#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace jubelle::jg1 {
using Word = std::uint64_t;
enum class Score { orchestra, band };
enum class Purpose : Word { activity = 1, rhythm = 2, rest = 3, tie = 4, pitch = 5, chord = 6, articulation = 7,
                            dynamic = 8, hairpin = 9, slur = 10, text = 11, lyric = 12, chordSymbol = 13,
                            pedal = 14, drums = 15, other = 16 };

constexpr Word scramble(Word x) {
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

struct Stream {
    Word state;
    constexpr Word next() {
        state += 0x9e3779b97f4a7c15ULL;
        return scramble(state);
    }
    // Compare to ceil(2^64 * numerator / denominator) without floating point.
    static constexpr bool below(Word draw, unsigned numerator, unsigned denominator) {
        constexpr Word max = ~Word{0};
        if (numerator == denominator) return true;
        return draw < (max / denominator) * numerator +
            ((max % denominator + 1) * numerator + denominator - 1) / denominator;
    }
    unsigned uniform(unsigned low, unsigned high) {
        const auto draw = next();
        for (unsigned i = low; i < high; ++i)
            if (below(draw, i - low + 1, high - low + 1)) return i;
        return high;
    }
};

// SPEC-900-R-23, Appendix A.1. Coordinates are zero based.
constexpr Stream stream(Score score, Purpose purpose, unsigned staff, unsigned bar,
                        unsigned flow = 0) {
    const auto mix = [](Word a, Word b) { return scramble(a ^ scramble(b)); };
    const Word seed = score == Score::band ? 0x4A47314242313801ULL : 0x4A47314F52434803ULL;
    return {mix(mix(mix(seed, static_cast<Word>(purpose)), staff), (Word{flow} << 20) + bar)};
}

struct Bar {
    unsigned numerator, denominator;
    int fifths;
    unsigned bpm, rehearsal;
    bool dottedBeat, ritardando, fermata;
    bool repeatStart, firstEnding, secondEnding, segno, toCoda, dalSegno, coda;
    bool operator==(const Bar&) const = default;
};

// A.3 uses one-based printed bar numbers. Rehearsals start at 1 for A.
constexpr Bar barPlan(Score score, unsigned n) {
    if (score == Score::band)
        return {n == 120 ? 2U : 4U, 4, n < 97 ? -2 : -3, 160,
                (n-1)%8 == 0 ? (n-1)/8 : 0, false, false, false,
                n == 9, n == 40, n == 41, n == 121, n == 168, n == 184, n == 185};
    const bool compound = n >= 151 && n < 187;
    constexpr int keys[]{0,-3,1,-2,2,-1};
    return {compound ? 6U : n >= 61 && n < 97 ? 3U : n >= 241 && n < 253 ? 2U : 4U,
            compound ? 8U : 4U, keys[(n-1)/50],
            n < 61 ? 96U : n < 151 ? 120U : compound ? 72U : n < 241 ? 108U : 96U,
            (n-1)%12 == 0 ? (n-1)/12 : 0, compound,
            (n >= 236 && n <= 240) || (n >= 296 && n <= 299), n == 300,
            n == 25, n == 36, n == 37, n == 201, n == 240, n == 288, n == 289};
}

struct Phrase { unsigned low, high, silenceLow, silenceHigh, percent; };
constexpr Phrase bandPhrase(unsigned staff) {
    if (staff < 5) return {8,24,2,6,80};
    if (staff < 9) return {6,12,4,8,60};
    if (staff < 13) return {6,14,4,8,65};
    if (staff < 15) return {16,32,1,3,90};
    if (staff == 15) return {12,24,1,5,85};
    return {24,48,1,3,95};
}

enum class Pattern { quarter, eighths, sixteenths, eighthTwoShort, sextuplet,
                     triplet, half, threeEighths, quarterEighth, dottedQuarter, slash };
struct Option { Pattern pattern; unsigned weight; };
template<std::size_t N>
Pattern pick(Stream& rng, const Option (&options)[N], unsigned remaining) {
    unsigned total = 100;
    for (;;) {
        const Word draw = rng.next();
        unsigned cumulative = 0;
        for (const auto& option : options) {
            if (total != 100 && option.pattern == Pattern::half) continue;
            cumulative += option.weight;
            if (!Stream::below(draw, cumulative, total)) continue;
            if (option.pattern != Pattern::half || remaining >= 2) return option.pattern;
            total -= option.weight; // A.4 redraw from one-beat options only.
            break;
        }
    }
}

inline Pattern rhythm(Stream& rng, Score score, unsigned staff, unsigned voice,
                      unsigned remaining, bool compound, bool slashes) {
    using enum Pattern;
    constexpr Option dense[]{{sixteenths,55},{eighths,20},{eighthTwoShort,15},{sextuplet,5},{quarter,5}};
    constexpr Option six[]{{threeEighths,50},{quarterEighth,30},{dottedQuarter,20}};
    constexpr Option horns[]{{eighths,45},{sixteenths,25},{triplet,10},{quarter,15},{half,5}};
    constexpr Option piano[]{{eighths,50},{quarter,30},{sixteenths,10},{half,10}};
    constexpr Option guitar[]{{eighths,50},{quarter,50}};
    constexpr Option bass[]{{quarter,80},{eighths,20}};
    constexpr Option cymbals[]{{eighths,70},{triplet,20},{quarter,10}};
    constexpr Option kick[]{{quarter,50},{eighths,30},{half,20}};
    if (score == Score::orchestra)
        return compound ? pick(rng,six,remaining) : pick(rng,dense,remaining);
    if (staff < 13) return pick(rng,horns,remaining);
    if (staff < 15) return pick(rng,piano,remaining);
    if (staff == 15) return slashes ? slash : pick(rng,guitar,remaining);
    if (staff == 16) return pick(rng,bass,remaining);
    return voice == 0 ? pick(rng,cymbals,remaining) : pick(rng,kick,remaining);
}

struct Cell {
    std::array<std::vector<Pattern>,2> voices;
    bool operator==(const Cell&) const = default;
};

// SPEC-900-R-25 stages 1–3. An empty cell means a silent staff-bar.
// Precondition: staff < 40 (orchestra) or 18 (band).
inline std::vector<Cell> staffPlan(Score score, unsigned staff) {
    const bool band = score == Score::band;
    const bool two = band ? staff == 17 : staff == 33 || staff == 34;
    std::vector<Cell> cells(band ? 200U : 300U);
    unsigned until = 0;
    bool playing = true;
    for (unsigned b = 0; b < cells.size(); ++b) {
        if (band && staff != 17 && b == until) {
            auto rng = stream(score,Purpose::activity,staff,b);
            const auto p = bandPhrase(staff);
            playing = b == 0 ? Stream::below(rng.next(),p.percent,100) : !playing;
            until += playing ? rng.uniform(p.low,p.high) : rng.uniform(p.silenceLow,p.silenceHigh);
        }
        // [confirm] Forced playing overlays the phrase clock without resetting it.
        if (!playing && !(staff < 13 && b >= 168 && b < 184)) continue;
        const auto bar = barPlan(score,b+1);
        auto rng = stream(score,Purpose::rhythm,staff,b);
        // [confirm] Use purpose 16 at the first bar of each guitar group.
        const bool slashes = band && staff == 15 &&
            Stream::below(stream(score,Purpose::other,staff,b-b%4).next(),60,100);
        for (unsigned voice = 0; voice < (two ? 2U : 1U); ++voice) {
            unsigned left = bar.dottedBeat ? 2 : bar.numerator;
            while (left) {
                const auto pattern = rhythm(rng,score,staff,voice,left,bar.dottedBeat,slashes);
                cells[b].voices[voice].push_back(pattern);
                left -= pattern == Pattern::half ? 2U : 1U;
            }
        }
    }
    return cells;
}
} // namespace jubelle::jg1
