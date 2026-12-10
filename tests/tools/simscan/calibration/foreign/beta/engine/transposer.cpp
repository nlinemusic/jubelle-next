// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Transposition by interval with key signatures, enharmonic simplification
// and written/sounding conversion for transposing instruments.

#include "beta/transposer.h"

#include <array>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace beta {

namespace {

constexpr std::array<int, 7> kStepSemitones = {0, 2, 4, 5, 7, 9, 11};

int floorDiv(int a, int b)
{
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) {
        --q;
    }
    return q;
}

int floorMod(int a, int b)
{
    return a - b * floorDiv(a, b);
}

} // namespace

int Interval::semitones() const
{
    int octaves = floorDiv(steps, 7);
    int step = floorMod(steps, 7);
    return 12 * octaves + kStepSemitones[static_cast<std::size_t>(step)] + quality;
}

Interval Interval::between(const Spelled& from, const Spelled& to)
{
    Interval iv;
    iv.steps = (to.octave * 7 + to.step) - (from.octave * 7 + from.step);
    int natural = 12 * floorDiv(iv.steps, 7) + kStepSemitones[static_cast<std::size_t>(floorMod(iv.steps, 7))];
    int actual = to.semitone() - from.semitone();
    iv.quality = actual - natural;
    return iv;
}

Interval Interval::inverted() const
{
    Interval iv;
    iv.steps = -steps;
    iv.quality = -quality;
    return iv;
}

std::string Interval::name() const
{
    static const char* stepNames[] = {"unison", "second", "third", "fourth", "fifth", "sixth", "seventh"};
    int s = floorMod(std::abs(steps), 7);
    bool perfectType = s == 0 || s == 3 || s == 4;
    std::string q;
    if (perfectType) {
        q = quality == 0 ? "perfect" : (quality > 0 ? "augmented" : "diminished");
    } else {
        q = quality == 0 ? "major" : (quality == -1 ? "minor" : (quality > 0 ? "augmented" : "diminished"));
    }
    std::string n = q + " " + stepNames[s];
    if (std::abs(steps) >= 7) {
        n += " plus " + std::to_string(std::abs(steps) / 7) + " octave(s)";
    }
    if (steps < 0) {
        n += " down";
    }
    return n;
}

int Spelled::semitone() const
{
    return 12 * octave + kStepSemitones[static_cast<std::size_t>(step)] + alter;
}

Spelled transpose(const Spelled& p, const Interval& iv)
{
    Spelled out;
    int absStep = p.octave * 7 + p.step + iv.steps;
    out.octave = floorDiv(absStep, 7);
    out.step = floorMod(absStep, 7);
    int target = p.semitone() + iv.semitones();
    out.alter = target - (12 * out.octave + kStepSemitones[static_cast<std::size_t>(out.step)]);
    return out;
}

Spelled simplify(const Spelled& p, int maxAlter)
{
    // Replaces double sharps and flats (or anything beyond maxAlter) with the
    // enharmonic spelling one letter away, keeping the sounding pitch.
    Spelled q = p;
    while (q.alter > maxAlter) {
        int up = q.step == 6 ? 0 : q.step + 1;
        int gap = (kStepSemitones[static_cast<std::size_t>(up)] - kStepSemitones[static_cast<std::size_t>(q.step)] + 12) % 12;
        if (q.step == 6) {
            ++q.octave;
        }
        q.step = up;
        q.alter -= gap;
    }
    while (q.alter < -maxAlter) {
        int down = q.step == 0 ? 6 : q.step - 1;
        int gap = (kStepSemitones[static_cast<std::size_t>(q.step)] - kStepSemitones[static_cast<std::size_t>(down)] + 12) % 12;
        if (q.step == 0) {
            --q.octave;
        }
        q.step = down;
        q.alter += gap;
    }
    return q;
}

int transposeKey(int fifths, const Interval& iv, KeyPreference pref)
{
    // Moving by a perfect fifth adds one sharp; the interval's position on
    // the line of fifths is 7 * semitones mod 12, adjusted by spelling.
    static constexpr std::array<int, 7> stepFifths = {0, 2, 4, -1, 1, 3, 5};
    int s = floorMod(iv.steps, 7);
    int shift = stepFifths[static_cast<std::size_t>(s)] + 7 * iv.quality;
    int k = fifths + shift;
    if (pref == KeyPreference::Simplest) {
        while (k > 6) {
            k -= 12;
        }
        while (k < -6) {
            k += 12;
        }
    } else if (pref == KeyPreference::Sharps && k < -5) {
        k += 12;
    } else if (pref == KeyPreference::Flats && k > 5) {
        k -= 12;
    }
    return k;
}

Spelled writtenFromSounding(const Spelled& sounding, const InstrumentTransposition& t)
{
    return transpose(sounding, t.toWritten);
}

Spelled soundingFromWritten(const Spelled& written, const InstrumentTransposition& t)
{
    return transpose(written, t.toWritten.inverted());
}

InstrumentTransposition transpositionFor(const std::string& instrumentId)
{
    // A few common transposing instruments; anything else sounds as written.
    InstrumentTransposition t;
    if (instrumentId == "clarinet-in-bb" || instrumentId == "trumpet-in-bb" || instrumentId == "soprano-saxophone") {
        t.toWritten = Interval{1, 0};
    } else if (instrumentId == "horn-in-f") {
        t.toWritten = Interval{4, 0};
    } else if (instrumentId == "alto-saxophone") {
        t.toWritten = Interval{12, -1};
    } else if (instrumentId == "tenor-saxophone" || instrumentId == "bass-clarinet") {
        t.toWritten = Interval{8, 0};
    } else if (instrumentId == "english-horn") {
        t.toWritten = Interval{4, 0};
    } else if (instrumentId == "contrabass" || instrumentId == "guitar") {
        t.toWritten = Interval{7, 0};
    } else if (instrumentId == "piccolo-flute" || instrumentId == "glockenspiel") {
        t.toWritten = Interval{-7, 0};
    }
    return t;
}

bool inRange(const Spelled& written, const Spelled& lowest, const Spelled& highest)
{
    int s = written.semitone();
    return s >= lowest.semitone() && s <= highest.semitone();
}

} // namespace beta
