#include "flows.h"
#include <algorithm>
#include <limits>

namespace jubelle::perform::clock {
Failure FlowMap::build(std::span<const Flow> flows, std::span<FlowSpan> storage) noexcept {
    rows_ = {};
    if (flows.size() > storage.size()) return Failure::overflow;
    constexpr auto max = std::numeric_limits<Tick>::max();
    Tick time = 0;
    std::size_t count = 0;
    for (const auto& flow : flows) {
        if (!flow.timeline || flow.timeline->segments().empty()) return Failure::invalid;
        if (flow.waits.failure != Failure::none) return flow.waits.failure;
        const auto end = flow.timeline->segments().back().end;
        if (!flow.waits.points.empty() && flow.waits.points.back().bare > end)
            return Failure::invalid;
        const auto finish = flow.waits.at(end);
        if (!finish) return Failure::overflow;
        if (count) {
            if (time > max - flow_gap) return Failure::overflow;
            time += flow_gap;
        }
        if (time > max - finish->departure) return Failure::overflow;
        storage[count++] = {flow, time, time + finish->departure};
        time += finish->departure;
    }
    rows_ = storage.first(count);
    return Failure::none;
}

std::optional<Cursor> FlowMap::locate(Tick time) const noexcept {
    const auto it = std::lower_bound(rows_.begin(), rows_.end(), time,
        [](const FlowSpan& flow, Tick t) { return flow.end < t; });
    if (it == rows_.end() || time < it->begin) return {};
    const auto beat = it->flow.timeline->locate(time - it->begin, it->flow.waits);
    if (!beat) return {};
    return Cursor{static_cast<std::size_t>(it - rows_.begin()), *beat};
}

std::optional<Boundary> FlowMap::times(Cursor cursor) const noexcept {
    if (cursor.flow >= rows_.size()) return {};
    const auto& row = rows_[cursor.flow];
    auto times = row.flow.timeline->times(cursor.beat, row.flow.waits);
    if (!times) return {};
    // Bare ticks remain local to the flow's unheld timeline.
    times->arrival += row.begin;
    times->release += row.begin;
    times->departure += row.begin;
    return times;
}
} // namespace jubelle::perform::clock
