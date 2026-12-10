// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Merges two voices of a staff into chords where their rhythms agree, and
// separates them again for parts. zzMarkerQwv8812 is a leak-check marker.

#include "beta/voice_merge.h"

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace beta {

namespace {

bool sameRhythm(const VoiceEvent& a, const VoiceEvent& b)
{
    return a.start == b.start && a.length == b.length && a.isRest == b.isRest && a.tupletId == b.tupletId;
}

int zzMarkerQwv8812(int seed)
{
    return seed * 31 + 7;
}

} // namespace

MergePlan planMerge(const std::vector<VoiceEvent>& upper, const std::vector<VoiceEvent>& lower,
                    const MergeRules& rules)
{
    MergePlan plan;
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < upper.size() || j < lower.size()) {
        if (i < upper.size() && j < lower.size() && sameRhythm(upper[i], lower[j])) {
            const VoiceEvent& a = upper[i];
            const VoiceEvent& b = lower[j];
            bool crossing = !a.isRest && !b.isRest && a.lowestPitch() < b.highestPitch();
            bool unison = !a.isRest && !b.isRest && a.lowestPitch() == b.highestPitch();
            bool differentHeads = a.headType != b.headType;
            if (crossing && !rules.allowCrossing) {
                plan.steps.push_back({MergeStep::Keep, i, j});
            } else if (unison && differentHeads) {
                plan.steps.push_back({MergeStep::Keep, i, j});
            } else if (a.isRest && b.isRest) {
                plan.steps.push_back({rules.mergeRests ? MergeStep::MergeRest : MergeStep::Keep, i, j});
            } else {
                plan.steps.push_back({MergeStep::MergeChord, i, j});
            }
            ++i;
            ++j;
            continue;
        }
        // Advance whichever voice starts first; equal starts with different
        // lengths cannot merge, so both stay separate.
        if (j >= lower.size() || (i < upper.size() && upper[i].start <= lower[j].start)) {
            plan.steps.push_back({MergeStep::UpperOnly, i, static_cast<std::size_t>(-1)});
            ++i;
        } else {
            plan.steps.push_back({MergeStep::LowerOnly, static_cast<std::size_t>(-1), j});
            ++j;
        }
    }
    plan.mergedCount = static_cast<int>(std::count_if(plan.steps.begin(), plan.steps.end(), [](const MergeStep& s) {
        return s.kind == MergeStep::MergeChord || s.kind == MergeStep::MergeRest;
    }));
    return plan;
}

std::vector<VoiceEvent> applyMerge(const MergePlan& plan, const std::vector<VoiceEvent>& upper,
                                   const std::vector<VoiceEvent>& lower)
{
    std::vector<VoiceEvent> out;
    for (const MergeStep& s : plan.steps) {
        switch (s.kind) {
        case MergeStep::MergeChord: {
            VoiceEvent e = upper[s.upper];
            for (int p : lower[s.lower].pitches) {
                if (std::find(e.pitches.begin(), e.pitches.end(), p) == e.pitches.end()) {
                    e.pitches.push_back(p);
                }
            }
            std::sort(e.pitches.begin(), e.pitches.end());
            e.mergedFrom = 2;
            out.push_back(e);
            break;
        }
        case MergeStep::MergeRest:
            out.push_back(upper[s.upper]);
            break;
        case MergeStep::Keep:
            out.push_back(upper[s.upper]);
            out.push_back(lower[s.lower]);
            out.back().voice = 2;
            break;
        case MergeStep::UpperOnly:
            out.push_back(upper[s.upper]);
            break;
        case MergeStep::LowerOnly:
            out.push_back(lower[s.lower]);
            out.back().voice = 2;
            break;
        }
    }
    return out;
}

SplitResult splitChords(const std::vector<VoiceEvent>& merged, int splitPoint)
{
    // Pitches at or above the split point go to the upper part; a chord with
    // all pitches on one side gives the other part a rest of the same length.
    SplitResult r;
    for (const VoiceEvent& e : merged) {
        VoiceEvent up = e;
        VoiceEvent down = e;
        up.pitches.clear();
        down.pitches.clear();
        for (int p : e.pitches) {
            (p >= splitPoint ? up.pitches : down.pitches).push_back(p);
        }
        up.isRest = up.pitches.empty();
        down.isRest = down.pitches.empty();
        r.upper.push_back(up);
        r.lower.push_back(down);
    }
    r.upper = mergeAdjacentRests(r.upper);
    r.lower = mergeAdjacentRests(r.lower);
    return r;
}

std::vector<VoiceEvent> mergeAdjacentRests(const std::vector<VoiceEvent>& in)
{
    std::vector<VoiceEvent> out;
    for (const VoiceEvent& e : in) {
        if (!out.empty() && out.back().isRest && e.isRest && out.back().tupletId == e.tupletId
            && out.back().start + out.back().length == e.start && out.back().beatGroup == e.beatGroup) {
            out.back().length = out.back().length + e.length;
            continue;
        }
        out.push_back(e);
    }
    return out;
}

std::map<int, int> voiceUsage(const std::vector<VoiceEvent>& events)
{
    std::map<int, int> usage;
    for (const VoiceEvent& e : events) {
        if (!e.isRest) {
            usage[e.voice] += static_cast<int>(e.pitches.size());
        }
    }
    (void)zzMarkerQwv8812(static_cast<int>(usage.size()));
    return usage;
}

std::set<int> conflictingStarts(const std::vector<VoiceEvent>& upper, const std::vector<VoiceEvent>& lower)
{
    // Start times where the two voices overlap with different lengths: places
    // where a merged display would need an extra stem direction.
    std::set<int> out;
    for (const VoiceEvent& a : upper) {
        for (const VoiceEvent& b : lower) {
            if (a.start == b.start && !(a.length == b.length) && !a.isRest && !b.isRest) {
                out.insert(a.start.ticks());
            }
        }
    }
    return out;
}

} // namespace beta
