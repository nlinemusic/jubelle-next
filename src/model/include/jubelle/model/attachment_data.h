// jubelle_model: the stored data of attachments (SPEC-001 section 5.8):
// markings attached to one host (a note, an event, a staff position or a
// system position), with their common properties (R-064, R-065) and their
// kind-specific contents (R-066 to R-082, R-215, R-221).
//
// This header is a part of jubelle/model/organisation.h, which includes it
// where the object table's data types are listed (the Anchor value and the
// pitch types used here are defined there). Include
// jubelle/model/organisation.h, not this file. Functions over these types
// are in jubelle/model/attachments.h. T-M01-06d.
//
// The host of an attachment is its owner (SPEC-001 section 4.1: events and
// notes hold their attachments; staff timelines hold staff attachments; the
// flow holds system attachments). The owner slot says which kind of host it
// is: note_attachments, event_attachments, timeline_attachments (a staff
// position) or flow_attachments (a system position). A staff or system
// attachment also stores its Position (SPEC-001-R-038).
//
// Field lists follow SPEC-001 section 5.8; names are our own.
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead of jubelle/model/attachment_data.h"
#endif

namespace jubelle::model {

// ---------------------------------------------------------------------------
// Common properties (SPEC-001-R-064, R-065)
// ---------------------------------------------------------------------------

enum class Placement : std::uint8_t { automatic, above, below };

// Which layouts show a marking (SPEC-001-R-064): all, the full score only,
// the parts only, or an explicit set of layout IDs.
// T-M01-06g: the explicit set's layout IDs are references
// (RefField::attachment_layouts, spanner_layouts: nullify, OD-913), sorted,
// without duplicates; an empty explicit set is valid and applies to no
// layout (OD-913).
enum class LayoutScopeKind : std::uint8_t { all, score_only, parts_only, explicit_set };
struct LayoutScope {
    LayoutScopeKind kind = LayoutScopeKind::all;
    std::vector<Id> layouts; // explicit_set only: layout IDs, sorted, no duplicates
    friend bool operator==(const LayoutScope&, const LayoutScope&) = default;
};

// One entry of a playback override block (SPEC-001-R-064 "optional playback
// override block (type-specific, section 5.15.2)").
// [confirm] SPEC-001-R-064: the block's parameters belong to the playback
// specification (SPEC-06x, section 5.15.2); the block is stored as a sparse
// list of (parameter identifier, exact value), sorted by identifier without
// duplicates; an empty list means "no override". The overrides that SPEC-001
// names itself (R-067 jazz articulations, R-068 ornaments, R-071 dynamics,
// R-085 hairpins and glissandos) are typed fields of those kinds.
struct PlaybackParam {
    std::string id; // lower-case ASCII identifier, e.g. "velocity"
    Rational value;
    friend bool operator==(const PlaybackParam&, const PlaybackParam&) = default;
};
using PlaybackOverrides = std::vector<PlaybackParam>;

// ---------------------------------------------------------------------------
// Rich text (SPEC-001-R-073)
// ---------------------------------------------------------------------------

// A run's content: plain Unicode text, a music symbol (SMuFL glyph name) or
// a field token (metadata, page number, part name, SPEC-001-R-009).
// [confirm] SPEC-001-R-073/R-009: a field token is stored as its name
// without braces, e.g. "title", "flow.title", "composer", "part.name",
// "page": lower-case ASCII letters, digits, '.' and '_'.
enum class RunKind : std::uint8_t { text, symbol, field };
enum class RunScript : std::uint8_t { normal, superscript, subscript };

// One run of rich text (SPEC-001-R-073).
// - style: a reference to a text style (object, score library), or none for
//   the text kind's default style.
//   T-M01-06f: a reference to the text-style library (RefField::run_style,
//   forbid, keep; jubelle/model/references.h). (T-M01-06d refused it until
//   the library existed.)
// - size: a size override in points, > 0 [confirm] (the unit is not stated).
struct TextRun {
    RunKind kind = RunKind::text;
    std::string value; // the text, the glyph name or the token name; not empty
    bool bold = false;
    bool italic = false;
    bool underline = false;
    std::optional<std::string> font_family;
    std::optional<Rational> size;
    RunScript script = RunScript::normal;
    Id style;
    friend bool operator==(const TextRun&, const TextRun&) = default;
};

// ---------------------------------------------------------------------------
// Articulations, jazz articulations, ornaments, arpeggios (R-066 to R-069)
// ---------------------------------------------------------------------------

// SPEC-001-R-066. Each kind's SMuFL glyph names are derived from the kind
// and the placement (articulation_glyph, jubelle/model/attachments.h).
// [confirm] SPEC-001-R-066 "Henze variants": the short and long Henze
// fermatas.
enum class ArticulationKind : std::uint8_t {
    staccato,
    staccatissimo_wedge,
    staccatissimo_stroke,
    tenuto,
    portato,
    accent,
    marcato,
    stress,
    unstress,
    soft_accent,
    fermata_short,
    fermata,
    fermata_long,
    fermata_very_long,
    fermata_short_henze,
    fermata_long_henze,
    up_bow,
    down_bow,
    harmonic,
    open,
    stopped,
    snap_pizzicato,
    left_hand_pizzicato,
};

// An articulation (object), event-level or note-level (SPEC-001-R-063,
// R-066). Its playback override is the common block.
struct Articulation {
    ArticulationKind kind = ArticulationKind::staccato;
    friend bool operator==(const Articulation&, const Articulation&) = default;
};

// SPEC-001-R-067. scoop is also called plop-up; lift is also called rip;
// bend is also called dip; shake is a lip trill.
enum class JazzKind : std::uint8_t {
    fall,
    doit,
    scoop,
    plop,
    lift,
    smear,
    bend,
    flip,
    shake,
    jazz_turn,
    valve_trill
};
enum class JazzLength : std::uint8_t { short_length, long_length };
enum class JazzStyle : std::uint8_t { smooth, rough };
enum class TurnWidth : std::uint8_t { half_step, whole_step };
enum class TurnStart : std::uint8_t { on_beat, before_beat };

// A jazz articulation (SPEC-001-R-067): kind, direction and style where
// applicable, and the per-element playback overrides the owner specified.
// - length: falls and doits (short or long); style: falls (smooth or rough).
// - depth: bends only, an optional depth in semitones (> 0).
// - start, range, contour_length, curve: the contour overrides of falls,
//   doits, scoops, plops, lifts, smears and bends.
// - turn_speed, turn_width, turn_start: the jazz turn's overrides.
// [confirm] SPEC-001-R-067: the units of the contour overrides are not
// stated; each is an exact rational whose meaning is the playback
// specification's: start and contour_length as fractions of the note (0 to
// 1), range in semitones (> 0), curve from -1 (concave) to +1 (convex);
// turn_speed as notes per quarter note (> 0). Fields that do not apply to the
// kind keep their defaults (none).
struct JazzArticulation {
    JazzKind kind = JazzKind::fall;
    JazzLength length = JazzLength::short_length;
    JazzStyle style = JazzStyle::smooth;
    std::optional<Rational> depth;
    std::optional<Rational> start;
    std::optional<Rational> range;
    std::optional<Rational> contour_length;
    std::optional<Rational> curve;
    std::optional<Rational> turn_speed;
    std::optional<TurnWidth> turn_width;
    std::optional<TurnStart> turn_start;
    friend bool operator==(const JazzArticulation&, const JazzArticulation&) = default;
};

// SPEC-001-R-068.
enum class OrnamentKind : std::uint8_t {
    trill,
    mordent,
    inverted_mordent,
    long_mordent,
    long_inverted_mordent,
    turn,
    inverted_turn,
    turn_with_slash
};
// [confirm] SPEC-001-R-068 "starting note": the main note, the upper or the
// lower auxiliary.
enum class OrnamentStart : std::uint8_t { main_note, upper, lower };

// An ornament (SPEC-001-R-068).
// - above, below: accidentals above and below the ornament, as spelled
//   alterations in [-3, +3].
// - auxiliary: a trill's explicit auxiliary spelled pitch (concert); a
//   trill's auxiliary accidental is `above`. Not both [confirm].
// - speed: a playback override (notes per quarter note, > 0) [confirm];
//   start: the starting note.
// A trill may continue as a trill-line spanner (SPEC-001-R-087), which
// starts at this ornament's event (the link is derived from that position).
struct Ornament {
    OrnamentKind kind = OrnamentKind::trill;
    std::optional<Rational> above;
    std::optional<Rational> below;
    std::optional<SpelledPitch> auxiliary;
    std::optional<Rational> speed;
    std::optional<OrnamentStart> start;
    friend bool operator==(const Ornament&, const Ornament&) = default;
};

// SPEC-001-R-069 (an event attachment; across staves it is a spanner).
enum class ArpeggioDirection : std::uint8_t { none, up, down, bracket, non_arpeggio };
struct Arpeggio {
    ArpeggioDirection direction = ArpeggioDirection::none;
    friend bool operator==(const Arpeggio&, const Arpeggio&) = default;
};

// ---------------------------------------------------------------------------
// Breath marks, dynamics (R-070, R-071)
// ---------------------------------------------------------------------------

enum class BreathKind : std::uint8_t {
    comma,
    tick,
    upbow_like,
    caesura,
    thick_caesura,
    short_caesura
};
// A breath mark or caesura (SPEC-001-R-070), a staff-position attachment,
// with an optional playback pause.
// [confirm] SPEC-001-R-070: the pause is in rational seconds (>= 0), as the
// section pause of SPEC-001-R-031.
struct BreathMark {
    BreathKind kind = BreathKind::comma;
    std::optional<Rational> pause;
    friend bool operator==(const BreathMark&, const BreathMark&) = default;
};

// SPEC-001-R-071. custom: the dynamic is the custom text.
enum class DynamicKind : std::uint8_t {
    ppppp,
    pppp,
    ppp,
    pp,
    p,
    mp,
    mf,
    f,
    ff,
    fff,
    ffff,
    fffff,
    sf,
    sfz,
    sffz,
    sfp,
    sfpp,
    fp,
    rf,
    rfz,
    fz,
    niente,
    custom
};

// A dynamic (object) (SPEC-001-R-071): a kind or custom text, optional
// prefix and suffix text ("più", "subito"), and an optional playback level
// override in dB relative to mf for the instrument family (absence: the
// family table of the playback settings).
// [confirm] SPEC-001-R-071: custom_text is non-empty exactly for the custom
// kind.
struct Dynamic {
    DynamicKind kind = DynamicKind::mf;
    std::string custom_text;
    std::optional<std::string> prefix;
    std::optional<std::string> suffix;
    std::optional<Rational> level_db;
    friend bool operator==(const Dynamic&, const Dynamic&) = default;
};

// ---------------------------------------------------------------------------
// Text, playing techniques, rehearsal marks (R-072 to R-074, R-215)
// ---------------------------------------------------------------------------

// The stored text kinds of SPEC-001-R-072 (playing techniques are a kind of
// their own, PlayingTechnique; rehearsal marks are RehearsalMark).
// [confirm] SPEC-001-R-072: tempo text (section 5.11) and swing markings
// (R-107) are later tasks'; instrument-change labels are derived only; frame
// text belongs to layout frames (section 5.13.8). None of them is stored
// here.
enum class TextKind : std::uint8_t { staff_text, expression, system_text };

// A text attachment (SPEC-001-R-072, R-073): its kind (which selects style,
// placement defaults and semantics) and its runs. An expression MAY carry a
// playback effect only through an explicit playing-technique link: a
// technique identifier (SPEC-001-R-215), never its displayed text.
struct Text {
    TextKind kind = TextKind::staff_text;
    std::vector<TextRun> runs; // at least one
    std::optional<std::string> technique_link; // expressions only
    friend bool operator==(const Text&, const Text&) = default;
};

// A playing technique (SPEC-001-R-215): the technique identifier (a
// catalogue ID such as "strings.pizzicato", or a user-defined ID), its cancel
// group (techniques of one group replace each other) and its displayed text
// (derived from the catalogue when `display` is empty; an override
// otherwise). The playback state "until cancelled" is derived from
// identifiers and cancel groups only.
// [confirm] SPEC-001-R-215 (Q-24): the catalogue's identifiers and cancel
// groups belong to the playback specification (SPEC-06x), and the score
// library of user-defined techniques needs root slots this task may not add;
// identifiers and groups are stored as text (lower-case ASCII letters,
// digits, '.', '_' and '-'; not empty) and not checked against a catalogue.
struct PlayingTechnique {
    std::string technique;
    std::string cancel_group;
    std::vector<TextRun> display;
    friend bool operator==(const PlayingTechnique&, const PlayingTechnique&) = default;
};

enum class Enclosure : std::uint8_t { none, box, circle };

// A rehearsal mark (SPEC-001-R-074), a system-position attachment: an
// explicit label, or none for automatic sequencing (the label is then
// derived from the mark's order in the flow and the style's sequence, and is
// never stored, SPEC-001-R-187); and its enclosure.
struct RehearsalMark {
    std::optional<std::string> label; // explicit label; none = automatic
    Enclosure enclosure = Enclosure::box;
    friend bool operator==(const RehearsalMark&, const RehearsalMark&) = default;
};

// ---------------------------------------------------------------------------
// Lyrics (R-075, R-076)
// ---------------------------------------------------------------------------

enum class LyricLineKind : std::uint8_t { verse, chorus, translation };
enum class Syllabic : std::uint8_t { single, begin, middle, end };

// A lyric syllable (object) (SPEC-001-R-075), an event attachment (its host
// event is in the voice the line follows, R-076).
// - line: the line (verse) number, >= 1.
// - elision: this syllable is elided with the next syllable of the same line
//   on the same event (shown with an undertie) [confirm: stored as a flag].
// - extender: a reference to the last event of the melisma (same staff and
//   voice, at or after the host event, SPEC-001-INV-032), or none.
// - verse_label: the verse label ("1.") of the first syllable of a line
//   [confirm: whether the syllable is the line's first is not checked].
// Hyphens are derived from the syllabic types (SPEC-001-R-187).
struct LyricSyllable {
    std::int64_t line = 1;
    LyricLineKind line_kind = LyricLineKind::verse;
    std::vector<TextRun> text; // at least one
    Syllabic syllabic = Syllabic::single;
    bool elision = false;
    Id extender;
    std::optional<std::string> verse_label;
    friend bool operator==(const LyricSyllable&, const LyricSyllable&) = default;
};

// ---------------------------------------------------------------------------
// Chord symbols (R-077 to R-080)
// ---------------------------------------------------------------------------

// A root or bass: letter and alteration (concert pitch), alteration in
// [-2, +2] (SPEC-001-INV-033).
struct ChordStep {
    Letter letter = Letter::C;
    Rational alteration;
    friend bool operator==(const ChordStep&, const ChordStep&) = default;
};

enum class ChordQuality : std::uint8_t {
    major,
    minor,
    diminished,
    half_diminished,
    augmented,
    dominant,
    suspended_2,
    suspended_4,
    power,
    no_chord,
    other
};

// The highest stacked extension (SPEC-001-R-077).
enum class ChordExtension : std::uint8_t {
    none,
    sixth,
    seventh,
    major_seventh,
    ninth,
    major_ninth,
    eleventh,
    thirteenth,
    major_thirteenth,
    six_nine
};

// A chord degree with an alteration: e.g. flat 9 = {9, -1}; add 9 = {9, 0}.
// [confirm] SPEC-001-R-077: degrees from 1 to 15; alterations in [-2, +2].
struct ChordDegree {
    std::int64_t degree = 9;
    Rational alteration;
    friend bool operator==(const ChordDegree&, const ChordDegree&) = default;
};

// The semantic harmony of a chord symbol (SPEC-001-R-077): root (none
// exactly for "N.C."), quality (other: with its text), extension,
// alterations (ordered), omissions (degrees) and additions, and an optional
// bass note.
struct ChordHarmony {
    std::optional<ChordStep> root;
    ChordQuality quality = ChordQuality::major;
    std::string quality_text; // non-empty exactly for quality = other
    ChordExtension extension = ChordExtension::none;
    std::vector<ChordDegree> alterations; // ordered as entered
    std::vector<std::int64_t> omissions;  // e.g. 3, 5
    std::vector<ChordDegree> additions;   // e.g. add 9, add 2
    std::optional<ChordStep> bass;
    friend bool operator==(const ChordHarmony&, const ChordHarmony&) = default;
};

enum class PolychordDisplay : std::uint8_t { over_line, slash };

// A chord symbol (object) (SPEC-001-R-077 to R-080), a staff-position
// attachment, in concert pitch (written pitch is derived, R-079).
// - upper: a polychord's upper structure, shown over a line or a slash.
// - optional_chord: shown in parentheses.
// - typed: the user's original typed string (display override, kept when
//   typed and parsed).
// - convention: a per-symbol display convention override (SPEC-001-R-078).
//   T-M01-06f: a reference to the conventions library
//   (RefField::chord_convention, forbid, keep; jubelle/model/references.h).
//   (T-M01-06d refused it until the library existed.)
// - identified_by: the chord identifier's version, when the symbol was
//   identified by the built-in chord identifier (provenance only, R-080).
struct ChordSymbol {
    ChordHarmony harmony;
    std::optional<ChordHarmony> upper;
    PolychordDisplay polychord_display = PolychordDisplay::over_line;
    bool optional_chord = false;
    std::optional<std::string> typed;
    Id convention;
    std::optional<std::string> identified_by;
    friend bool operator==(const ChordSymbol&, const ChordSymbol&) = default;
};

// ---------------------------------------------------------------------------
// Fretboard diagrams (R-081)
// ---------------------------------------------------------------------------

enum class FretFinger : std::uint8_t { none, one, two, three, four, thumb };
enum class StringStateKind : std::uint8_t { open, muted, fretted };
enum class DotShape : std::uint8_t { circle, square, triangle, diamond, cross };

// One string of a diagram: open, muted, or a fret (>= 1) with an optional
// finger. Strings are listed from the lowest-pitched (string 1) up
// [confirm].
struct StringState {
    StringStateKind kind = StringStateKind::open;
    std::int64_t fret = 0; // fretted only: >= 1; else 0
    FretFinger finger = FretFinger::none;
    friend bool operator==(const StringState&, const StringState&) = default;
};

// A barre across strings from_string to to_string (1-based, inclusive) at a
// fret, with an optional finger.
struct Barre {
    std::int64_t fret = 1;
    std::int64_t from_string = 1;
    std::int64_t to_string = 6;
    FretFinger finger = FretFinger::none;
    friend bool operator==(const Barre&, const Barre&) = default;
};

// An extra dot of an interval or scale diagram (1-based string, fret >= 0).
struct DiagramDot {
    std::int64_t string = 1;
    std::int64_t fret = 1;
    DotShape shape = DotShape::circle;
    friend bool operator==(const DiagramDot&, const DiagramDot&) = default;
};

// A fretboard diagram (object) (SPEC-001-R-081), a staff-position
// attachment: string count, frets shown, base fret, per-string state,
// barres, optional dots, and an optional link to the chord symbol at the
// same position (a reference; nullify when that symbol is deleted).
// [confirm] SPEC-001-R-081: 1-16 strings, 1-36 frets shown, base fret >= 1.
struct FretboardDiagram {
    std::int64_t string_count = 6;
    std::int64_t frets_shown = 4;
    std::int64_t base_fret = 1;
    std::vector<StringState> strings; // string_count entries (SPEC-001-INV-034)
    std::vector<Barre> barres;
    std::vector<DiagramDot> dots;
    Id chord_symbol; // reference to a chord-symbol attachment, or none
    friend bool operator==(const FretboardDiagram&, const FretboardDiagram&) = default;
};

// ---------------------------------------------------------------------------
// Fingerings, string numbers, guitar techniques, capo (R-082, R-221, R-027)
// ---------------------------------------------------------------------------

// A fingering (SPEC-001-R-082), note-level: a finger and an optional
// substitution (e.g. "4" then "3", shown "4-3").
// [confirm] SPEC-001-R-082: each finger is one of "0" to "5", "T", "p",
// "i", "m", "a", "c".
struct Fingering {
    std::string finger;
    std::optional<std::string> substitution;
    friend bool operator==(const Fingering&, const Fingering&) = default;
};

// A string number (circled) (SPEC-001-R-082), note-level: 1 to 16
// [confirm].
struct StringNumber {
    std::int64_t string = 1;
    friend bool operator==(const StringNumber&, const StringNumber&) = default;
};

// A guitar bend (SPEC-001-R-221), on a pitched note: amount in semitones
// (> 0 and <= 4, default 2), pre-bend and release flags.
struct GuitarBend {
    Rational amount = Rational::integer(2);
    bool pre_bend = false;
    bool release = false;
    friend bool operator==(const GuitarBend&, const GuitarBend&) = default;
};

// Tapping (SPEC-001-R-221), on a pitched note; no further properties.
struct Tapping {
    friend bool operator==(const Tapping&, const Tapping&) = default;
};

// A capo change (SPEC-001-R-027, R-063): from its position on, the capo of
// the staff's instrument's tuning is at `fret`, or removed (none). A
// state-carrying object (SPEC-001-R-211).
// [confirm] SPEC-001-R-027: the fret lies from 1 to the tuning's fret count;
// the derived fret of SPEC-001-INV-024 still uses the tuning's own capo
// (capo changes are for display and playback until the tablature rules,
// SPEC-03x, say otherwise).
struct CapoChange {
    std::optional<std::int64_t> fret;
    friend bool operator==(const CapoChange&, const CapoChange&) = default;
};

// ---------------------------------------------------------------------------
// The attachment object
// ---------------------------------------------------------------------------

// The kind-specific content of an attachment. Which hosts each kind allows
// (SPEC-001-R-063, INV-029) is attachment_hosts (jubelle/model/attachments.h).
// [confirm] SPEC-001-R-063: figured bass and harp pedal diagrams are listed
// as staff-position attachments but SPEC-001 gives them no fields; they are
// not stored by this version. Tempo marks, swing markings and structure
// items are sections 5.10 and 5.11's (later tasks).
// T-M01-13 (SPEC-001-R-190, SPEC-900 PB-113): the alternatives larger than
// 32 bytes are held out of line (Boxed, jubelle/model/boxed.h), so that an
// attachment takes the size of its common kinds (articulations) rather than
// that of a chord symbol. Read and write them with alt_if, alt_get,
// alt_holds and visit_unboxed, which accept both forms.
using AttachmentContent =
    std::variant<Articulation, Boxed<JazzArticulation>, Boxed<Ornament>, Arpeggio, BreathMark,
                 Boxed<Dynamic>, Boxed<Text>, Boxed<PlayingTechnique>, Boxed<RehearsalMark>,
                 Boxed<LyricSyllable>, Boxed<ChordSymbol>, Boxed<FretboardDiagram>,
                 Boxed<Fingering>, StringNumber, GuitarBend, Tapping, CapoChange>;

// The kinds, in the order of AttachmentContent's alternatives.
enum class AttachmentKind : std::uint8_t {
    articulation,
    jazz_articulation,
    ornament,
    arpeggio,
    breath_mark,
    dynamic,
    text,
    playing_technique,
    rehearsal_mark,
    lyric,
    chord_symbol,
    fretboard,
    fingering,
    string_number,
    guitar_bend,
    tapping,
    capo_change
};
inline AttachmentKind kind_of(const AttachmentContent& c) noexcept {
    return static_cast<AttachmentKind>(c.index());
}

// (object) An attachment (SPEC-001-R-063 to R-065): its content and the
// common properties. position and voice are used by staff-position hosts
// (position, and the voice it applies to: none = all voices, R-065) and
// system-position hosts (position only); note and event hosts keep the
// defaults.
struct AttachmentData {
    AttachmentContent content;
    Anchor position;
    std::optional<std::int64_t> voice; // 1-8; none = all voices
    Placement placement = Placement::automatic;
    bool visible = true;
    // T-M01-14: colour next to the one-byte fields, so that the three share
    // one 8-byte slot (no padding; AttachmentData 160 bytes with libc++,
    // whose std::variant is larger than libstdc++'s).
    std::optional<Colour> colour;
    LayoutScope layout_scope;
    PlaybackOverrides playback;
    friend bool operator==(const AttachmentData&, const AttachmentData&) = default;
};

} // namespace jubelle::model
