#pragma once
#include "notes.h"

namespace jubelle::perform::clock {
struct Tone {
    core::Id note;
    Pitch pitch;
    core::Id forward{};
    bool elsewhere = false;
    bool let_ring = false;
    NoteFlags flags{};
};
struct Chord {
    core::Id event, voice, instrument;
    PlayedRange range;
    Beat beat;
    core::Rational length;
    std::uint32_t occurrence;
    std::span<const Tone> tones;
    std::optional<Tick> instrument_change{};
    // Nonzero only for consecutive bars in the same resolved bar-repeat run.
    std::uint32_t copy_run = 0;
};
struct ChainNote {
    AttackKey key;
    core::Id event, voice, instrument;
    Tone tone;
    NoteWindow window;
    std::uint32_t copy_run;
    std::optional<std::size_t> next{};
    bool continuation = false;
    bool cut = false;
};
struct Chains {
    std::span<const ChainNote> notes;
    Failure failure;
    std::size_t attacks;
};
// Scratch is caller-owned. notes are in instrument and attack order.
// Start at any non-continuation and follow next to enumerate source IDs.
[[nodiscard]] Chains assemble(const Timeline& timeline, WaitIndex waits,
    std::span<const Chord> chords, std::span<ChainNote> notes,
    std::span<std::size_t> ends) noexcept;
} // namespace jubelle::perform::clock
