// jubelle_model: the properties of the Score root and of the organisation
// objects, as the `Set` primitive addresses them (SPEC-001-R-168: "change one
// scalar or value-typed property (including references)").
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/organisation.h"

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace jubelle::model {

class Score;

// Every settable property. A property belongs to one object kind, or to the
// Score root (addressed with Id()). The child lists are not properties: they
// change through Create, Delete and Move.
enum class Property : std::uint8_t {
    // Score root: metadata (SPEC-001-R-007) and project metadata (R-008).
    score_title,
    score_subtitle,
    score_composer,
    score_arranger,
    score_lyricist,
    score_orchestrator,
    score_copyright,
    score_publisher,
    score_opus,
    score_work_number,
    score_dedication,
    score_instructions,
    score_creation_date,
    score_custom_fields,
    project_composition_name,
    project_tags,
    project_category_hint,
    // Player (R-013).
    player_name_full,
    player_name_short,
    player_number,
    player_kind,
    player_family_hint,
    // Player group (R-014).
    group_name,
    group_members,
    group_bracket,
    group_join_barlines,
    // Instrument (R-015).
    instrument_type_id,
    instrument_family,
    instrument_name_full,
    instrument_name_short,
    instrument_change_name,
    instrument_transposition,
    instrument_keep_octave_in_concert,
    instrument_ranges,
    instrument_key_signature_policy,
    instrument_drum_kit,
    instrument_tuning,
    // Staff (R-019 to R-021).
    staff_type,
    staff_line_count,
    staff_initial_clef,
    staff_mirror_source,
    staff_size_factor,
    // Flow (R-009, R-010).
    flow_title,
    flow_subtitle,
    flow_number,
    flow_players,
    // Instrument change (R-016).
    change_player,
    change_position,
    change_instrument,
    // Drum component (R-025).
    component_name,
    component_short_name,
    component_category,
    component_staff_position,
    component_notehead,
    component_stem,
    component_default_voice,
    component_midi_note,
    component_shortcut,
    // Drum variant (R-026).
    variant_name,
    variant_notehead,
    variant_articulation,
    variant_midi_note,
    // Tuning (R-027).
    tuning_strings,
    tuning_frets,
    tuning_capo,
    // Import record (R-220).
    import_source,
    import_options,
    import_app_version,
    import_date,
};
inline constexpr std::size_t property_count = static_cast<std::size_t>(Property::import_date) + 1;

// A property value. Enumerations travel as their own types; references as Id
// (Id() = none); reference lists as std::vector<Id>.
using PropertyValue =
    std::variant<bool, std::int64_t, std::optional<std::int64_t>, std::string,
                 std::optional<std::string>, Rational, Id, std::vector<Id>, SpelledInterval,
                 std::optional<InstrumentRanges>, Clef, StaffTypeSpec, Anchor, StemExportCategory,
                 std::vector<std::string>, std::vector<CustomField>, std::vector<TuningString>,
                 std::vector<ImportOption>, PlayerKind, std::optional<InstrumentFamily>,
                 InstrumentFamily, BracketHint, KeySignaturePolicy, StemDirection,
                 ImportSourceKind>;

struct PropertyInfo {
    Property property;
    bool on_root;     // a property of the Score root
    ObjectKind owner; // the object kind (meaningless when on_root)
    std::size_t type; // PropertyValue alternative index
    const char* name;
};
const PropertyInfo& property_info(Property property) noexcept;

// The current value of a property. model.E-PRECONDITION if the object does
// not exist or the property is not one of its kind's (Id() for root ones).
[[nodiscard]] core::Result<PropertyValue> get_property(const Score& score, Id id,
                                                       Property property) noexcept;

// Writes value into a copy of the data (no checks beyond the value's type;
// false if the property is not of this data's kind or the type differs).
bool write_property(ObjectData& data, Property property, const PropertyValue& value);
bool write_root_property(ScoreMetadata& metadata, ProjectMetadata& project, Property property,
                         const PropertyValue& value);

} // namespace jubelle::model
