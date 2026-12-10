// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Beam planning: groups short notes into beams and picks a slope for each.

#include "alpha/beam_planner.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>
#include <vector>

namespace alpha {

namespace {

int flagCount(const Ratio& written)
{
    // An eighth has one flag, a sixteenth two, and so on; a quarter or longer
    // has none and never joins a beam.
    int flags = 0;
    Ratio r = written;
    Ratio eighth{1, 8};
    while (!(eighth < r) && flags < 8) {
        ++flags;
        r = r * Ratio{2, 1};
    }
    return flags;
}

double meanOf(const std::vector<double>& v)
{
    if (v.empty()) {
        return 0.0;
    }
    return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
}

} // namespace

BeamPlanner::BeamPlanner(const MeterGrid& grid, BeamStyle style)
    : grid_(grid), style_(style)
{
}

std::vector<BeamGroup> BeamPlanner::group(const std::vector<BeamInput>& notes) const
{
    std::vector<BeamGroup> out;
    BeamGroup current;
    std::vector<int> breaks = preferredBeamBreaks(grid_, onsetsOf(notes));
    std::size_t nextBreak = 0;
    for (std::size_t i = 0; i < notes.size(); ++i) {
        const BeamInput& n = notes[i];
        bool atBreak = nextBreak < breaks.size() && breaks[nextBreak] == static_cast<int>(i);
        if (atBreak) {
            ++nextBreak;
        }
        bool beamable = !n.isRest && flagCount(n.written) > 0 && !n.forceUnbeamed;
        if (!beamable || (atBreak && !n.forceJoin)) {
            closeGroup(current, out);
        }
        if (beamable) {
            current.members.push_back(static_cast<int>(i));
            current.maxFlags = std::max(current.maxFlags, flagCount(n.written));
        } else if (n.isRest && style_.beamOverRests && !current.members.empty()) {
            current.restsInside.push_back(static_cast<int>(i));
        }
    }
    closeGroup(current, out);
    return out;
}

void BeamPlanner::closeGroup(BeamGroup& g, std::vector<BeamGroup>& out) const
{
    if (g.members.size() >= 2) {
        out.push_back(g);
    }
    g = BeamGroup{};
}

std::vector<Ratio> BeamPlanner::onsetsOf(const std::vector<BeamInput>& notes)
{
    std::vector<Ratio> out;
    out.reserve(notes.size());
    for (const BeamInput& n : notes) {
        out.push_back(n.onset);
    }
    return out;
}

// Chooses the slope of a beam from the first and last note heads, limited by
// the style's maximum and flattened when the inner notes form a concave line
// or when the outer notes are at the same height.
double BeamPlanner::slopeFor(const std::vector<double>& heads, const std::vector<double>& xs) const
{
    if (heads.size() < 2 || xs.size() != heads.size()) {
        return 0.0;
    }
    double dx = xs.back() - xs.front();
    if (dx <= 0.0) {
        return 0.0;
    }
    double dy = heads.back() - heads.front();
    if (std::fabs(dy) < 1e-9) {
        return 0.0;
    }
    bool concave = true;
    for (std::size_t i = 1; i + 1 < heads.size(); ++i) {
        double t = (xs[i] - xs.front()) / dx;
        double line = heads.front() + t * dy;
        bool inside = dy > 0 ? heads[i] > line : heads[i] < line;
        if (!inside) {
            concave = false;
            break;
        }
    }
    if (concave && heads.size() > 2) {
        return 0.0;
    }
    double slope = dy / dx;
    double limit = style_.maxSlope;
    if (dx < style_.shortBeamWidth) {
        limit *= 0.5;
    }
    return std::clamp(slope, -limit, limit);
}

BeamGeometry BeamPlanner::place(const BeamGroup& g, const std::vector<double>& heads,
                                const std::vector<double>& xs, bool stemsUp) const
{
    BeamGeometry geo;
    std::vector<double> hs;
    std::vector<double> xv;
    for (int idx : g.members) {
        hs.push_back(heads[static_cast<std::size_t>(idx)]);
        xv.push_back(xs[static_cast<std::size_t>(idx)]);
    }
    geo.slope = slopeFor(hs, xv);
    double sign = stemsUp ? 1.0 : -1.0;
    // Start from the mean head height plus one octave of stem, then move the
    // whole beam until the shortest stem is at least the minimum length.
    double anchor = meanOf(hs) + sign * style_.stemLength;
    double x0 = xv.front();
    double shift = 0.0;
    for (std::size_t i = 0; i < hs.size(); ++i) {
        double y = anchor + geo.slope * (xv[i] - x0) - geo.slope * (meanOf(xv) - x0);
        double stem = sign * (y - hs[i]);
        double need = style_.minStem + (g.maxFlags - 1) * style_.beamSpacing;
        if (stem < need) {
            shift = std::max(shift, need - stem);
        }
    }
    geo.startY = anchor - geo.slope * (meanOf(xv) - x0) + sign * shift;
    geo.endY = geo.startY + geo.slope * (xv.back() - x0);
    geo.levels = g.maxFlags;
    return geo;
}

std::vector<std::pair<int, int>> BeamPlanner::secondaryBreaks(const BeamGroup& g,
                                                              const std::vector<BeamInput>& notes) const
{
    // Secondary beams break at every beat inside a long group, so that a run
    // of sixteenths in 4/4 reads in fours even under one primary beam.
    std::vector<std::pair<int, int>> spans;
    int start = -1;
    Ratio beat = Ratio{1, 4};
    for (std::size_t m = 0; m < g.members.size(); ++m) {
        const BeamInput& n = notes[static_cast<std::size_t>(g.members[m])];
        bool sub = flagCount(n.written) >= 2;
        Ratio q = n.onset / beat;
        bool onBeat = q.den == 1 && m > 0;
        if (sub && start < 0) {
            start = static_cast<int>(m);
        }
        if ((!sub || onBeat) && start >= 0 && static_cast<int>(m) > start) {
            spans.emplace_back(start, static_cast<int>(m) - 1);
            start = sub ? static_cast<int>(m) : -1;
        }
    }
    if (start >= 0) {
        spans.emplace_back(start, static_cast<int>(g.members.size()) - 1);
    }
    return spans;
}

bool BeamPlanner::stemsUpFor(const std::vector<double>& heads, double middleLine) const
{
    // Majority rule weighted by distance from the middle line: the note
    // furthest from the middle decides when the sum is balanced.
    double sum = 0.0;
    double far = 0.0;
    for (double h : heads) {
        double d = h - middleLine;
        sum += d;
        if (std::fabs(d) > std::fabs(far)) {
            far = d;
        }
    }
    if (std::fabs(sum) < 1e-9) {
        return far < 0.0;
    }
    return sum < 0.0;
}

} // namespace alpha
