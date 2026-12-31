// jubelle_model: time in a flow (SPEC-001 section 5.6): meter arithmetic,
// the derived bar map with its conversions (SPEC-001-R-029, R-039, R-040),
// and the bar edits that keep the flow-start and state-carrying objects in
// place (SPEC-001-R-162, R-210, R-211). T-M01-06c.
//
// The stored objects (bars, meter changes, staff timelines, clef changes)
// are listed in jubelle/model/organisation.h (time_data.h).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/core/time.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace jubelle::model {

// --- Meters (SPEC-001-R-032) ----------------------------------------------------

// The bar duration of a meter: the sum of the numerators over the
// denominator of its first (sounding) group. model.E-PRECONDITION for a
// meter without groups or numerators; model.E-OVERFLOW if not representable.
[[nodiscard]] core::Result<Rational> meter_bar_duration(const Meter& meter) noexcept;

// The beat grouping: the stored one, or the default derived from the first
// group: an additive group (several numerators) beats by its numerators
// (2+2+3/8 -> 1/4 1/4 3/8); a single numerator n over d is compound when n is
// a multiple of 3 greater than 3 (6/8 -> two dotted quarters, 9/8, 12/8, and
// also 6/4), and beats in units of 3/d; otherwise it beats in units of 1/d
// (Gould: compound meters beat in dotted values, additive meters by their
// groups). An open meter beats as one unit.
// [confirm] SPEC-001-R-032 does not define the default further; the compound
// rule is applied for every denominator (6/4 = two dotted halves).
[[nodiscard]] core::Result<std::vector<Rational>> meter_beats(const Meter& meter) noexcept;

// --- The bar map (SPEC-001-R-029, R-039, R-040) -------------------------------------

// (displayed bar number, beat) of a position (SPEC-001-R-039). number is
// absent for a bar that does not count for numbering; display_text is the
// bar's override (e.g. "12a"), if any. beat is 1-based in the meter's beat
// grouping; beat_offset is the position's distance from that beat's start.
// [confirm] SPEC-001-R-029/R-039: numbering starts at 1 with the first
// counting bar; a numbering restart sets the number of its bar; a bar that
// does not count has no number. In a pickup (the first bar, irregular and
// shorter than its meter, SPEC-001-R-030) the beats are counted from the
// bar's end (a quarter pickup in 4/4 is beat 4); other irregular bars count
// from their start. Beats use the global meter.
struct BarBeat {
    std::optional<std::int64_t> number;
    std::optional<std::string> display_text;
    std::int64_t beat = 1;
    Rational beat_offset;
    friend bool operator==(const BarBeat&, const BarBeat&) = default;
};

// The derived index of one flow's bars: prefix sums of the actual durations,
// bar ID -> index, the global meter in force at each bar and the displayed
// numbers (SPEC-001-R-029, R-039). Built in O(B log B) for B bars; queries
// run in O(log B). A BarMap is a value computed from one Score; it is never
// stored in the document (SPEC-001-R-187) and is safe to read from any
// thread once built (SPEC-001-R-184).
// T-M01-15: a BarMap is a handle to immutable shared data (copying it is
// O(1)). The document keeps the bar maps of its flows with each committed
// Score as an in-memory cache (never compared, saved or authoritative,
// R-187): a change keeps the maps of the flows whose inputs it does not
// touch, so a map is rebuilt only for a changed flow, and build() returns
// the kept map of a Score that has one.
// [confirm] SPEC-001-R-039 asks for the prefix-sum index to be "rebuilt
// incrementally"; this version rebuilds the map of a changed flow whole.
class BarMap {
public:
    // The bar map of a flow. model.E-PRECONDITION if flow is not a live
    // flow or lists a missing bar; model.E-OVERFLOW if the flow's length is
    // not representable.
    [[nodiscard]] static core::Result<BarMap> build(const Score& score, Id flow) noexcept;

    Id flow() const noexcept { return d().flow; }
    std::size_t size() const noexcept { return d().bars.size(); }
    Id bar_at(std::size_t index) const noexcept { return d().bars[index]; }
    // The bar's index in the bar map (R-029), or none if the bar is not in
    // this flow. O(log B).
    std::optional<std::size_t> index_of(Id bar) const noexcept;
    // The flow time at the start of the bar at index, and its actual
    // duration.
    Rational start_of(std::size_t index) const noexcept { return d().starts[index]; }
    Rational duration_of(std::size_t index) const noexcept;
    // The flow's total length (the end of the last bar).
    Rational length() const noexcept { return d().starts.empty() ? Rational() : d().starts.back(); }

    // The global meter in force at the bar at index (the last meter change
    // at or before it), or nullptr if none is (SPEC-001-INV-011 violated).
    const Meter* meter_at(std::size_t index) const noexcept;

    // Position -> flow time (SPEC-001-R-039). model.E-PRECONDITION if the
    // anchor's bar is not in this flow or its offset lies outside
    // [0, bar duration].
    [[nodiscard]] core::Result<Rational> flow_time(const Anchor& position) const noexcept;
    // The ordering key (flow time, grace slot) of a position (SPEC-001-R-040).
    [[nodiscard]] core::Result<core::FlowInstant> instant(const Anchor& position) const noexcept;

    // Flow time -> Position (SPEC-001-R-039): the bar whose half-open
    // interval contains the time, or the end of the last bar (an end-of-bar
    // anchor) for the flow's length. model.E-PRECONDITION for a negative
    // time, a time past the end, or an empty bar map.
    [[nodiscard]] core::Result<Anchor> position_at(Rational flow_time) const noexcept;

    // Whether the bar at index is the flow's pickup (SPEC-001-R-030).
    bool is_pickup(std::size_t index) const noexcept { return d().pickup[index]; }

    // Position -> (displayed bar number, beat) (SPEC-001-R-039).
    [[nodiscard]] core::Result<BarBeat> bar_and_beat(const Anchor& position) const noexcept;

    // T-M01-15: whether the map was built from the object with this ID (the
    // flow, one of its bars or an entry of its meter-change list), i.e.
    // whether a change of that object can change the map. O(log B).
    bool reads(Id id) const noexcept;
    // True when both share the same built data.
    bool same_data(const BarMap& other) const noexcept { return data_ == other.data_; }

private:
    struct Data {
        Id flow;
        std::vector<Id> bars;                         // in order
        std::vector<Rational> starts;                 // size() + 1 prefix sums
        std::vector<std::pair<Id, std::size_t>> ids;  // sorted by ID
        std::vector<std::pair<std::size_t, Meter>> meters; // (bar index, meter), sorted
        std::vector<std::optional<std::int64_t>> numbers;
        std::vector<std::optional<std::string>> texts;
        std::vector<bool> pickup;
        std::vector<Id> meter_entries; // the flow's meter-change list, sorted (T-M01-15)
    };
    friend struct detail::ScoreAccess;
    static const Data& empty_data() noexcept;
    const Data& d() const noexcept { return data_ ? *data_ : empty_data(); }
    [[nodiscard]] static core::Result<BarMap> compute(const Score& score, Id flow) noexcept;
    std::shared_ptr<const Data> data_;
};

// Whether the flow's first bar is a pickup (SPEC-001-R-030): irregular, not
// counting for numbering, and shorter than its meter's bar duration.
[[nodiscard]] core::Result<bool> has_pickup(const Score& score, Id flow) noexcept;

// --- Bar edits (SPEC-001-R-162, R-210, R-211) -------------------------------------

// The primitives that insert `count` bars of the given actual duration at
// `index` of the flow's bar map (cells absent, i.e. bar rests; SPEC-001
// section 8.3 "Insert bars"). When index = 0 the flow-start objects (the
// first global meter, and each player's first instrument change) move to
// offset 0 of the new first bar (SPEC-001-R-210), so the inserted bars take
// the flow's initial meter and instruments; whether to add explicit changes
// at the old first bar is the editing command's (SPEC-02x). The bars are
// regular when `duration` equals the nominal duration of the meter in force
// there, otherwise irregular. Applying the result with apply_all gives the
// new document; the IDs are allocated by the first primitive.
// [confirm] SPEC-001-R-210 also names the first global key and the first
// tempo mark, which are later tasks' objects; clef changes at the old start
// stay where they are (they are not flow-start objects).
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_insert_bars(const Score& score, Id flow, std::size_t index, std::size_t count,
                 Rational duration) noexcept;

// The primitives that delete bars (SPEC-001-R-162, R-211) of one flow:
// 1. cells of those bars are deleted (with their content; the on-delete
//    policies of references to the deleted notes apply: ties to them are
//    removed, item 5);
// 2./3./4. (ranges, point anchors, structure: later tasks' objects);
// R-211: for each kind and scope (global meter: flow; local meter and clef
//    change: staff timeline; instrument change: player), the last such
//    object inside the deleted range is moved to offset 0, grace slot 0 of
//    the first surviving bar after the range, unless that bar already has
//    one of the same kind and scope there, in which case it is deleted; if
//    no bar survives after the range it is deleted; the others in the range
//    are deleted;
// 5. ties whose source and target are no longer adjacent after the cut are
//    removed (SPEC-001-INV-027).
// model.E-PRECONDITION if a bar is not a bar of the flow, or if every bar of
// the flow would be deleted (SPEC-001-R-012).
// [confirm] SPEC-001-R-162 item 5: crossing ties are removed (not converted
// to the tie-from-elsewhere flag); the editing specification may choose the
// flag instead.
[[nodiscard]] core::Result<std::vector<Primitive>>
plan_delete_bars(const Score& score, Id flow, std::span<const Id> bars) noexcept;

} // namespace jubelle::model
