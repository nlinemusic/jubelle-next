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
struct Volta {
    std::size_t begin, end; // written bar indices, end excluded
    std::span<const Number> numbers;
    bool play = true;
};
struct VoltaGroup { std::span<const Volta> endings; };
struct NavigationScratch {
    std::span<Ending> endings;
    std::span<Pass> passes;
};
struct SectionState {
    std::size_t first, last;
    bool heard, unused_start;
    const VoltaGroup* group = nullptr;
    std::optional<std::size_t> ending{};
    bool inner = false;
    bool unused_end = false;
    bool ignored_count = false;
    bool group_heard = false;
    std::size_t group_start = 0;
    std::optional<Number> unserved{}; // structural diagnostic at the group start
};
enum class NavigationError { none, invalid, capacity, too_long };
struct Route {
    std::span<const PlayedBar> visits;
    NavigationError error;
    std::optional<std::size_t> largest_repeat_end{};
};
// One flow with sorted nonoverlapping groups. Jumps are in strict written order.
// Caller supplies one state per bar and one taken flag per jump.
[[nodiscard]] Route navigate(std::span<const SignBar> bars, std::span<const Jump> jumps,
    std::span<SectionState> state, std::span<bool> taken, std::span<PlayedBar> output,
    std::span<const VoltaGroup> groups = {}, NavigationScratch scratch = {}) noexcept;
} // namespace jubelle::perform::clock
