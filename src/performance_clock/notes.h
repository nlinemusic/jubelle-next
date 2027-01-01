#pragma once
#include "timeline.h"

namespace jubelle::perform::clock {
struct NoteFlags {
    bool active = true;
    bool hidden = false;
    bool skip = false;
    bool slash = false;
    bool cue = false;
    bool ossia = false;
    bool mirror = false;
};

// Hidden ink does not imply silent playback.
[[nodiscard]] constexpr bool audible(NoteFlags f) noexcept {
    return f.active && !f.skip && !f.slash && !f.cue && !f.ossia && !f.mirror;
}

struct Pitch {
    int key;
    int hundredth_cents;
    auto operator<=>(const Pitch&) const = default;
};

// Absolute concert pitch and tuning are both expressed in hundredths of a cent.
// No display, transposition or clef parameters enter this calculation.
[[nodiscard]] std::optional<Pitch> sounding_pitch(std::int32_t concert,
                                                  std::int32_t tuning) noexcept;
struct Drum {
    core::Id component;
    core::Id variant;
    std::optional<int> key;
};
struct Strike {
    core::Id component;
    core::Id variant;
    Pitch pitch;
};
[[nodiscard]] std::optional<Strike> percussion(Drum drum) noexcept;

struct NoteWindow {
    Tick start;
    Tick end;
    bool clipped;
    bool held;
};
// Use the resolved logical duration, including any nested tuplet ratios.
// Missing means outside the visit, invalid input or unrepresentable timing.
[[nodiscard]] std::optional<NoteWindow> note_window(
    const Timeline& timeline, WaitIndex waits, PlayedRange range, Beat attack,
    core::Rational logical_duration) noexcept;

// For repeated bar content, retain the played location separately from the
// source note. Generated index zero identifies the written attack.
struct AttackKey {
    core::Id note;
    core::Id played_bar;
    std::uint32_t occurrence;
    std::uint32_t generated = 0;
    auto operator<=>(const AttackKey&) const = default;
};
} // namespace jubelle::perform::clock
