// jubelle_model: the objects of a score's organisation (SPEC-001 sections 5.2
// to 5.5): score root, metadata, flows, players, player groups, instruments,
// staves, instrument changes, drum kits and tablature tunings.
//
// Every object listed here has a stable 64-bit ID (SPEC-001-R-155) and is
// stored in the score's object table (jubelle/model/score.h) as an Object:
// its ID, its owner (parent ID and slot) and its data. The data structs below
// hold the object's properties and the IDs of its children, in order. All
// references between objects are by ID (SPEC-001-R-159); the kind each
// reference may point to and its on-delete policy are declared in
// jubelle/model/references.h.
//
// Field lists follow SPEC-001 section 5; names are our own (section 5:
// "names are illustrative").
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/rational.h"
#include "jubelle/model/boxed.h" // T-M01-13
#include "jubelle/model/pitch.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace jubelle::model {

using core::Id;
using core::Rational;

// ---------------------------------------------------------------------------
// Score root values (SPEC-001-R-006)
// ---------------------------------------------------------------------------

// The document identifier: a 128-bit random UUID (RFC 4122 version 4),
// created once and kept for the file's life (SPEC-001-R-006). The model never
// draws randomness itself (SPEC-002-R-121): the caller supplies 16 random
// bytes from the operating system.
class DocumentId {
public:
    constexpr DocumentId() noexcept = default;
    // Sets the version (4) and variant (RFC 4122) bits of the given bytes.
    static DocumentId from_random_bytes(const std::array<std::uint8_t, 16>& bytes) noexcept;
    // Wraps stored bytes unchanged (a file being loaded).
    static constexpr DocumentId from_bytes(const std::array<std::uint8_t, 16>& bytes) noexcept {
        DocumentId d;
        d.bytes_ = bytes;
        return d;
    }
    constexpr const std::array<std::uint8_t, 16>& bytes() const noexcept { return bytes_; }
    // True for a version-4, RFC 4122-variant UUID.
    bool is_valid() const noexcept;
    // The canonical 36-character lower-case text form.
    std::string to_string() const;
    friend constexpr bool operator==(const DocumentId&, const DocumentId&) noexcept = default;

private:
    std::array<std::uint8_t, 16> bytes_{};
};

// The schema version of the document, major.minor (SPEC-001-R-006; its
// serialised form is SPEC-010's format version).
// [confirm] SPEC-001-R-006/SPEC-010: the value of the first schema version is
// SPEC-010's to fix; this task uses 1.0.
struct SchemaVersion {
    std::uint32_t major = 1;
    std::uint32_t minor = 0;
    friend constexpr bool operator==(SchemaVersion, SchemaVersion) noexcept = default;
};
inline constexpr SchemaVersion current_schema_version{1, 0};

// One custom metadata field (SPEC-001-R-007).
struct CustomField {
    std::string name;
    std::string value;
    friend bool operator==(const CustomField&, const CustomField&) = default;
};

// Score metadata (SPEC-001-R-007): each an optional plain-text string. The
// dates are ISO 8601 text. last_modified and saved_by are save stamps
// (SPEC-001-R-007): only apply_save_stamps (jubelle/model/score.h) changes
// them, never a primitive.
struct ScoreMetadata {
    std::optional<std::string> title;
    std::optional<std::string> subtitle;
    std::optional<std::string> composer;
    std::optional<std::string> arranger;
    std::optional<std::string> lyricist;
    std::optional<std::string> orchestrator; // orchestrator or transcriber
    std::optional<std::string> copyright;
    std::optional<std::string> publisher;
    std::optional<std::string> opus; // opus or catalogue number
    std::optional<std::string> work_number;
    std::optional<std::string> dedication;
    std::optional<std::string> instructions; // instructions or notes
    std::optional<std::string> creation_date;
    std::optional<std::string> last_modified; // save stamp
    std::optional<std::string> saved_by;      // application version that last saved; save stamp
    std::vector<CustomField> custom_fields;   // ordered
    friend bool operator==(const ScoreMetadata&, const ScoreMetadata&) = default;
};

// Project metadata that travels with the file (SPEC-001-R-008). There is
// deliberately no field for the project picture or the folder location.
struct ProjectMetadata {
    std::optional<std::string> composition_name;
    std::vector<std::string> tags;
    std::optional<std::string> category_hint; // the project library is authoritative
    friend bool operator==(const ProjectMetadata&, const ProjectMetadata&) = default;
};

// True for ISO 8601 text of the forms YYYY-MM-DD and
// YYYY-MM-DDTHH:MM[:SS[.fraction]][Z|+HH:MM|-HH:MM] (SPEC-001-R-007, R-220).
// [confirm] SPEC-001-R-007: "ISO 8601" admits more forms (week dates, ordinal
// dates, basic format); only the extended calendar forms above are accepted.
bool is_iso8601_date(std::string_view text) noexcept;

// ---------------------------------------------------------------------------
// Import records (SPEC-001-R-220)
// ---------------------------------------------------------------------------

enum class ImportSourceKind : std::uint8_t { musicxml, musicxml_compressed, midi_file };

// An import option's value. The option IDs and their value types are the
// importer's (SPEC-012, SPEC-013).
// [confirm] SPEC-001-R-220: the set of value types is not fixed by SPEC-001;
// booleans, integers, exact rationals and text are provided.
using ImportOptionValue = std::variant<bool, std::int64_t, Rational, std::string>;

struct ImportOption {
    std::string option_id;
    ImportOptionValue value;
    friend bool operator==(const ImportOption&, const ImportOption&) = default;
};

// (object) One import that built or added to the document (SPEC-001-R-220).
// No source path or file name is held. options is sparse and sorted by
// option_id, without duplicates.
struct ImportRecordData {
    ImportSourceKind source = ImportSourceKind::musicxml;
    std::vector<ImportOption> options;
    std::string app_version;
    std::string date; // ISO 8601
    friend bool operator==(const ImportRecordData&, const ImportRecordData&) = default;
};

// ---------------------------------------------------------------------------
// Players and player groups (SPEC-001-R-013, R-014, R-017)
// ---------------------------------------------------------------------------

// individual, section (several performers reading one part) or
// percussion_multi (may hold several instruments at once, SPEC-001-R-017).
enum class PlayerKind : std::uint8_t { individual, section, percussion_multi };

// Instrument families (SPEC-001-R-015).
enum class InstrumentFamily : std::uint8_t {
    woodwind,
    brass,
    percussion,
    keyboards,
    strings,
    voices,
    plucked,
    electronic,
    other
};

// (object) A player (SPEC-001-R-013).
// [confirm] SPEC-001-R-013: the type of the "family-grouping hint" is not
// specified; an optional instrument family is used.
struct PlayerData {
    std::string name_full;
    std::string name_short;
    std::optional<std::int64_t> number; // >= 1, for players of the same name
    PlayerKind kind = PlayerKind::individual;
    std::optional<InstrumentFamily> family_hint;
    std::vector<Id> instruments; // children, ordered
    friend bool operator==(const PlayerData&, const PlayerData&) = default;
};

// [confirm] SPEC-001-R-014: the bracket hint's values are not listed; none,
// bracket, brace and sub-bracket are provided.
enum class BracketHint : std::uint8_t { none, bracket, brace, sub_bracket };

// (object) A named, ordered, nestable group of adjacent players
// (SPEC-001-R-014). members lists every player of the group, those of its
// subgroups included, in score order.
// [confirm] SPEC-001-R-014: "nestable" is read as: a subgroup's members are a
// subset of its parent group's members; every group's members are adjacent
// in score order.
struct PlayerGroupData {
    std::string name;
    std::vector<Id> members; // references to players
    BracketHint bracket = BracketHint::bracket;
    bool join_barlines = false;
    std::vector<Id> subgroups; // children, ordered
    friend bool operator==(const PlayerGroupData&, const PlayerGroupData&) = default;
};

// ---------------------------------------------------------------------------
// Instruments (SPEC-001-R-015)
// ---------------------------------------------------------------------------

// Professional and comfortable ranges in concert pitch (SPEC-001-R-015),
// stored only as a score-level override of the catalogue default.
struct InstrumentRanges {
    SpelledPitch professional_low;
    SpelledPitch professional_high;
    SpelledPitch comfortable_low;
    SpelledPitch comfortable_high;
    friend bool operator==(const InstrumentRanges&, const InstrumentRanges&) = default;
};

// normal, or "no key signature" (written accidentals instead).
enum class KeySignaturePolicy : std::uint8_t { normal, none };

// (object) An instrument held by a player (SPEC-001-R-015). Playback hints
// are not stored here (they belong to the playback setup, SPEC-001-R-015).
// [confirm] SPEC-001-R-015: names "default from catalogue": the catalogue
// does not exist yet, so the names are stored as given.
struct InstrumentData {
    std::string type_id; // catalogue identifier, e.g. "brass.trumpet.bflat"
    InstrumentFamily family = InstrumentFamily::other;
    std::string name_full;
    std::string name_short;
    std::optional<std::string> change_name; // used in "To Flute" labels
    SpelledInterval transposition;          // concert = written + transposition
    bool keep_octave_in_concert = false;    // octave-transposition flag
    std::optional<InstrumentRanges> ranges; // score-level override
    KeySignaturePolicy key_signature_policy = KeySignaturePolicy::normal;
    Id drum_kit;            // reference to a drum kit (unpitched percussion), or none
    Id tuning;              // reference to a tablature tuning (fretted), or none
    std::vector<Id> staves; // children, ordered, at least one (SPEC-001-INV-005)
    friend bool operator==(const InstrumentData&, const InstrumentData&) = default;
};

// ---------------------------------------------------------------------------
// Staves, staff types and clefs (SPEC-001-R-019 to R-021, R-023)
// ---------------------------------------------------------------------------

enum class StaffKind : std::uint8_t { standard, percussion, tablature, slash };

// [confirm] SPEC-001-R-021: the values of "fret-number style" are not listed;
// numbers and letters are provided.
enum class FretNumberStyle : std::uint8_t { numbers, letters };
enum class TabRhythmDisplay : std::uint8_t { none, stems, full };

// A staff type with its type-specific properties (SPEC-001-R-021). The
// percussion staff's drum kit and the tablature staff's tuning are the
// instrument's (SPEC-001-R-015).
// [confirm] SPEC-001-R-021: the standard staff's "notehead set default" is
// stored as a name (empty = style default); its vocabulary is SPEC-03x's.
struct StaffTypeSpec {
    StaffKind kind = StaffKind::standard;
    std::string notehead_set;                                 // standard
    FretNumberStyle fret_style = FretNumberStyle::numbers;    // tablature
    TabRhythmDisplay rhythm_display = TabRhythmDisplay::none; // tablature
    bool show_tab_clef = true;                                // tablature
    friend bool operator==(const StaffTypeSpec&, const StaffTypeSpec&) = default;
};

// The allowed line counts of each staff type (SPEC-001-INV-005).
// standard 1-5 (default 5), percussion 1-5 (default 5), slash 1-5 (default
// 5); tablature: equal to the instrument's tuning's string count.
// [confirm] SPEC-001-R-019/R-021/INV-005: only the percussion range (1-5) is
// given; the standard and slash ranges and the tablature rule are assumed.
struct LineCountRange {
    std::int64_t min = 1;
    std::int64_t max = 5;
};
LineCountRange line_count_range(StaffKind kind) noexcept;

// Clef kinds (SPEC-001-R-023).
enum class ClefKind : std::uint8_t { g, f, c, percussion, tab, none };

// A clef value: kind, the staff line it sits on (1 = bottom line), and
// octave displacement -2..+2 (SPEC-001-R-023).
// [confirm] SPEC-001-R-023: line numbering is not specified; lines are
// counted from 1 at the bottom (treble G clef on line 2, bass F on line 4,
// alto C on line 3), and a line from 1 to 5 is accepted.
struct Clef {
    ClefKind kind = ClefKind::g;
    std::int32_t line = 2;
    std::int32_t octave = 0;
    friend constexpr bool operator==(Clef, Clef) noexcept = default;
};

// (object) A staff of an instrument (SPEC-001-R-019, R-020).
// [confirm] SPEC-001-R-019: the default size factor is stored as an exact
// positive rational (e.g. 4/5).
// [confirm] SPEC-001-R-019/R-023: clef changes, with their applies-to flag,
// live in the per-flow staff timeline (task T-M01-06c); the initial clef here
// has no applies-to flag.
struct StaffData {
    StaffTypeSpec type;
    std::int64_t line_count = 5;
    Clef initial_clef;
    Id mirror_source; // a mirror staff presents this staff's content (SPEC-001-R-020)
    Rational size_factor = Rational::integer(1);
    friend bool operator==(const StaffData&, const StaffData&) = default;
};

// ---------------------------------------------------------------------------
// Flows and instrument changes (SPEC-001-R-009 to R-012, R-016)
// ---------------------------------------------------------------------------

// An anchor (bar ID, offset in the bar, grace slot) (SPEC-001-R-038). Bars
// are task T-M01-06c's: here only the reference type is defined.
// [confirm] SPEC-001-R-038/INV-013: whether the bar exists and the offset
// lies in it is checked once the bar map exists (T-M01-06c); this task checks
// offset >= 0 and grace slot <= 0 only.
struct Anchor {
    Id bar;
    Rational offset;
    std::int32_t grace_slot = 0;
    friend constexpr bool operator==(Anchor, Anchor) noexcept = default;
};

// (object) An instrument change: from `position` on, `instrument` is the
// player's active instrument in this flow (SPEC-001-R-016).
struct InstrumentChangeData {
    Id player; // reference to a player
    Anchor position;
    Id instrument; // reference to an instrument of that player
    friend bool operator==(const InstrumentChangeData&, const InstrumentChangeData&) = default;
};

// (object) A flow (SPEC-001-R-010). This task stores its header and the
// players taking part and owns the instrument-change records; the bar map,
// meter and key maps, tempo, structure, staff timelines, spanners and the
// Jubelle-specific records are later tasks' (T-M01-06c and after).
// [confirm] SPEC-001-R-009: the flow number is stored as an optional
// integer >= 0.
struct FlowData {
    std::optional<std::string> title;
    std::optional<std::string> subtitle;
    std::optional<std::int64_t> number;
    std::vector<Id> players;            // references: the players taking part, sorted by ID
    std::vector<Id> instrument_changes; // children; per player in list order
    // T-M01-06c (SPEC-001-R-010, R-028, R-033; section 4.1):
    std::vector<Id> bars;            // children: the bar map, in order
    std::vector<Id> meter_changes;   // children: global meter changes, any order
    std::vector<Id> staff_timelines; // children: per-staff timelines, any order
    // T-M01-06d (SPEC-001-R-010; section 4.1 "SystemAttachments",
    // "Spanners[]"):
    std::vector<Id> system_attachments; // children: system-position attachments, any order
    std::vector<Id> spanners;           // children: spanners, any order
    // T-M01-06e (SPEC-001-R-010 "the key maps, the tempo map, recorded
    // tempo, swing map, structure objects"): each any order, except the
    // tempo track (at most one).
    std::vector<Id> markers;         // children: navigation markers (R-092)
    std::vector<Id> jumps;           // children: jumps (R-093)
    std::vector<Id> tempo_marks;     // children: tempo marks (R-097)
    std::vector<Id> tempo_tracks;    // children: the recorded tempo track (R-101), at most one
    std::vector<Id> swing_changes;   // children: positional swing changes (R-105)
    std::vector<Id> swing_overrides; // children: per-instrument swing overrides (R-105)
    std::vector<Id> swing_markings;  // children: swing markings (R-107)
    std::vector<Id> key_changes;     // children: the global key map (R-109)
    // T-M01-06g (SPEC-001-R-131, R-141, R-149): linked-passage groups (in
    // order), timeline markers and generation records (any order).
    std::vector<Id> link_groups;        // children: linked-passage groups
    std::vector<Id> timeline_markers;   // children: custom timeline markers
    std::vector<Id> generation_records; // children: Big Band Harmony records
    friend bool operator==(const FlowData&, const FlowData&) = default;
};

// ---------------------------------------------------------------------------
// Drum kits (SPEC-001-R-025, R-026)
// ---------------------------------------------------------------------------

enum class StemExportCategoryKind : std::uint8_t {
    kick,
    snare,
    closed_hi_hat,
    open_hi_hat,
    hi_hat_pedal,
    high_tom,
    mid_tom,
    floor_tom,
    ride_cymbal,
    crash_cymbal,
    tambourine,
    other_percussion,
    user_defined
};

// A stem-export category: one of the built-in ones, or a user-defined one
// with its name (SPEC-001-R-025).
struct StemExportCategory {
    StemExportCategoryKind kind = StemExportCategoryKind::other_percussion;
    std::string user_name; // non-empty exactly for user_defined
    friend bool operator==(const StemExportCategory&, const StemExportCategory&) = default;
};

enum class StemDirection : std::uint8_t { up, down };

// (object) A drum kit: an ordered list of components (SPEC-001-R-025).
struct DrumKitData {
    std::vector<Id> components; // children, ordered
    friend bool operator==(const DrumKitData&, const DrumKitData&) = default;
};

// (object) One component of a drum kit (SPEC-001-R-025).
// notehead is a SMuFL glyph name; midi_note is the default playback key, a
// 0-based MIDI note number 0-127; shortcut is an optional single letter A-Z.
// [confirm] SPEC-001-R-025: the entry shortcut is stored upper-case.
struct DrumComponentData {
    std::string name;
    std::string short_name;
    StemExportCategory category;
    std::int64_t staff_position = 0; // staff step
    std::string notehead = "noteheadBlack";
    StemDirection stem = StemDirection::up;
    std::int64_t default_voice = 1; // 1-8
    std::int64_t midi_note = 38;
    std::optional<std::string> shortcut;
    std::vector<Id> variants; // children, ordered
    friend bool operator==(const DrumComponentData&, const DrumComponentData&) = default;
};

// (object) A named variant of a component, with its own notehead or
// articulation and playback key (SPEC-001-R-026).
struct DrumVariantData {
    std::string name;
    std::string notehead = "noteheadBlack";  // SMuFL glyph name
    std::optional<std::string> articulation; // SMuFL glyph name
    std::int64_t midi_note = 38;
    friend bool operator==(const DrumVariantData&, const DrumVariantData&) = default;
};

// ---------------------------------------------------------------------------
// Tablature tunings (SPEC-001-R-027)
// ---------------------------------------------------------------------------

// One string: its open concert pitch and the fret at which it starts (0 for
// a full-length string; e.g. 5 for a banjo's short fifth string).
struct TuningString {
    SpelledPitch pitch;
    std::int64_t first_fret = 0;
    friend bool operator==(const TuningString&, const TuningString&) = default;
};

// (object) A tablature tuning (SPEC-001-R-027): strings from highest to
// lowest pitch, the number of frets and an optional capo fret.
// [confirm] SPEC-001-R-027: the limits are not specified; 1-16 strings,
// 1-36 frets, a capo at fret 1 to the fret count and first frets from 0 to
// the fret count are accepted. The string order (highest to lowest) is not
// checked, because re-entrant tunings exist.
struct TuningData {
    std::vector<TuningString> strings;
    std::int64_t frets = 24;
    std::optional<std::int64_t> capo;
    friend bool operator==(const TuningData&, const TuningData&) = default;
};

} // namespace jubelle::model

// T-M01-06c: the time objects (bars, meters, staff timelines, clef changes)
// and the content objects (cells, voices, events, tuplets, tremolos, grace
// groups, notes), which use Anchor and Clef above.
#define JUBELLE_MODEL_ORGANISATION_TYPES 1
#include "jubelle/model/event_data.h"
#include "jubelle/model/time_data.h"
// T-M01-06d: attachments (section 5.8) and spanners (section 5.9).
#include "jubelle/model/attachment_data.h"
// T-M01-06e: structure and navigation (section 5.10), tempo and swing
// (5.11), key signatures (5.12) and the libraries; before spanner_data.h,
// whose SpannerContent lists their spanner kinds.
#include "jubelle/model/key_data.h"
#include "jubelle/model/structure_data.h"
#include "jubelle/model/tempo_data.h"
#include "jubelle/model/spanner_data.h"
// T-M01-06f: layouts (section 5.13) and condensing data (5.14), which use
// TextRun, Anchor and the organisation enumerations above.
#include "jubelle/model/condensing_data.h"
#include "jubelle/model/layout_data.h"
// T-M01-06g: the Jubelle-specific records (section 5.15), which use
// LayoutScope, ArticulationOverrideBlock, ImportOption and Anchor.
#include "jubelle/model/jubelle_data.h"

namespace jubelle::model {

// ---------------------------------------------------------------------------
// Objects
// ---------------------------------------------------------------------------

// The kinds of object of this task. The order is part of the canonical dump.
enum class ObjectKind : std::uint8_t {
    player,
    player_group,
    instrument,
    staff,
    flow,
    instrument_change,
    drum_kit,
    drum_component,
    drum_variant,
    tuning,
    import_record,
    // T-M01-06c: time (SPEC-001 section 5.6, R-023) and content (5.7).
    bar,
    meter_change,
    staff_timeline,
    clef_change,
    local_meter_change,
    cell,
    voice,
    event,
    tuplet,
    tremolo,
    grace_group,
    note,
    // T-M01-06d: attachments (SPEC-001 section 5.8) and spanners (5.9).
    attachment,
    spanner,
    // T-M01-06e: structure (SPEC-001 section 5.10), tempo and swing (5.11),
    // keys (5.12), the libraries (R-073, R-078, R-215) and playback
    // settings (R-006).
    marker,
    jump,
    tempo_mark,
    tempo_track,
    tempo_take,
    tempo_point,
    swing_feel,
    swing_change,
    swing_override,
    swing_marking,
    playback_settings,
    key_change,
    local_key_change,
    text_style,
    chord_convention,
    technique,
    // T-M01-06f: layouts (SPEC-001 section 5.13) and condensing data (5.14).
    layout,
    layout_mark,
    staff_override,
    element_override,
    frame,
    frame_item,
    condensing_settings,
    condensing_group,
    condensing_change,
    // T-M01-06g: the Jubelle-specific records (SPEC-001 section 5.15).
    link_group,
    link_passage,
    link_follower,
    timeline_marker,
    dismissal,
    style,
    engraving_rule,
    applied_style,
    generation_record,
    playback_setup,
    stem_export,
    articulation_playback,
};
// The number of organisation kinds (T-M01-06b, player to import_record).
inline constexpr std::size_t object_kind_count = 11;
// The number of all kinds, the time and content kinds of T-M01-06c included.
inline constexpr std::size_t all_object_kind_count = static_cast<std::size_t>(ObjectKind::note) + 1;
// The number of every kind, the attachments and spanners of T-M01-06d
// included. (all_object_kind_count keeps its T-M01-06c value, the kinds up
// to `note`, because the tests of T-M01-06c use it as that bound.)
inline constexpr std::size_t model_object_kind_count =
    static_cast<std::size_t>(ObjectKind::spanner) + 1;
// The number of every kind, those of T-M01-06e included (structure, tempo,
// swing, keys, libraries, playback settings). model_object_kind_count keeps
// its T-M01-06d value, because the tests of T-M01-06d check it.
inline constexpr std::size_t structure_object_kind_count =
    static_cast<std::size_t>(ObjectKind::technique) + 1;
// The number of every kind, the layouts and condensing data of T-M01-06f
// included. structure_object_kind_count keeps its T-M01-06e value, because
// the tests of T-M01-06e check it.
inline constexpr std::size_t layout_object_kind_count =
    static_cast<std::size_t>(ObjectKind::condensing_change) + 1;
// The number of every kind, the Jubelle-specific records of T-M01-06g
// included. layout_object_kind_count keeps its T-M01-06f value, because the
// tests of T-M01-06f check it.
inline constexpr std::size_t jubelle_object_kind_count =
    static_cast<std::size_t>(ObjectKind::articulation_playback) + 1;

using ObjectData = std::variant<PlayerData, PlayerGroupData, InstrumentData, StaffData, FlowData,
                                InstrumentChangeData, DrumKitData, DrumComponentData,
                                DrumVariantData, TuningData, ImportRecordData, BarData,
                                MeterChangeData, StaffTimelineData, ClefChangeData,
                                LocalMeterChangeData, CellData, VoiceData, EventData, TupletData,
                                TremoloData, GraceGroupData, NoteData,
                                // T-M01-06d.
                                AttachmentData, SpannerData,
                                // T-M01-06e.
                                MarkerData, JumpData, TempoMarkData, TempoTrackData,
                                TempoTakeData, TempoPointData, SwingFeelData, SwingChangeData,
                                SwingOverrideData, SwingMarkingData, PlaybackSettingsData,
                                KeyChangeData, LocalKeyChangeData, TextStyleData,
                                ChordConventionData, TechniqueData,
                                // T-M01-06f.
                                LayoutData, LayoutMarkData, StaffOverrideData,
                                ElementOverrideData, FrameData, FrameItemData,
                                CondensingSettingsData, CondensingGroupData,
                                CondensingChangeData,
                                // T-M01-06g: one alternative for its twelve kinds
                                // (jubelle_data.h).
                                JubelleData>;

// The kind of an object's data. T-M01-06g: the data of its kinds is held
// by the one alternative JubelleData, whose inner index is added.
inline ObjectKind kind_of(const ObjectData& data) noexcept {
    if (const auto* j = std::get_if<JubelleData>(&data)) {
        return static_cast<ObjectKind>(data.index() + j->content().index());
    }
    return static_cast<ObjectKind>(data.index());
}

// T-M01-06g: the data of a T-M01-06g kind inside ObjectData, or nullptr.
template <class T>
const T* jubelle_if(const ObjectData& data) noexcept {
    const auto* j = std::get_if<JubelleData>(&data);
    return j != nullptr ? std::get_if<T>(&j->content()) : nullptr;
}
template <class T>
T* jubelle_if(ObjectData& data) noexcept {
    auto* j = std::get_if<JubelleData>(&data);
    return j != nullptr ? std::get_if<T>(&j->mutable_content()) : nullptr;
}
// The data of a T-M01-06g kind; the object must be of that kind.
template <class T>
const T& jubelle_get(const ObjectData& data) {
    return std::get<T>(std::get<JubelleData>(data).content());
}

// The owned child lists. Each slot belongs to one owner kind (or the Score
// root) and holds children of one kind.
enum class Slot : std::uint8_t {
    score_players,
    score_player_groups,
    score_flows,
    score_drum_kits,
    score_tunings,
    score_import_records,
    player_instruments,
    group_subgroups,
    instrument_staves,
    flow_instrument_changes,
    kit_components,
    component_variants,
    // T-M01-06c.
    flow_bars,
    flow_meter_changes,
    flow_staff_timelines,
    timeline_clef_changes,
    timeline_local_meters,
    timeline_cells,
    cell_voices,
    voice_items,  // events, tuplets and two-note tremolos
    tuplet_items, // events, tuplets and two-note tremolos
    tremolo_items,
    event_notes,
    event_grace_groups,
    grace_events,
    // T-M01-06d: the hosts of attachments (SPEC-001-R-063) and the spanners.
    note_attachments,     // note-level attachments
    event_attachments,    // event-level attachments
    timeline_attachments, // staff-position attachments
    flow_attachments,     // system-position attachments
    flow_spanners,
    spanner_cells, // the cells of an ossia (SPEC-001-R-088)
    // T-M01-06e: the Score's library and settings slots (root slots, after
    // the six of T-M01-06b), and the flow's and timeline's new lists.
    score_swing_feels,
    score_text_styles,
    score_chord_conventions,
    score_techniques,
    score_playback_settings,
    flow_markers,
    flow_jumps,
    flow_tempo_marks,
    flow_tempo_tracks,
    flow_swing_changes,
    flow_swing_overrides,
    flow_swing_markings,
    flow_key_changes,
    timeline_local_keys,
    track_takes,
    take_points,
    // T-M01-06f: the Score's layouts (a root slot, after the eleven of
    // T-M01-06b and T-M01-06e) and the layout's and frame's lists.
    score_layouts,
    layout_marks,
    layout_staff_overrides,
    layout_element_overrides,
    layout_frames,
    frame_items,
    layout_condensing_settings,
    layout_condensing_groups,
    layout_condensing_changes,
    // T-M01-06g: the flow's linked-passage groups, timeline markers and
    // generation records; the group's leader and followers and the
    // follower's passage; the Score's dismissals, style, engraving rules,
    // applied-style records, playback setups, stem-export setups and
    // articulation-playback levels (root slots after score_layouts); the
    // layout's style overrides.
    flow_link_groups,
    link_group_leader,
    link_group_followers,
    link_follower_passage,
    flow_timeline_markers,
    flow_generation_records,
    score_dismissals,
    score_style,
    score_engraving_rules,
    score_applied_styles,
    score_playback_setups,
    score_stem_exports,
    score_articulation_playback,
    layout_style,
};
inline constexpr std::size_t slot_count = static_cast<std::size_t>(Slot::layout_style) + 1;

// Whether a slot belongs to the Score root (owner ID 0) or to an object.
bool slot_is_root(Slot slot) noexcept;
// The index of a root slot in the Score's root child lists (0 to
// root_slot_count - 1, jubelle/model/score.h): the six root slots of
// T-M01-06b keep their enumeration values as indices; the library and
// settings slots of T-M01-06e follow, then (T-M01-06f) score_layouts at
// index 11 (score_root_slot_count, score.h), then (T-M01-06g) the seven
// root slots from score_dismissals at indices 12 to 18
// (jubelle_root_slot_count, score.h). Meaningless for other slots.
// T-M01-06e.
std::size_t root_slot_index(Slot slot) noexcept;
// The kind of owner of an object slot (meaningless for root slots).
ObjectKind slot_owner_kind(Slot slot) noexcept;
// The kind of the children a slot holds (for the item slots, voice_items and
// tuplet_items: event, the first of the kinds they accept).
ObjectKind slot_child_kind(Slot slot) noexcept;
// Whether a slot may hold a child of this kind: the slot's child kind, and
// for the item slots also tuplets and two-note tremolos (SPEC-001 section 4,
// "Item": an event or a container holding items). T-M01-06c.
bool slot_accepts(Slot slot, ObjectKind kind) noexcept;
const char* slot_name(Slot slot) noexcept;
const char* object_kind_name(ObjectKind kind) noexcept;

// An object in the score's object table: its ID, its owner (parent ID, 0 for
// the Score root, and the slot) and its data. Every object except the Score
// has exactly one owner (SPEC-001-R-159, INV-002).
struct Object {
    Id id;
    Id parent; // Id() = the Score
    Slot slot = Slot::score_players;
    ObjectData data;

    ObjectKind kind() const noexcept { return kind_of(data); }
    // T-M01-13: the same typed access as ObjectRef's (below), so that code
    // reads an Object value and a stored object alike.
    template <class T>
    const T* get_if() const noexcept;
    template <class T>
    T* get_if() noexcept;
    template <class T>
    const T& get() const;
    template <class T>
    T& get();
    template <class T>
    bool holds() const noexcept {
        return get_if<T>() != nullptr;
    }
    template <class F>
    decltype(auto) visit(F&& f) const {
        return std::visit(std::forward<F>(f), data);
    }
    Object to_object() const { return *this; }
    friend bool operator==(const Object&, const Object&) = default;
};

// ---------------------------------------------------------------------------
// Typed read access to object data (T-M01-13; SPEC-001-R-190, SPEC-900 PB-113)
// ---------------------------------------------------------------------------
//
// The object table (jubelle/model/score.h) stores each object at the size of
// its own kind's data, not as an ObjectData value (whose size is that of the
// largest kind). DataRef and ObjectRef read that storage, and equally an
// ObjectData or Object value held elsewhere, without copying it.

namespace detail {
template <class T, class V>
struct variant_index;
template <class T, class... U>
struct variant_index<T, std::variant<U...>> {
    static constexpr std::size_t value = [] {
        constexpr bool same[] = {std::is_same_v<T, U>...};
        for (std::size_t i = 0; i < sizeof...(U); ++i) {
            if (same[i]) {
                return i;
            }
        }
        return sizeof...(U);
    }();
};
// The ObjectData alternative index of a data type (variant_size for none).
template <class T>
inline constexpr std::size_t data_index = variant_index<T, ObjectData>::value;
inline constexpr std::size_t jubelle_data_index = data_index<JubelleData>;
[[noreturn]] void bad_data_access();
} // namespace detail

// A read-only reference to one object's data: which ObjectData alternative it
// is, and where that alternative lives. Valid while the storage it refers to
// lives (a Score value or an ObjectData value). Converts implicitly from
// const ObjectData&.
class DataRef {
public:
    DataRef() noexcept = default;
    DataRef(const ObjectData& data) noexcept // NOLINT: implicit by design
        : ptr_(std::visit([](const auto& x) -> const void* { return &x; }, data)),
          index_(static_cast<std::uint8_t>(data.index())) {}
    DataRef(std::size_t index, const void* ptr) noexcept
        : ptr_(ptr), index_(static_cast<std::uint8_t>(index)) {}

    bool valid() const noexcept { return ptr_ != nullptr; }
    // The ObjectData alternative index.
    std::size_t index() const noexcept { return index_; }
    ObjectKind kind() const noexcept {
        if (index_ == detail::jubelle_data_index) {
            return static_cast<ObjectKind>(
                index_ + static_cast<const JubelleData*>(ptr_)->content().index());
        }
        return static_cast<ObjectKind>(index_);
    }
    // The data as T (an ObjectData alternative, or the data type of a
    // T-M01-06g kind held by JubelleData), or nullptr.
    template <class T>
    const T* get_if() const noexcept {
        if constexpr (detail::data_index<T> < std::variant_size_v<ObjectData>) {
            return index_ == detail::data_index<T> ? static_cast<const T*>(ptr_) : nullptr;
        } else {
            static_assert(is_jubelle_kind_data<T>, "not an object data type");
            return index_ == detail::jubelle_data_index
                       ? std::get_if<T>(&static_cast<const JubelleData*>(ptr_)->content())
                       : nullptr;
        }
    }
    // The data as T; std::bad_variant_access if it is not.
    template <class T>
    const T& get() const {
        const T* p = get_if<T>();
        if (p == nullptr) {
            detail::bad_data_access();
        }
        return *p;
    }
    template <class T>
    bool holds() const noexcept {
        return get_if<T>() != nullptr;
    }
    // Calls f(const A&) with the ObjectData alternative A it holds (as
    // std::visit on an ObjectData would).
    template <class F>
    decltype(auto) visit(F&& f) const {
        return visit_impl(f, std::make_index_sequence<std::variant_size_v<ObjectData>>{});
    }
    // A copy as an ObjectData value.
    ObjectData to_data() const;
    // Where the data is stored (identity, not value).
    const void* address() const noexcept { return ptr_; }

    // Equality of the data (not of the storage).
    friend bool operator==(const DataRef& a, const DataRef& b);

private:
    template <class F, std::size_t... I>
    decltype(auto) visit_impl(F& f, std::index_sequence<I...>) const {
        using R = std::invoke_result_t<F&, const std::variant_alternative_t<0, ObjectData>&>;
        using Fn = R (*)(F&, const void*);
        static constexpr Fn visit_alternative_fns[] = {[](F& g, const void* p) -> R {
            return std::invoke(g, *static_cast<const std::variant_alternative_t<I, ObjectData>*>(p));
        }...};
        return visit_alternative_fns[index_](f, ptr_);
    }

    const void* ptr_ = nullptr;
    std::uint8_t index_ = 0;
};

// Calls f with the alternative a DataRef or an ObjectData holds: one
// spelling for code that reads either (std::visit for ObjectData and any
// other std::variant).
template <class F>
decltype(auto) visit_data(F&& f, const DataRef& data) {
    return data.visit(std::forward<F>(f));
}
namespace detail {
template <class V>
struct is_std_variant : std::false_type {};
template <class... T>
struct is_std_variant<std::variant<T...>> : std::true_type {};
} // namespace detail
// T-M01-13: an alternative held out of line (Boxed, boxed.h) is passed
// unboxed, so callers see the data types themselves.
template <class F, class V>
    requires detail::is_std_variant<std::remove_cvref_t<V>>::value
decltype(auto) visit_data(F&& f, V&& data) {
    return std::visit(
        [&f](auto&& x) -> decltype(auto) {
            return std::invoke(f, unbox_forward(std::forward<decltype(x)>(x)));
        },
        std::forward<V>(data));
}
// get_if on a DataRef or an ObjectData (std::get_if for ObjectData).
template <class T>
const T* data_if(const DataRef& data) noexcept {
    return data.get_if<T>();
}
template <class T>
const T* data_if(const ObjectData& data) noexcept {
    return std::get_if<T>(&data);
}
template <class T>
T* data_if(ObjectData& data) noexcept {
    return std::get_if<T>(&data);
}

// The kind of the data (as kind_of on an ObjectData).
inline ObjectKind kind_of(const DataRef& data) noexcept { return data.kind(); }
// T-M01-06g data through a DataRef (as jubelle_if / jubelle_get).
template <class T>
const T* jubelle_if(const DataRef& data) noexcept {
    return data.get_if<T>();
}
template <class T>
const T& jubelle_get(const DataRef& data) {
    return data.get<T>();
}

// A read-only reference to an object: its ID, owner and slot, and a DataRef
// to its data. What Score::find returns (empty when there is no such object)
// and what Score::for_each_object passes; also made from an Object value
// (then valid while that value lives). Behaves like a pointer to a const
// object: `ref->id`, `ref->get<NoteData>()`, `if (ref)`, `ref == nullptr`.
class ObjectRef {
public:
    Id id;
    Id parent; // Id() = the Score
    Slot slot = Slot::score_players;
    DataRef data;

    ObjectRef() noexcept = default;
    ObjectRef(std::nullptr_t) noexcept {} // NOLINT: implicit by design
    ObjectRef(const Object& object) noexcept // NOLINT: implicit by design
        : id(object.id), parent(object.parent), slot(object.slot), data(object.data) {}
    ObjectRef(Id id_, Id parent_, Slot slot_, DataRef data_) noexcept
        : id(id_), parent(parent_), slot(slot_), data(data_) {}

    explicit operator bool() const noexcept { return data.valid(); }
    const ObjectRef* operator->() const noexcept { return this; }
    const ObjectRef& operator*() const noexcept { return *this; }

    ObjectKind kind() const noexcept { return data.kind(); }
    template <class T>
    const T* get_if() const noexcept {
        return data.get_if<T>();
    }
    template <class T>
    const T& get() const {
        return data.get<T>();
    }
    template <class T>
    bool holds() const noexcept {
        return data.holds<T>();
    }
    template <class F>
    decltype(auto) visit(F&& f) const {
        return data.visit(std::forward<F>(f));
    }
    // A copy as an Object value.
    Object to_object() const { return Object{id, parent, slot, data.to_data()}; }
    // True when both refer to the same stored data (the same node of the
    // object table, or the same Object value), not merely equal data.
    bool same_storage(const ObjectRef& other) const noexcept {
        return data.address() == other.data.address();
    }

    // Value equality (as Object's), and emptiness.
    friend bool operator==(const ObjectRef& a, const ObjectRef& b) {
        if (!a || !b) {
            return !a && !b;
        }
        return a.id == b.id && a.parent == b.parent && a.slot == b.slot && a.data == b.data;
    }
    friend bool operator==(const ObjectRef& a, std::nullptr_t) noexcept { return !a; }
};

template <class T>
const T* Object::get_if() const noexcept {
    return DataRef(data).get_if<T>();
}
template <class T>
T* Object::get_if() noexcept {
    if constexpr (detail::data_index<T> < std::variant_size_v<ObjectData>) {
        return std::get_if<T>(&data);
    } else {
        return jubelle_if<T>(data);
    }
}
template <class T>
const T& Object::get() const {
    return DataRef(data).get<T>();
}
template <class T>
T& Object::get() {
    T* p = get_if<T>();
    if (p == nullptr) {
        detail::bad_data_access();
    }
    return *p;
}

// The child list of `data` for `slot`, or nullptr if the slot is not one of
// the data's kind.
const std::vector<Id>* children_of(const ObjectData& data, Slot slot) noexcept;
std::vector<Id>* children_of(ObjectData& data, Slot slot) noexcept;
const std::vector<Id>* children_of(const DataRef& data, Slot slot) noexcept; // T-M01-13

// The slots an object kind owns (empty span for kinds without children).
std::span<const Slot> slots_of(ObjectKind kind) noexcept;

// Checks the values of one object's data that do not involve other objects
// (value ranges, text forms; the per-kind rules documented above). Invariants
// that involve other objects or the document (SPEC-001 section 7) are the
// validator's (jubelle/model/validate.h). model.E-PRECONDITION on failure.
[[nodiscard]] core::Result<void> check_object_values(const ObjectData& data) noexcept;
[[nodiscard]] core::Result<void> check_metadata_values(const ScoreMetadata& metadata,
                                                       const ProjectMetadata& project) noexcept;

} // namespace jubelle::model
