// jubelle_model: the stored data of tempo, recorded tempo and swing
// (SPEC-001 section 5.11): tempo marks (R-097), the gradual tempo change
// spanner kind (R-098), the fermata playback parameters (R-099, in the
// attachment's playback block), the recorded tempo track with its takes and points
// (R-101 to R-103), swing feels (R-104), swing assignments (R-105), swing
// markings (R-107) and the automatic swing marking setting (R-214).
//
// This header is a part of jubelle/model/organisation.h, which includes it
// where the object table's data types are listed. Include
// jubelle/model/organisation.h, not this file. Functions over these types
// (the effective tempo function, the resolved swing feel) are in
// jubelle/model/tempo.h. T-M01-06e.
//
// Field lists follow SPEC-001 section 5.11; names are our own. The tempo
// map, the time in seconds and the performance timing are derived, never
// stored (SPEC-001-R-100, R-187).
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead of jubelle/model/tempo_data.h"
#endif

namespace jubelle::model {

// ---------------------------------------------------------------------------
// Tempo marks (SPEC-001-R-097)
// ---------------------------------------------------------------------------

// What a tempo mark shows (SPEC-001-R-097 "text only, metronome only, both,
// hidden, parenthesised").
// [confirm] SPEC-001-R-097: "parenthesised" is read as a flag on the
// metronome mark (shown in parentheses), separate from the four choices.
enum class TempoDisplay : std::uint8_t { text_only, metronome_only, both, hidden };

// A relative mark ("a tempo", "Tempo I"): it takes the tempo of an earlier
// mark of the flow (earlier_mark, with that mark's ID), or the tempo in
// force before the last gradual change before it (before_last_gradual)
// (SPEC-001-R-097). mark is none for before_last_gradual.
enum class RelativeTempoKind : std::uint8_t { earlier_mark, before_last_gradual };
struct RelativeTempo {
    RelativeTempoKind kind = RelativeTempoKind::earlier_mark;
    Id mark; // reference to a tempo mark (earlier_mark only)
    friend bool operator==(const RelativeTempo&, const RelativeTempo&) = default;
};

// A beat-unit equation of a metric modulation mark, e.g. quarter = dotted
// quarter: `left` (the new beat) lasts as long as `right` (the old beat)
// (SPEC-001-R-097).
// [confirm] SPEC-001-R-097 only requires that such marks be representable:
// the equation is shown; the mark's bpm and beat unit stay the tempo that
// playback uses.
struct BeatEquation {
    NoteValue left;
    NoteValue right;
    friend bool operator==(const BeatEquation&, const BeatEquation&) = default;
};

// (object) A tempo mark at a system position (SPEC-001-R-097): beats per
// minute (> 0, exact) of the beat unit (a notated value with dots), optional
// text ("Allegro", "Medium swing"), display options, an optional relative
// reference and an optional metric-modulation equation. Owned by the flow
// (slot flow_tempo_marks). A flow's start mark may be a hidden default
// created with the flow (SPEC-001-INV-038: display hidden).
// [confirm] SPEC-001-R-097: a relative mark also stores bpm and beat unit:
// the tempo it becomes when its reference is deleted (SPEC-001-R-211 "becomes
// absolute at the tempo that was in force"); while relative, the tempo map
// uses the referenced tempo.
struct TempoMarkData {
    Anchor position;
    Rational bpm = Rational::integer(120);
    NoteValue beat_unit;
    std::optional<std::string> text;
    TempoDisplay display = TempoDisplay::both;
    bool parenthesised = false;
    std::optional<RelativeTempo> relative;
    std::optional<BeatEquation> equation;
    friend bool operator==(const TempoMarkData&, const TempoMarkData&) = default;
};

// ---------------------------------------------------------------------------
// Fermata playback (SPEC-001-R-099)
// ---------------------------------------------------------------------------

// A fermata articulation carries its playback overrides in the attachment's
// playback override block (SPEC-001-R-064; attachment_data.h) under these
// parameter identifiers: a hold factor (a multiple of the note's duration,
// > 0) or an absolute added time in seconds (>= 0), not both, and a pause
// after it in seconds (>= 0). Only articulations of a fermata kind may hold
// them (checked with the attachment's values).
// [confirm] SPEC-001-R-099 names the overrides but not their storage; the
// block of R-064 is used because the articulation's fields belong to
// T-M01-06d, whose tests construct articulations by aggregate
// initialisation with every field.
inline constexpr std::string_view fermata_hold_factor = "fermata.hold_factor";
inline constexpr std::string_view fermata_added_seconds = "fermata.added_seconds";
inline constexpr std::string_view fermata_pause_after = "fermata.pause_after";

// ---------------------------------------------------------------------------
// Gradual tempo changes: a spanner kind (SPEC-001-R-098)
// ---------------------------------------------------------------------------

enum class TempoChangeDirection : std::uint8_t {
    ritardando,
    rallentando,
    accelerando,
    allargando,
    custom
};

// The target of a gradual change: an absolute BPM (in the beat unit of the
// tempo in force at the change's start [confirm]), a percentage of the
// start tempo, or "until the next tempo mark" (value unused, zero).
enum class TempoTargetKind : std::uint8_t { absolute, percentage, next_mark };
struct TempoTarget {
    TempoTargetKind kind = TempoTargetKind::next_mark;
    Rational value;
    friend bool operator==(const TempoTarget&, const TempoTarget&) = default;
};

// The curve of a gradual change: linear, ease-in, ease-out, or a power
// exponent (> 0; the other kinds keep exponent 1).
// [confirm] SPEC-001-R-098 names the curves only; tempo.h states the
// formulas used by the derived tempo function.
enum class TempoCurveKind : std::uint8_t { linear, ease_in, ease_out, power };
struct TempoCurve {
    TempoCurveKind kind = TempoCurveKind::linear;
    Rational exponent = Rational::integer(1);
    friend bool operator==(const TempoCurve&, const TempoCurve&) = default;
};

// A gradual tempo change (spanner kind, time-anchored, system scope)
// (SPEC-001-R-098): direction ("rit.", "rall.", "accel.", "allarg.", or
// custom text), target and curve. text is the custom direction's text
// (required for custom) or a display override for the others.
struct TempoChange {
    TempoChangeDirection direction = TempoChangeDirection::ritardando;
    std::optional<std::string> text;
    TempoTarget target;
    TempoCurve curve;
    friend bool operator==(const TempoChange&, const TempoChange&) = default;
};

// ---------------------------------------------------------------------------
// Recorded tempo (SPEC-001-R-101 to R-103)
// ---------------------------------------------------------------------------

// How a take was entered (SPEC-001-R-101); imported: created by an importer
// from a file's tempo map.
enum class TakeSource : std::uint8_t { key, mouse, midi_note, sustain_pedal, imported };

// The transition from a tempo point to the next one (SPEC-001-R-101): a
// step (constant until the next point), linear, or a curve with a shape
// parameter (an exponent > 0; the other kinds keep 1) [confirm].
enum class TempoTransition : std::uint8_t { step, linear, curve };

// (object) The recorded tempo track of a flow (SPEC-001-R-101), hidden in
// print and PDF: the enabled flag (playback follows the takes when on) and
// the takes, ordered by position. At most one per flow (slot
// flow_tempo_tracks); a flow without a track has no recorded tempo
// [confirm] (created on demand, like staff timelines).
struct TempoTrackData {
    bool enabled = false;
    std::vector<Id> takes; // children, in time order
    friend bool operator==(const TempoTrackData&, const TempoTrackData&) = default;
};

// (object) A take (SPEC-001-R-101): the half-open range [start, end) it
// covers, its tempo points in order, the smoothing strength used
// (informational; a rational >= 0 [confirm]), the input source and the
// creation date (ISO 8601).
struct TempoTakeData {
    Anchor start;
    Anchor end;
    std::optional<Rational> smoothing;
    TakeSource source = TakeSource::key;
    std::string date = "1970-01-01";
    std::vector<Id> points; // children, strictly ordered by position
    friend bool operator==(const TempoTakeData&, const TempoTakeData&) = default;
};

// (object) A tempo point (SPEC-001-R-101): position, BPM (> 0, exact; in
// quarter notes per minute [confirm]), the transition to the next point, and
// the reserved pass number of SPEC-001-R-103 (must be none in this version:
// setting it is model.E-UNSUPPORTED; points apply to every pass).
struct TempoPointData {
    Anchor position;
    Rational bpm = Rational::integer(120);
    TempoTransition transition = TempoTransition::step;
    Rational shape = Rational::integer(1);
    std::optional<std::int64_t> pass;
    friend bool operator==(const TempoPointData&, const TempoPointData&) = default;
};

// ---------------------------------------------------------------------------
// Swing (SPEC-001-R-104 to R-107, R-214)
// ---------------------------------------------------------------------------

// The built-in feels, identified by stable built-in IDs (SPEC-001-R-104).
// Their parameter values belong to the playback specification and are not
// stored.
enum class BuiltInFeel : std::uint8_t {
    straight,
    light,
    medium,
    heavy,
    two_to_one,
    three_to_one,
    basie
};

// A swing assignment's feel: a built-in feel, or a custom feel of the score
// library (SPEC-001-INV-040). Exactly one is set.
struct FeelRef {
    std::optional<BuiltInFeel> builtin = BuiltInFeel::straight;
    Id custom; // reference to a swing feel (object), or none
    friend bool operator==(const FeelRef&, const FeelRef&) = default;
};

enum class SwingSubdivision : std::uint8_t { eighth, sixteenth };

// The roles of SPEC-001-R-104's per-role adjustments.
enum class SwingRole : std::uint8_t { drums, horns, rhythm_section, other };

// How a tempo-dependent ratio is interpolated between its two tempos.
// [confirm] SPEC-001-R-104 names "interpolation" without values: linear
// (in tempo) and step (the low ratio below the midpoint, the high one
// above) are provided.
enum class RatioInterpolation : std::uint8_t { linear, step };

// A tempo-dependent swing ratio (SPEC-001-R-104): the ratio at a low tempo
// and at a high tempo (tempos in quarter notes per minute, > 0, low < high;
// ratios > 0, long:short as a rational, e.g. 2 for 2:1) [confirm].
struct TempoDependentRatio {
    Rational low_tempo = Rational::integer(80);
    Rational low_ratio = Rational::integer(2);
    Rational high_tempo = Rational::integer(240);
    Rational high_ratio = Rational::integer(1);
    RatioInterpolation interpolation = RatioInterpolation::linear;
    friend bool operator==(const TempoDependentRatio&, const TempoDependentRatio&) = default;
};

// A per-role adjustment (SPEC-001-R-104): onset offset (a fraction of the
// subdivision, may be negative), length (a factor > 0) and velocity delta
// (-127 to +127) [confirm] (no units or values are fixed by SPEC-001).
struct RoleAdjustment {
    SwingRole role = SwingRole::other;
    Rational onset_offset;
    Rational length = Rational::integer(1);
    std::int64_t velocity = 0;
    friend bool operator==(const RoleAdjustment&, const RoleAdjustment&) = default;
};

// (object) A custom swing feel of the score library (SPEC-001-R-104): name
// (not empty), subdivision, and a parameter set: a fixed ratio or a
// tempo-dependent ratio (exactly one [confirm]), and per-role adjustments
// sorted by role without duplicates. The parameter schema belongs to the
// playback specification; no numeric value is fixed here. Owned by the Score
// (root slot score_swing_feels).
struct SwingFeelData {
    std::string name;
    SwingSubdivision subdivision = SwingSubdivision::eighth;
    std::optional<Rational> fixed_ratio = Rational::integer(2);
    std::optional<TempoDependentRatio> tempo_ratio;
    std::vector<RoleAdjustment> roles;
    friend bool operator==(const SwingFeelData&, const SwingFeelData&) = default;
};

// (object) A positional swing change (SPEC-001-R-105 item 2): from its
// position on, feel X in this flow, optionally restricted to a set of
// players (sorted by ID, no duplicates; empty = all players). Owned by the
// flow (slot flow_swing_changes).
struct SwingChangeData {
    Anchor position;
    FeelRef feel;
    std::vector<Id> players; // references to players
    friend bool operator==(const SwingChangeData&, const SwingChangeData&) = default;
};

// (object) A per-instrument swing override (SPEC-001-R-105 item 3): for an
// instrument, feel X for the whole flow (from = none) or from a position.
// Owned by the flow (slot flow_swing_overrides).
struct SwingOverrideData {
    Id instrument; // reference to an instrument
    FeelRef feel;
    std::optional<Anchor> from;
    friend bool operator==(const SwingOverrideData&, const SwingOverrideData&) = default;
};

// The style of a swing marking's generated text (SPEC-001-R-107, R-214):
// text only; text plus rhythmic equation in the music font; or the user's
// custom description (custom_text).
enum class SwingMarkingStyle : std::uint8_t { text, text_and_equation, custom };

// (object) A swing marking (SPEC-001-R-107): a visible text item at a system
// position, explicitly linked to one swing source: a positional swing change
// of the same flow (change), or, with change = none, the score default feel
// as it applies at the start of this flow. Its displayed text is generated
// from the source in the given style; it can be hidden. generated marks the
// markings that the automatic swing marking setting created (R-214), so that
// they are never duplicated. A marking never changes swing by itself.
// Owned by the flow (slot flow_swing_markings).
// [confirm] SPEC-001-R-107: a marking that is not linked to a source is
// plain text (a text attachment), so every swing marking has a source.
struct SwingMarkingData {
    Anchor position;
    Id change; // reference to a positional swing change, or none
    bool generated = false;
    SwingMarkingStyle style = SwingMarkingStyle::text;
    std::optional<std::string> custom_text; // exactly for style custom
    bool visible = true;
    friend bool operator==(const SwingMarkingData&, const SwingMarkingData&) = default;
};

// Where generated swing markings go (SPEC-001-R-214): just above the first
// tempo mark of the flow, else at the flow start. The only rule named.
enum class SwingMarkingPlacement : std::uint8_t { above_first_tempo_mark };

// The automatic swing marking setting (SPEC-001-R-214).
// [confirm] SPEC-001-R-214 (Q-23): the default of `enabled` is open; off is
// used.
struct AutoSwingMarking {
    bool enabled = false;
    SwingMarkingStyle style = SwingMarkingStyle::text;
    std::optional<std::string> custom_text; // exactly for style custom
    SwingMarkingPlacement placement = SwingMarkingPlacement::above_first_tempo_mark;
    friend bool operator==(const AutoSwingMarking&, const AutoSwingMarking&) = default;
};

// (object) The score's playback settings (SPEC-001-R-006 "playback settings
// (section 5.11, 5.15.2)") as far as section 5.11 defines them: the score
// default swing feel (R-105 item 1; Straight means off) and the automatic
// swing marking setting (R-214). Owned by the Score (root slot
// score_playback_settings), at most one.
// [confirm] SPEC-001-R-006/R-105: a score without this object uses the
// defaults (Straight, automatic marking off); it is created on demand, so
// that documents built before T-M01-06e keep their object counts and IDs.
struct PlaybackSettingsData {
    FeelRef default_feel;
    AutoSwingMarking auto_marking;
    friend bool operator==(const PlaybackSettingsData&, const PlaybackSettingsData&) = default;
};

} // namespace jubelle::model
