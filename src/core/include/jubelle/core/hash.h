// jubelle_core: deterministic, seedless hashing for container keys
// (T-M01-02; SPEC-002-R-115, R-116, R-120, R-121, R-122).
//
// Every hash here is a pure function of the key's value: no seed, no
// per-process randomisation, no memory address, no std::hash (whose results
// the C++ standard leaves to each library). The same key gives the same 64-bit
// hash on every platform, compiler, build flavour and run, so that the
// persistent hash map's structure and iteration order (jubelle/core/
// persistent_map.h) are the same on Windows and macOS.
//
// Building blocks:
// - fnv1a64: the 64-bit FNV-1a hash of a byte string (Fowler, Noll and Vo;
//   public domain; offset basis 14695981039346656037, prime 1099511628211),
//   written from the published definition.
// - mix64: a bijective 64-bit finaliser (xor-shift and multiply rounds with
//   the constants of the SplitMix64 output function, Steele, Lea and Flood
//   2014, the generator SPEC-002-R-121 names). Being a bijection, it maps
//   distinct integers to distinct hashes.
// - hash_combine: combines two hashes in an order-dependent way.
//
// Integers are hashed by mathematical value: a signed value is sign-extended
// to 64 bits and an unsigned value zero-extended, so 5 has the same hash as an
// int, a std::uint8_t or a std::uint64_t. Byte strings are hashed by their
// bytes (UTF-8 for text); no locale or collation is involved (SPEC-002-R-120).
//
// There is deliberately no hash for pointers or floating-point values:
// hashing an address breaks determinism (SPEC-002-R-116), and floating-point
// keys have several representations of equal values (+0 and -0). Using such a
// key is a compile-time error.
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/rational.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace jubelle::core {

using HashValue = std::uint64_t;

inline constexpr HashValue fnv1a64_offset_basis = 14695981039346656037u;
inline constexpr HashValue fnv1a64_prime = 1099511628211u;

// The bijective finaliser.
constexpr HashValue mix64(HashValue x) noexcept {
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9u;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBu;
    return x ^ (x >> 31);
}

// FNV-1a over bytes, continuing from `state` (fnv1a64_offset_basis to start).
constexpr HashValue fnv1a64(std::string_view bytes, HashValue state = fnv1a64_offset_basis) noexcept {
    for (const char c : bytes) {
        state ^= static_cast<HashValue>(static_cast<unsigned char>(c));
        state *= fnv1a64_prime;
    }
    return state;
}

// The hash of a byte string: FNV-1a, then the finaliser so that every input
// bit affects the low bits the hash map uses first, combined with the length.
// Defined out of line in hash.cpp.
HashValue hash_bytes(std::string_view bytes) noexcept;
HashValue hash_bytes(std::span<const std::byte> bytes) noexcept;

// The hash of an unsigned 64-bit value.
constexpr HashValue hash_u64(std::uint64_t value) noexcept {
    return mix64(value);
}

// Combines an accumulated hash with the hash of the next component. Order
// matters: hash_combine(a, b) != hash_combine(b, a) in general.
constexpr HashValue hash_combine(HashValue seed, HashValue value) noexcept {
    return mix64(seed + 0x9E3779B97F4A7C15u + mix64(value ^ 0x5851F42D4C957F2Du));
}

// The stable hash of a key type. Specialise it for model key types; the
// primary template is deliberately undefined.
template <class T>
struct StableHash;

template <std::integral T>
struct StableHash<T> {
    constexpr HashValue operator()(T value) const noexcept {
        if constexpr (std::is_signed_v<T>) {
            // Sign extension, then the two's complement bit pattern
            // (well-defined in C++20).
            return hash_u64(static_cast<std::uint64_t>(static_cast<std::int64_t>(value)));
        } else {
            return hash_u64(static_cast<std::uint64_t>(value));
        }
    }
};

template <class T>
    requires std::is_enum_v<T>
struct StableHash<T> {
    constexpr HashValue operator()(T value) const noexcept {
        return StableHash<std::underlying_type_t<T>>{}(static_cast<std::underlying_type_t<T>>(value));
    }
};

template <>
struct StableHash<Id> {
    constexpr HashValue operator()(Id id) const noexcept { return hash_u64(id.value()); }
};

template <>
struct StableHash<Rational> {
    constexpr HashValue operator()(const Rational& r) const noexcept {
        // Rationals are normalised, so equal values have equal components.
        return hash_combine(StableHash<std::int64_t>{}(r.num()), StableHash<std::int64_t>{}(r.den()));
    }
};

template <>
struct StableHash<std::string_view> {
    HashValue operator()(std::string_view s) const noexcept { return hash_bytes(s); }
};

template <>
struct StableHash<std::string> {
    HashValue operator()(const std::string& s) const noexcept { return hash_bytes(std::string_view(s)); }
};

// A hash usable by the persistent containers: noexcept, returns HashValue.
template <class H, class K>
concept KeyHasher = std::is_nothrow_default_constructible_v<H> && requires(const H& h, const K& k) {
    { h(k) } noexcept -> std::same_as<HashValue>;
};

// True when StableHash<K> is defined (complete) and usable.
template <class K>
concept StablyHashable = requires { sizeof(StableHash<K>); } && KeyHasher<StableHash<K>, K>;

} // namespace jubelle::core
