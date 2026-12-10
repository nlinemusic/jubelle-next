// Independent re-implementations for the scanner's calibration (negative
// controls, SPEC-906-R-104 (a)), written from DESCRIPTIONS.md only.

#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace reimpl {

struct Frac {
    std::int64_t top;
    std::int64_t bottom;
};

// 1. Fraction reduction.
Frac normaliseFrac(std::int64_t top, std::int64_t bottom)
{
    if (!bottom)
        throw std::domain_error("bottom is zero");
    std::int64_t sign = (bottom < 0) ? -1 : 1;
    top *= sign;
    bottom *= sign;
    if (!top)
        return {0, 1};
    std::int64_t x = std::llabs(top), y = bottom;
    while (y) {
        std::int64_t t = x % y;
        x = y;
        y = t;
    }
    return {top / x, bottom / x};
}

// 5. Flooring division and remainder.
std::pair<int, int> floorDivMod(int numer, int denom)
{
    int q = numer / denom;
    int r = numer % denom;
    if (r && ((r ^ denom) < 0)) {
        q -= 1;
        r += denom;
    }
    return {q, r};
}

// 8. Spring force by bisection.
struct SpringSpec {
    double restLen;
    double minLen;
    double k;
};

static double rowWidth(const std::vector<SpringSpec>& row, double f)
{
    double sum = 0;
    for (auto const& s : row) {
        double len = s.restLen + f / s.k;
        sum += len < s.minLen ? s.minLen : len;
    }
    return sum;
}

double solveForce(const std::vector<SpringSpec>& row, double wanted)
{
    double a = -16.0, b = 16.0;
    while (rowWidth(row, a) > wanted && a > -1.0e12) a *= 4.0;
    while (rowWidth(row, b) < wanted && b < 1.0e12) b *= 4.0;
    for (unsigned step = 0; step != 100; ++step) {
        double m = (a + b) / 2;
        (rowWidth(row, m) >= wanted ? b : a) = m;
    }
    return (a + b) / 2;
}

// 10. Skyline as a sorted list of [x0, x1) heights; smaller y is higher.
struct Seg {
    double from, to, height;
};

void skylineInsert(std::vector<Seg>& sky, double l, double t, double r)
{
    if (r <= l)
        return;
    std::vector<Seg> result;
    double cursor = l;
    for (Seg s : sky) {
        if (s.to <= l || s.from >= r) {
            result.push_back(s);
            continue;
        }
        if (s.from > cursor)
            result.push_back({cursor, s.from, t});
        if (s.from < l)
            result.push_back({s.from, l, s.height});
        double lo = s.from < l ? l : s.from, hi = s.to > r ? r : s.to;
        result.push_back({lo, hi, s.height < t ? s.height : t});
        if (s.to > r)
            result.push_back({r, s.to, s.height});
        cursor = hi;
    }
    if (cursor < r)
        result.push_back({cursor, r, t});
    std::vector<Seg> merged;
    for (auto const& s : result) {
        bool joinable = !merged.empty() && merged.back().to == s.from && merged.back().height == s.height;
        if (joinable)
            merged.back().to = s.to;
        else
            merged.push_back(s);
    }
    sky.swap(merged);
}

// 11. Beam slope.
double beamSlope(const std::vector<double>& ys, const std::vector<double>& xs, double maxSlope, double shortWidth)
{
    std::size_t n = ys.size();
    if (n < 2 || xs.size() != n)
        return 0;
    double run = xs[n - 1] - xs[0], rise = ys[n - 1] - ys[0];
    if (run <= 0 || rise == 0)
        return 0;
    std::size_t bulging = 0;
    for (std::size_t k = 1; k + 1 < n; ++k) {
        double onLine = ys[0] + rise * (xs[k] - xs[0]) / run;
        if ((rise > 0) == (ys[k] > onLine))
            ++bulging;
    }
    if (n > 2 && bulging == n - 2)
        return 0;
    double cap = run < shortWidth ? maxSlope / 2 : maxSlope;
    double m = rise / run;
    return m > cap ? cap : (m < -cap ? -cap : m);
}

// 13. Spelled transposition.
struct Spelling {
    int letter;   // 0 = C ... 6 = B
    int accidental;
    int octave;
};

int pitchClassOfLetter(int letter)
{
    static const int table[] = {0, 2, 4, 5, 7, 9, 11};
    return table[letter];
}

Spelling shiftSpelling(Spelling s, int letterSteps, int qualityOffset)
{
    auto semis = [](int l, int a, int o) { return o * 12 + pitchClassOfLetter(l) + a; };
    int before = semis(s.letter, s.accidental, s.octave);
    int total = s.octave * 7 + s.letter + letterSteps;
    auto [oct, let] = floorDivMod(total, 7);
    auto [octs, inOct] = floorDivMod(letterSteps, 7);
    int ivSemis = octs * 12 + pitchClassOfLetter(inOct) + qualityOffset;
    Spelling out{let, 0, oct};
    out.accidental = before + ivSemis - semis(let, 0, oct);
    return out;
}

// 12. Part file name.
std::string partName(const std::string& title, const std::string& instrument)
{
    auto squash = [](const std::string& in) {
        std::string res;
        bool pendingDash = false;
        for (unsigned char ch : in) {
            bool keep = (ch >= '0' && ch <= '9') || ((ch | 0x20) >= 'a' && (ch | 0x20) <= 'z');
            if (keep) {
                if (pendingDash && !res.empty())
                    res.push_back('-');
                res.push_back(static_cast<char>(ch));
                pendingDash = false;
            } else {
                pendingDash = true;
            }
        }
        return res;
    };
    return squash(title) + "_" + squash(instrument) + ".part";
}

} // namespace reimpl
