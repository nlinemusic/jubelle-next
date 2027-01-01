#pragma once
#include "chains.h"
#include "grace.h"
#include "articulation.h"

namespace jubelle::perform::clock {
// One staff of one flow. A sign covers [begin,end) in written order.
struct RepeatSign { std::size_t begin, end, group; };
struct SourceBar { std::size_t index; bool copied; };
[[nodiscard]] Failure resolve_sources(std::span<const RepeatSign> signs,
                                      std::span<SourceBar> bars) noexcept;

struct StaffVisit {
    PlayedRange range;
    std::size_t written;
    std::uint32_t occurrence;
    core::Id instrument;
    std::optional<Tick> change{};
};
struct WrittenEvent {
    core::Id event, voice;
    core::Rational offset, length;
    std::span<const Tone> tones;
};
struct Projection {
    std::span<const Chord> chords;
    Failure failure;
};
[[nodiscard]] Projection project(std::span<const StaffVisit> visits,
    std::span<const SourceBar> sources, std::span<const std::span<const WrittenEvent>> events,
    std::span<Chord> storage) noexcept;

struct Passage {
    core::Id id, instrument;
    core::Rational from, to;
    Mark mark;
    Override settings;
};
// Returns a copy. A reused mark never inherits the previous query's passage.
[[nodiscard]] MarkSettings apply_passage(MarkSettings mark, core::Id instrument,
    core::Rational written, std::span<const Passage> candidates, bool enabled = true) noexcept;

struct PerformedGroup {
    Failure failure;
    Tick principal_start{};
    std::optional<Tick> previous_limit{};
    std::optional<Tick> principal_limit{};
};
// Supply a principal chain root. Output slice shifts become absolute starts.
[[nodiscard]] PerformedGroup place_graces(const ChainNote& principal,
    GraceContext context, std::span<const core::Rational> values,
    std::span<GraceSlice> slices, Tick feel_offset = 0) noexcept;
} // namespace jubelle::perform::clock
