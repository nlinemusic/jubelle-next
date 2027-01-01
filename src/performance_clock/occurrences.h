#pragma once
#include "clock.h"
#include "jubelle/core/id.h"
#include <span>

namespace jubelle::perform::clock {
// Input projection of S1 in performance order. Bar IDs are document-unique.
// Offsets are measured from the written bar start, including on a jump.
struct PlayedRange {
    core::Id bar;
    core::Rational from;
    core::Rational to;
};

struct VisitChange {
    core::Id bar;
    core::Rational offset;
    std::uint32_t visit;
    bool entering;
    std::uint32_t root;
};

struct VisitNode {
    std::uint32_t left, right;
    std::uint32_t count;
    std::uint32_t compact;
};

struct VisitMatches {
    std::size_t count; // required output slots, even if the buffer is too small
    Failure failure;
};

class Occurrences {
public:
    // Caller-owned, disjoint buffers. Keep both alive and unchanged after build.
    // Two changes per visit. A conservative node bound is returned below.
    [[nodiscard]] static std::optional<std::size_t> node_bound(std::size_t visits) noexcept;
    [[nodiscard]] Failure build(std::span<const PlayedRange> ranges,
                                std::span<VisitChange> changes,
                                std::span<VisitNode> nodes) noexcept;

    // Writes zero-based visit indices in performance order. The playing offset
    // is the requested written offset. No partial writes on insufficient space.
    [[nodiscard]] VisitMatches find(core::Id bar, core::Rational offset,
                                    std::span<std::uint32_t> out) const noexcept;
private:
    std::span<const VisitChange> anchors_;
    std::span<const VisitNode> tree_;
    Failure state_ = Failure::invalid;
};
} // namespace jubelle::perform::clock
