// jubelle_editing: the value codec of the fragment serialisation
// (SPEC-021-R-107, section 10.7), T-M02-06.
//
// A small JSON writer and reader, and an encoder and decoder of the model's
// stored values written once for every value type: integers, enumerations
// (as their underlying number), text, rationals, IDs, spelled pitches and
// intervals, optionals, boxes, lists, variants (as [alternative, value]) and
// aggregates (as the list of their fields in declaration order). The output
// is canonical: the same value always gives the same bytes.
// [confirm] SPEC-010-R-30's subtree encoding (named members by SPEC-010
// section 5.3) is not implemented in this repository; this encoding names
// fields by position, so it is tied to the fragment format version
// (fragment_format_version, clipboard.h), which must change whenever a
// stored type's fields change.
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/rational.h"
#include "jubelle/model/organisation.h"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace jubelle::editing::clip::codec {

// A decoding failure (malformed or unknown data): caught at the public
// functions and returned as a refusal.
struct Malformed {};
// A value this encoding has no form for (a kind that never appears in a
// fragment).
struct Unsupported {};

// --- JSON values ----------------------------------------------------------------------

struct Json {
    enum class Kind : std::uint8_t { null, boolean, number, string, array, object };
    Kind kind = Kind::null;
    bool boolean = false;
    std::string text; // a number's digits, or a string's decoded text
    std::vector<Json> items;        // an array's items, or an object's member values
    std::vector<std::string> keys;  // an object's member names, in order
    const Json* member(std::string_view key) const {
        if (kind != Kind::object) return nullptr;
        for (std::size_t i = 0; i < keys.size(); ++i)
            if (keys[i] == key) return &items[i];
        return nullptr;
    }
    const Json& at(std::string_view key) const {
        const Json* m = member(key);
        if (!m) throw Malformed{};
        return *m;
    }
};

// Parses one JSON document (RFC 8259; numbers kept as text). Throws
// Malformed. Nesting deeper than 256 levels is refused.
Json parse(std::string_view text);

void put_string(std::string& out, std::string_view s);
inline void put_int(std::string& out, std::int64_t v) {
    char buf[24];
    auto r = std::to_chars(buf, buf + sizeof buf, v);
    out.append(buf, r.ptr);
}
inline void put_uint(std::string& out, std::uint64_t v) {
    char buf[24];
    auto r = std::to_chars(buf, buf + sizeof buf, v);
    out.append(buf, r.ptr);
}
std::int64_t get_int(const Json& j);
std::uint64_t get_uint(const Json& j);
const std::string& get_text(const Json& j);
const std::vector<Json>& get_array(const Json& j, std::size_t size = static_cast<std::size_t>(-1));

// --- Field access of aggregates ----------------------------------------------------------

namespace detail {

struct AnyField {
    template <class U>
    operator U() const; // never defined: used in unevaluated contexts only
};
template <class T, std::size_t... I>
constexpr bool init_with(std::index_sequence<I...>) {
    return requires { T{(void(I), AnyField{})...}; };
}
template <class T, std::size_t N = 0>
constexpr std::size_t field_count() {
    if constexpr (N > 40) return 41;
    else if constexpr (!init_with<T>(std::make_index_sequence<N + 1>{})) return N;
    else return field_count<T, N + 1>();
}

// Calls f on each field of an aggregate with N fields (N = 1 to 40), in
// declaration order.
template <std::size_t N, class T, class F>
void each_field(T& t, F&& f) {
    if constexpr (N == 1) {
        auto& [m0] = t;
        f(m0);
    } else if constexpr (N == 2) {
        auto& [m0, m1] = t;
        f(m0); f(m1);
    } else if constexpr (N == 3) {
        auto& [m0, m1, m2] = t;
        f(m0); f(m1); f(m2);
    } else if constexpr (N == 4) {
        auto& [m0, m1, m2, m3] = t;
        f(m0); f(m1); f(m2); f(m3);
    } else if constexpr (N == 5) {
        auto& [m0, m1, m2, m3, m4] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4);
    } else if constexpr (N == 6) {
        auto& [m0, m1, m2, m3, m4, m5] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5);
    } else if constexpr (N == 7) {
        auto& [m0, m1, m2, m3, m4, m5, m6] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6);
    } else if constexpr (N == 8) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7);
    } else if constexpr (N == 9) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8);
    } else if constexpr (N == 10) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9);
    } else if constexpr (N == 11) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10);
    } else if constexpr (N == 12) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11);
    } else if constexpr (N == 13) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12);
    } else if constexpr (N == 14) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13);
    } else if constexpr (N == 15) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14);
    } else if constexpr (N == 16) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15);
    } else if constexpr (N == 17) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16);
    } else if constexpr (N == 18) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17);
    } else if constexpr (N == 19) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18);
    } else if constexpr (N == 20) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19);
    } else if constexpr (N == 21) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20);
    } else if constexpr (N == 22) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21);
    } else if constexpr (N == 23) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22);
    } else if constexpr (N == 24) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23);
    } else if constexpr (N == 25) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24);
    } else if constexpr (N == 26) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25);
    } else if constexpr (N == 27) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26);
    } else if constexpr (N == 28) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27);
    } else if constexpr (N == 29) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28);
    } else if constexpr (N == 30) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29);
    } else if constexpr (N == 31) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30);
    } else if constexpr (N == 32) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31);
    } else if constexpr (N == 33) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32);
    } else if constexpr (N == 34) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32, m33] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32); f(m33);
    } else if constexpr (N == 35) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32, m33, m34] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32); f(m33); f(m34);
    } else if constexpr (N == 36) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32, m33, m34, m35] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32); f(m33); f(m34); f(m35);
    } else if constexpr (N == 37) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32, m33, m34, m35, m36] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32); f(m33); f(m34); f(m35); f(m36);
    } else if constexpr (N == 38) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32, m33, m34, m35, m36, m37] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32); f(m33); f(m34); f(m35); f(m36); f(m37);
    } else if constexpr (N == 39) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32, m33, m34, m35, m36, m37, m38] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32); f(m33); f(m34); f(m35); f(m36); f(m37); f(m38);
    } else if constexpr (N == 40) {
        auto& [m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32, m33, m34, m35, m36, m37, m38, m39] = t;
        f(m0); f(m1); f(m2); f(m3); f(m4); f(m5); f(m6); f(m7); f(m8); f(m9); f(m10); f(m11); f(m12); f(m13); f(m14); f(m15); f(m16); f(m17); f(m18); f(m19); f(m20); f(m21); f(m22); f(m23); f(m24); f(m25); f(m26); f(m27); f(m28); f(m29); f(m30); f(m31); f(m32); f(m33); f(m34); f(m35); f(m36); f(m37); f(m38); f(m39);
    } else {
        static_assert(N <= 40, "too many fields");
    }
}

template <class T>
struct is_optional : std::false_type {};
template <class T>
struct is_optional<std::optional<T>> : std::true_type {};
template <class T>
struct is_vector : std::false_type {};
template <class T, class A>
struct is_vector<std::vector<T, A>> : std::true_type {};
template <class T>
struct is_variant : std::false_type {};
template <class... T>
struct is_variant<std::variant<T...>> : std::true_type {};
template <class T>
struct is_boxed : std::false_type {};
template <class T>
struct is_boxed<model::Boxed<T>> : std::true_type {};
template <class T>
struct is_optional_box : std::false_type {};
template <class T>
struct is_optional_box<model::OptionalBox<T>> : std::true_type {};
template <class T>
struct is_pair : std::false_type {};
template <class A, class B>
struct is_pair<std::pair<A, B>> : std::true_type {};
template <class T>
struct is_array : std::false_type {};
template <class T, std::size_t N>
struct is_array<std::array<T, N>> : std::true_type {};
template <class T>
struct is_map : std::false_type {};
template <class K, class V, class C, class A>
struct is_map<std::map<K, V, C, A>> : std::true_type {};

} // namespace detail

// --- Encoding -----------------------------------------------------------------------------

template <class T>
void put(std::string& out, const T& v);

template <class V, std::size_t... I>
void put_variant(std::string& out, const V& v, std::index_sequence<I...>) {
    out += '[';
    put_uint(out, v.index());
    out += ',';
    ((v.index() == I ? put(out, std::get<I>(v)) : void()), ...);
    out += ']';
}

template <class T>
void put(std::string& out, const T& v) {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_same_v<U, bool>) {
        out += v ? "true" : "false";
    } else if constexpr (std::is_enum_v<U>) {
        put_int(out, static_cast<std::int64_t>(static_cast<std::underlying_type_t<U>>(v)));
    } else if constexpr (std::is_integral_v<U> && std::is_signed_v<U>) {
        put_int(out, static_cast<std::int64_t>(v));
    } else if constexpr (std::is_integral_v<U>) {
        put_uint(out, static_cast<std::uint64_t>(v));
    } else if constexpr (std::is_same_v<U, std::string>) {
        put_string(out, v);
    } else if constexpr (std::is_same_v<U, core::Rational>) {
        out += '[';
        put_int(out, v.num());
        out += ',';
        put_int(out, v.den());
        out += ']';
    } else if constexpr (std::is_same_v<U, core::Id>) {
        put_uint(out, v.value());
    } else if constexpr (std::is_same_v<U, model::SpelledPitch>) {
        out += '[';
        put(out, v.letter());
        out += ',';
        put(out, v.alteration());
        out += ',';
        put_int(out, v.octave());
        out += ']';
    } else if constexpr (std::is_same_v<U, model::SpelledInterval>) {
        out += '[';
        put_int(out, v.steps());
        out += ',';
        put(out, v.semitones());
        out += ']';
    } else if constexpr (detail::is_optional<U>::value || detail::is_optional_box<U>::value) {
        if (v.has_value()) put(out, *v);
        else out += "null";
    } else if constexpr (detail::is_boxed<U>::value) {
        put(out, v.get());
    } else if constexpr (detail::is_vector<U>::value || detail::is_array<U>::value) {
        out += '[';
        bool first = true;
        for (const auto& x : v) {
            if (!first) out += ',';
            first = false;
            put(out, x);
        }
        out += ']';
    } else if constexpr (detail::is_map<U>::value) {
        out += '[';
        bool first = true;
        for (const auto& [k, x] : v) {
            if (!first) out += ',';
            first = false;
            out += '[';
            put(out, k);
            out += ',';
            put(out, x);
            out += ']';
        }
        out += ']';
    } else if constexpr (detail::is_pair<U>::value) {
        out += '[';
        put(out, v.first);
        out += ',';
        put(out, v.second);
        out += ']';
    } else if constexpr (detail::is_variant<U>::value) {
        put_variant(out, v, std::make_index_sequence<std::variant_size_v<U>>{});
    } else if constexpr (std::is_aggregate_v<U> && !std::is_array_v<U> && detail::field_count<U>() <= 40) {
        out += '[';
        bool first = true;
        if constexpr (detail::field_count<U>() > 0) {
            detail::each_field<detail::field_count<U>()>(v, [&](const auto& m) {
                if (!first) out += ',';
                first = false;
                put(out, m);
            });
        }
        out += ']';
    } else {
        throw Unsupported{};
    }
}

// --- Decoding -----------------------------------------------------------------------------

template <class T>
void get(const Json& j, T& v);

template <class V, std::size_t I = 0>
void get_variant(const Json& j, std::size_t index, V& v) {
    if constexpr (I < std::variant_size_v<V>) {
        if (index == I) {
            std::variant_alternative_t<I, V> x{};
            get(j, x);
            v.template emplace<I>(std::move(x));
            return;
        }
        get_variant<V, I + 1>(j, index, v);
    } else {
        throw Malformed{};
    }
}

template <class T>
void get(const Json& j, T& v) {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_same_v<U, bool>) {
        if (j.kind != Json::Kind::boolean) throw Malformed{};
        v = j.boolean;
    } else if constexpr (std::is_enum_v<U>) {
        using B = std::underlying_type_t<U>;
        const std::int64_t x = get_int(j);
        if (x < static_cast<std::int64_t>(std::numeric_limits<B>::min()) ||
            x > static_cast<std::int64_t>(std::numeric_limits<B>::max()))
            throw Malformed{};
        v = static_cast<U>(static_cast<B>(x));
    } else if constexpr (std::is_integral_v<U> && std::is_signed_v<U>) {
        const std::int64_t x = get_int(j);
        if (x < static_cast<std::int64_t>(std::numeric_limits<U>::min()) ||
            x > static_cast<std::int64_t>(std::numeric_limits<U>::max()))
            throw Malformed{};
        v = static_cast<U>(x);
    } else if constexpr (std::is_integral_v<U>) {
        const std::uint64_t x = get_uint(j);
        if (x > static_cast<std::uint64_t>(std::numeric_limits<U>::max())) throw Malformed{};
        v = static_cast<U>(x);
    } else if constexpr (std::is_same_v<U, std::string>) {
        v = get_text(j);
    } else if constexpr (std::is_same_v<U, core::Rational>) {
        const auto& a = get_array(j, 2);
        auto r = core::Rational::make(get_int(a[0]), get_int(a[1]));
        if (!r || r->num() != get_int(a[0]) || r->den() != get_int(a[1])) throw Malformed{}; // canonical only
        v = *r;
    } else if constexpr (std::is_same_v<U, core::Id>) {
        v = core::Id::from_value(get_uint(j));
    } else if constexpr (std::is_same_v<U, model::SpelledPitch>) {
        const auto& a = get_array(j, 3);
        model::Letter letter{};
        core::Rational alteration;
        get(a[0], letter);
        get(a[1], alteration);
        const std::int64_t octave = get_int(a[2]);
        if (octave < std::numeric_limits<std::int32_t>::min() || octave > std::numeric_limits<std::int32_t>::max())
            throw Malformed{};
        auto p = model::SpelledPitch::make(letter, alteration, static_cast<std::int32_t>(octave));
        if (!p) throw Malformed{};
        v = *p;
    } else if constexpr (std::is_same_v<U, model::SpelledInterval>) {
        const auto& a = get_array(j, 2);
        core::Rational semitones;
        get(a[1], semitones);
        v = model::SpelledInterval::make(get_int(a[0]), semitones);
    } else if constexpr (detail::is_optional<U>::value || detail::is_optional_box<U>::value) {
        if (j.kind == Json::Kind::null) {
            v = std::nullopt;
        } else {
            typename std::remove_cvref_t<decltype(*v)> x{};
            get(j, x);
            v = std::move(x);
        }
    } else if constexpr (detail::is_boxed<U>::value) {
        typename std::remove_cvref_t<decltype(v.get())> x{};
        get(j, x);
        v = U(std::move(x));
    } else if constexpr (detail::is_vector<U>::value) {
        const auto& a = get_array(j);
        v.clear();
        v.reserve(a.size());
        for (const Json& x : a) {
            typename U::value_type e{};
            get(x, e);
            v.push_back(std::move(e));
        }
    } else if constexpr (detail::is_array<U>::value) {
        const auto& a = get_array(j, std::tuple_size_v<U>);
        for (std::size_t i = 0; i < a.size(); ++i) get(a[i], v[i]);
    } else if constexpr (detail::is_map<U>::value) {
        v.clear();
        for (const Json& x : get_array(j)) {
            const auto& kv = get_array(x, 2);
            typename U::key_type k{};
            typename U::mapped_type m{};
            get(kv[0], k);
            get(kv[1], m);
            if (!v.emplace(std::move(k), std::move(m)).second) throw Malformed{};
        }
    } else if constexpr (detail::is_pair<U>::value) {
        const auto& a = get_array(j, 2);
        get(a[0], v.first);
        get(a[1], v.second);
    } else if constexpr (detail::is_variant<U>::value) {
        const auto& a = get_array(j, 2);
        get_variant(a[1], static_cast<std::size_t>(get_uint(a[0])), v);
    } else if constexpr (std::is_aggregate_v<U> && !std::is_array_v<U> && detail::field_count<U>() <= 40) {
        constexpr std::size_t n = detail::field_count<U>();
        const auto& a = get_array(j, n);
        if constexpr (n > 0) {
            std::size_t i = 0;
            detail::each_field<n>(v, [&](auto& m) { get(a[i++], m); });
        }
    } else {
        throw Unsupported{};
    }
}

} // namespace jubelle::editing::clip::codec
