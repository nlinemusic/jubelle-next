#include <stdexcept>
#include <cstdlib>

// Steps run from C (0) to B (6). Quality is relative to major or perfect.
struct Pitch { int step; long long alteration, octave; };

Pitch transpose(Pitch p, int steps, int quality) {
    if (p.step < 0 || p.step > 6)
        throw std::invalid_argument("invalid pitch letter");
    constexpr int scale[] = {0, 2, 4, 5, 7, 9, 11};
    long long count = std::abs(static_cast<long long>(steps));
    long long distance = 12 * (count / 7) + scale[count % 7] + quality;
    if (steps < 0)
        distance = -distance;
    long long letter = p.step + static_cast<long long>(steps);
    int step = (letter % 7 + 7) % 7;
    long long octaves = (letter - step) / 7;
    auto accidental = p.alteration + scale[p.step] + distance - 12 * octaves - scale[step];
    return {step, accidental, p.octave + octaves};
}
