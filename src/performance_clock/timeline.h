#pragma once
#include <cstddef>
#include "occurrences.h"
#include "tempo.h"
#include "waits.h"

namespace jubelle::perform::clock {
struct Beat {
    std::size_t visit;
    core::Rational offset;
    auto operator<=>(const Beat&) const = default;
};

struct Segment {
    Beat begin;
    core::Rational limit;
    core::Rational quarter_bpm;
    Tick start;
    Tick end;
};

struct WrittenSegment {
    PlayedRange range;
    core::Rational quarter_bpm;
};

// Return the segments intersecting one visit, in written order. They may
// extend beyond either edge. The provider retains ownership of the span.
class TempoSource {
public:
    virtual ~TempoSource() = default;
    [[nodiscard]] virtual std::span<const WrittenSegment>
        segments_for(PlayedRange visit) const noexcept = 0;
};

class PrintedTempo final : public TempoSource {
public:
    // Resolved numeric marks and ramp steps sorted by bar ID and offset.
    [[nodiscard]] Failure bind(std::span<const WrittenSegment> written) noexcept;
    [[nodiscard]] std::span<const WrittenSegment>
        segments_for(PlayedRange visit) const noexcept override;
private:
    std::span<const WrittenSegment> written_;
};

// Offline builder over borrowed storage. Supply segments in performance order,
// splitting at marks, visit boundaries and wait anchors before adding waits.
class Timeline {
public:
    explicit Timeline(std::span<Segment> storage) noexcept : storage_(storage) {}
    [[nodiscard]] Failure append(Beat begin, core::Rational limit,
                                 core::Rational quarter_bpm) noexcept;
    // Append a complete visit or leave the timeline unchanged.
    [[nodiscard]] Failure append_visit(PlayedRange visit, const TempoSource& source,
        std::span<const core::Rational> anchors = {}) noexcept;
    // Translate spanner-relative step offsets into the current written bar.
    [[nodiscard]] Failure append_ramp(Beat landing, const RampIndex& ramp) noexcept;
    [[nodiscard]] std::span<const Segment> segments() const noexcept {
        return storage_.first(count_);
    }
    [[nodiscard]] std::optional<Boundary> times(Beat beat, WaitIndex waits) const noexcept;
    [[nodiscard]] std::optional<Beat> locate(Tick playback, WaitIndex waits) const noexcept;
private:
    std::span<Segment> storage_;
    std::size_t count_ = 0;
};
} // namespace jubelle::perform::clock
