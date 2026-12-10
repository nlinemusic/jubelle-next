// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Horizontal spacing of a line of music: springs per column, stretched or
// compressed to fill the line width.

#include "alpha/staff_layout.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <vector>

namespace alpha {

namespace {

// The ideal space after a note grows with the logarithm of its duration
// relative to the shortest duration on the line.
double idealSpace(double duration, double shortest, double base, double factor)
{
    if (duration <= 0.0 || shortest <= 0.0) {
        return base;
    }
    double ratio = duration / shortest;
    return base * (1.0 + factor * std::log2(ratio));
}

} // namespace

void SpringLine::addColumn(const Column& c)
{
    columns_.push_back(c);
}

double SpringLine::shortestDuration() const
{
    double shortest = std::numeric_limits<double>::infinity();
    for (const Column& c : columns_) {
        if (c.duration > 0.0) {
            shortest = std::min(shortest, c.duration);
        }
    }
    return std::isinf(shortest) ? 1.0 : shortest;
}

std::vector<Spring> SpringLine::springs(const SpacingStyle& style) const
{
    std::vector<Spring> out;
    double shortest = shortestDuration();
    for (const Column& c : columns_) {
        Spring s;
        s.rest = idealSpace(c.duration, shortest, style.baseSpace, style.durationFactor);
        s.minimum = std::max(c.leftExtent + c.rightExtent + style.padding, style.minimumSpace);
        if (s.rest < s.minimum) {
            s.rest = s.minimum;
        }
        // Springs of long notes are softer, so stretching a line widens the
        // long notes more than the short ones.
        s.stiffness = 1.0 / s.rest;
        out.push_back(s);
    }
    return out;
}

double SpringLine::naturalWidth(const SpacingStyle& style) const
{
    double w = 0.0;
    for (const Spring& s : springs(style)) {
        w += s.rest;
    }
    return w;
}

double SpringLine::minimumWidth(const SpacingStyle& style) const
{
    double w = 0.0;
    for (const Spring& s : springs(style)) {
        w += s.minimum;
    }
    return w;
}

// Finds the force at which the sum of spring lengths equals the target width.
// Each spring's length is max(minimum, rest + force / stiffness), so the total
// is a monotone, piecewise-linear function of the force; bisection is enough.
double SpringLine::forceFor(double target, const SpacingStyle& style) const
{
    std::vector<Spring> sp = springs(style);
    auto total = [&sp](double force) {
        double w = 0.0;
        for (const Spring& s : sp) {
            w += std::max(s.minimum, s.rest + force / s.stiffness);
        }
        return w;
    };
    double lo = -1.0;
    while (total(lo) > target && lo > -1e9) {
        lo *= 2.0;
    }
    double hi = 1.0;
    while (total(hi) < target && hi < 1e9) {
        hi *= 2.0;
    }
    for (int i = 0; i < 80; ++i) {
        double mid = 0.5 * (lo + hi);
        if (total(mid) < target) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return 0.5 * (lo + hi);
}

std::vector<double> SpringLine::positions(double width, const SpacingStyle& style) const
{
    std::vector<double> out;
    std::vector<Spring> sp = springs(style);
    double force = forceFor(width, style);
    double x = 0.0;
    for (const Spring& s : sp) {
        out.push_back(x);
        x += std::max(s.minimum, s.rest + force / s.stiffness);
    }
    return out;
}

// Greedy line breaking: adds bars to the current line while its minimum width
// fits, then prefers the break whose stretch is closest to the style's target.
std::vector<int> breakIntoLines(const std::vector<SpringLine>& bars, double lineWidth,
                                const SpacingStyle& style)
{
    std::vector<int> breaks;
    double used = 0.0;
    double usedNatural = 0.0;
    for (std::size_t i = 0; i < bars.size(); ++i) {
        double minW = bars[i].minimumWidth(style);
        double natW = bars[i].naturalWidth(style);
        if (used > 0.0 && used + minW > lineWidth) {
            breaks.push_back(static_cast<int>(i));
            used = 0.0;
            usedNatural = 0.0;
        }
        used += minW;
        usedNatural += natW;
        if (usedNatural > lineWidth * style.maxStretch && i + 1 < bars.size()) {
            double nextMin = bars[i + 1].minimumWidth(style);
            if (used + nextMin > lineWidth) {
                breaks.push_back(static_cast<int>(i) + 1);
                used = 0.0;
                usedNatural = 0.0;
            }
        }
    }
    return breaks;
}

double SpringLine::compressionRatio(double width, const SpacingStyle& style) const
{
    double natural = naturalWidth(style);
    if (natural <= 0.0) {
        return 1.0;
    }
    return width / natural;
}

std::map<int, double> alignLyricsColumns(const std::vector<double>& noteX,
                                         const std::vector<double>& syllableWidths, double gap)
{
    // Pushes columns right when a syllable would collide with the next one;
    // returns the extra space needed after each column index.
    std::map<int, double> extra;
    double prevRight = -std::numeric_limits<double>::infinity();
    double shift = 0.0;
    for (std::size_t i = 0; i < noteX.size() && i < syllableWidths.size(); ++i) {
        double left = noteX[i] + shift - 0.5 * syllableWidths[i];
        if (left < prevRight + gap) {
            double need = prevRight + gap - left;
            extra[static_cast<int>(i) - 1] += need;
            shift += need;
            left += need;
        }
        prevRight = left + syllableWidths[i];
    }
    return extra;
}

void SpringLine::clear()
{
    columns_.clear();
}

} // namespace alpha
