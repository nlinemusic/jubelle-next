// Pseudo-foreign calibration code (invented for the scanner's self-test).
// A tempo map: converts between score time (in quarter notes) and seconds
// across tempo changes, including gradual accelerando and ritardando spans.

#include "beta/tempo_map.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace beta {

namespace {

// Seconds taken to cover 'q' quarters when the tempo moves linearly from
// bpm0 to bpm1 over a span of 'len' quarters (q <= len). With a linear
// change in tempo, time is the integral of 60 / bpm(x).
double rampSeconds(double bpm0, double bpm1, double len, double q)
{
    if (len <= 0.0 || std::fabs(bpm1 - bpm0) < 1e-9) {
        return 60.0 * q / bpm0;
    }
    double slope = (bpm1 - bpm0) / len;
    return 60.0 / slope * std::log((bpm0 + slope * q) / bpm0);
}

// Inverse of rampSeconds: quarters covered after 's' seconds in the ramp.
double rampQuarters(double bpm0, double bpm1, double len, double s)
{
    if (len <= 0.0 || std::fabs(bpm1 - bpm0) < 1e-9) {
        return s * bpm0 / 60.0;
    }
    double slope = (bpm1 - bpm0) / len;
    return bpm0 * (std::exp(s * slope / 60.0) - 1.0) / slope;
}

} // namespace

void TempoMap::set(double quarter, double bpm, TempoShape shape)
{
    if (bpm <= 0.0) {
        throw std::invalid_argument("tempo must be positive");
    }
    auto it = std::lower_bound(points_.begin(), points_.end(), quarter,
                               [](const TempoPoint& p, double q) { return p.quarter < q; });
    if (it != points_.end() && std::fabs(it->quarter - quarter) < 1e-12) {
        it->bpm = bpm;
        it->shape = shape;
    } else {
        points_.insert(it, TempoPoint{quarter, bpm, shape, 0.0});
    }
    rebuild();
}

void TempoMap::remove(double quarter)
{
    points_.erase(std::remove_if(points_.begin(), points_.end(),
                                 [quarter](const TempoPoint& p) { return std::fabs(p.quarter - quarter) < 1e-12 && p.quarter > 0.0; }),
                  points_.end());
    rebuild();
}

void TempoMap::rebuild()
{
    if (points_.empty() || points_.front().quarter > 0.0) {
        points_.insert(points_.begin(), TempoPoint{0.0, defaultBpm_, TempoShape::Step, 0.0});
    }
    double seconds = 0.0;
    for (std::size_t i = 0; i < points_.size(); ++i) {
        points_[i].seconds = seconds;
        if (i + 1 < points_.size()) {
            double len = points_[i + 1].quarter - points_[i].quarter;
            double endBpm = points_[i].shape == TempoShape::Linear ? points_[i + 1].bpm : points_[i].bpm;
            seconds += rampSeconds(points_[i].bpm, endBpm, len, len);
        }
    }
}

std::size_t TempoMap::segmentAtQuarter(double q) const
{
    auto it = std::upper_bound(points_.begin(), points_.end(), q,
                               [](double v, const TempoPoint& p) { return v < p.quarter; });
    return it == points_.begin() ? 0 : static_cast<std::size_t>(it - points_.begin()) - 1;
}

std::size_t TempoMap::segmentAtSeconds(double s) const
{
    auto it = std::upper_bound(points_.begin(), points_.end(), s,
                               [](double v, const TempoPoint& p) { return v < p.seconds; });
    return it == points_.begin() ? 0 : static_cast<std::size_t>(it - points_.begin()) - 1;
}

double TempoMap::secondsAt(double quarter) const
{
    std::size_t i = segmentAtQuarter(quarter);
    const TempoPoint& p = points_[i];
    double into = quarter - p.quarter;
    if (i + 1 < points_.size() && p.shape == TempoShape::Linear) {
        double len = points_[i + 1].quarter - p.quarter;
        return p.seconds + rampSeconds(p.bpm, points_[i + 1].bpm, len, into);
    }
    return p.seconds + 60.0 * into / p.bpm;
}

double TempoMap::quarterAt(double seconds) const
{
    std::size_t i = segmentAtSeconds(seconds);
    const TempoPoint& p = points_[i];
    double into = seconds - p.seconds;
    if (i + 1 < points_.size() && p.shape == TempoShape::Linear) {
        double len = points_[i + 1].quarter - p.quarter;
        return p.quarter + std::min(len, rampQuarters(p.bpm, points_[i + 1].bpm, len, into));
    }
    return p.quarter + into * p.bpm / 60.0;
}

double TempoMap::bpmAt(double quarter) const
{
    std::size_t i = segmentAtQuarter(quarter);
    const TempoPoint& p = points_[i];
    if (i + 1 < points_.size() && p.shape == TempoShape::Linear) {
        double len = points_[i + 1].quarter - p.quarter;
        double t = len > 0.0 ? (quarter - p.quarter) / len : 0.0;
        return p.bpm + t * (points_[i + 1].bpm - p.bpm);
    }
    return p.bpm;
}

void TempoMap::scaleAll(double factor)
{
    if (factor <= 0.0) {
        throw std::invalid_argument("scale factor must be positive");
    }
    for (TempoPoint& p : points_) {
        p.bpm *= factor;
    }
    defaultBpm_ *= factor;
    rebuild();
}

std::vector<double> TempoMap::beatTimes(double fromQuarter, double toQuarter, double beatQuarters) const
{
    std::vector<double> out;
    if (beatQuarters <= 0.0) {
        return out;
    }
    double first = std::ceil(fromQuarter / beatQuarters - 1e-9) * beatQuarters;
    for (double q = first; q < toQuarter - 1e-12; q += beatQuarters) {
        out.push_back(secondsAt(q));
    }
    return out;
}

// A fermata holds the note at 'quarter' for 'extra' seconds: implemented as
// an offset added to every later time, kept separately from the tempo points.
void TempoMap::addPause(double quarter, double extra)
{
    pauses_.push_back(Pause{quarter, extra});
    std::sort(pauses_.begin(), pauses_.end(), [](const Pause& a, const Pause& b) { return a.quarter < b.quarter; });
}

double TempoMap::secondsWithPauses(double quarter) const
{
    double s = secondsAt(quarter);
    for (const Pause& p : pauses_) {
        if (p.quarter < quarter) {
            s += p.extra;
        }
    }
    return s;
}

} // namespace beta
