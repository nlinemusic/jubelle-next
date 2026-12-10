// Property tests of the persistent containers against std::vector and
// std::map (T-M01-02 acceptance: at least 10^5 random operation sequences per
// container; SPEC-001-R-182, R-183; SPEC-002-R-116; SPEC-901-R-25, R-26 seeds).
//
// Each case starts from one of several prebuilt bases (sizes chosen at the
// trie's boundaries), applies a random sequence of operations to the
// persistent container and to a std reference side by side, sometimes
// continues from an earlier version (persistence), and checks every version
// and the base at the end. Seeds are reported by run_property (property.h);
// JUBELLE_PROPERTY_CASE_SEED replays one case.
#include "jubelle/core/persistent_map.h"
#include "jubelle/core/persistent_vector.h"

#include "property.h"
#include "support.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace jubelle::core;
using jubelle::test::CollidingHash;
using jubelle::test::DeepHash;
using jubelle::test::live_nodes;
using jubelle::test::run_property;
using jubelle::test::SplitMix64;

namespace {

constexpr std::uint64_t cases_per_container = 100000;

using Vec = PersistentVector<std::uint64_t>;
using Ref = std::vector<std::uint64_t>;

bool same(const Vec& p, const Ref& r) {
    if (p.size() != r.size()) {
        return false;
    }
    std::size_t i = 0;
    for (const std::uint64_t x : p) {
        if (x != r[i]) {
            return false;
        }
        ++i;
    }
    return i == r.size();
}

struct VecBase {
    Vec p;
    Ref r;
};

std::vector<VecBase> make_vector_bases() {
    std::vector<VecBase> bases;
    for (const std::size_t n : {0u, 1u, 31u, 32u, 33u, 1023u, 1024u, 1025u, 32769u}) {
        Ref r(n);
        for (std::size_t i = 0; i < n; ++i) {
            r[i] = i * 3 + 1;
        }
        bases.push_back({Vec::from(std::span<const std::uint64_t>(r)).value(), r});
    }
    return bases;
}

template <class Hash>
using MapT = PersistentMap<std::uint64_t, std::uint64_t, Hash>;
using RefMap = std::map<std::uint64_t, std::uint64_t>;

template <class Hash>
bool same(const MapT<Hash>& p, const RefMap& r) {
    if (p.size() != r.size()) {
        return false;
    }
    std::size_t seen = 0;
    for (const auto& [k, v] : p) {
        const auto it = r.find(k);
        if (it == r.end() || it->second != v) {
            return false;
        }
        ++seen;
    }
    if (seen != r.size()) {
        return false;
    }
    for (const auto& [k, v] : r) {
        const std::uint64_t* found = p.find(k);
        if (found == nullptr || *found != v) {
            return false;
        }
    }
    return true;
}

// The canonical-shape property: building the same contents from scratch, in
// sorted order, gives an equal map with the identical iteration order.
template <class Hash>
bool canonical(const MapT<Hash>& p, const RefMap& r) {
    MapT<Hash> fresh;
    for (const auto& [k, v] : r) {
        fresh = fresh.set(k, v).value();
    }
    if (!(fresh == p) || fresh.reachable_nodes() != p.reachable_nodes()) {
        return false;
    }
    auto a = p.begin();
    auto b = fresh.begin();
    for (; a != p.end() && b != fresh.end(); ++a, ++b) {
        if (a->first != b->first) {
            return false;
        }
    }
    return a == p.end() && b == fresh.end();
}

template <class Hash>
struct MapBase {
    MapT<Hash> p;
    RefMap r;
};

template <class Hash>
std::vector<MapBase<Hash>> make_map_bases() {
    std::vector<MapBase<Hash>> bases;
    for (const std::uint64_t n : {0u, 1u, 2u, 33u, 300u, 20000u}) {
        MapBase<Hash> b;
        for (std::uint64_t k = 0; k < n; ++k) {
            b.p = b.p.set(k * 5, k).value();
            b.r[k * 5] = k;
        }
        bases.push_back(std::move(b));
    }
    return bases;
}

template <class Hash>
bool map_case(SplitMix64& rng, std::string& message, const std::vector<MapBase<Hash>>& bases) {
    // Small bases mostly; the 20000-key base in 1% of cases.
    std::size_t bi = static_cast<std::size_t>(rng.below(bases.size() - 1));
    if (rng.below(100) == 0) {
        bi = bases.size() - 1;
    }
    const MapBase<Hash>& base = bases[bi];
    const std::uint64_t universe = std::uint64_t{1} << (4 + rng.below(10)); // 16 .. 8192
    std::vector<std::pair<MapT<Hash>, RefMap>> versions;
    MapT<Hash> p = base.p;
    RefMap r = base.r;
    const bool keep_history = base.r.size() <= 300;
    const std::uint64_t steps = 1 + rng.below(24);
    for (std::uint64_t s = 0; s < steps; ++s) {
        const std::uint64_t op = rng.below(100);
        const std::uint64_t key = rng.below(universe) * (rng.below(2) == 0 ? 5 : 1);
        if (op < 50) {
            const std::uint64_t value = rng.next();
            auto next = p.set(key, value);
            if (!next) {
                message = "set failed";
                return false;
            }
            p = std::move(next).value();
            r[key] = value;
        } else if (op < 80) {
            auto next = p.erase(key);
            if (!next) {
                message = "erase failed";
                return false;
            }
            p = std::move(next).value();
            r.erase(key);
        } else if (op < 92) {
            const std::uint64_t* found = p.find(key);
            const auto it = r.find(key);
            if ((found == nullptr) != (it == r.end()) || (found != nullptr && *found != it->second)) {
                message = "find disagrees with std::map for key " + std::to_string(key);
                return false;
            }
        } else if (!versions.empty()) {
            // Continue from an earlier version.
            const auto& v = versions[static_cast<std::size_t>(rng.below(versions.size()))];
            p = v.first;
            r = v.second;
        }
        if (p.size() != r.size()) {
            message = "size disagrees after operation " + std::to_string(s);
            return false;
        }
        if (keep_history) {
            versions.emplace_back(p, r);
        }
    }
    if (!same(p, r)) {
        message = "final version differs from std::map";
        return false;
    }
    if (r.size() <= 400 && !canonical(p, r)) {
        message = "shape or iteration order depends on history";
        return false;
    }
    for (const auto& [vp, vr] : versions) {
        if (!same(vp, vr)) {
            message = "an earlier version changed";
            return false;
        }
    }
    if (!same(base.p, base.r)) {
        message = "the base changed";
        return false;
    }
    return true;
}

} // namespace

TEST_CASE("SPEC-001-R-182 SPEC-001-R-183 persistent vector equals std::vector over 10^5 random sequences",
          "[persistent][vector][property]") {
    const std::int64_t baseline = live_nodes();
    {
        const auto bases = make_vector_bases();
        const auto outcome = run_property(0x5045525356454301u, cases_per_container, [&](SplitMix64& rng, std::string& message) {
            std::size_t bi = static_cast<std::size_t>(rng.below(bases.size() - 1));
            if (rng.below(200) == 0) {
                bi = bases.size() - 1; // the 32769-element base, 0.5% of cases
            }
            const VecBase& base = bases[bi];
            const bool keep_history = base.r.size() <= 1025;
            std::vector<std::pair<Vec, Ref>> versions;
            Vec p = base.p;
            Ref r = base.r;
            const std::uint64_t steps = 1 + rng.below(24);
            for (std::uint64_t s = 0; s < steps; ++s) {
                const std::uint64_t op = rng.below(100);
                if (op < 35) {
                    const std::uint64_t value = rng.next();
                    p = p.push_back(value).value();
                    r.push_back(value);
                } else if (op < 55) {
                    auto next = p.pop_back();
                    if (r.empty()) {
                        if (next.has_value() || next.error().code() != ErrorCode::model_precondition) {
                            message = "pop_back on an empty vector did not fail with E-PRECONDITION";
                            return false;
                        }
                    } else {
                        p = std::move(next).value();
                        r.pop_back();
                    }
                } else if (op < 92) {
                    const std::size_t i = static_cast<std::size_t>(rng.below(r.size() + 1));
                    const std::uint64_t value = rng.next();
                    auto next = p.set(i, value);
                    if (i == r.size()) {
                        if (next.has_value()) {
                            message = "set past the end succeeded";
                            return false;
                        }
                    } else {
                        p = std::move(next).value();
                        r[i] = value;
                        if (p[i] != value) {
                            message = "set value not visible at index " + std::to_string(i);
                            return false;
                        }
                    }
                } else if (!versions.empty()) {
                    const auto& v = versions[static_cast<std::size_t>(rng.below(versions.size()))];
                    p = v.first;
                    r = v.second;
                }
                if (p.size() != r.size() || p.find(r.size()) != nullptr ||
                    (!r.empty() && *p.find(r.size() - 1) != r.back())) {
                    message = "size or last element disagrees after operation " + std::to_string(s);
                    return false;
                }
                if (keep_history) {
                    versions.emplace_back(p, r);
                }
            }
            if (!same(p, r)) {
                message = "final version differs from std::vector";
                return false;
            }
            // Canonical shape: rebuilding from the contents gives an equal
            // vector with the same number of nodes.
            if (r.size() <= 1100) {
                const Vec fresh = Vec::from(std::span<const std::uint64_t>(r)).value();
                if (!(fresh == p) || fresh.reachable_nodes() != p.reachable_nodes() || fresh.height() != p.height()) {
                    message = "shape depends on history";
                    return false;
                }
            }
            for (const auto& [vp, vr] : versions) {
                if (!same(vp, vr)) {
                    message = "an earlier version changed";
                    return false;
                }
            }
            if (!same(base.p, base.r)) {
                message = "the base changed";
                return false;
            }
            return true;
        });
        INFO(outcome.report());
        CHECK(outcome.cases_run == (outcome.replay ? 1u : cases_per_container));
        CHECK(outcome.failures == 0);
    }
    CHECK(live_nodes() == baseline);
}

TEST_CASE("SPEC-001-R-182 SPEC-001-R-183 SPEC-002-R-116 persistent map equals std::map over 10^5 random sequences",
          "[persistent][map][property]") {
    const std::int64_t baseline = live_nodes();
    {
        // Three hash policies share the cases: the stable hash (most), a hash
        // with full 64-bit collisions, and one that forces the deepest tries.
        const auto stable_bases = make_map_bases<StableHash<std::uint64_t>>();
        const auto colliding_bases = make_map_bases<CollidingHash>();
        const auto deep_bases = make_map_bases<DeepHash>();
        const auto outcome = run_property(0x5045525348414d01u, cases_per_container, [&](SplitMix64& rng, std::string& message) {
            const std::uint64_t policy = rng.below(10);
            if (policy < 6) {
                return map_case(rng, message, stable_bases);
            }
            if (policy < 8) {
                return map_case(rng, message, colliding_bases);
            }
            return map_case(rng, message, deep_bases);
        });
        INFO(outcome.report());
        CHECK(outcome.cases_run == (outcome.replay ? 1u : cases_per_container));
        CHECK(outcome.failures == 0);
    }
    CHECK(live_nodes() == baseline);
}
