// Jubelle's immutable score-model value types (SPEC-001 v0.5).
// This first slice covers the score hierarchy and the musical primitives
// owned by T-M01-06. Mutations and invariant validation are implemented in
// the model operations layer; stored time and pitch remain exact core values.
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/persistent_vector.h"
#include "jubelle/core/rational.h"
#include "jubelle/core/time.h"
#include "jubelle/model/pitch.h"

#include <cstdint>
#include <string>

namespace jubelle::model {

using jubelle::core::Id;
using jubelle::core::PersistentVector;
using jubelle::core::Position;
using jubelle::core::Rational;

enum class PlayerKind : std::uint8_t { individual, section, percussion_multi };
enum class StaffKind : std::uint8_t { standard, percussion, tablature, slash };
enum class ClefKind : std::uint8_t { treble, bass, alto, tenor, percussion, tab, none };
enum class BarlineKind : std::uint8_t {
    single, double_line, final, dashed, dotted, short_line, tick, heavy, heavy_heavy, none
};
enum class EventKind : std::uint8_t { chord, rest, space };
enum class PitchKind : std::uint8_t { pitched, unpitched, slash };
enum class StemDirection : std::uint8_t { automatic, up, down };
enum class BeamMode : std::uint8_t {
    automatic, begin, continue_beam, break_all, break_to_level, none
};
enum class TablatureRhythmDisplay : std::uint8_t { none, stems, full };

struct CustomField {
    std::string name;
    std::string value;
    friend bool operator==(const CustomField&, const CustomField&) = default;
};

struct ScoreMetadata {
    std::string title;
    std::string subtitle;
    std::string composer;
    std::string arranger;
    std::string lyricist;
    std::string orchestrator_transcriber;
    std::string copyright;
    std::string publisher;
    std::string catalogue_number;
    std::string work_number;
    std::string dedication;
    std::string instructions;
    PersistentVector<CustomField> custom_fields;
    std::string creation_date;
    std::string last_modified_date;
    std::string last_saved_application_version;
    friend bool operator==(const ScoreMetadata&, const ScoreMetadata&) = default;
};

struct ProjectMetadata {
    std::string composition_name;
    PersistentVector<std::string> tags;
    std::string category_hint;
    friend bool operator==(const ProjectMetadata&, const ProjectMetadata&) = default;
};

enum class MeterDisplayStyle : std::uint8_t {
    numeric, common_time, cut_time, numerator_only, hidden, custom_glyphs
};

struct MeterGroup {
    PersistentVector<std::uint32_t> numerators;
    std::uint32_t denominator = 4;
    friend bool operator==(const MeterGroup&, const MeterGroup&) = default;
};

struct Meter {
    PersistentVector<MeterGroup> groups;
    PersistentVector<Rational> beat_grouping;
    MeterDisplayStyle display_style = MeterDisplayStyle::numeric;
    PersistentVector<std::string> custom_glyphs;
    bool open = false;
    friend bool operator==(const Meter&, const Meter&) = default;
};

struct MeterChange {
    Id bar_id;
    Meter meter;
    friend bool operator==(const MeterChange&, const MeterChange&) = default;
};

struct DocumentId {
    std::uint64_t high = 0;
    std::uint64_t low = 0;
    [[nodiscard]] constexpr bool is_valid() const noexcept { return high != 0 || low != 0; }
    friend constexpr bool operator==(DocumentId, DocumentId) noexcept = default;
};

struct Bar {
    Id id;
    Rational actual_duration = Rational::integer(1);
    bool irregular = false;
    bool counts_for_numbering = true;
    std::uint32_t numbering_restart = 0;
    std::string display_number_override;
    bool section_start = false;
    BarlineKind start_barline = BarlineKind::single;
    BarlineKind end_barline = BarlineKind::single;
    friend bool operator==(const Bar&, const Bar&) = default;
};

struct Note {
    Id id;
    PitchKind pitch_kind = PitchKind::pitched;
    SpelledPitch concert_pitch;
    bool has_written_spelling_override = false;
    SpelledPitch written_spelling_override;
    Rational tuning_offset_cents{};
    Id percussion_component;
    std::string percussion_variant;
    std::string notehead_glyph;
    friend bool operator==(const Note&, const Note&) = default;
};

struct Event {
    Id id;
    EventKind kind = EventKind::rest;
    core::NotatedValue notated_value = core::NotatedValue::make(core::BaseValue::quarter, 0).value();
    PersistentVector<Note> notes;
    bool is_bar_rest = false;
    bool visible = true;
    bool cue_size = false;
    StemDirection stem_direction = StemDirection::automatic;
    BeamMode beam_mode = BeamMode::automatic;
    std::int32_t staff_shift = 0;
    bool irregular_notation = false;
    Rational explicit_logical_duration{};
    friend bool operator==(const Event&, const Event&) = default;
};

struct Voice {
    std::uint8_t number = 1;
    StemDirection default_stem_direction = StemDirection::automatic;
    PersistentVector<Event> items;
    friend bool operator==(const Voice&, const Voice&) = default;
};

struct Cell {
    Id staff_id;
    Id bar_id;
    PersistentVector<Voice> voices;
    friend bool operator==(const Cell&, const Cell&) = default;
};

struct Staff {
    Id id;
    StaffKind kind = StaffKind::standard;
    std::uint8_t line_count = 5;
    ClefKind initial_clef = ClefKind::treble;
    bool mirror = false;
    Id mirror_source_staff;
    Rational default_size_factor = Rational::integer(1);
    std::string fret_number_style = "numeric";
    TablatureRhythmDisplay tablature_rhythm_display = TablatureRhythmDisplay::full;
    bool show_tab_clef = true;
    friend bool operator==(const Staff&, const Staff&) = default;
};

struct Instrument {
    Id id;
    std::string catalogue_type;
    std::string full_name;
    std::string short_name;
    std::string instrument_change_name;
    SpelledInterval written_to_concert;
    bool keep_octave_in_concert_pitch = true;
    bool no_key_signature = false;
    bool has_professional_range_override = false;
    SpelledPitch professional_range_low;
    SpelledPitch professional_range_high;
    bool has_comfortable_range_override = false;
    SpelledPitch comfortable_range_low;
    SpelledPitch comfortable_range_high;
    Id drum_kit_id;
    Id tablature_tuning_id;
    PersistentVector<Staff> staves;
    friend bool operator==(const Instrument&, const Instrument&) = default;
};

struct Player {
    Id id;
    std::string full_name;
    std::string short_name;
    std::uint32_t same_name_number = 0;
    PlayerKind kind = PlayerKind::individual;
    std::string family_grouping_hint;
    PersistentVector<Instrument> instruments;
    friend bool operator==(const Player&, const Player&) = default;
};

struct FlowHeader {
    std::string title;
    std::string subtitle;
    std::uint32_t number = 0;
    friend bool operator==(const FlowHeader&, const FlowHeader&) = default;
};

struct Flow {
    Id id;
    FlowHeader header;
    PersistentVector<Id> participating_players;
    PersistentVector<Bar> bars;
    PersistentVector<MeterChange> meter_map;
    PersistentVector<Cell> cells;
    friend bool operator==(const Flow&, const Flow&) = default;
};

struct DrumKitComponentVariant {
    std::string name;
    std::string notehead_glyph;
    std::string articulation;
    std::uint8_t midi_note_number = 0;
    friend bool operator==(const DrumKitComponentVariant&, const DrumKitComponentVariant&) = default;
};

struct DrumKitComponent {
    Id id;
    std::string name;
    std::string short_name;
    std::string stem_export_category;
    std::int32_t staff_step = 0;
    std::string default_notehead_glyph;
    StemDirection default_stem_direction = StemDirection::automatic;
    std::uint8_t default_voice = 1;
    std::uint8_t midi_note_number = 0;
    std::string entry_shortcut;
    PersistentVector<DrumKitComponentVariant> variants;
    friend bool operator==(const DrumKitComponent&, const DrumKitComponent&) = default;
};

struct DrumKit {
    Id id;
    std::string name;
    PersistentVector<DrumKitComponent> components;
    friend bool operator==(const DrumKit&, const DrumKit&) = default;
};

struct TablatureString {
    SpelledPitch open_concert_pitch;
    std::int32_t first_fret_offset = 0;
    friend bool operator==(const TablatureString&, const TablatureString&) = default;
};

struct TablatureTuning {
    Id id;
    std::string name;
    PersistentVector<TablatureString> strings;
    std::uint16_t fret_count = 24;
    bool has_capo = false;
    std::uint16_t capo_fret = 0;
    friend bool operator==(const TablatureTuning&, const TablatureTuning&) = default;
};

struct Score {
    DocumentId document_id;
    std::uint32_t schema_version = 1;
    core::IdAllocator id_allocator;
    ScoreMetadata metadata;
    ProjectMetadata project;
    PersistentVector<Player> players;
    PersistentVector<DrumKit> drum_kits;
    PersistentVector<TablatureTuning> tablature_tunings;
    PersistentVector<Flow> flows;
    friend bool operator==(const Score&, const Score&) = default;
};

// Kept for the build-system smoke test until its test is replaced by model
// behaviour tests.
const char* library_name() noexcept;

} // namespace jubelle::model
