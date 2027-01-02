#pragma once
#include "occurrences.h"

namespace jubelle::perform::clock {
using Number = std::uint32_t;
struct Ending {
    std::span<const Number> numbers;
    bool play = true;
    bool own_repeat = false; // excludes inner repeats
    bool repeat_enabled = true;
};
struct Entry {
    bool visited_before = false;
    bool after_jump = false;
    bool replay_repeats = false;
    std::optional<std::size_t> landing_ending{};
};
struct Pass {
    Number number;
    std::optional<std::size_t> ending;
    bool last_for_ending;
    bool starts_inside_ending;
};
struct PassPlan {
    std::span<const Pass> order;
    Failure failure;
    std::optional<Number> unserved{};
};
// Supply the resolved endings in written order. Storage doubles as sorting
// scratch and needs one slot per ending number plus one for a possible skip.
[[nodiscard]] PassPlan resolve_passes(Number count, bool enabled,
    std::span<const Ending> endings, Entry entry, std::span<Pass> storage) noexcept;

struct PlayedBar {
    PlayedRange range;
    Number pass;
    std::optional<Number> outer_pass{}; // set while inside a nested repeat
};
struct SectionOrder {
    std::span<const PlayedBar> bars;
    Failure failure;
};
// Expand a section without internal jumps. Each written range can be a
// pickup or partial bar. Pass only the body and this section's ending ranges.
[[nodiscard]] SectionOrder expand_section(PassPlan plan,
    std::span<const PlayedRange> body,
    std::span<const std::span<const PlayedRange>> endings,
    std::span<PlayedBar> storage) noexcept;
} // namespace jubelle::perform::clock
