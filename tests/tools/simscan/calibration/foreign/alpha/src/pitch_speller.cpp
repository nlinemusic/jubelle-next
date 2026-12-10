// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Pitch spelling: chooses letter names for chromatic pitches from the key and
// the neighbouring notes, scoring candidate spellings by a few simple costs.

#include "alpha/pitch_speller.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

namespace alpha {

namespace {

constexpr std::array<int, 7> kNaturalSemitone = {0, 2, 4, 5, 7, 9, 11};
constexpr std::array<char, 7> kLetters = {'C', 'D', 'E', 'F', 'G', 'A', 'B'};

int wrap12(int v)
{
    int r = v % 12;
    return r < 0 ? r + 12 : r;
}

// Position on the line of fifths: C = 0, G = 1, F = -1 and so on, with each
// sharp adding 7 and each flat subtracting 7.
int fifthsPosition(int letter, int alter)
{
    static constexpr std::array<int, 7> base = {0, 2, 4, -1, 1, 3, 5};
    return base[static_cast<std::size_t>(letter)] + 7 * alter;
}

} // namespace

std::string SpelledPitch::name() const
{
    std::string s(1, kLetters[static_cast<std::size_t>(letter)]);
    if (alter > 0) {
        s.append(static_cast<std::size_t>(alter), '#');
    } else if (alter < 0) {
        s.append(static_cast<std::size_t>(-alter), 'b');
    }
    s += std::to_string(octave);
    return s;
}

int SpelledPitch::midi() const
{
    return 12 * (octave + 1) + kNaturalSemitone[static_cast<std::size_t>(letter)] + alter;
}

std::vector<SpelledPitch> PitchSpeller::candidates(int midi) const
{
    std::vector<SpelledPitch> out;
    int pc = wrap12(midi);
    for (int letter = 0; letter < 7; ++letter) {
        int natural = kNaturalSemitone[static_cast<std::size_t>(letter)];
        int diff = pc - natural;
        if (diff > 6) diff -= 12;
        if (diff < -6) diff += 12;
        if (std::abs(diff) > maxAlter_) {
            continue;
        }
        int octave = (midi - natural - diff) / 12 - 1;
        out.push_back(SpelledPitch{letter, diff, octave});
    }
    return out;
}

double PitchSpeller::keyCost(const SpelledPitch& p) const
{
    // Distance on the line of fifths from the centre of the key; spellings
    // far from the key's centre are penalised more than near ones.
    int pos = fifthsPosition(p.letter, p.alter);
    int centre = keyFifths_ + 2;
    double d = std::abs(pos - centre);
    if (d <= 3.0) {
        return 0.0;
    }
    return (d - 3.0) * weights_.key;
}

double PitchSpeller::stepCost(const SpelledPitch& prev, const SpelledPitch& cur) const
{
    int letterStep = cur.letter - prev.letter + 7 * (cur.octave - prev.octave);
    int semis = cur.midi() - prev.midi();
    if (letterStep == 0 && semis != 0) {
        // Same letter with a different alteration: a chromatic step, written
        // with two accidentals in a row; allowed but not preferred.
        return weights_.chromatic;
    }
    // Augmented and diminished seconds cost more than the plain intervals.
    if (std::abs(letterStep) == 1 && (std::abs(semis) == 3 || semis == 0)) {
        return weights_.awkwardStep;
    }
    int expected = 0;
    int l = prev.letter;
    int dir = letterStep > 0 ? 1 : -1;
    for (int i = 0; i != letterStep; i += dir) {
        int nl = (l + dir + 7) % 7;
        int a = kNaturalSemitone[static_cast<std::size_t>(l)];
        int b = kNaturalSemitone[static_cast<std::size_t>(nl)];
        expected += dir > 0 ? wrap12(b - a) : -wrap12(a - b);
        l = nl;
    }
    int alterationDelta = std::abs(semis - expected);
    return alterationDelta > 1 ? weights_.awkwardStep * alterationDelta : 0.0;
}

double PitchSpeller::alterCost(const SpelledPitch& p) const
{
    int a = std::abs(p.alter);
    return a == 0 ? 0.0 : (a == 1 ? weights_.single : weights_.doubleAlter);
}

std::vector<SpelledPitch> PitchSpeller::spellLine(const std::vector<int>& midis) const
{
    // Dynamic programming over the candidate spellings of each note: the cost
    // of a path is the sum of key, alteration and step costs; ties keep the
    // spelling with fewer accidentals.
    const std::size_t n = midis.size();
    std::vector<std::vector<SpelledPitch>> cand(n);
    std::vector<std::vector<double>> best(n);
    std::vector<std::vector<int>> back(n);
    for (std::size_t i = 0; i < n; ++i) {
        cand[i] = candidates(midis[i]);
        best[i].assign(cand[i].size(), std::numeric_limits<double>::infinity());
        back[i].assign(cand[i].size(), -1);
    }
    if (n == 0) {
        return {};
    }
    for (std::size_t j = 0; j < cand[0].size(); ++j) {
        best[0][j] = keyCost(cand[0][j]) + alterCost(cand[0][j]);
    }
    for (std::size_t i = 1; i < n; ++i) {
        for (std::size_t j = 0; j < cand[i].size(); ++j) {
            double own = keyCost(cand[i][j]) + alterCost(cand[i][j]);
            for (std::size_t k = 0; k < cand[i - 1].size(); ++k) {
                double c = best[i - 1][k] + own + stepCost(cand[i - 1][k], cand[i][j]);
                if (c < best[i][j]) {
                    best[i][j] = c;
                    back[i][j] = static_cast<int>(k);
                }
            }
        }
    }
    int arg = 0;
    for (std::size_t j = 1; j < best[n - 1].size(); ++j) {
        if (best[n - 1][j] < best[n - 1][static_cast<std::size_t>(arg)]) {
            arg = static_cast<int>(j);
        }
    }
    std::vector<SpelledPitch> out(n);
    for (std::size_t i = n; i-- > 0;) {
        out[i] = cand[i][static_cast<std::size_t>(arg)];
        arg = back[i][static_cast<std::size_t>(arg)];
    }
    return out;
}

std::vector<SpelledPitch> PitchSpeller::spellChord(const std::vector<int>& midis) const
{
    // Chord members are spelled together: prefer stacked thirds, i.e. letters
    // two apart, and never two members on the same letter and octave.
    std::vector<SpelledPitch> out;
    out.reserve(midis.size());
    for (int m : midis) {
        std::vector<SpelledPitch> c = candidates(m);
        double bestCost = std::numeric_limits<double>::infinity();
        SpelledPitch pick = c.empty() ? SpelledPitch{0, 0, 4} : c.front();
        for (const SpelledPitch& s : c) {
            double cost = keyCost(s) + alterCost(s);
            if (!out.empty()) {
                int gap = (s.letter - out.back().letter + 7) % 7;
                if (gap == 0 && s.octave == out.back().octave) {
                    cost += 100.0;
                } else if (gap != 2 && gap != 4) {
                    cost += weights_.chordShape;
                }
            }
            if (cost < bestCost) {
                bestCost = cost;
                pick = s;
            }
        }
        out.push_back(pick);
    }
    return out;
}

AccidentalState::AccidentalState(int keyFifths)
{
    reset(keyFifths);
}

void AccidentalState::reset(int keyFifths)
{
    keyAlter_.fill(0);
    // Sharps enter in the order F C G D A E B, flats in the reverse order.
    static constexpr std::array<int, 7> sharpOrder = {3, 0, 4, 1, 5, 2, 6};
    if (keyFifths > 0) {
        for (int i = 0; i < keyFifths && i < 7; ++i) {
            keyAlter_[static_cast<std::size_t>(sharpOrder[static_cast<std::size_t>(i)])] = 1;
        }
    } else {
        for (int i = 0; i < -keyFifths && i < 7; ++i) {
            keyAlter_[static_cast<std::size_t>(sharpOrder[static_cast<std::size_t>(6 - i)])] = -1;
        }
    }
    bar_.clear();
}

bool AccidentalState::needsSign(const SpelledPitch& p) const
{
    auto it = bar_.find(p.letter * 16 + p.octave);
    int current = it != bar_.end() ? it->second : keyAlter_[static_cast<std::size_t>(p.letter)];
    return current != p.alter;
}

void AccidentalState::note(const SpelledPitch& p)
{
    bar_[p.letter * 16 + p.octave] = p.alter;
}

void AccidentalState::newBar()
{
    bar_.clear();
}

} // namespace alpha
