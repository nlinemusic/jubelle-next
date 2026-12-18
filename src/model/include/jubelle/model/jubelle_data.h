// jubelle_model (T-M01-06g): the stored data of the Jubelle-specific records
// (SPEC-001 section 5.15): linked-passage groups (R-131 to R-133, refined by
// SPEC-141 section 6), articulation-playback levels (R-134 to R-139),
// timeline markers (R-141), proofread dismissals (R-142), the style and the
// layout style overrides (R-143, R-144, R-154, R-112), the last-resolved font
// records (R-219), engraving rules (R-145), applied-style records (R-146),
// Big Band Harmony generation records (R-149), playback setups (R-152) and
// stem-export setups (R-153).
//
// Included by jubelle/model/organisation.h after the layout data; not meant
// to be included on its own. Field names are our own (SPEC-001 section 5:
// "names are illustrative").
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead"
#endif

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

namespace jubelle::model {

// ---------------------------------------------------------------------------
// Linked passages (SPEC-001-R-131 to R-133; SPEC-141-R-03 to R-13)
// ---------------------------------------------------------------------------

// The sync categories (SPEC-141 section 4) and, for own marks only, the
// `pitch` category (SPEC-141-R-13). A set is a bit mask of these values.
enum class SyncCategory : std::uint8_t {
    rhythm = 1,
    durations = 2,
    articulations = 4,
    dynamics = 8,
    markings = 16,
    pitch = 32,
};
struct CategorySet {
    std::uint8_t bits = 0;
    bool has(SyncCategory c) const noexcept {
        return (bits & static_cast<std::uint8_t>(c)) != 0;
    }
    // "All": the five sync categories (SPEC-141 section 4).
    static constexpr CategorySet all() noexcept { return CategorySet{31}; }
    friend constexpr bool operator==(CategorySet, CategorySet) noexcept = default;
};
// The bits a group's or follower's set may hold (the five), and those an own
// mark may hold (the five and pitch).
inline constexpr std::uint8_t sync_category_bits = 31;
inline constexpr std::uint8_t own_mark_category_bits = 63;

// (object) A linked-passage group (SPEC-001-R-131, SPEC-141-R-03), owned by
// its flow (slot flow_link_groups): the group's default sync categories
// (any subset of the five), the optional ID of the group a Cut removed and
// this group restores (`restored_from`: an ID value, not a reference, since
// that group no longer exists [confirm]), and its children: exactly one
// leader passage (slot link_group_leader) and one or more followers (slot
// link_group_followers, in the order they were added).
struct LinkGroupData {
    CategorySet categories = CategorySet::all();
    Id restored_from;
    std::vector<Id> leader;    // child: exactly one passage
    std::vector<Id> followers; // children: one or more followers
    friend bool operator==(const LinkGroupData&, const LinkGroupData&) = default;
};

// (object) A passage (SPEC-141-R-04): one staff (reference), an ordered,
// non-empty list of distinct voice numbers 1 to 8, and the half-open range
// [start, end) in the normal form of SPEC-141-R-09 (start at grace slot 0
// and never an end-of-bar anchor; end at grace slot 0, an end-of-bar anchor
// when it falls on a barline). Owned by its group (the leader) or by its
// follower; never in the flow's spanner list (SPEC-141-R-06).
struct LinkPassageData {
    Id staff;
    std::vector<std::int64_t> voices{1};
    Anchor start;
    Anchor end;
    friend bool operator==(const LinkPassageData&, const LinkPassageData&) = default;
};

// A follower's pitch relation (SPEC-141-R-11): `own` (stored name
// `independent`, SPEC-001-R-131; the default), a signed spelled interval in
// concert pitch (`sounding_interval`, at most four octaves) or in written
// pitch (`written_interval`), or `scale_steps` n (-21 <= n <= 21, n != 0).
// The unused value stays at its default (unison, 0).
// [confirm] SPEC-141-R-11 bounds only the sounding interval; the written
// interval uses the same four-octave bound.
enum class PitchRelationKind : std::uint8_t {
    independent,
    sounding_interval,
    written_interval,
    scale_steps
};
struct PitchRelation {
    PitchRelationKind kind = PitchRelationKind::independent;
    SpelledInterval interval;
    std::int64_t steps = 0;
    friend bool operator==(const PitchRelation&, const PitchRelation&) = default;
};

// One correspondence entry (SPEC-141-R-05): a leader event and the ordered
// follower events (one or more, distinct) that correspond to it. Entries are
// sorted by leader event, each leader once.
struct CorrespondenceEntry {
    Id leader;
    std::vector<Id> followers;
    friend bool operator==(const CorrespondenceEntry&, const CorrespondenceEntry&) = default;
};

// One own mark (SPEC-141-R-13): a follower element (event, note,
// attachment or spanner) and its protected categories (not empty). Marks
// are sorted by element, each element once.
struct OwnMark {
    Id element;
    CategorySet categories;
    friend bool operator==(const OwnMark&, const OwnMark&) = default;
};

// (object) A follower (SPEC-141-R-05), owned by its group (slot
// link_group_followers): its categories (none = `inherit`, the default;
// else an explicit subset of the five), its pitch relation, correspondence,
// own marks, guessed notes (sorted set of note IDs) and its child passage
// (slot link_follower_passage, exactly one, whose voice list has the
// leader's length).
// [confirm] SPEC-141-R-05 / Q-141-04: the optional `paused` flag is stored
// only if the owner adopts "Pause following"; it has no field.
struct LinkFollowerData {
    std::optional<CategorySet> categories;
    PitchRelation pitch;
    std::vector<CorrespondenceEntry> correspondence;
    std::vector<OwnMark> own_marks;
    std::vector<Id> guessed_notes;
    std::vector<Id> passage; // child: exactly one passage
    friend bool operator==(const LinkFollowerData&, const LinkFollowerData&) = default;
};

// ---------------------------------------------------------------------------
// Articulation-playback levels (SPEC-001-R-134 to R-139)
// ---------------------------------------------------------------------------

// One row of the dynamic level table (SPEC-001-R-139): the dB relative to
// mf of one dynamic for one instrument family.
// [confirm] SPEC-001-R-139: dynamics are named by identifier ("ppp" to
// "fff", "sfz", ...; lower-case ASCII letters, digits, '.', '_', '-'); the
// list belongs to the playback specification. Rows are sorted by (family,
// dynamic), each pair once.
struct DynamicLevel {
    InstrumentFamily family = InstrumentFamily::other;
    std::string dynamic = "mf";
    Rational decibels;
    friend bool operator==(const DynamicLevel&, const DynamicLevel&) = default;
};

// (object) Articulation-playback settings at the instrument or score level
// (SPEC-001-R-134), owned by the Score (root slot
// score_articulation_playback): `instrument` (a reference; none = the score
// level), one override block per articulation kind (as a playback
// passage's, SPEC-001-R-135; sorted by kind, unique), and the dynamic level
// table (score level only) or the instrument's level trim in dB (instrument
// level only) (SPEC-001-R-139). At most one record per level.
struct ArticulationPlaybackData {
    Id instrument;
    std::vector<ArticulationOverrideBlock> blocks;
    std::vector<DynamicLevel> dynamic_levels;
    std::optional<Rational> dynamic_trim;
    friend bool operator==(const ArticulationPlaybackData&, const ArticulationPlaybackData&) =
        default;
};

// ---------------------------------------------------------------------------
// Timeline markers (SPEC-001-R-141)
// ---------------------------------------------------------------------------

// (object) A custom timeline marker, owned by its flow (slot
// flow_timeline_markers): name (not empty), Position, optional colour,
// optional comment and creation date (ISO 8601). Never printed or exported
// as notation; every stored marker is `custom` (rehearsal-mark markers are
// derived and not stored).
struct TimelineMarkerData {
    std::string name = "Marker";
    Anchor position;
    std::optional<Colour> colour;
    std::optional<std::string> comment;
    std::string created = "2026-01-01";
    friend bool operator==(const TimelineMarkerData&, const TimelineMarkerData&) = default;
};

// ---------------------------------------------------------------------------
// Proofread dismissals (SPEC-001-R-142)
// ---------------------------------------------------------------------------

enum class DismissalKind : std::uint8_t { intentional, dismissed };

// (object) A proofread dismissal, owned by the Score (root slot
// score_dismissals): the check's identifier (e.g. "range.professional";
// lower-case ASCII letters, digits, '.', '_', '-'), its version (>= 0), the
// elements the finding was about (references to any element, sorted, at
// least one [confirm]), an optional Position, the kind and the content
// fingerprint (lower-case hexadecimal, not empty [confirm]).
// [confirm] SPEC-001-R-142 / Q-08: a dismissal is stale when the fingerprint
// differs, or when the check's version differs (dismissal_is_stale,
// jubelle/model/jubelle.h).
struct DismissalData {
    std::string check = "check";
    std::int64_t check_version = 1;
    std::vector<Id> elements;
    std::optional<Anchor> position;
    DismissalKind kind = DismissalKind::intentional;
    std::string fingerprint = "0";
    friend bool operator==(const DismissalData&, const DismissalData&) = default;
};

// ---------------------------------------------------------------------------
// Style (SPEC-001-R-143, R-144, R-154; SPEC-030-R-31, R-42) and layout style
// overrides (SPEC-001-R-112)
// ---------------------------------------------------------------------------

// A font reference (SPEC-031-R-08): family name (not empty, stored exactly
// as chosen), optional weight 1-1000, optional italic flag, optional width
// (1-9 [confirm]) and optional named-instance name (not empty).
struct FontReference {
    std::string family = "Font";
    std::optional<std::int64_t> weight;
    std::optional<bool> italic;
    std::optional<std::int64_t> width;
    std::optional<std::string> instance;
    friend bool operator==(const FontReference&, const FontReference&) = default;
};

// A reference from a style value to a score library object: a text style
// (`textStyleRef`, SPEC-030-R-42) or a chord-symbol display convention (the
// score default and per-layout convention, SPEC-001-R-078).
struct LibraryRef {
    Id target;
    friend bool operator==(const LibraryRef&, const LibraryRef&) = default;
};

// The sentinels of `optional<T>` settings (SPEC-030-R-42).
enum class StyleSentinel : std::uint8_t { font, automatic, none };

// A style value in the stored forms of SPEC-030-R-31: bool; int (counts,
// and lengths, ratios and angles in their integer stored forms); text (enum
// value names, glyph names); colour; font reference; library reference; a
// sentinel; integer and text lists.
// [confirm] SPEC-030-R-41/R-42: the registry (types, ranges, defaults per
// setting ID) is not yet in the repository, so the model checks only the
// value's own form, not that it matches the setting's declared type; the
// registry's record types are not stored by this version.
using StyleValue = std::variant<bool, std::int64_t, std::string, Colour, FontReference,
                                LibraryRef, StyleSentinel, std::vector<std::int64_t>,
                                std::vector<std::string>>;

// One setting: its ID (a dotted name: segments of ASCII letters, digits and
// '_', separated by single dots, e.g. "fonts.music", "text.user.solo.size")
// and value.
struct StyleSetting {
    std::string id;
    StyleValue value;
    friend bool operator==(const StyleSetting&, const StyleSetting&) = default;
};
// A style dictionary: settings sorted by ID, each ID once. Only values that
// differ from the built-in defaults need to be stored (SPEC-001-R-143).
using StyleSettings = std::vector<StyleSetting>;

// (object) A style dictionary: the score style (root slot score_style, at
// most one; none = every setting at its built-in default) or a layout's
// style overrides (slot layout_style, at most one per layout). The music
// font is the setting `fonts.music` (SPEC-030-R-46; never replaced by the
// model, SPEC-001-R-144); courtesy-accidental rules are settings
// (SPEC-001-R-154); the score's default chord-symbol convention and a
// layout's convention are the setting `chordSymbols.convention`, a
// LibraryRef to a convention [confirm] (the setting ID is the registry's).
struct StyleData {
    StyleSettings settings;
    friend bool operator==(const StyleData&, const StyleData&) = default;
};

// The setting ID of the chord-symbol display convention [confirm].
inline constexpr std::string_view chord_convention_setting = "chordSymbols.convention";
// The setting ID of the music font (SPEC-030-R-46).
inline constexpr std::string_view music_font_setting = "fonts.music";

// ---------------------------------------------------------------------------
// Last-resolved font records (SPEC-001-R-219, SPEC-031-R-116): save stamps
// ---------------------------------------------------------------------------

enum class FontClassHint : std::uint8_t {
    serif,
    sans,
    script,
    monospace,
    symbol,
    music,
    music_text
};
enum class MusicFontCategory : std::uint8_t { none, engraved, handwritten, jazz };
enum class FontSourceKind : std::uint8_t { bundled, system };

// The face a reference resolved to (SPEC-031-R-116): family and subfamily
// names, PostScript name, version string, the first 16 hexadecimal digits
// of its content hash (lower case), its source, and for music fonts the
// metadata's fontVersion and SMuFL coverage class.
struct ResolvedFace {
    std::string family;
    std::string subfamily;
    std::string postscript_name;
    std::string version;
    std::string content_hash; // 16 lower-case hexadecimal digits
    FontSourceKind source = FontSourceKind::bundled;
    std::optional<std::string> smufl_font_version;
    std::optional<std::string> smufl_coverage;
    friend bool operator==(const ResolvedFace&, const ResolvedFace&) = default;
};

// One last-resolved record: the reference as requested, its roles
// (SPEC-031-R-10; identifiers, sorted, unique, at least one [confirm]), its
// class hint, its music-font category, and the face it resolved to (none =
// missing at that save). The record's content is SPEC-031-R-116's.
struct FontRecord {
    FontReference reference;
    std::vector<std::string> roles;
    FontClassHint class_hint = FontClassHint::serif;
    MusicFontCategory category = MusicFontCategory::none;
    std::optional<ResolvedFace> face;
    friend bool operator==(const FontRecord&, const FontRecord&) = default;
};

// ---------------------------------------------------------------------------
// Engraving rules (SPEC-001-R-145) and applied-style records (R-146)
// ---------------------------------------------------------------------------

// A rule's scope: the whole score, a player group, an instrument family, an
// instrument type (catalogue ID) or one instrument (narrowest).
// [confirm] SPEC-001-R-145 "a player group/family": both are offered, and a
// player group ranks with a family.
enum class RuleScopeKind : std::uint8_t {
    whole_score,
    player_group,
    family,
    instrument_type,
    instrument
};
struct RuleScope {
    RuleScopeKind kind = RuleScopeKind::whole_score;
    Id group;                  // player_group: a reference to a player group
    InstrumentFamily family = InstrumentFamily::other; // family
    std::string instrument_type; // instrument_type: a catalogue ID, not empty
    Id instrument;             // instrument: a reference to an instrument
    friend bool operator==(const RuleScope&, const RuleScope&) = default;
};

// (object) An engraving rule (SPEC-001-R-145), owned by the Score (root
// slot score_engraving_rules, ordered: later wins at equal scope): scope,
// target element kind (an identifier, e.g. "dynamics", "slurs"
// [confirm]: the kinds are the layout specification's), the property (a
// style setting ID, SPEC-030-R-41 item 5), its value, the enabled flag and
// the layout scope (as an attachment's, SPEC-001-R-064; an explicit set
// that becomes empty is kept and applies to no layout).
struct EngravingRuleData {
    RuleScope scope;
    std::string target = "element";
    std::string setting = "setting";
    StyleValue value = false;
    bool enabled = true;
    LayoutScope layouts;
    friend bool operator==(const EngravingRuleData&, const EngravingRuleData&) = default;
};

enum class AppliedStyleKind : std::uint8_t { engraving_preset, house_style, style_file };

// (object) An applied-style record (SPEC-001-R-146), owned by the Score
// (root slot score_applied_styles, oldest first, never pruned): kind, name
// (not empty), the library item's ID (text, not empty), version (text) and
// date applied (ISO 8601).
struct AppliedStyleData {
    AppliedStyleKind kind = AppliedStyleKind::engraving_preset;
    std::string name = "Style";
    std::string library_id = "style";
    std::string version;
    std::string date = "2026-01-01";
    friend bool operator==(const AppliedStyleData&, const AppliedStyleData&) = default;
};

// ---------------------------------------------------------------------------
// Big Band Harmony generation records (SPEC-001-R-149)
// ---------------------------------------------------------------------------

// A staff range: staff (reference) and [start, end) (start before end).
struct GenerationRange {
    Id staff;
    Anchor start;
    Anchor end;
    friend bool operator==(const GenerationRange&, const GenerationRange&) = default;
};

// (object) A generation record, owned by its flow (slot
// flow_generation_records): the technique (identifier, not empty), the
// options chosen (sorted by option ID, unique; the values of an import
// option), the melody passage, the target staves and ranges, the staves
// whose chord symbols were used (references, sorted [confirm]: "chord-symbol
// sources used" is read as source staves), the engine's rule-set version,
// the creation date (ISO 8601) and the report summary.
// [confirm] SPEC-001-R-149: the generation tags on events and chord symbols
// are not yet stored (see the task report: an earlier task's test requires
// EventData::generation_tag to stay refused).
struct GenerationRecordData {
    std::string technique = "technique";
    std::vector<ImportOption> options;
    GenerationRange melody;
    std::vector<GenerationRange> targets;
    std::vector<Id> chord_sources;
    std::string rule_set_version;
    std::string created = "2026-01-01";
    std::string report;
    friend bool operator==(const GenerationRecordData&, const GenerationRecordData&) = default;
};

// ---------------------------------------------------------------------------
// Playback setup (SPEC-001-R-152) and stem-export setup (R-153)
// ---------------------------------------------------------------------------

// The sound source of an instrument: none, a built-in sound (id = its
// sound ID), a SoundFont preset (id = the SoundFont's name; bank 0-16383
// and program 0-127) or a plug-in instance (id = the plug-in's
// identifier). id is not empty unless kind is none.
// [confirm] SPEC-001-R-152: the fields of each source kind are SPEC-06x's.
enum class SoundSourceKind : std::uint8_t { none, builtin, soundfont, plugin };
struct SoundSource {
    SoundSourceKind kind = SoundSourceKind::none;
    std::string id;
    std::optional<std::int64_t> bank;
    std::optional<std::int64_t> program;
    friend bool operator==(const SoundSource&, const SoundSource&) = default;
};

// An opaque plug-in state blob with the plug-in's identifier and version
// (SPEC-001-R-152); the model never interprets the bytes.
struct PluginState {
    std::string plugin;
    std::string version;
    std::vector<std::uint8_t> blob;
    friend bool operator==(const PluginState&, const PluginState&) = default;
};

// A mixer send: the bus identifier (not empty, unique per channel) and its
// level in dB.
struct MixerSend {
    std::string bus;
    Rational level;
    friend bool operator==(const MixerSend&, const MixerSend&) = default;
};
// Mixer channel state (SPEC-001-R-152): volume in dB, pan -1 (left) to +1
// (right), mute, solo, sends (sorted by bus).
struct MixerState {
    Rational volume;
    Rational pan;
    bool mute = false;
    bool solo = false;
    std::vector<MixerSend> sends;
    friend bool operator==(const MixerState&, const MixerState&) = default;
};

// (object) The playback setup of one instrument (SPEC-001-R-152), owned by
// the Score (root slot score_playback_setups; at most one per instrument):
// the instrument (reference; cascade), sound source, plug-in state (only
// for a plug-in source), mixer channel, level trim in dB, pitch-bend range
// in semitones for plug-ins (1-48 [confirm]) and a key-switch map
// reference (an identifier of the user library's map [confirm]).
struct PlaybackSetupData {
    Id instrument;
    SoundSource source;
    std::optional<PluginState> plugin_state;
    MixerState mixer;
    Rational trim;
    std::optional<std::int64_t> bend_range;
    std::optional<std::string> keyswitch_map;
    friend bool operator==(const PlaybackSetupData&, const PlaybackSetupData&) = default;
};

// One export group: a name (not empty, unique in the setup) and drum-kit
// components (references, in order, at least one [confirm]).
struct StemGroup {
    std::string name;
    std::vector<Id> components;
    friend bool operator==(const StemGroup&, const StemGroup&) = default;
};

// (object) The stem-export setup of one percussion instrument
// (SPEC-001-R-153), owned by the Score (root slot score_stem_exports; at
// most one per instrument; the instrument has a drum kit): the ordered
// export groups. Components in no group are exported individually; each
// component is in at most one group and belongs to the instrument's kit
// (SPEC-001-INV-049).
struct StemExportData {
    Id instrument;
    std::vector<StemGroup> groups;
    friend bool operator==(const StemExportData&, const StemExportData&) = default;
};

// ---------------------------------------------------------------------------
// The wrappers held by ObjectData and PropertyValue
// ---------------------------------------------------------------------------

// The data of the twelve T-M01-06g kinds (ObjectKind::link_group to
// ObjectKind::articulation_playback, in this order).
using JubelleContent =
    std::variant<LinkGroupData, LinkPassageData, LinkFollowerData, TimelineMarkerData,
                 DismissalData, StyleData, EngravingRuleData, AppliedStyleData,
                 GenerationRecordData, PlaybackSetupData, StemExportData,
                 ArticulationPlaybackData>;

template <class T, class Variant>
struct variant_holds_type;
template <class T, class... U>
struct variant_holds_type<T, std::variant<U...>>
    : std::bool_constant<(std::is_same_v<T, U> || ...)> {};

// True for the data types of the T-M01-06g kinds.
template <class T>
inline constexpr bool is_jubelle_kind_data = variant_holds_type<T, JubelleContent>::value;

// The one ObjectData alternative holding the data of every T-M01-06g kind
// (kind_of, organisation.h, adds the inner index). A wrapper keeps
// ObjectData's own list of alternatives short: every alternative lengthens
// the name of every instantiation involving ObjectData, which made debug
// builds too large to link in CI. The content is shared, immutable once
// shared, and copied on write (mutable_content), with its copy, comparison
// and destruction compiled once (src/model/jubelle/values.cpp), so other
// translation units copy only a shared pointer. A value: copies compare
// equal by content. Converts implicitly from each data type.
class JubelleData {
public:
    JubelleData(); // a default linked-passage group
    template <class T>
        requires is_jubelle_kind_data<std::remove_cvref_t<T>>
    JubelleData(T&& data) // NOLINT: implicit by design
        : content_(make(JubelleContent(std::forward<T>(data)))) {}
    const JubelleContent& content() const noexcept { return *content_; }
    // The content for writing; copied first if another value shares it.
    JubelleContent& mutable_content();
    friend bool operator==(const JubelleData& a, const JubelleData& b) noexcept;

private:
    static std::shared_ptr<JubelleContent> make(JubelleContent&& content);
    std::shared_ptr<JubelleContent> content_;
};
// The content of const or non-const JubelleData.
inline const JubelleContent& content_of(const JubelleData& d) noexcept { return d.content(); }
inline JubelleContent& content_of(JubelleData& d) { return d.mutable_content(); }

// The property value types of T-M01-06g that are not already values of
// PropertyValue, held by its one alternative JubelleValue for the same
// reason.
using JubelleValueContent =
    std::variant<CategorySet, std::vector<std::int64_t>, std::optional<CategorySet>,
                 PitchRelation, std::vector<CorrespondenceEntry>, std::vector<OwnMark>,
                 DismissalKind, StyleSettings, RuleScope, StyleValue, AppliedStyleKind,
                 GenerationRange, std::vector<GenerationRange>, SoundSource,
                 std::optional<PluginState>, MixerState, std::vector<StemGroup>,
                 std::vector<ArticulationOverrideBlock>, std::vector<DynamicLevel>>;
template <class T>
inline constexpr bool is_jubelle_value_type = variant_holds_type<T, JubelleValueContent>::value;
// Immutable shared content, compiled once like JubelleData's.
class JubelleValue {
public:
    JubelleValue(); // a CategorySet with no category
    template <class T>
        requires is_jubelle_value_type<std::remove_cvref_t<T>>
    JubelleValue(T&& v) // NOLINT: implicit by design
        : value_(make(JubelleValueContent(std::forward<T>(v)))) {}
    const JubelleValueContent& value() const noexcept { return *value_; }
    friend bool operator==(const JubelleValue& a, const JubelleValue& b) noexcept;

private:
    static std::shared_ptr<const JubelleValueContent> make(JubelleValueContent&& content);
    std::shared_ptr<const JubelleValueContent> value_;
};

} // namespace jubelle::model
