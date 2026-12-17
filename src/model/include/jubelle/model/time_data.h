// jubelle_model: the stored data of a flow's time objects (SPEC-001 section
// 5.6 and the clef changes of R-023): bars, global meter changes, staff
// timelines with their clef changes and local meter changes.
//
// This header is a part of jubelle/model/organisation.h, which includes it
// where the object table's data types are listed (the Anchor and Clef values
// used here are defined there). Include jubelle/model/organisation.h, not
// this file. Functions over these types (meter arithmetic, the bar map of
// SPEC-001-R-039) are in jubelle/model/time.h. T-M01-06c.
//
// Field lists follow SPEC-001 section 5.6; names are our own.
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead of jubelle/model/time_data.h"
#endif

namespace jubelle::model {

// The barline at a bar's end (SPEC-001-R-028). Repeat semantics are separate
// (section 5.10, a later task).
enum class BarlineKind : std::uint8_t {
    single,
    double_bar,
    final_bar,
    dashed,
    dotted,
    short_bar,
    tick,
    heavy,
    heavy_heavy,
    none
};

// One group of a meter: one or more numerators over one denominator, e.g.
// 3/4 is {3}/4 and 2+2+3/8 is {2,2,3}/8 (SPEC-001-R-032).
struct MeterGroup {
    std::vector<std::int64_t> numerators;
    std::int64_t denominator = 4;
    friend bool operator==(const MeterGroup&, const MeterGroup&) = default;
};

// Display styles of a meter (SPEC-001-R-032).
enum class MeterDisplay : std::uint8_t { numeric, common, cut, numerator_only, hidden, custom };

// A meter (time signature) (SPEC-001-R-032): one or more groups (the first is
// the sounding one: its numerators over its denominator sum to the bar
// duration), the beat grouping, the display style and the "open / senza
// misura" flag.
// [confirm] SPEC-001-R-032: the beat grouping is "default derived from the
// signature"; it is stored only when it differs from the default (an empty
// list means "derived", jubelle/model/time.h meter_beats()).
// [confirm] SPEC-001-R-032: the denominator is not restricted to powers of
// two (irrational meters such as 4/3 are representable); it must be >= 1, and
// each numerator >= 1.
struct Meter {
    std::vector<MeterGroup> groups{MeterGroup{{4}, 4}};
    std::vector<Rational> beats;             // explicit beat grouping; empty = derived
    MeterDisplay display = MeterDisplay::numeric;
    std::vector<std::string> custom_glyphs;  // SMuFL names; exactly when display = custom
    bool open = false;                       // unmetered: the bar's duration is set explicitly
    friend bool operator==(const Meter&, const Meter&) = default;
};

// An end repeat at a bar's end (SPEC-001-R-090, T-M01-06e): the play count
// (default 2 = played twice; SPEC-001-INV-035 requires >= 2) and the playback
// switch playRepeat (default true; when false, playback goes straight on and
// the printed signs stay).
struct EndRepeat {
    std::int64_t play_count = 2;
    bool play = true;
    friend bool operator==(const EndRepeat&, const EndRepeat&) = default;
};

// (object) A bar of a flow's bar map (SPEC-001-R-028 to R-031). Its index and
// displayed number are derived (R-029), never stored.
// [confirm] SPEC-001-R-028: "the barline ... (and, for the first bar, at its
// start)": every bar stores a start barline, which only the first bar of a
// flow shows; default none.
// [confirm] SPEC-001-R-031: the playback pause (rational seconds >= 0) may be
// stored only on a bar with the section start flag.
struct BarData {
    Rational actual_duration = Rational::integer(1); // > 0 (SPEC-001-INV-010)
    bool irregular = false;           // actual duration intentionally differs from the meter
    bool counts_for_numbering = true; // false for a pickup or a split bar's second half
    std::optional<std::int64_t> numbering_restart;
    std::optional<std::string> display_text; // e.g. "12a"
    bool section_start = false;
    std::optional<Rational> section_pause; // seconds
    BarlineKind end_barline = BarlineKind::single;
    BarlineKind start_barline = BarlineKind::none;
    // T-M01-06e (SPEC-001-R-090): the start-repeat flag at the bar's start
    // and the end repeat at its end, independent of the barline kinds.
    bool start_repeat = false;
    std::optional<EndRepeat> end_repeat;
    friend bool operator==(const BarData&, const BarData&) = default;
};

// (object) A global meter change, at a bar start (SPEC-001-R-033, INV-012).
// Owned by the flow; the list's order carries no meaning (the meter in force
// at a bar is derived from the bar order).
struct MeterChangeData {
    Anchor position;
    Meter meter;
    friend bool operator==(const MeterChangeData&, const MeterChangeData&) = default;
};

// (object) A local meter change of one staff, at a bar start, with the same
// bar duration as the global meter (SPEC-001-R-034, INV-012).
struct LocalMeterChangeData {
    Anchor position;
    Meter meter;
    friend bool operator==(const LocalMeterChangeData&, const LocalMeterChangeData&) = default;
};

// Which layouts a clef change applies to (SPEC-001-R-023).
enum class ClefAppliesTo : std::uint8_t { both, transposed_only, concert_only };

// (object) A clef change in a staff timeline (SPEC-001-R-023); it may be at a
// grace slot.
struct ClefChangeData {
    Anchor position;
    Clef clef;
    ClefAppliesTo applies_to = ClefAppliesTo::both;
    friend bool operator==(const ClefChangeData&, const ClefChangeData&) = default;
};

// (object) The timeline of one staff in one flow (SPEC-001 section 4.1 "Per
// staff: StaffTimeline"): its clef changes, local meters and cells. A staff
// without a timeline in a flow has no cells there (every bar a bar rest,
// SPEC-001-R-045) and only its initial clef.
// [confirm] SPEC-001 section 4.1: timelines are created on demand; at most
// one per (flow, staff), checked under SPEC-001-R-045.
// independent_barlines is the reserved field of SPEC-001-R-044 (non-aligned
// polymeter): setting it is refused with model.E-UNSUPPORTED.
struct StaffTimelineData {
    Id staff; // reference to the staff
    bool independent_barlines = false;
    std::vector<Id> clef_changes;  // children
    std::vector<Id> local_meters;  // children
    std::vector<Id> cells;         // children, any order (keyed by bar)
    // T-M01-06d (SPEC-001-R-063; section 4.1 "staff attachments"): the
    // staff-position attachments, any order.
    std::vector<Id> attachments; // children
    // T-M01-06e (SPEC-001-R-110): the staff's local key changes, any order.
    std::vector<Id> local_keys; // children
    friend bool operator==(const StaffTimelineData&, const StaffTimelineData&) = default;
};

} // namespace jubelle::model
