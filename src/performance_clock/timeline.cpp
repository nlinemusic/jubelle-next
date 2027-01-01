#include "timeline.h"
#include <algorithm>

namespace jubelle::perform::clock {
using Q = core::Rational;

Failure PrintedTempo::bind(std::span<const WrittenSegment> written) noexcept {
    written_ = {};
    const WrittenSegment* prior = nullptr;
    for (const auto& row : written) {
        const auto& r = row.range;
        if (!r.bar.is_valid() || r.from.sign() < 0 || r.from >= r.to ||
            row.quarter_bpm.sign() <= 0) return Failure::invalid;
        if (prior && (prior->range.bar > r.bar ||
            (prior->range.bar == r.bar && prior->range.to != r.from))) return Failure::invalid;
        prior = &row;
    }
    written_ = written;
    return Failure::none;
}

std::span<const WrittenSegment> PrintedTempo::segments_for(PlayedRange visit) const noexcept {
    if (visit.from >= visit.to) return {};
    const auto begin = std::partition_point(written_.begin(), written_.end(),
        [visit](const WrittenSegment& row) {
            return row.range.bar < visit.bar ||
                   (row.range.bar == visit.bar && row.range.to <= visit.from);
        });
    const auto end = std::partition_point(begin, written_.end(),
        [visit](const WrittenSegment& row) {
            return row.range.bar == visit.bar && row.range.from < visit.to;
        });
    return {begin, end};
}

Failure Timeline::append_visit(PlayedRange visit, const TempoSource& source,
        std::span<const core::Rational> anchors) noexcept {
    if (!visit.bar.is_valid() || visit.from.sign() < 0 || visit.from >= visit.to)
        return Failure::invalid;
    // Anchors are written offsets for this visit. Coincident marks share
    // one boundary. Endpoint waits already coincide with visit boundaries.
    if (!std::is_sorted(anchors.begin(), anchors.end()) ||
        (!anchors.empty() && (anchors.front() < visit.from || anchors.back() > visit.to)))
        return Failure::invalid;
    const auto before = count_;
    const auto index = count_ ? storage_[count_ - 1].begin.visit + 1 : 0;
    Q cursor = visit.from;
    for (const auto& row : source.segments_for(visit)) {
        const auto& r = row.range;
        if (r.bar != visit.bar || r.from.sign() < 0 || std::max(visit.from, r.from) != cursor) {
            count_ = before;
            return Failure::invalid;
        }
        const auto end = std::min(visit.to, r.to);
        while (!anchors.empty() && anchors.front() <= end) {
            const auto split = anchors.front();
            anchors = anchors.subspan(1);
            if (split == cursor || split == end) continue;
            const auto part = append({index, cursor}, split, row.quarter_bpm);
            if (part != Failure::none) {
                count_ = before;
                return part;
            }
            cursor = split;
        }
        const auto status = append({index, cursor}, end, row.quarter_bpm);
        if (status != Failure::none) {
            count_ = before;
            return status;
        }
        cursor = end;
    }
    if (cursor == visit.to) return Failure::none;
    count_ = before;
    return Failure::invalid;
}

Failure Timeline::append(Beat begin, Q limit, Q rate) noexcept {
    if (begin.offset.sign() < 0 || begin.offset >= limit || rate.sign() <= 0)
        return Failure::invalid;
    if (count_ == storage_.size()) return Failure::overflow;
    Tick start = 0;
    if (count_) {
        const auto& prior = storage_[count_ - 1];
        if (begin.visit == prior.begin.visit) {
            if (begin.offset != prior.limit) return Failure::invalid;
        } else if (begin.visit != prior.begin.visit + 1) return Failure::invalid;
        start = prior.end;
    } else if (begin.visit != 0) return Failure::invalid;
    const auto distance = limit.subtract(begin.offset);
    if (!distance) return Failure::overflow;
    const auto finish = position(start, *distance, rate, *Q::make(1, 4));
    if (finish.failure != Failure::none) return finish.failure;
    if (finish.time == start) return Failure::invalid;
    storage_[count_++] = {begin, limit, rate, start, finish.time};
    return Failure::none;
}

Failure Timeline::append_ramp(Beat landing, const RampIndex& ramp) noexcept {
    if (ramp.end.failure != Failure::none) return ramp.end.failure;
    if (ramp.steps.empty()) return Failure::none;
    if (ramp.steps.size() > storage_.size() - count_) return Failure::overflow;
    const auto before = count_;
    Beat cursor = landing;
    for (std::size_t i = 0; i < ramp.steps.size(); ++i) {
        const Q right = i + 1 == ramp.steps.size() ? ramp.leave : ramp.steps[i + 1].begin;
        const auto elapsed = right.subtract(ramp.steps.front().begin);
        if (!elapsed) {
            count_ = before;
            return Failure::overflow;
        }
        const auto limit = landing.offset.add(*elapsed);
        const auto status = limit ? append(cursor, *limit, ramp.steps[i].quarter_bpm)
                                  : Failure::overflow;
        if (status != Failure::none) {
            count_ = before;
            return status;
        }
        cursor.offset = *limit;
    }
    return Failure::none;
}

std::optional<Boundary> Timeline::times(Beat beat, WaitIndex waits) const noexcept {
    const auto rows = segments();
    auto it = std::upper_bound(rows.begin(), rows.end(), beat,
        [](Beat b, const Segment& s) { return b < s.begin; });
    if (it == rows.begin()) return {};
    const auto& s = *--it;
    if (beat.visit != s.begin.visit || beat.offset > s.limit) return {};
    if (beat.offset == s.limit) return waits.at(s.end);
    const auto distance = beat.offset.subtract(s.begin.offset);
    if (!distance) return {};
    const auto time = position(s.start, *distance, s.quarter_bpm, *Q::make(1, 4));
    if (time.failure != Failure::none) return {};
    return waits.at(time.time);
}

std::optional<Beat> Timeline::locate(Tick playback, WaitIndex waits) const noexcept {
    const auto bare = waits.bare_time(playback);
    const auto rows = segments();
    if (!bare || *bare < 0 || rows.empty() || *bare > rows.back().end) return {};
    if (*bare == rows.back().end) return Beat{rows.back().begin.visit, rows.back().limit};
    auto it = std::upper_bound(rows.begin(), rows.end(), *bare,
        [](Tick t, const Segment& s) { return t < s.start; });
    const auto& s = *--it;
    if (*bare == s.start) return s.begin;
    // Invert the clock at the center of the rounded tick. Multiple distinct
    // rational offsets may map to that tick, so only anchors are unique.
    const auto fraction = Q::make(*bare - s.start, 240 * frequency);
    const auto distance = fraction->multiply(s.quarter_bpm);
    if (distance) {
        const auto offset = s.begin.offset.add(*distance);
        if (offset) return Beat{s.begin.visit, *offset};
    }

    // A fractional BPM can make the exact tick center exceed Rational's
    // component range. Search a grid aligned to the segment origin. Return
    // only a representable position that maps back to this exact tick.
    const Tick ceiling = s.limit.num() / s.limit.den() +
                         (s.limit.num() % s.limit.den() != 0);
    const Tick scale = Q::max_component / ceiling / s.begin.offset.den();
    if (!scale) return {};
    const Tick denominator = scale * s.begin.offset.den();
    const Tick base = scale * s.begin.offset.num();
    Tick lo = 0, hi = ceiling * denominator - base;
    while (lo <= hi) {
        const Tick mid = lo + (hi - lo) / 2;
        const auto candidate = *Q::make(base + mid, denominator);
        if (candidate >= s.limit) {
            hi = mid - 1;
            continue;
        }
        const auto tick = position(s.start, *Q::make(mid, denominator),
                                   s.quarter_bpm, *Q::make(1, 4));
        if (tick.failure != Failure::none) return {};
        if (tick.time == *bare) return Beat{s.begin.visit, candidate};
        if (tick.time > *bare) hi = mid - 1;
        else lo = mid + 1;
    }
    return {};
}
} // namespace jubelle::perform::clock
