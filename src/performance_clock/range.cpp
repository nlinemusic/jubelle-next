#include "range.h"

namespace jubelle::perform::clock {
std::optional<PlaybackRange> PlaybackRange::select(Route route, Beat begin, Beat end) noexcept {
    const auto rows = route.visits;
    if (route.error != NavigationError::none || begin >= end || end.visit >= rows.size()) return {};
    const auto& a = rows[begin.visit].range;
    const auto& b = rows[end.visit].range;
    if (begin.offset < a.from || begin.offset > a.to ||
        end.offset < b.from || end.offset > b.to) return {};
    if (begin.offset == a.to) {
        ++begin.visit;
        begin.offset = rows[begin.visit].range.from;
    }
    if (end.offset == b.from) {
        --end.visit;
        end.offset = rows[end.visit].range.to;
    }
    if (begin >= end) return {};
    return PlaybackRange(rows.subspan(begin.visit, end.visit - begin.visit + 1), begin, end);
}

std::optional<PlayedBar> PlaybackRange::at(std::size_t relative) const noexcept {
    if (relative >= rows_.size()) return {};
    auto bar = rows_[relative];
    if (!relative) bar.range.from = first_.offset;
    if (relative + 1 == rows_.size()) bar.range.to = last_.offset;
    return bar;
}

std::optional<Tick> PlaybackRange::duration(const Timeline& line, WaitIndex waits) const noexcept {
    const auto begin = line.times(first_, waits);
    const auto end = line.times(last_, waits);
    // [confirm] SPEC-060-R-04: count through the final hold, excluding
    // silence after release and any wait before the selected attack.
    if (!begin || !end || end->release < begin->departure) return {};
    return end->release - begin->departure;
}
} // namespace jubelle::perform::clock
