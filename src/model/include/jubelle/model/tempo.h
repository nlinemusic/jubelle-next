// jubelle_model: tempo, recorded tempo and swing (SPEC-001 section 5.11):
// the derived effective tempo function and the mapping from flow time to
// seconds along the playback order (R-100, R-102), the planner that records
// a take over a range (R-102), and the resolved swing feel with its source
// (R-106). T-M01-06e.
//
// The stored objects are listed in jubelle/model/organisation.h
// (tempo_data.h). Everything here is derived, never stored
// (SPEC-001-R-100, R-187).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"
#include "jubelle/model/structure.h"

#include <cstdint>
#include <vector>

namespace jubelle::model {

// --- The effective tempo function (SPEC-001-R-100) ------------------------------
//
// Tempo is measured in quarter notes per minute (a mark of 60 BPM on a
// dotted quarter is 90 quarter notes per minute); time in flow time (whole
// notes). The values are derived playback quantities, computed in double
// precision; nothing here is stored.
// [confirm] SPEC-001-R-100 does not fix units or precision; gradual changes
// and curves have no exact rational form, so binary floating point is used
// for the derived tempo and seconds only.
//
// The tempo at flow time t:
// 1. Recorded tempo (SPEC-001-R-102): if the flow's track is enabled and a
//    take covers t ([start, end)), the take's points: before the first point
//    its BPM [confirm]; from a point to the next, its BPM held (step),
//    interpolated linearly, or along u^shape (curve), u the fraction of the
//    way; after the last point its BPM until the take ends. Point BPM is in
//    quarter notes per minute [confirm].
// 2. Otherwise the printed tempo map: the last tempo mark at or before t
//    (ordered by flow time, then grace slot, then ID); a relative mark takes
//    the tempo of the mark it names, or ("previous tempo before the last
//    gradual change") the tempo in force at the start of the last gradual
//    change starting before it (its own BPM if there is none) [confirm]. A
//    gradual change starting at s (not before the last mark) and ending at
//    e applies from s: tempo(t) = T0 + (T1 - T0) c(u), u = (t - s)/(e - s),
//    with c(u) = u (linear), u^2 (ease-in), 1 - (1 - u)^2 (ease-out) or u^p
//    (power); T0 is the tempo in force at s, T1 its target: the absolute
//    BPM in the beat unit of the mark in force at s, the percentage of T0,
//    or the tempo of the first mark at or after e (T0 if none); from e the
//    target holds until the next mark [confirm].
// Fermata holds and pauses (SPEC-001-R-099) are performance timing for the
// playback specification and are not included [confirm].
class TempoMap {
public:
    // model.E-PRECONDITION if the flow does not exist, its bar map cannot be
    // built, or a tempo in it is not > 0.
    [[nodiscard]] static core::Result<TempoMap> build(const Score& score, Id flow) noexcept;

    // The tempo in quarter notes per minute at flow time t (t clamped to
    // the flow's extent). 120 if the flow has no tempo mark [confirm]
    // (SPEC-001-INV-038 requires one).
    double quarters_per_minute(Rational flow_time) const noexcept;

    // The seconds that the flow time [a, b) lasts in written order (a <= b),
    // integrated exactly over constant pieces and by composite Simpson's
    // rule (64 intervals) over varying ones.
    double seconds_between(Rational a, Rational b) const noexcept;

    Rational length() const noexcept { return length_; }

private:
    // A piece of the tempo function over [start, end) (flow time in whole
    // notes): constant t0, or the curve of a gradual change or of a tempo
    // point's transition from (cs, t0) to (ce, t1).
    struct Piece {
        double start = 0;
        double end = 0;
        int curve = 0; // 0 constant, 1 linear, 2 ease-in, 3 ease-out, 4 power
        double cs = 0;
        double ce = 0;
        double t0 = 120; // quarters per minute
        double t1 = 120;
        double exponent = 1;
    };
    double tempo_in(const Piece& p, double t) const noexcept;
    std::vector<Piece> pieces_; // ordered, covering [0, length)
    Rational length_;
};

// One bar of the playback order with its time in seconds (SPEC-001-R-100):
// when it starts after the start of playback, and how long it lasts.
struct TimedStep {
    Id bar;
    std::int64_t pass = 1;
    double start_seconds = 0;
    double duration_seconds = 0;
};

// The playback order of the flow (structure.h) with the time of each bar.
// Tempo points apply to every pass of a repeat (SPEC-001-R-103). Errors as
// playback_order and TempoMap::build.
[[nodiscard]] core::Result<std::vector<TimedStep>> playback_timing(const Score& score,
                                                                   Id flow) noexcept;

// --- Recording a take (SPEC-001-R-102) ----------------------------------------------

// The primitives that record a take over [take.start, take.end) into the
// flow's tempo track (created, enabled, if the flow has none [confirm]):
// the parts of existing takes in that range are replaced, in one
// transaction: a take wholly inside is deleted; a take overlapping one side
// is shortened (its points outside its new range deleted); a take spanning
// the whole range is split in two (the part after the range becomes a new
// take with the points after the range moved to it). Then the new take is
// created with `points` (their positions; IDs are allocated). Printed tempo
// marks are never changed (SPEC-001-R-102). model.E-PRECONDITION if the
// flow does not exist, the range is empty or not in the flow, or a point
// lies outside the range.
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_record_take(const Score& score, Id flow, TempoTakeData take,
                 std::vector<TempoPointData> points) noexcept;

// --- Swing (SPEC-001-R-105, R-106) ---------------------------------------------------

// Where a resolved feel comes from (SPEC-001-R-106, for the Properties
// "where does this come from" display).
enum class FeelSource : std::uint8_t { instrument_override, positional_change, score_default };

struct ResolvedFeel {
    FeelRef feel;
    FeelSource source = FeelSource::score_default;
    Id object; // the override, the change or the playback settings (none: built-in default)
    friend bool operator==(const ResolvedFeel&, const ResolvedFeel&) = default;
};

// The effective swing feel of an instrument at a position of a flow
// (SPEC-001-R-106), highest first: (a) the per-instrument override in
// force (the latest one whose `from` is at or before the position; whole-
// flow overrides count as from the flow start); (b) the latest positional
// change at or before the position whose player set is empty or holds the
// instrument's player; (c) the score default (the playback settings, or
// Straight when the score has none). Ties at one position go to the higher
// ID [confirm].
// [confirm] SPEC-001-R-106 (Q-07): whether a later positional change should
// win over an earlier instrument override is open; the order above is the
// one SPEC-001 states.
// model.E-PRECONDITION if the flow or instrument does not exist or the
// position is not in the flow.
[[nodiscard]] core::Result<ResolvedFeel> resolve_swing(const Score& score, Id flow, Id instrument,
                                                       const Anchor& at) noexcept;

} // namespace jubelle::model
