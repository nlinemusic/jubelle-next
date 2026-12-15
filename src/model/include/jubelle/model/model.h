// Jubelle's immutable score-model value types (SPEC-001 v0.5).
// This first slice covers the score hierarchy and the musical primitives
// owned by T-M01-06. Mutations and invariant validation are implemented in
// the model operations layer; stored time and pitch remain exact core values.
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/persistent_vector.h"
#include "jubelle/core/rational.h"
#include "jubelle/core/time.h"

#include <cstdint>
#include <string>

namespace jubelle::model {

using jubelle::core::Id;
using jubelle::core::PersistentVector;
using jubelle::core::Rational;

enum class PitchLetter : std::uint8_t { C, D, E, F, G, A, B };

struct SpelledPitch {
    PitchLetter letter = PitchLetter::C;
    Rational alteration{}; // semitones; -3 through +3
    std::int32_t octave = 4;
    friend bool operator==(const SpelledPitch&, const SpelledPitch&) noexcept = default;
};

struct SpelledInterval {
    std::int32_t diatonic_steps = 0;
    Rational semitones{};
    friend bool operator==(const SpelledInterval&, const SpelledInterval&) noexcept = default;
};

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

struct Bar {
    Id id;
    Rational actual_duration = Rational::integer(1);
    bool irregular = false;
    bool counts_for_numbering = true;
    std::uint32_t numbering_restart = 0;
    std::string display_number_override;
    bool section_start = false;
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
    std::uint32_t percussion_component = 0;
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
    friend bool operator==(const Staff&, const Staff&) = default;
};

struct Instrument {
    Id id;
    std::string catalogue_type;
    std::string full_name;
    std::string short_name;
    SpelledInterval written_to_concert;
    bool keep_octave_in_concert_pitch = true;
    bool no_key_signature = false;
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
    PersistentVector<Cell> cells;
    friend bool operator==(const Flow&, const Flow&) = default;
};

struct Score {
    Id document_id;
    std::uint32_t schema_version = 1;
    core::IdAllocator id_allocator;
    ScoreMetadata metadata;
    ProjectMetadata project;
    PersistentVector<Player> players;
    PersistentVector<Flow> flows;
    friend bool operator==(const Score&, const Score&) = default;
};

// Kept for the build-system smoke test until its test is replaced by model
// behaviour tests.
const char* library_name() noexcept;

} // namespace jubelle::model
