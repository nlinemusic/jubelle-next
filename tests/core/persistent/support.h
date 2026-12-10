// Test support for the persistent-container tests (T-M01-02): leak checks,
// an element type whose copy can be made to fail, and deliberately weak
// hashes that force deep tries and full-hash collisions.
#pragma once

#include "jubelle/core/hash.h"
#include "jubelle/core/persistent_common.h"

#include <cstdint>
#include <stdexcept>

namespace jubelle::test {

// Live persistent nodes now; tests compare before and after a scope.
inline std::int64_t live_nodes() noexcept {
    return core::persistent_stats().live_nodes;
}

// An element whose copy throws when copies_left reaches zero (per thread).
struct Fragile {
    static inline thread_local std::int64_t copies_left = -1; // -1: never throw
    static inline thread_local std::int64_t alive = 0;
    std::uint64_t value = 0;

    explicit Fragile(std::uint64_t v) noexcept : value(v) { ++alive; }
    Fragile(const Fragile& other) : value(other.value) {
        if (copies_left == 0) {
            copies_left = -1;
            throw std::runtime_error("injected copy failure");
        }
        if (copies_left > 0) {
            --copies_left;
        }
        ++alive;
    }
    Fragile& operator=(const Fragile&) = delete;
    ~Fragile() { --alive; }
    friend bool operator==(const Fragile& a, const Fragile& b) noexcept { return a.value == b.value; }
    friend bool operator<(const Fragile& a, const Fragile& b) noexcept { return a.value < b.value; }
};

// Only 8 distinct hashes: most keys collide on the full 64 bits.
struct CollidingHash {
    core::HashValue operator()(std::uint64_t k) const noexcept { return core::hash_u64(k % 8); }
};

// Hashes that agree on their low 60 bits: every key pair needs all levels.
struct DeepHash {
    core::HashValue operator()(std::uint64_t k) const noexcept { return (k % 16) << 60; }
};

// The identity: a predictable layout for shape tests.
struct IdentityHash {
    core::HashValue operator()(std::uint64_t k) const noexcept { return k; }
};

} // namespace jubelle::test

namespace jubelle::core {
template <>
struct StableHash<test::Fragile> {
    HashValue operator()(const test::Fragile& f) const noexcept { return hash_u64(f.value); }
};
} // namespace jubelle::core
