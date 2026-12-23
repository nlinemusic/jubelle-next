#pragma once
#include "plan.h"
#include <algorithm>
#include <cstdlib>

namespace jubelle::jg1 {

// Concert MIDI bounds, ordered by staff. Choir voice 1 is the lower voice.
struct Range { int low, high; };
constexpr Range range(Score score, unsigned staff, unsigned voice) {
    constexpr Range orchestra[]{
        {74,93},{62,91},{62,91},{62,84},{62,84},{53,72},{53,77},{53,77},
        {38,60},{36,60},{36,60},{24,48},{53,72},{48,67},{53,72},{48,67},
        {62,81},{62,81},{62,81},{45,65},{45,65},{40,58},{29,48},{38,57},
        {0,0},{0,0},{79,108},{60,91},{36,59},{60,96},{36,59},{72,96},{60,71},
        {60,79},{48,67},{55,93},{55,88},{48,84},{36,69},{28,50}};
    constexpr Range band[]{
        {53,76},{53,76},{48,69},{48,69},{41,62},{62,84},{62,81},{62,81},
        {62,81},{45,65},{45,65},{45,65},{40,58},{60,96},{36,59},{43,72},{28,48},{0,0}};
    if (score == Score::band) return band[staff];
    if (voice && staff == 33) return {55,74};
    if (voice && staff == 34) return {41,62};
    return orchestra[staff];
}

enum class Hit { none, kick, snare, kickSnare, ride, hat, crash, highTom, midTom,
                 floorTom, bassDrum, cymbal, triangle, tamTam };
enum class Mark { none, staccato, accent, tenuto, marcato, staccatissimo,
                  fall, doit, scoop, plop, shortFall };
struct Note {
    int midi{}, alteration{}; // chromatic offset from the in-key degree
    bool operator==(const Note&) const = default;
};
struct Event {
    unsigned offset{}, duration{}; // 48 units per quarter within this bar
    Pattern pattern{};
    unsigned member{};
    std::vector<Note> notes;
    Hit hit{};
    bool slash{}, tiedFromPrevious{};
    Mark first{}, second{};
    bool operator==(const Event&) const = default;
};
using Voice = std::vector<Event>;
using Music = std::vector<std::array<Voice,2>>;

inline bool chance(Stream& rng, unsigned percent) {
    return Stream::below(rng.next(),percent,100);
}

inline std::vector<int> scaleFor(Range limits, int fifths) {
    std::vector<int> scale;
    constexpr bool major[]{true,false,true,false,true,true,false,true,false,true,false,true};
    const int root = (7*fifths+36)%12;
    for (int n = limits.low; n <= limits.high; ++n)
        if (major[(n-root+12)%12]) scale.push_back(n);
    return scale;
}

// [confirm] At a modulation, anchor the walk to the closest in-key degree.
inline int nextDegree(Stream& pitch, const std::vector<int>& scale, int previous) {
    const int last = static_cast<int>(scale.size())-1;
    if (previous < 0)
        return static_cast<int>(pitch.uniform(static_cast<unsigned>((last+1)/3),
                                              static_cast<unsigned>(last-(last+1)/3)));
    const auto nearest = std::min_element(scale.begin(),scale.end(),[previous](int a,int b) {
        return std::abs(previous-a) < std::abs(previous-b);
    });
    const auto draw = pitch.uniform(1,100);
    const int distance = draw <= 60 ? 1 : static_cast<int>(draw <= 90 ?
        pitch.uniform(2,3) : pitch.uniform(4,7));
    int target = static_cast<int>(nearest-scale.begin()) + (chance(pitch,50) ? distance : -distance);
    while (target < 0 || target > last) target = target < 0 ? -target : 2*last-target;
    return target;
}

inline void pitched(Event& e, Score score, unsigned staff, Range limits,
                    const std::vector<int>& scale, int& previous, Stream& pitch, Stream& chord) {
    int top = nextDegree(pitch,scale,previous);
    const bool band = score == Score::band;
    const unsigned roll = chord.uniform(1,100);
    int count = 1;
    int gap = 2;
    if (!band && staff >= 35 && staff <= 38 && roll > 70) {
        count = 2;
        gap = chance(chord,50) ? 2 : 5;
    } else if (!band && (staff == 27 || staff == 29 || staff == 31)) {
        count = roll <= 10 ? 1 : roll <= 30 ? 2 : roll <= 65 ? 3 : 4;
    } else if (band && staff == 13) {
        count = roll <= 30 ? 3 : roll <= 80 ? 4 : 5;
    } else if (band && staff == 15 && roll > 70) {
        count = 3;
    } else if ((band ? staff == 14 : staff == 28 || staff == 30 || staff == 32) && roll > 50) {
        count = 2;
        gap = chance(chord,50) ? 4 : 7;
    }
    // [confirm] Move up to fit the requested voicing. Shorten only if the
    // entire hand range is narrower than the chord, as on lower celesta.
    const int last = static_cast<int>(scale.size())-1;
    count = std::min(count,1+last/gap);
    top = std::max(top,(count-1)*gap);
    int alteration = chance(pitch,10) ? (chance(pitch,50) ? 1 : -1) : 0;
    previous = scale[static_cast<unsigned>(top)];
    if (previous+alteration < limits.low || previous+alteration > limits.high)
        alteration = -alteration;
    previous += alteration;
    e.notes.push_back({previous,alteration});
    for (int i = 1; i < count; ++i)
        e.notes.push_back({scale[static_cast<unsigned>(top-i*gap)],0});
}

inline Mark mark(Stream& rng, bool horns) {
    using enum Mark;
    const auto x = rng.uniform(1,100);
    if (horns) return x <= 25 ? accent : x <= 45 ? staccato : x <= 60 ? marcato :
        x <= 70 ? tenuto : x <= 80 ? fall : x <= 85 ? doit : x <= 90 ? scoop :
        x <= 95 ? plop : shortFall;
    return x <= 35 ? staccato : x <= 60 ? accent : x <= 80 ? tenuto :
           x <= 90 ? marcato : staccatissimo;
}

struct Durations { unsigned count, first, remaining; };
constexpr Durations durations(Pattern pattern) {
    using enum Pattern;
    switch (pattern) {
    case half: return {1,96,0};
    case quarter: case slash: return {1,48,0};
    case eighths: return {2,24,24};
    case sixteenths: return {4,12,12};
    case eighthTwoShort: return {3,24,12};
    case triplet: return {3,16,16};
    case sextuplet: return {6,8,8};
    case threeEighths: return {3,24,24};
    case quarterEighth: return {2,48,24};
    case dottedQuarter: return {1,72,0};
    }
    return {};
}

struct Walk {
    int previous = -1;
    std::vector<Note> pending;
};

inline Hit percussion(Score score, unsigned staff, unsigned voice, bool fill,
                      bool crashAtStart, Stream& drum, Stream& chord) {
    using enum Hit;
    if (score == Score::orchestra) {
        // [confirm] Uniform choice from the listed orchestral percussion.
        constexpr Hit metals[]{cymbal,triangle,tamTam};
        return staff == 24 ? (chance(drum,50) ? snare : bassDrum) : metals[drum.uniform(0,2)];
    }
    if (!voice) return crashAtStart ? Hit::crash : chance(drum,70) ? ride : hat;
    constexpr Hit toms[]{highTom,midTom,floorTom};
    if (fill) return toms[drum.uniform(0,2)];
    if (chance(chord,15)) return kickSnare;
    return chance(drum,50) ? kick : snare;
}

// SPEC-900-R-25. Purpose streams are per staff-bar, consumed in voice order.
// Only pitch and a pending tie can cross an active bar boundary.
inline Music music(Score score, unsigned staff) {
    const auto plan = staffPlan(score,staff);
    Music result(plan.size());
    const bool band = score == Score::band;
    const bool kit = band && staff == 17;
    const bool horns = band && staff < 13;
    const bool orchestral = !band && (staff < 23 || staff >= 33);
    const bool unpitched = kit || (!band && (staff == 24 || staff == 25));
    std::array<Walk,2> walks;
    for (unsigned b = 0; b < plan.size(); ++b) {
        const auto bar = barPlan(score,b+1);
        auto rest = stream(score,Purpose::rest,staff,b);
        auto tie = stream(score,Purpose::tie,staff,b);
        auto pitch = stream(score,Purpose::pitch,staff,b);
        auto chord = stream(score,Purpose::chord,staff,b);
        auto drum = stream(score,Purpose::drums,staff,b);
        auto art = stream(score,Purpose::articulation,staff,b);
        for (unsigned v = 0; v < 2; ++v) {
            auto& walk = walks[v];
            const auto& patterns = plan[b].voices[v];
            if (patterns.empty()) {
                walk = Walk{};
                continue;
            }
            const auto limits = range(score,staff,v);
            const auto scale = scaleFor(limits,bar.fifths);
            const bool fill = kit && v == 1 && b%8 == 7;
            const unsigned groups = fill ? bar.numerator : static_cast<unsigned>(patterns.size());
            unsigned offset = 0;
            for (unsigned i = 0; i < groups; ++i) {
                const auto pattern = fill ? Pattern::sixteenths : patterns[i];
                const auto d = durations(pattern);
                for (unsigned m = 0; m < d.count; ++m) {
                    auto& e = result[b][v].emplace_back();
                    e.offset = offset;
                    e.duration = m ? d.remaining : d.first;
                    e.member = m;
                    e.pattern = pattern;
                    offset += e.duration;
                    const bool crashBeat = kit && v == 0 && e.offset == 0 && bar.rehearsal != 0;
                    if (pattern == Pattern::slash) {
                        e.slash = true;
                        walk.pending.clear();
                        continue;
                    }
                    if (!walk.pending.empty()) {
                        e.notes.swap(walk.pending);
                        e.tiedFromPrevious = true;
                    } else if (!crashBeat && !fill &&
                               chance(rest,!band && staff >= 12 && staff < 27 ? 10 : 5)) {
                        continue;
                    } else if (unpitched) {
                        e.hit = percussion(score,staff,v,fill,crashBeat,drum,chord);
                    } else {
                        pitched(e,score,staff,limits,scale,walk.previous,pitch,chord);
                    }
                    if (!e.notes.empty() && chance(tie,5)) walk.pending = e.notes;
                    if (chance(art,horns ? 75 : orchestral ? 60 : 20)) {
                        e.first = mark(art,horns);
                        if ((horns || orchestral) && chance(art,15)) {
                            do { e.second = mark(art,horns); } while (e.second == e.first);
                        }
                    }
                }
            }
        }
    }
    return result;
}
} // namespace jubelle::jg1
