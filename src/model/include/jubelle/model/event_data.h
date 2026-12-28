// jubelle_model: the stored data of a staff's musical content (SPEC-001
// section 5.7 and the tuplets of 5.6.5): cells, voices, events, tuplets,
// two-note tremolos, grace groups and notes.
//
// This header is a part of jubelle/model/organisation.h, which includes it
// where the object table's data types are listed. Include
// jubelle/model/organisation.h, not this file. Functions over these types
// (logical durations, the content index) are in jubelle/model/events.h.
// T-M01-06c.
//
// Field lists follow SPEC-001 sections 5.6.5 and 5.7; names are our own.
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead of jubelle/model/event_data.h"
#endif

#include "jubelle/core/time.h"

namespace jubelle::model {

// A notated value as stored: base value and dot count 0-4 (SPEC-001-R-035).
// core::NotatedValue (jubelle/core/time.h) is the checked form used for
// arithmetic; this plain pair is what the object table holds.
struct NoteValue {
    core::BaseValue base = core::BaseValue::quarter;
    std::int64_t dots = 0;
    friend constexpr bool operator==(NoteValue, NoteValue) noexcept = default;
};

// auto (derived), up or down: a voice's default stem direction in a cell
// (SPEC-001-R-047) and an event's stem direction (R-048).
enum class StemChoice : std::uint8_t { automatic, up, down };

// (object) The content of one staff in one bar (SPEC-001-R-045): its voices.
// A missing cell means voice 1 holds one bar rest.
struct CellData {
    Id bar; // reference to the bar of the cell's flow
    std::vector<Id> voices; // children
    friend bool operator==(const CellData&, const CellData&) = default;
};

// (object) A voice in a cell (SPEC-001-R-046, R-047): number 1-8 and its
// ordered item sequence (events, tuplets, two-note tremolos).
struct VoiceData {
    std::int64_t number = 1;
    StemChoice stem = StemChoice::automatic;
    std::vector<Id> items; // children
    friend bool operator==(const VoiceData&, const VoiceData&) = default;
};

// The variant of an event: a property, not part of its identity
// (SPEC-001-R-048).
enum class EventVariant : std::uint8_t { chord, rest, space };

// Beam mode (SPEC-001-R-051). level is used by break_to_level only (keep the
// beams down to that level, break the ones below; >= 1).
enum class BeamModeKind : std::uint8_t { automatic, begin, continue_beam, break_all, break_to_level, none };
struct BeamMode {
    BeamModeKind kind = BeamModeKind::automatic;
    std::int64_t level = 1;
    friend constexpr bool operator==(BeamMode, BeamMode) noexcept = default;
};

// A feathered beam, stored on the first event of the beam group
// (SPEC-001-R-051).
enum class Feather : std::uint8_t { none, accelerando, ritardando };

// A single-note tremolo (SPEC-001-R-061): none, a stroke count 1-5, or buzz.
enum class TremoloKind : std::uint8_t { none, strokes, buzz };
struct SingleTremolo {
    TremoloKind kind = TremoloKind::none;
    std::int64_t strokes = 0; // 1-5 exactly for kind = strokes, else 0
    friend constexpr bool operator==(SingleTremolo, SingleTremolo) noexcept = default;
};

// (object) An event (SPEC-001-R-048 to R-051, R-061): a chord, a rest
// (possibly a bar rest) or a space, in a voice, a tuplet, a two-note tremolo
// or a grace group.
// - explicit_duration: the explicit logical duration of an event flagged
//   irregularNotation (SPEC-001-R-037); its presence is the flag.
// - grace data (R-052) is the event's membership of a grace group.
// [confirm] SPEC-001-R-037: an explicit logical duration is the event's
// logical duration as it stands (not scaled again by enclosing tuplets).
// [confirm] SPEC-001-R-048: the attachment list (section 5.8) and the
// generation tag (R-149, generation records) are later tasks' and have no
// field yet.
struct EventData {
    // T-M01-13 (SPEC-001-R-190, SPEC-900 PB-113): the fields are ordered by
    // size (8-byte fields first, then the one-byte ones) so that the struct
    // has no padding between them, and the rarely set explicit duration is
    // held out of line (OptionalBox, jubelle/model/boxed.h). The fields and
    // their meaning are unchanged.
    NoteValue value;
    OptionalBox<Rational> explicit_duration; // irregularNotation (SPEC-001-R-037)
    BeamMode beam;
    std::int64_t staff_shift = 0; // cross-staff: -1, +1, ... staves of the same instrument
    std::optional<std::int64_t> rest_position; // staff step (SPEC-001-R-049); rests only
    SingleTremolo tremolo;
    std::vector<Id> notes;        // children
    std::vector<Id> grace_groups; // children: at most one before and one after
    // T-M01-06d (SPEC-001-R-048): the event-level attachments, and the
    // generation tag (a reference to a generation record, SPEC-001-R-149).
    // [confirm] SPEC-001-R-149: generation records (section 5.15.9) are a
    // later task's; the tag is the reference type only and must be none
    // until they exist (model.E-UNSUPPORTED otherwise).
    std::vector<Id> attachments; // children
    Id generation_tag;
    std::optional<Colour> colour;
    EventVariant variant = EventVariant::rest;
    bool bar_rest = false; // a whole-bar rest: logical duration = the bar's
    bool visible = true;
    bool cue = false;
    StemChoice stem = StemChoice::automatic;
    Feather feather = Feather::none;
    friend bool operator==(const EventData&, const EventData&) = default;
};

// Tuplet display options (SPEC-001-R-041).
enum class TupletNumber : std::uint8_t { none, actual, ratio, ratio_with_note };
enum class TupletBracket : std::uint8_t { automatic, on, off };

// (object) A tuplet: a container item holding events, nested tuplets or
// two-note tremolos (SPEC-001-R-041, R-042). Ratio actual : normal (both >= 1,
// SPEC-001-INV-015), unit = the notated value of "actual in the time of
// normal units".
// [confirm] SPEC-001-R-041 says the content is "events or nested tuplets";
// a two-note tremolo inside a tuplet is also accepted.
struct TupletData {
    std::int64_t actual = 3;
    std::int64_t normal = 2;
    NoteValue unit{core::BaseValue::eighth, 0};
    TupletNumber number = TupletNumber::actual;
    TupletBracket bracket = TupletBracket::automatic;
    std::vector<Id> items; // children
    friend bool operator==(const TupletData&, const TupletData&) = default;
};

// (object) A two-note tremolo: a container of exactly two chords with the
// same notated value V; it lasts V (SPEC-001-R-062, INV-016).
struct TremoloData {
    std::int64_t strokes = 3; // 1-5
    std::vector<Id> items;    // children
    friend bool operator==(const TremoloData&, const TremoloData&) = default;
};

// Grace group properties (SPEC-001-R-052).
enum class GracePosition : std::uint8_t { before, after };
enum class GraceKind : std::uint8_t { acciaccatura, appoggiatura };
enum class GracePlayback : std::uint8_t { automatic, on_beat, before_beat };

// An explicit playback duration of a grace group: a fraction of the principal
// note (of_principal = true, 0 < value <= 1) or a rational of a whole note
// (> 0).
struct GraceDuration {
    bool of_principal = true;
    Rational value = Rational::integer(1);
    friend constexpr bool operator==(GraceDuration, GraceDuration) noexcept = default;
};

// (object) A grace group attached to its owner, the principal event
// (SPEC-001-R-052, R-053): an ordered list of chords (and rarely rests), each
// of logical duration 0.
struct GraceGroupData {
    GracePosition position = GracePosition::before;
    GraceKind kind = GraceKind::acciaccatura;
    bool slur_to_principal = false;
    GracePlayback playback = GracePlayback::automatic;
    std::optional<GraceDuration> playback_duration;
    std::vector<Id> events; // children
    friend bool operator==(const GraceGroupData&, const GraceGroupData&) = default;
};

// The kind of a note (SPEC-001-R-054).
enum class PitchKind : std::uint8_t { pitched, unpitched, slash };

// Accidental display override (SPEC-001-R-054).
enum class AccidentalDisplay : std::uint8_t {
    automatic,
    force_show,
    force_hide,
    courtesy_parentheses,
    courtesy_brackets
};

// (object) A note in a chord (SPEC-001-R-054 to R-060).
// - pitch: the concert spelled pitch (pitched notes only; ignored otherwise);
//   written_override: an optional written spelling (R-055).
// - tie: tie_target (a later note, R-057) or laissez_vibrer, not both;
//   tie_from_elsewhere marks a tie arriving from a non-adjacent bar.
// - component, variant: the drum-kit component and variant of an unpitched
//   note (R-060); variant may be none (the component's default).
// - tuning_cents: playback-only tuning offset, -100..+100 cents (R-003).
// [confirm] SPEC-001-R-054: the playback velocity override is a MIDI-style
// value 1-127.
// [confirm] SPEC-001-R-054: notehead "auto" is stored as no value; an
// explicit notehead is a SMuFL glyph name.
// [confirm] SPEC-001-R-054: the note-level attachments are section 5.8's
// (a later task) and have no field yet.
struct NoteData {
    // T-M01-13 (SPEC-001-R-190, SPEC-900 PB-113): the fields are ordered by
    // size (8-byte fields first, then the one-byte ones) so that the struct
    // has no padding between them, and the rarely set written spelling,
    // tuning offset and glyph names are held out of line (OptionalBox,
    // jubelle/model/boxed.h). The fields and their meaning are unchanged.
    SpelledPitch pitch;
    OptionalBox<SpelledPitch> written_override;
    OptionalBox<Rational> tuning_cents;
    OptionalBox<std::string> accidental_glyph; // SMuFL name
    OptionalBox<std::string> notehead;         // SMuFL name; none = auto
    Id tie_target; // reference to a note, or none
    std::optional<std::int64_t> string_index; // 0 = the tuning's first (highest) string
    std::optional<std::int64_t> velocity;
    Id component; // reference to a drum component (unpitched notes)
    Id variant;   // reference to a drum variant of that component, or none
    // T-M01-06d (SPEC-001-R-054): the note-level attachments.
    std::vector<Id> attachments; // children
    std::optional<Colour> colour;
    PitchKind kind = PitchKind::pitched;
    AccidentalDisplay accidental = AccidentalDisplay::automatic;
    bool parenthesised = false;
    bool laissez_vibrer = false;
    bool tie_from_elsewhere = false;
    bool visible = true;
    bool cue = false;
    bool playback_skip = false;
    friend bool operator==(const NoteData&, const NoteData&) = default;
};

} // namespace jubelle::model
