#pragma once
#include "notes.h"
#include <array>

namespace jubelle::perform::clock {
// Millibels relative to mf. Clamp only at the velocity conversion boundary.
[[nodiscard]] int velocity(int level) noexcept;
[[nodiscard]] std::optional<int> millibels(int velocity) noexcept;

enum class Mark { staccato, staccatissimo, tenuto, portato, accent, marcato,
                  soft_accent, stress, unstress };
enum class Source { element, passage, instrument, score, builtin };
struct Addition {
    int amount;
    bool velocity_delta = false;
};
struct Override {
    std::optional<int> percent{};
    std::optional<Addition> addition{};
};
struct MarkSettings {
    Mark kind;
    std::array<Override,4> overrides{}; // highest precedence first
    core::Id passage{};
};
struct Choice {
    int value;
    Source source;
    core::Id passage{};
};
struct Style {
    std::optional<Choice> percent{};
    std::optional<Choice> addition{};
};
[[nodiscard]] std::optional<Style> resolve_marks(std::span<const MarkSettings> marks,
    int level, std::optional<int> dynamic_accent = {}) noexcept;

// Shifted start and hard end limits are supplied in the same plan ticks.
[[nodiscard]] Position sounding_end(NoteWindow note, Tick start, const Style& style,
    bool slurred, std::optional<Tick> limit = {}) noexcept;
} // namespace jubelle::perform::clock
