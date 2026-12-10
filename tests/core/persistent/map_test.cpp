// Unit tests of PersistentMap (T-M01-02; SPEC-001-R-182, R-183, R-185;
// SPEC-002-R-25, R-27, R-78, R-90, R-115, R-116).
#include "jubelle/core/persistent_map.h"

#include "support.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using namespace jubelle::core;
using jubelle::test::CollidingHash;
using jubelle::test::DeepHash;
using jubelle::test::Fragile;
using jubelle::test::IdentityHash;
using jubelle::test::live_nodes;

namespace {
using Map = PersistentMap<std::uint64_t, std::uint64_t>;

template <class M>
M build(const std::vector<std::uint64_t>& keys) {
    M m;
    for (const std::uint64_t k : keys) {
        m = m.set(k, k * 10).value();
    }
    return m;
}

template <class M>
std::vector<std::uint64_t> keys_in_order(const M& m) {
    std::vector<std::uint64_t> out;
    for (const auto& [k, v] : m) {
        out.push_back(k);
    }
    return out;
}
} // namespace

TEST_CASE("SPEC-001-R-182 a map version never changes after later operations", "[persistent][map]") {
    const Map m0;
    const Map m1 = m0.set(1, 100).value();
    const Map m2 = m1.set(2, 200).value();
    const Map m3 = m2.set(1, 111).value();
    const Map m4 = m3.erase(2).value();
    CHECK(m0.empty());
    CHECK(m1.size() == 1);
    CHECK(*m1.find(1) == 100);
    CHECK(m1.find(2) == nullptr);
    CHECK(m2.size() == 2);
    CHECK(*m2.find(1) == 100);
    CHECK(*m3.find(1) == 111);
    CHECK(m3.size() == 2);
    CHECK(m4.size() == 1);
    CHECK_FALSE(m4.contains(2));
    CHECK(*m4.find(1) == 111);
}

TEST_CASE("SPEC-001-R-183 a map snapshot is O(1) and an update copies one path", "[persistent][map]") {
    std::vector<std::uint64_t> keys;
    for (std::uint64_t k = 1; k <= 100000; ++k) {
        keys.push_back(k);
    }
    const Map big = build<Map>(keys);
    const auto before = persistent_stats();
    const Map snapshot = big;
    CHECK(persistent_stats().allocated_nodes_total == before.allocated_nodes_total);
    CHECK(snapshot.same_root(big));
    const Map changed = big.set(54321, 1).value();
    const auto allocated = persistent_stats().allocated_nodes_total - before.allocated_nodes_total;
    CHECK(allocated >= 1);
    CHECK(static_cast<std::size_t>(allocated) <= big.max_depth());
    CHECK(*changed.find(54321) == 1);
    CHECK(*big.find(54321) == 543210);
    CHECK(changed.size() == big.size());
    // log32(100000) is about 3.3; a few key pairs share longer hash prefixes.
    // The hash is fixed, so the depth is too (7 for these keys).
    CHECK(big.max_depth() <= 8);
}

TEST_CASE("SPEC-002-R-116 map iteration order depends only on the key set", "[persistent][map]") {
    std::vector<std::uint64_t> keys;
    for (std::uint64_t k = 1; k <= 3000; ++k) {
        keys.push_back(k * 7919);
    }
    const Map forward = build<Map>(keys);
    std::vector<std::uint64_t> reversed(keys.rbegin(), keys.rend());
    const Map backward = build<Map>(reversed);
    // A history with extra keys inserted and erased again.
    Map detour = build<Map>(reversed);
    for (std::uint64_t k = 1; k <= 500; ++k) {
        detour = detour.set(k * 13, 0).value();
    }
    for (std::uint64_t k = 1; k <= 500; ++k) {
        if ((k * 13) % 7919 != 0) {
            detour = detour.erase(k * 13).value();
        }
    }
    CHECK(keys_in_order(forward) == keys_in_order(backward));
    CHECK(keys_in_order(forward) == keys_in_order(detour));
    CHECK(forward == backward);
    CHECK(forward == detour);
    CHECK(forward.reachable_nodes() == detour.reachable_nodes());
}

TEST_CASE("SPEC-002-R-115 map iteration order is a frozen function of the keys", "[persistent][map]") {
    // D1 across platforms: the first keys of 1..1000 in trie order, and a
    // digest of the whole order, are fixed constants.
    std::vector<std::uint64_t> keys;
    for (std::uint64_t k = 1; k <= 1000; ++k) {
        keys.push_back(k);
    }
    const auto order = keys_in_order(build<Map>(keys));
    REQUIRE(order.size() == 1000);
    HashValue digest = 0;
    for (const std::uint64_t k : order) {
        digest = hash_combine(digest, k);
    }
    CHECK(order.front() == 143);
    CHECK(digest == 0x7608394a16cee988u);
}

TEST_CASE("SPEC-002-R-116 full-hash collisions are kept in key order", "[persistent][map]") {
    using CMap = PersistentMap<std::uint64_t, std::uint64_t, CollidingHash>;
    std::vector<std::uint64_t> keys;
    for (std::uint64_t k = 0; k < 400; ++k) {
        keys.push_back((k * 37) % 400);
    }
    const CMap m = build<CMap>(keys);
    CHECK(m.size() == 400);
    for (std::uint64_t k = 0; k < 400; ++k) {
        REQUIRE(m.find(k) != nullptr);
        CHECK(*m.find(k) == k * 10);
    }
    CHECK(m.find(400) == nullptr);
    // Keys with the same hash appear consecutively and ascending.
    const auto order = keys_in_order(m);
    for (std::size_t i = 1; i < order.size(); ++i) {
        if (order[i] % 8 == order[i - 1] % 8) {
            CHECK(order[i - 1] < order[i]);
        }
    }
    CMap e = m;
    for (std::uint64_t k = 0; k < 400; k += 2) {
        e = e.erase(k).value();
    }
    CHECK(e.size() == 200);
    CHECK(e.find(2) == nullptr);
    CHECK(*e.find(3) == 30);
}

TEST_CASE("SPEC-001-R-183 keys that share 60 hash bits use every level and contract on erase", "[persistent][map]") {
    using DMap = PersistentMap<std::uint64_t, std::uint64_t, DeepHash>;
    DMap m = DMap().set(1, 1).value().set(2, 2).value();
    CHECK(m.max_depth() == 13); // 12 single-child branches, then a two-entry branch
    m = m.erase(2).value();
    CHECK(m.max_depth() == 1); // contracted back to the root
    CHECK(*m.find(1) == 1);
    const DMap single = DMap().set(1, 1).value();
    CHECK(m == single);
    CHECK(m.reachable_nodes() == 1);
}

TEST_CASE("SPEC-001-R-183 erasing an absent key shares the whole map", "[persistent][map]") {
    const Map m = build<Map>({1, 2, 3});
    const Map n = m.erase(4).value();
    CHECK(n.same_root(m));
    CHECK(Map().erase(1).value().empty());
}

TEST_CASE("SPEC-002-R-90 map allocation failure is memory.E-NOMEM and leaks nothing", "[persistent][map]") {
    if (!persistent_detail::allocation_failure_injection_available()) {
        SKIP("failure injection is compiled only into builds with check level 2 or more");
    }
    const std::int64_t baseline = live_nodes();
    {
        std::vector<std::uint64_t> keys;
        for (std::uint64_t k = 1; k <= 20000; ++k) {
            keys.push_back(k);
        }
        const Map m = build<Map>(keys);
        const std::int64_t with_m = live_nodes();
        for (std::int64_t k = 0; k < 4; ++k) {
            persistent_detail::inject_allocation_failure_after(k);
            auto r = m.set(777777, 1);
            persistent_detail::inject_allocation_failure_after(-1);
            if (r.has_value()) {
                break; // fewer allocations than k+1: the operation completed
            }
            CHECK(r.error().code() == ErrorCode::memory_nomem);
            CHECK(live_nodes() == with_m);
        }
        persistent_detail::inject_allocation_failure_after(0);
        auto e = m.erase(5);
        persistent_detail::inject_allocation_failure_after(-1);
        REQUIRE_FALSE(e.has_value());
        CHECK(e.error().code() == ErrorCode::memory_nomem);
        CHECK(live_nodes() == with_m);
        CHECK(m.size() == 20000);
        CHECK(m.contains(5));
    }
    CHECK(live_nodes() == baseline);
}

TEST_CASE("SPEC-002-R-182 a map entry copy failure is reported and leaks nothing", "[persistent][map]") {
    const std::int64_t baseline = live_nodes();
    {
        using FMap = PersistentMap<Fragile, Fragile>;
        FMap m;
        for (std::uint64_t i = 0; i < 300; ++i) {
            m = m.set(Fragile(i), Fragile(i)).value();
        }
        const std::int64_t alive = Fragile::alive;
        Fragile::copies_left = 5;
        auto r = m.set(Fragile(7), Fragile(70));
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code() == ErrorCode::internal_contract);
        CHECK(Fragile::alive == alive);
        CHECK(m.find(Fragile(7))->value == 7);
        Fragile::copies_left = -1;
    }
    CHECK(live_nodes() == baseline);
    CHECK(Fragile::alive == 0);
}

TEST_CASE("SPEC-001-R-185 SPEC-002-R-27 map nodes are freed when the last version is dropped", "[persistent][map]") {
    const std::int64_t baseline = live_nodes();
    {
        PersistentMap<std::string, std::string> m;
        for (int i = 0; i < 2000; ++i) {
            m = m.set("key " + std::to_string(i), std::string(30, 'x')).value();
        }
        auto n = m.erase("key 5").value();
        CHECK(n.size() == 1999);
        CHECK(m.size() == 2000);
        CHECK(*m.find("key 1999") == std::string(30, 'x'));
    }
    CHECK(live_nodes() == baseline);
}

TEST_CASE("SPEC-001-R-183 identity-hash layout puts small keys in one root node", "[persistent][map]") {
    using IMap = PersistentMap<std::uint64_t, std::uint64_t, IdentityHash>;
    std::vector<std::uint64_t> keys;
    for (std::uint64_t k = 0; k < 32; ++k) {
        keys.push_back(31 - k);
    }
    const IMap m = build<IMap>(keys);
    CHECK(m.reachable_nodes() == 1);
    const auto order = keys_in_order(m);
    CHECK(std::is_sorted(order.begin(), order.end()));
}
