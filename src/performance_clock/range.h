#pragma once
#include "navigation.h"
#include "timeline.h"

namespace jubelle::perform::clock {
// A half-open view into a resolved route. Retains original visit indices
// so that clipping cannot renumber repeat passes or lose an inner repeat.
class PlaybackRange {
public:
    [[nodiscard]] static std::optional<PlaybackRange> select(
        Route route, Beat begin, Beat end) noexcept;
    [[nodiscard]] std::size_t first_visit() const noexcept { return first_.visit; }
    [[nodiscard]] std::size_t size() const noexcept { return rows_.size(); }
    [[nodiscard]] std::optional<PlayedBar> at(std::size_t relative) const noexcept;
    [[nodiscard]] std::optional<Tick> duration(const Timeline& line, WaitIndex waits) const noexcept;
private:
    PlaybackRange(std::span<const PlayedBar> rows, Beat first, Beat last) noexcept
        : rows_(rows), first_(first), last_(last) {}
    std::span<const PlayedBar> rows_;
    Beat first_, last_;
};
} // namespace jubelle::perform::clock
