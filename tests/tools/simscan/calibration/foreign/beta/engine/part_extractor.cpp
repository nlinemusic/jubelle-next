// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Extracts instrumental parts from a full score: copies the staves of one
// instrument, condenses long rests into multi-bar rests and adds cue marks.

#include "beta/part_extractor.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace beta {

namespace {

bool barIsEmpty(const BarContent& bar)
{
    for (const VoiceEvent& e : bar.events) {
        if (!e.isRest) {
            return false;
        }
    }
    return bar.annotations.empty();
}

bool breaksRest(const BarContent& bar, const RestRules& rules)
{
    // A multi-bar rest must stop at rehearsal marks, meter and key changes,
    // double bar lines and (if configured) every system-defining mark.
    if (bar.hasRehearsalMark || bar.meterChanged || bar.keyChanged) {
        return true;
    }
    if (bar.barlineBefore == BarlineKind::Double || bar.barlineBefore == BarlineKind::RepeatStart) {
        return true;
    }
    return rules.breakAtTempoChanges && bar.hasTempoMark;
}

} // namespace

std::vector<PartBar> condenseRests(const std::vector<BarContent>& bars, const RestRules& rules)
{
    std::vector<PartBar> out;
    std::size_t i = 0;
    while (i < bars.size()) {
        if (!barIsEmpty(bars[i])) {
            out.push_back(PartBar{static_cast<int>(i), 1, false});
            ++i;
            continue;
        }
        std::size_t j = i + 1;
        while (j < bars.size() && barIsEmpty(bars[j]) && !breaksRest(bars[j], rules)) {
            ++j;
        }
        int count = static_cast<int>(j - i);
        if (count >= rules.minimumBars) {
            out.push_back(PartBar{static_cast<int>(i), count, true});
        } else {
            for (std::size_t k = i; k < j; ++k) {
                out.push_back(PartBar{static_cast<int>(k), 1, false});
            }
        }
        i = j;
    }
    return out;
}

std::vector<CueSuggestion> suggestCues(const std::vector<PartBar>& part, const ScoreView& score, int instrument,
                                       const CueRules& rules)
{
    // Before an entry that follows a long rest, look for the most prominent
    // other instrument playing in the bars just before it.
    std::vector<CueSuggestion> out;
    for (std::size_t n = 1; n < part.size(); ++n) {
        const PartBar& prev = part[n - 1];
        if (!prev.isMultiRest || prev.count < rules.minimumRestBars) {
            continue;
        }
        int entryBar = part[n].firstBar;
        int from = std::max(0, entryBar - rules.lookBackBars);
        std::map<int, int> notesPerInstrument;
        for (int b = from; b < entryBar; ++b) {
            for (int other : score.instrumentsPlayingIn(b)) {
                if (other != instrument) {
                    notesPerInstrument[other] += score.noteCount(other, b);
                }
            }
        }
        int best = -1;
        int bestCount = 0;
        for (const auto& [inst, count] : notesPerInstrument) {
            int weighted = count * score.prominence(inst);
            if (weighted > bestCount) {
                best = inst;
                bestCount = weighted;
            }
        }
        if (best >= 0) {
            out.push_back(CueSuggestion{entryBar - std::min(rules.cueBars, entryBar - from), entryBar, best});
        }
    }
    return out;
}

std::string partFileName(const std::string& scoreTitle, const std::string& instrumentName, int number)
{
    auto clean = [](const std::string& s) {
        std::string r;
        for (char c : s) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
                r += c;
            } else if (!r.empty() && r.back() != '-') {
                r += '-';
            }
        }
        while (!r.empty() && r.back() == '-') {
            r.pop_back();
        }
        return r;
    };
    std::string name = clean(scoreTitle) + "_" + clean(instrumentName);
    if (number > 0) {
        name += "_" + std::to_string(number);
    }
    return name + ".part";
}

std::vector<int> pageTurnBars(const std::vector<PartBar>& part, int barsPerPage, int minimumRest)
{
    // Prefers page turns inside multi-bar rests at least 'minimumRest' long,
    // falling back to the nominal page length when none is near.
    std::vector<int> turns;
    int sinceTurn = 0;
    for (std::size_t i = 0; i < part.size(); ++i) {
        sinceTurn += part[i].isMultiRest ? 1 : part[i].count;
        bool goodSpot = part[i].isMultiRest && part[i].count >= minimumRest;
        if ((goodSpot && sinceTurn >= barsPerPage * 3 / 4) || sinceTurn >= barsPerPage * 5 / 4) {
            turns.push_back(part[i].firstBar);
            sinceTurn = 0;
        }
    }
    return turns;
}

int countPlayedBars(const std::vector<PartBar>& part)
{
    int n = 0;
    for (const PartBar& b : part) {
        if (!b.isMultiRest) {
            n += b.count;
        }
    }
    return n;
}

} // namespace beta
