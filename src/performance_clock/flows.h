#pragma once
#include "timeline.h"

namespace jubelle::perform::clock {
// [confirm] SPEC-060-R-06: provisional silence between successive flows.
inline constexpr Tick flow_gap = 2 * frequency;
struct Flow {
    const Timeline* timeline;
    WaitIndex waits;
};
struct FlowSpan {
    Flow flow;
    Tick begin, end;
};
struct Cursor {
    std::size_t flow;
    Beat beat;
};

class FlowMap {
public:
    // All supplied storage and timelines must remain alive and immutable after build.
    [[nodiscard]] Failure build(std::span<const Flow> flows,
                                std::span<FlowSpan> storage) noexcept;
    [[nodiscard]] Tick duration() const noexcept {
        return rows_.empty() ? 0 : rows_.back().end;
    }
    // Silence between flows has no score position.
    [[nodiscard]] std::optional<Cursor> locate(Tick time) const noexcept;
    [[nodiscard]] std::optional<Boundary> times(Cursor cursor) const noexcept;
private:
    std::span<const FlowSpan> rows_;
};
} // namespace jubelle::perform::clock
