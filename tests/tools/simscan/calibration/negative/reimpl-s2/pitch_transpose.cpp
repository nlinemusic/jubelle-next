// Negative control for SPEC-906-R-104 (a), description 13.
// Written by session T-M01-04b from the plain-language description only.
#include <array>

namespace calib_s2 {

struct SpelledPitch {
    int letter;     // 0 = C, 1 = D, ... 6 = B
    int accidental; // -2 .. +2 (flats negative)
    int octave;     // C4 = middle C
};

struct Interval {
    int letterSteps; // 0 = unison, 2 = third, may be negative
    int quality;     // semitone adjustment from the major/perfect size
};

namespace {
constexpr std::array<int, 7> kNaturalSemis = {0, 2, 4, 5, 7, 9, 11};

int semitoneOf(int letter, int octave) { return octave * 12 + kNaturalSemis[letter]; }

int floorDiv7(int v) { return v >= 0 ? v / 7 : -((-v + 6) / 7); }
}

SpelledPitch transposeSpelled(const SpelledPitch& p, const Interval& iv)
{
    // Size of the plain (major or perfect) interval in semitones, measured
    // upward from C so that "major/perfect" is the reference quality.
    const int ivOct = floorDiv7(iv.letterSteps);
    const int ivStep = iv.letterSteps - 7 * ivOct;
    const int ivSemis = ivOct * 12 + kNaturalSemis[ivStep] + iv.quality;

    const int stepIndex = p.letter + iv.letterSteps + 7 * p.octave;
    SpelledPitch r;
    r.octave = floorDiv7(stepIndex);
    r.letter = stepIndex - 7 * r.octave;

    const int targetSemis = semitoneOf(p.letter, p.octave) + p.accidental + ivSemis;
    r.accidental = targetSemis - semitoneOf(r.letter, r.octave);
    return r;
}

} // namespace calib_s2
