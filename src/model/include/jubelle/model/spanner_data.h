// jubelle_model: the stored data of spanners (SPEC-001 section 5.9):
// markings with a start and an end anchor (R-083), with their scope, the
// common properties of attachments (R-064) and kind-specific properties
// (R-085 to R-089, R-221).
//
// This header is a part of jubelle/model/organisation.h, which includes it
// where the object table's data types are listed. Include
// jubelle/model/organisation.h, not this file. Functions over these types
// are in jubelle/model/spanners.h. T-M01-06d.
//
// Spanners are owned by their flow (SPEC-001 section 4.1, "Spanners[]";
// slot flow_spanners). An ossia owns the cells of its alternative music
// (SPEC-001-R-088; slot spanner_cells).
//
// Field lists follow SPEC-001 section 5.9; names are our own.
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead of jubelle/model/spanner_data.h"
#endif

namespace jubelle::model {

// ---------------------------------------------------------------------------
// Anchors and scope (SPEC-001-R-083, R-084)
// ---------------------------------------------------------------------------

// What both ends of a spanner anchor to: a note (note ID), an event (event
// ID) or a time (a staff or system Position).
// [confirm] SPEC-001-R-083: both ends of one spanner use the same anchor
// kind.
enum class AnchorKind : std::uint8_t { note, event, time };

// One end: the anchored note or event (note and event anchors), or the
// position (time anchors; the end may be an end-of-bar anchor,
// SPEC-001-R-038). The unused member keeps its default.
struct SpannerEnd {
    Id element;      // reference to a note or an event, or none
    Anchor position; // time anchors
    friend bool operator==(const SpannerEnd&, const SpannerEnd&) = default;
};

// Both ends with their anchor kind, set together (a change of anchor kind
// changes both ends at once).
struct SpannerEnds {
    AnchorKind kind = AnchorKind::time;
    SpannerEnd start;
    SpannerEnd end;
    friend bool operator==(const SpannerEnds&, const SpannerEnds&) = default;
};

// The scope of a spanner (SPEC-001-R-083).
// [confirm] SPEC-001-R-083/R-085: the scope each kind takes is fixed by
// spanner_rules (jubelle/model/spanners.h): slurs, glissandos, two-staff
// arpeggios and cross-staff tremolos are instrument-scoped (cross-voice and
// cross-staff within one instrument); hammer-ons, pull-offs and the
// time-anchored staff kinds are staff-scoped (hairpins with an optional
// voice, R-065); trill lines are voice-scoped; generic lines are staff- or
// system-scoped. No kind of this version uses the `note` scope.
enum class SpannerScope : std::uint8_t { note, voice, staff, instrument, system };

// ---------------------------------------------------------------------------
// Kinds (SPEC-001-R-085 to R-089, R-221)
// ---------------------------------------------------------------------------

enum class CurveDirection : std::uint8_t { automatic, up, down };
enum class LineStyle : std::uint8_t { solid, dashed, dotted, wavy };

// A slur: direction and style (solid, dashed, dotted); nested slurs are
// allowed (several slurs may overlap).
struct Slur {
    CurveDirection direction = CurveDirection::automatic;
    LineStyle style = LineStyle::solid;
    friend bool operator==(const Slur&, const Slur&) = default;
};

enum class HairpinKind : std::uint8_t { crescendo, diminuendo };
enum class HairpinStyle : std::uint8_t { wedge, text };
// A hairpin: crescendo or diminuendo, niente circle, style (a wedge, or the
// "cresc." / "dim." text with dashes), and an optional target dynamic for
// playback.
struct Hairpin {
    HairpinKind kind = HairpinKind::crescendo;
    bool niente = false;
    HairpinStyle style = HairpinStyle::wedge;
    std::optional<DynamicKind> target;
    friend bool operator==(const Hairpin&, const Hairpin&) = default;
};

// An octave line: 8va, 8vb, 15ma, 15mb, 22ma, 22mb. It never changes stored
// pitches (SPEC-001-R-086); the written display under it is shifted by
// octave_shift() (jubelle/model/spanners.h).
enum class OctaveKind : std::uint8_t { ottava_alta, ottava_bassa, quindicesima_alta,
                                       quindicesima_bassa, ventiduesima_alta,
                                       ventiduesima_bassa };
struct OctaveLine {
    OctaveKind kind = OctaveKind::ottava_alta;
    friend bool operator==(const OctaveLine&, const OctaveLine&) = default;
};

enum class PedalKind : std::uint8_t { sustain, sostenuto, una_corda };
enum class PedalStyle : std::uint8_t { text, lines, mixed };
// A pedal line: kind, style, and the pedal change points (positions strictly
// inside the span, in order, where the pedal is released and depressed
// again).
struct Pedal {
    PedalKind kind = PedalKind::sustain;
    PedalStyle style = PedalStyle::text;
    std::vector<Anchor> changes;
    friend bool operator==(const Pedal&, const Pedal&) = default;
};

// A trill line (SPEC-001-R-087): it starts at the event carrying a trill
// ornament, or carries its own trill symbol (own_symbol).
struct TrillLine {
    bool own_symbol = false;
    friend bool operator==(const TrillLine&, const TrillLine&) = default;
};

enum class GlissandoKind : std::uint8_t { glissando, portamento, slide };
enum class GlissandoPlayback : std::uint8_t { automatic, continuous, chromatic, white_key,
                                              black_key, harp };
// [confirm] SPEC-001-R-085 "speed curve": linear, accelerating or
// decelerating.
enum class SpeedCurve : std::uint8_t { linear, accelerating, decelerating };
// The playback start of a glissando: a fraction 0-0.9 of the first note
// (of_note = true), or a musical position: the distance from the first
// note's start in whole notes (>= 0) [confirm].
struct GlissandoStart {
    bool of_note = true;
    Rational value;
    friend bool operator==(const GlissandoStart&, const GlissandoStart&) = default;
};
// A glissando, portamento or slide (note to note).
// [confirm] SPEC-001-R-085: the line style is straight (LineStyle::solid)
// or wavy (LineStyle::wavy).
struct Glissando {
    GlissandoKind kind = GlissandoKind::glissando;
    LineStyle line = LineStyle::solid;
    std::optional<std::string> text; // e.g. "gliss."
    GlissandoPlayback playback = GlissandoPlayback::automatic;
    std::optional<GlissandoStart> start;
    SpeedCurve speed = SpeedCurve::linear;
    friend bool operator==(const Glissando&, const Glissando&) = default;
};

// [confirm] SPEC-001-R-085 "end text/hook": none, a hook up, a hook down or
// an arrow.
enum class LineEnd : std::uint8_t { none, hook_up, hook_down, arrow };
// A generic line ("rit.", "accel.", "let ring", "palm mute", brackets):
// start, continuation and end text, end hook and line style.
struct GenericLine {
    std::optional<std::string> start_text;
    std::optional<std::string> continuation_text;
    std::optional<std::string> end_text;
    LineEnd end = LineEnd::none;
    LineStyle line = LineStyle::solid;
    friend bool operator==(const GenericLine&, const GenericLine&) = default;
};

// An ossia (SPEC-001-R-088): bar-aligned; it owns the cells of the bars it
// covers (an alternative version of the music, not played by default). Its
// content follows the cell invariants.
struct Ossia {
    friend bool operator==(const Ossia&, const Ossia&) = default;
};

// A cue (SPEC-001-R-089): a source (player, instrument, staff and voice set)
// and the spanner's time range; its notes are derived from the source, never
// stored. Shown at cue size, transposed for the target instrument with the
// clef and octave choices; never played, never condensed; normally
// parts-only (layout scope).
// - voices: the source voices shown (1-8, sorted, no duplicates; empty =
//   all).
// - clef: the clef choice (none = the target staff's clef); octave: an
//   octave shift of the cue notes, -2 to +2 [confirm].
// - label: a label override (none = derived from the source's name).
struct Cue {
    Id player;
    Id instrument;
    Id staff;
    std::vector<std::int64_t> voices;
    std::optional<Clef> clef;
    std::int64_t octave = 0;
    std::optional<std::string> label;
    friend bool operator==(const Cue&, const Cue&) = default;
};

// Hammer-on and pull-off (SPEC-001-R-221): note to note on one staff, with
// an optional label override (none: the derived "H" or "P").
struct HammerOn {
    std::optional<std::string> label;
    friend bool operator==(const HammerOn&, const HammerOn&) = default;
};
struct PullOff {
    std::optional<std::string> label;
    friend bool operator==(const PullOff&, const PullOff&) = default;
};

// A two-staff arpeggio (SPEC-001-R-069): from the top event to the bottom
// event of one instrument.
struct StaffArpeggio {
    ArpeggioDirection direction = ArpeggioDirection::none;
    friend bool operator==(const StaffArpeggio&, const StaffArpeggio&) = default;
};

// A two-note tremolo across staves (cross-staff only; on one staff it is the
// container of SPEC-001-R-062): strokes 1-5.
struct CrossStaffTremolo {
    std::int64_t strokes = 3;
    friend bool operator==(const CrossStaffTremolo&, const CrossStaffTremolo&) = default;
};

// A slash region on a standard staff (SPEC-001-R-022): beat slashes for a
// range; the content shown is derived.
struct SlashRegion {
    friend bool operator==(const SlashRegion&, const SlashRegion&) = default;
};

// The kind-specific content of a spanner.
// [confirm] SPEC-001-R-085: tempo changes (R-098), voltas (R-091), bar
// repeats (R-094, INV-051) and playback passages (R-136) are spanner kinds
// whose properties are sections 5.10, 5.11 and 5.15's (later tasks); linked
// passages are not in the flow's spanner list. They are not stored by this
// version.
// T-M01-06e: voltas (R-091), gradual tempo changes (R-098), bar repeats
// (R-094) and playback passages (R-136) are appended (structure_data.h,
// tempo_data.h); linked passages stay outside the flow's spanner list.
using SpannerContent =
    std::variant<Slur, Hairpin, OctaveLine, Pedal, TrillLine, Glissando, GenericLine, Ossia, Cue,
                 HammerOn, PullOff, StaffArpeggio, CrossStaffTremolo, SlashRegion,
                 // T-M01-06e.
                 Volta, TempoChange, BarRepeat, PlaybackPassage>;

// The kinds, in the order of SpannerContent's alternatives.
enum class SpannerKind : std::uint8_t {
    slur,
    hairpin,
    octave_line,
    pedal,
    trill_line,
    glissando,
    generic_line,
    ossia,
    cue,
    hammer_on,
    pull_off,
    staff_arpeggio,
    cross_staff_tremolo,
    slash_region,
    // T-M01-06e.
    volta,
    tempo_change,
    bar_repeat,
    playback_passage
};
inline SpannerKind kind_of(const SpannerContent& c) noexcept {
    return static_cast<SpannerKind>(c.index());
}

// (object) A spanner (SPEC-001-R-083): its content, its two ends, its scope,
// the staff of a staff- or voice-scoped time-anchored spanner, the voice it
// applies to (voice scope: required; hairpins: optional, none = all voices,
// R-065), the common properties of attachments (R-064), and, for an ossia,
// its cells.
struct SpannerData {
    SpannerContent content;
    SpannerEnds ends;
    SpannerScope scope = SpannerScope::staff;
    Id staff; // reference to the staff (time anchors, staff or voice scope)
    std::optional<std::int64_t> voice;
    Placement placement = Placement::automatic;
    bool visible = true;
    LayoutScope layout_scope;
    std::optional<Colour> colour;
    PlaybackOverrides playback;
    std::vector<Id> cells; // children (ossia only)
    friend bool operator==(const SpannerData&, const SpannerData&) = default;
};

} // namespace jubelle::model
