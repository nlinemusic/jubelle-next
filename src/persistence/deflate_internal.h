// SPEC-010-R-07/08. RFC 1951 raw streams only (no wrapper or dictionary).
#pragma once

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <string_view>

namespace jubelle::persistence::detail {
namespace deflate {

struct InvalidStream {};

class Bits {
public:
    explicit Bits(std::string_view bytes) : remaining_(bytes) {}

    // Numeric fields have at most 16 bits. Never prefetch a whole extra
    // byte: remaining_ therefore detects trailing data after the last block.
    unsigned take(unsigned width) {
        while (available_ < width) {
            if (remaining_.empty()) throw InvalidStream{};
            buffer_ |= static_cast<unsigned>(static_cast<unsigned char>(remaining_.front()))
                       << available_;
            remaining_.remove_prefix(1);
            available_ += 8;
        }
        const unsigned result = buffer_ & ((1U << width) - 1);
        buffer_ >>= width;
        available_ -= width;
        return result;
    }

    void align() { buffer_ = available_ = 0; }
    bool exhausted() const { return remaining_.empty(); }

private:
    std::string_view remaining_;
    unsigned buffer_ = 0;
    unsigned available_ = 0;
};

// Canonical codes at each width form one consecutive range. Its symbols
// are ordered by alphabet index. No untrusted allocations or recursion.
class Alphabet {
public:
    explicit Alphabet(std::span<const unsigned> widths, bool require_complete = false) {
        for (auto width : widths)
            if (width != 0) ++count_[width];

        unsigned free = 1;
        unsigned used = 0;
        auto positions = count_;
        for (unsigned w = 1; w <= 15; ++w) {
            positions[w] = used;
            used += count_[w];
            free *= 2;
            if (count_[w] > free) throw InvalidStream{};
            free -= count_[w];
        }
        // A single one-bit symbol may leave a hole. A lone zero-width
        // distance symbol denotes a literal-only block (RFC 1951 §3.2.7).
        if (free && (require_complete ||
                     !((used == 1 && count_[1]) || (used == 0 && widths.size() == 1))))
            throw InvalidStream{};
        for (unsigned s = 0; s < widths.size(); ++s)
            if (widths[s]) symbols_[positions[widths[s]]++] = s;
    }

    unsigned read(Bits& bits) const {
        unsigned rank = 0;
        unsigned offset = 0;
        for (unsigned w = 1; w <= 15; ++w) {
            rank = 2 * rank + bits.take(1);
            if (rank < count_[w]) return symbols_[offset + rank];
            rank -= count_[w];
            offset += count_[w];
        }
        throw InvalidStream{};
    }

private:
    std::array<unsigned, 16> count_{};
    std::array<unsigned, 288> symbols_{};
};

struct Tables {
    Alphabet literals;
    Alphabet distances;
};

inline const Tables& fixed() {
    static const Tables tables = [] {
        std::array<unsigned, 288> widths{};
        for (unsigned i = 0; i < widths.size(); ++i)
            widths[i] = i < 144 ? 8U : i < 256 ? 9U : i < 280 ? 7U : 8U;
        std::array<unsigned, 32> distances{};
        distances.fill(5);
        return Tables{Alphabet(widths), Alphabet(distances)};
    }();
    return tables;
}

inline Tables dynamic(Bits& bits) {
    const unsigned nl = bits.take(5) + 257;
    const unsigned nd = bits.take(5) + 1;
    const unsigned nc = bits.take(4) + 4;
    if (nl > 286) throw InvalidStream{};
    constexpr unsigned order[]{16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    std::array<unsigned, 19> codes{};
    for (unsigned i = 0; i < nc; ++i) codes[order[i]] = bits.take(3);
    const Alphabet lengths(codes, true);

    std::array<unsigned, 286 + 32> widths{};
    for (unsigned i = 0; i < nl + nd;) {
        const auto symbol = lengths.read(bits);
        if (symbol <= 15) {
            widths[i++] = symbol;
            continue;
        }
        if (symbol == 16 && i == 0) throw InvalidStream{};
        const unsigned repeat = symbol == 16 ? 3 + bits.take(2) :
                                symbol == 17 ? 3 + bits.take(3) : 11 + bits.take(7);
        if (repeat > nl + nd - i) throw InvalidStream{};
        const unsigned width = symbol == 16 ? widths[i - 1] : 0;
        std::fill_n(widths.data() + i, repeat, width);
        i += repeat;
    }
    if (!widths[256]) throw InvalidStream{};
    return {Alphabet({widths.data(), nl}), Alphabet({widths.data() + nl, nd})};
}

inline void compressed(Bits& bits, const Tables& tables, std::string& out, std::size_t limit) {
    constexpr unsigned bases[]{3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,
                               35,43,51,59,67,83,99,115,131,163,195,227,258};
    for (;;) {
        const auto symbol = tables.literals.read(bits);
        if (symbol == 256) return;
        if (symbol < 256) {
            if (out.size() == limit) throw InvalidStream{};
            out.push_back(static_cast<char>(symbol));
            continue;
        }
        if (symbol > 285) throw InvalidStream{};
        const unsigned index = symbol - 257;
        const unsigned extra = index < 8 || index == 28 ? 0 : index / 4 - 1;
        const unsigned length = bases[index] + bits.take(extra);
        if (length > limit - out.size() || (index == 27 && length == 258))
            throw InvalidStream{};

        const auto code = tables.distances.read(bits);
        if (code >= 30) throw InvalidStream{};
        const unsigned width = code < 4 ? 0 : code / 2 - 1;
        const unsigned distance = code < 4 ? code + 1 :
            1 + ((2 + code % 2) << width) + bits.take(width);
        if (distance > out.size()) throw InvalidStream{};
        // Overlapping matches intentionally read newly produced bytes.
        for (unsigned i = 0; i < length; ++i)
            out.push_back(out[out.size() - distance]);
    }
}

inline bool decode(std::string_view bytes, std::string& out, std::size_t limit) try {
    Bits bits(bytes);
    bool last;
    do {
        last = bits.take(1) != 0;
        switch (bits.take(2)) {
        case 0: {
            bits.align();
            const unsigned length = bits.take(16);
            if (bits.take(16) != (length ^ 65535U) || length > limit - out.size())
                return false;
            for (unsigned i = 0; i < length; ++i)
                out.push_back(static_cast<char>(bits.take(8)));
            break;
        }
        case 1: compressed(bits, fixed(), out, limit); break;
        case 2: compressed(bits, dynamic(bits), out, limit); break;
        default: return false;
        }
    } while (!last);
    return bits.exhausted() && out.size() == limit;
} catch (const InvalidStream&) {
    return false;
}

} // namespace deflate
} // namespace jubelle::persistence::detail
