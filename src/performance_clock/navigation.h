#pragma once
#include "passes.h"

namespace jubelle::perform::clock {
struct SignBar {
    core::Id id;
    core::Rational length;
    bool section_start = false;
    bool repeat_start = false;
    Number end_count = 0; // zero means no end sign
    bool enabled = true;
};
struct Point {
    std::size_t bar;
    core::Rational offset;
    auto operator<=>(const Point&) const = default;
};
// D.C. targets {0,0}. D.S. targets the resolved Segno. An until without
// a continuation is Fine, otherwise the pair represents To Coda and Coda.
struct Jump {
    Point at, target;
    std::optional<Point> until{};
    std::optional<Point> continuation{};
    bool enabled = true;
    bool replay = false;
};
struct SectionState {
    std::size_t first, last;
    bool heard, unused_start;
};
enum class NavigationError { none, invalid, capacity, too_long };
struct Route {
    std::span<const PlayedBar> visits;
    NavigationError error;
    std::optional<std::size_t> largest_repeat_end{};
};
// One flow without voltas. Jumps are in strict written order.
// Caller supplies one state per bar and one taken flag per jump.
[[nodiscard]] Route navigate(std::span<const SignBar> bars, std::span<const Jump> jumps,
    std::span<SectionState> state, std::span<bool> taken, std::span<PlayedBar> output) noexcept;
} // namespace jubelle::perform::clock
