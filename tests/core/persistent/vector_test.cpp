// Unit tests of PersistentVector (T-M01-02; SPEC-001-R-182, R-183, R-185;
// SPEC-002-R-25, R-27, R-78, R-90, R-116).
#include "jubelle/core/persistent_vector.h"

#include "support.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <vector>

using namespace jubelle::core;
using jubelle::test::Fragile;
using jubelle::test::live_nodes;

namespace {
using Vec = PersistentVector<std::uint64_t>;

Vec iota(std::size_t n) {
    std::vector<std::uint64_t> v(n);
    for (std::size_t i = 0; i < n; ++i) {
        v[i] = i;
    }
    return Vec::from(std::span<const std::uint64_t>(v)).value();
}
} // namespace

TEST_CASE("SPEC-001-R-182 a vector version never changes after later operations", "[persistent][vector]") {
    Vec v0;
    Vec v1 = v0.push_back(10).value();
    Vec v2 = v1.push_back(20).value();
    Vec v3 = v2.set(0, 99).value();
    Vec v4 = v3.pop_back().value();
    CHECK(v0.empty());
    REQUIRE(v1.size() == 1);
    CHECK(v1[0] == 10);
    REQUIRE(v2.size() == 2);
    CHECK(v2[0] == 10);
    CHECK(v2[1] == 20);
    CHECK(v3[0] == 99);
    CHECK(v3[1] == 20);
    REQUIRE(v4.size() == 1);
    CHECK(v4[0] == 99);
}

TEST_CASE("SPEC-001-R-183 a vector snapshot is O(1) and an update copies one path", "[persistent][vector]") {
    const Vec big = iota(100000);
    CHECK(big.height() == 3); // 32^4 > 100000 > 32^3
    const auto before = persistent_stats();
    const Vec snapshot = big; // a snapshot: no allocation
    CHECK(persistent_stats().allocated_nodes_total == before.allocated_nodes_total);
    CHECK(snapshot.same_root(big));

    const Vec changed = big.set(54321, 7).value();
    const auto after = persistent_stats();
    // One node per level: height + 1 nodes.
    CHECK(after.allocated_nodes_total - before.allocated_nodes_total == 4);
    CHECK(changed[54321] == 7);
    CHECK(big[54321] == 54321);
    CHECK(changed.size() == big.size());
}

TEST_CASE("SPEC-001-R-183 push_back and pop_back keep a canonical shape", "[persistent][vector]") {
    Vec v;
    for (std::uint64_t i = 0; i < 1100; ++i) {
        v = v.push_back(i).value();
    }
    CHECK(v.height() == 2);
    CHECK(v == iota(1100));
    for (std::size_t n = 1100; n > 1024; --n) {
        v = v.pop_back().value();
    }
    CHECK(v.height() == 1); // 1024 = 32^2 fits under one level of branches
    CHECK(v == iota(1024));
    CHECK(v.reachable_nodes() == iota(1024).reachable_nodes());
    for (std::size_t n = 1024; n > 0; --n) {
        v = v.pop_back().value();
    }
    CHECK(v.empty());
    CHECK(v.height() == 0);
}

TEST_CASE("SPEC-002-R-116 vector iteration is in index order", "[persistent][vector]") {
    const Vec v = iota(5000);
    std::uint64_t expected = 0;
    for (const std::uint64_t x : v) {
        REQUIRE(x == expected);
        ++expected;
    }
    CHECK(expected == 5000);
    CHECK(Vec().begin() == Vec().end());
}

TEST_CASE("SPEC-002-R-78 vector preconditions are reported as results", "[persistent][vector]") {
    const Vec v = iota(3);
    auto bad_set = v.set(3, 1);
    REQUIRE_FALSE(bad_set.has_value());
    CHECK(bad_set.error().code() == ErrorCode::model_precondition);
    auto bad_pop = Vec().pop_back();
    REQUIRE_FALSE(bad_pop.has_value());
    CHECK(bad_pop.error().code() == ErrorCode::model_precondition);
    CHECK(v.find(3) == nullptr);
    REQUIRE(v.find(2) != nullptr);
    CHECK(*v.find(2) == 2);
}

TEST_CASE("SPEC-002-R-90 vector allocation failure is memory.E-NOMEM and leaks nothing", "[persistent][vector]") {
    if (!persistent_detail::allocation_failure_injection_available()) {
        SKIP("failure injection is compiled only into builds with check level 2 or more");
    }
    const std::int64_t baseline = live_nodes();
    {
        const Vec v = iota(40000);
        const std::int64_t with_v = live_nodes();
        for (std::int64_t k = 0; k < 4; ++k) {
            persistent_detail::inject_allocation_failure_after(k);
            auto r = v.set(39999, 1);
            REQUIRE_FALSE(r.has_value());
            CHECK(r.error().code() == ErrorCode::memory_nomem);
            CHECK(live_nodes() == with_v);
            CHECK(v[39999] == 39999);
        }
        persistent_detail::inject_allocation_failure_after(1);
        auto p = v.push_back(5);
        CHECK_FALSE(p.has_value());
        persistent_detail::inject_allocation_failure_after(0);
        auto q = v.pop_back();
        CHECK_FALSE(q.has_value());
        persistent_detail::inject_allocation_failure_after(-1);
        CHECK(live_nodes() == with_v);
        CHECK(v == iota(40000));
    }
    CHECK(live_nodes() == baseline);
}

TEST_CASE("SPEC-002-R-182 an element copy failure is reported and leaks nothing", "[persistent][vector]") {
    const std::int64_t baseline = live_nodes();
    {
        PersistentVector<Fragile> v;
        for (std::uint64_t i = 0; i < 20; ++i) {
            v = v.push_back(Fragile(i)).value();
        }
        const std::int64_t alive = Fragile::alive;
        Fragile::copies_left = 7; // fails while copying the leaf
        auto r = v.set(3, Fragile(100));
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code() == ErrorCode::internal_contract);
        CHECK(Fragile::alive == alive);
        CHECK(v[3].value == 3);
        Fragile::copies_left = -1;
    }
    CHECK(live_nodes() == baseline);
    CHECK(Fragile::alive == 0);
}

TEST_CASE("SPEC-001-R-185 SPEC-002-R-25 vector nodes are freed when the last version is dropped", "[persistent][vector]") {
    const std::int64_t baseline = live_nodes();
    {
        Vec a = iota(70000);
        Vec b = a.set(1, 2).value();
        Vec c = b.push_back(3).value();
        a = Vec();
        CHECK(c[1] == 2);
        CHECK(live_nodes() > baseline);
    }
    CHECK(live_nodes() == baseline);
}

TEST_CASE("SPEC-002-R-27 a vector of strings releases its elements", "[persistent][vector]") {
    const std::int64_t baseline = live_nodes();
    {
        PersistentVector<std::string> v;
        for (int i = 0; i < 100; ++i) {
            v = v.push_back(std::string(40, static_cast<char>('a' + i % 26))).value();
        }
        CHECK(v[99] == std::string(40, static_cast<char>('a' + 99 % 26)));
    }
    CHECK(live_nodes() == baseline);
}
