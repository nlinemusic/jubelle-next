// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Meter grids: beat positions, subdivision levels and tuplet spans for a bar.

#include "alpha/meter_grid.h"

#include <algorithm>
#include <cassert>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace alpha {

namespace {

long long gcdOf(long long a, long long b)
{
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        long long r = a % b;
        a = b;
        b = r;
    }
    return a == 0 ? 1 : a;
}

// Reduces a ratio so that the denominator is positive and the two parts
// share no common factor; a zero numerator becomes 0/1.
Ratio reduced(long long num, long long den)
{
    if (den == 0) {
        throw std::invalid_argument("ratio with a zero denominator");
    }
    if (den < 0) {
        num = -num;
        den = -den;
    }
    if (num == 0) {
        return Ratio{0, 1};
    }
    long long g = gcdOf(num, den);
    return Ratio{num / g, den / g};
}

} // namespace

Ratio Ratio::operator+(const Ratio& o) const
{
    return reduced(num * o.den + o.num * den, den * o.den);
}

Ratio Ratio::operator-(const Ratio& o) const
{
    return reduced(num * o.den - o.num * den, den * o.den);
}

Ratio Ratio::operator*(const Ratio& o) const
{
    return reduced(num * o.num, den * o.den);
}

Ratio Ratio::operator/(const Ratio& o) const
{
    return reduced(num * o.den, den * o.num);
}

bool Ratio::operator<(const Ratio& o) const
{
    return num * o.den < o.num * den;
}

MeterGrid::MeterGrid(int upper, int lower)
    : upper_(upper), lower_(lower)
{
    if (upper <= 0 || lower <= 0 || (lower & (lower - 1)) != 0) {
        throw std::invalid_argument("meter must have a positive count and a power-of-two unit");
    }
    rebuildGroups();
}

void MeterGrid::rebuildGroups()
{
    groups_.clear();
    // Compound meters (6, 9, 12 over 8 or 16) group the units in threes;
    // other meters beat on every unit unless a custom grouping is set.
    if (lower_ >= 8 && upper_ % 3 == 0 && upper_ > 3) {
        for (int i = 0; i < upper_ / 3; ++i) {
            groups_.push_back(3);
        }
    } else {
        for (int i = 0; i < upper_; ++i) {
            groups_.push_back(1);
        }
    }
}

void MeterGrid::setGrouping(const std::vector<int>& groups)
{
    int total = std::accumulate(groups.begin(), groups.end(), 0);
    if (total != upper_) {
        throw std::invalid_argument("grouping does not add up to the meter's count");
    }
    for (int g : groups) {
        if (g <= 0) {
            throw std::invalid_argument("grouping entries must be positive");
        }
    }
    groups_ = groups;
}

Ratio MeterGrid::barLength() const
{
    return reduced(upper_, lower_);
}

std::vector<Ratio> MeterGrid::beatOffsets() const
{
    std::vector<Ratio> out;
    long long units = 0;
    for (int g : groups_) {
        out.push_back(reduced(units, lower_));
        units += g;
    }
    return out;
}

int MeterGrid::beatIndexAt(const Ratio& offset) const
{
    std::vector<Ratio> beats = beatOffsets();
    int index = 0;
    for (std::size_t i = 0; i < beats.size(); ++i) {
        if (beats[i] < offset || !(offset < beats[i])) {
            index = static_cast<int>(i);
        }
    }
    return index;
}

// Returns how strong the given offset is inside the bar: 0 for the downbeat,
// 1 for other beats, and higher numbers for finer subdivisions; -1 when the
// offset falls on none of the first 'maxLevel' binary subdivisions.
int MeterGrid::strengthAt(const Ratio& offset, int maxLevel) const
{
    if (offset.num == 0) {
        return 0;
    }
    for (const Ratio& b : beatOffsets()) {
        if (!(b < offset) && !(offset < b)) {
            return 1;
        }
    }
    Ratio unit = reduced(1, lower_);
    for (int level = 2; level <= maxLevel; ++level) {
        Ratio step = unit / Ratio{1LL << (level - 2), 1};
        Ratio q = offset / step;
        if (q.den == 1) {
            return level;
        }
    }
    return -1;
}

std::vector<Ratio> MeterGrid::subdivision(int level) const
{
    std::vector<Ratio> out;
    Ratio step = reduced(1, lower_) / Ratio{1LL << std::max(0, level), 1};
    Ratio pos{0, 1};
    Ratio end = barLength();
    while (pos < end) {
        out.push_back(pos);
        pos = pos + step;
    }
    return out;
}

TupletSpan::TupletSpan(int actual, int normal, Ratio unit)
    : actual_(actual), normal_(normal), unit_(unit)
{
    if (actual <= 0 || normal <= 0) {
        throw std::invalid_argument("tuplet counts must be positive");
    }
}

Ratio TupletSpan::scale() const
{
    return reduced(normal_, actual_);
}

Ratio TupletSpan::spanLength() const
{
    return unit_ * Ratio{normal_, 1};
}

Ratio TupletSpan::playedLength(const Ratio& written) const
{
    return written * scale();
}

std::vector<Ratio> TupletSpan::slotOffsets(const Ratio& start) const
{
    std::vector<Ratio> out;
    Ratio played = playedLength(unit_);
    Ratio pos = start;
    for (int i = 0; i < actual_; ++i) {
        out.push_back(pos);
        pos = pos + played;
    }
    return out;
}

bool TupletSpan::fits(const MeterGrid& grid, const Ratio& start) const
{
    Ratio end = start + spanLength();
    return !(grid.barLength() < end);
}

// Splits a duration that crosses beat-group boundaries into pieces that each
// stay inside one group, the way a written rhythm would be tied over.
std::vector<Ratio> splitAtGroups(const MeterGrid& grid, Ratio start, Ratio length)
{
    std::vector<Ratio> pieces;
    std::vector<Ratio> beats = grid.beatOffsets();
    beats.push_back(grid.barLength());
    Ratio end = start + length;
    for (std::size_t i = 1; i < beats.size() && start < end; ++i) {
        if (start < beats[i]) {
            Ratio stop = end < beats[i] ? end : beats[i];
            pieces.push_back(stop - start);
            start = stop;
        }
    }
    if (start < end) {
        pieces.push_back(end - start);
    }
    return pieces;
}

std::vector<int> preferredBeamBreaks(const MeterGrid& grid, const std::vector<Ratio>& onsets)
{
    std::vector<int> breaks;
    std::vector<Ratio> beats = grid.beatOffsets();
    std::size_t next = 1;
    for (std::size_t i = 0; i < onsets.size(); ++i) {
        while (next < beats.size() && beats[next] < onsets[i]) {
            ++next;
        }
        if (next < beats.size() && !(beats[next] < onsets[i]) && !(onsets[i] < beats[next])) {
            breaks.push_back(static_cast<int>(i));
            ++next;
        }
    }
    return breaks;
}

double MeterGrid::secondsFor(const Ratio& length, double quarterBpm) const
{
    assert(quarterBpm > 0.0);
    double quarters = 4.0 * static_cast<double>(length.num) / static_cast<double>(length.den);
    return quarters * 60.0 / quarterBpm;
}

std::string MeterGrid::label() const
{
    std::string s = std::to_string(upper_);
    s += '/';
    s += std::to_string(lower_);
    if (groups_.size() > 1 && groups_.front() != 1) {
        s += " (";
        for (std::size_t i = 0; i < groups_.size(); ++i) {
            if (i) s += '+';
            s += std::to_string(groups_[i]);
        }
        s += ')';
    }
    return s;
}

} // namespace alpha
