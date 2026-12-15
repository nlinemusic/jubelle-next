// jubelle_model: property table and access for the Set primitive
// (SPEC-001-R-168).
#include "jubelle/model/property.h"

#include "errors.h"
#include "jubelle/model/score.h"

#include <array>
#include <type_traits>

namespace jubelle::model {

namespace {

template <class T>
constexpr std::size_t type_index() {
    return []<std::size_t... I>(std::index_sequence<I...>) {
        std::size_t result = std::variant_size_v<PropertyValue>;
        ((std::is_same_v<std::variant_alternative_t<I, PropertyValue>, T> ? (result = I) : 0), ...);
        return result;
    }(std::make_index_sequence<std::variant_size_v<PropertyValue>>{});
}

using OptString = std::optional<std::string>;
using OptInt = std::optional<std::int64_t>;

// Root properties have no owner kind; the field holds an unused value.
constexpr ObjectKind R = ObjectKind::player;

constexpr std::array<PropertyInfo, property_count> table = {{
    {Property::score_title, true, R, type_index<OptString>(), "score.title"},
    {Property::score_subtitle, true, R, type_index<OptString>(), "score.subtitle"},
    {Property::score_composer, true, R, type_index<OptString>(), "score.composer"},
    {Property::score_arranger, true, R, type_index<OptString>(), "score.arranger"},
    {Property::score_lyricist, true, R, type_index<OptString>(), "score.lyricist"},
    {Property::score_orchestrator, true, R, type_index<OptString>(), "score.orchestrator"},
    {Property::score_copyright, true, R, type_index<OptString>(), "score.copyright"},
    {Property::score_publisher, true, R, type_index<OptString>(), "score.publisher"},
    {Property::score_opus, true, R, type_index<OptString>(), "score.opus"},
    {Property::score_work_number, true, R, type_index<OptString>(), "score.work_number"},
    {Property::score_dedication, true, R, type_index<OptString>(), "score.dedication"},
    {Property::score_instructions, true, R, type_index<OptString>(), "score.instructions"},
    {Property::score_creation_date, true, R, type_index<OptString>(), "score.creation_date"},
    {Property::score_custom_fields, true, R, type_index<std::vector<CustomField>>(),
     "score.custom_fields"},
    {Property::project_composition_name, true, R, type_index<OptString>(),
     "project.composition_name"},
    {Property::project_tags, true, R, type_index<std::vector<std::string>>(), "project.tags"},
    {Property::project_category_hint, true, R, type_index<OptString>(), "project.category_hint"},
    {Property::player_name_full, false, ObjectKind::player, type_index<std::string>(),
     "player.name_full"},
    {Property::player_name_short, false, ObjectKind::player, type_index<std::string>(),
     "player.name_short"},
    {Property::player_number, false, ObjectKind::player, type_index<OptInt>(), "player.number"},
    {Property::player_kind, false, ObjectKind::player, type_index<PlayerKind>(), "player.kind"},
    {Property::player_family_hint, false, ObjectKind::player,
     type_index<std::optional<InstrumentFamily>>(), "player.family_hint"},
    {Property::group_name, false, ObjectKind::player_group, type_index<std::string>(),
     "group.name"},
    {Property::group_members, false, ObjectKind::player_group, type_index<std::vector<Id>>(),
     "group.members"},
    {Property::group_bracket, false, ObjectKind::player_group, type_index<BracketHint>(),
     "group.bracket"},
    {Property::group_join_barlines, false, ObjectKind::player_group, type_index<bool>(),
     "group.join_barlines"},
    {Property::instrument_type_id, false, ObjectKind::instrument, type_index<std::string>(),
     "instrument.type_id"},
    {Property::instrument_family, false, ObjectKind::instrument, type_index<InstrumentFamily>(),
     "instrument.family"},
    {Property::instrument_name_full, false, ObjectKind::instrument, type_index<std::string>(),
     "instrument.name_full"},
    {Property::instrument_name_short, false, ObjectKind::instrument, type_index<std::string>(),
     "instrument.name_short"},
    {Property::instrument_change_name, false, ObjectKind::instrument, type_index<OptString>(),
     "instrument.change_name"},
    {Property::instrument_transposition, false, ObjectKind::instrument,
     type_index<SpelledInterval>(), "instrument.transposition"},
    {Property::instrument_keep_octave_in_concert, false, ObjectKind::instrument, type_index<bool>(),
     "instrument.keep_octave_in_concert"},
    {Property::instrument_ranges, false, ObjectKind::instrument,
     type_index<std::optional<InstrumentRanges>>(), "instrument.ranges"},
    {Property::instrument_key_signature_policy, false, ObjectKind::instrument,
     type_index<KeySignaturePolicy>(), "instrument.key_signature_policy"},
    {Property::instrument_drum_kit, false, ObjectKind::instrument, type_index<Id>(),
     "instrument.drum_kit"},
    {Property::instrument_tuning, false, ObjectKind::instrument, type_index<Id>(),
     "instrument.tuning"},
    {Property::staff_type, false, ObjectKind::staff, type_index<StaffTypeSpec>(), "staff.type"},
    {Property::staff_line_count, false, ObjectKind::staff, type_index<std::int64_t>(),
     "staff.line_count"},
    {Property::staff_initial_clef, false, ObjectKind::staff, type_index<Clef>(),
     "staff.initial_clef"},
    {Property::staff_mirror_source, false, ObjectKind::staff, type_index<Id>(),
     "staff.mirror_source"},
    {Property::staff_size_factor, false, ObjectKind::staff, type_index<Rational>(),
     "staff.size_factor"},
    {Property::flow_title, false, ObjectKind::flow, type_index<OptString>(), "flow.title"},
    {Property::flow_subtitle, false, ObjectKind::flow, type_index<OptString>(), "flow.subtitle"},
    {Property::flow_number, false, ObjectKind::flow, type_index<OptInt>(), "flow.number"},
    {Property::flow_players, false, ObjectKind::flow, type_index<std::vector<Id>>(),
     "flow.players"},
    {Property::change_player, false, ObjectKind::instrument_change, type_index<Id>(),
     "instrument_change.player"},
    {Property::change_position, false, ObjectKind::instrument_change, type_index<Anchor>(),
     "instrument_change.position"},
    {Property::change_instrument, false, ObjectKind::instrument_change, type_index<Id>(),
     "instrument_change.instrument"},
    {Property::component_name, false, ObjectKind::drum_component, type_index<std::string>(),
     "component.name"},
    {Property::component_short_name, false, ObjectKind::drum_component, type_index<std::string>(),
     "component.short_name"},
    {Property::component_category, false, ObjectKind::drum_component,
     type_index<StemExportCategory>(), "component.category"},
    {Property::component_staff_position, false, ObjectKind::drum_component,
     type_index<std::int64_t>(), "component.staff_position"},
    {Property::component_notehead, false, ObjectKind::drum_component, type_index<std::string>(),
     "component.notehead"},
    {Property::component_stem, false, ObjectKind::drum_component, type_index<StemDirection>(),
     "component.stem"},
    {Property::component_default_voice, false, ObjectKind::drum_component,
     type_index<std::int64_t>(), "component.default_voice"},
    {Property::component_midi_note, false, ObjectKind::drum_component, type_index<std::int64_t>(),
     "component.midi_note"},
    {Property::component_shortcut, false, ObjectKind::drum_component, type_index<OptString>(),
     "component.shortcut"},
    {Property::variant_name, false, ObjectKind::drum_variant, type_index<std::string>(),
     "variant.name"},
    {Property::variant_notehead, false, ObjectKind::drum_variant, type_index<std::string>(),
     "variant.notehead"},
    {Property::variant_articulation, false, ObjectKind::drum_variant, type_index<OptString>(),
     "variant.articulation"},
    {Property::variant_midi_note, false, ObjectKind::drum_variant, type_index<std::int64_t>(),
     "variant.midi_note"},
    {Property::tuning_strings, false, ObjectKind::tuning, type_index<std::vector<TuningString>>(),
     "tuning.strings"},
    {Property::tuning_frets, false, ObjectKind::tuning, type_index<std::int64_t>(), "tuning.frets"},
    {Property::tuning_capo, false, ObjectKind::tuning, type_index<OptInt>(), "tuning.capo"},
    {Property::import_source, false, ObjectKind::import_record, type_index<ImportSourceKind>(),
     "import.source"},
    {Property::import_options, false, ObjectKind::import_record,
     type_index<std::vector<ImportOption>>(), "import.options"},
    {Property::import_app_version, false, ObjectKind::import_record, type_index<std::string>(),
     "import.app_version"},
    {Property::import_date, false, ObjectKind::import_record, type_index<std::string>(),
     "import.date"},
}};

constexpr bool table_in_order() {
    for (std::size_t i = 0; i < table.size(); ++i) {
        if (static_cast<std::size_t>(table[i].property) != i ||
            table[i].type >= std::variant_size_v<PropertyValue>) {
            return false;
        }
    }
    return true;
}
static_assert(table_in_order(), "property table must list every property in order");

// Visits the field a property names, as a reference, if the data is of the
// property's kind. f(field&) returns void.
template <class Data, class F>
bool with_field(Data& data, Property p, F&& f) {
    return std::visit(
        [&](auto& d) -> bool {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, PlayerData>) {
                switch (p) {
                case Property::player_name_full:
                    f(d.name_full);
                    return true;
                case Property::player_name_short:
                    f(d.name_short);
                    return true;
                case Property::player_number:
                    f(d.number);
                    return true;
                case Property::player_kind:
                    f(d.kind);
                    return true;
                case Property::player_family_hint:
                    f(d.family_hint);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, PlayerGroupData>) {
                switch (p) {
                case Property::group_name:
                    f(d.name);
                    return true;
                case Property::group_members:
                    f(d.members);
                    return true;
                case Property::group_bracket:
                    f(d.bracket);
                    return true;
                case Property::group_join_barlines:
                    f(d.join_barlines);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, InstrumentData>) {
                switch (p) {
                case Property::instrument_type_id:
                    f(d.type_id);
                    return true;
                case Property::instrument_family:
                    f(d.family);
                    return true;
                case Property::instrument_name_full:
                    f(d.name_full);
                    return true;
                case Property::instrument_name_short:
                    f(d.name_short);
                    return true;
                case Property::instrument_change_name:
                    f(d.change_name);
                    return true;
                case Property::instrument_transposition:
                    f(d.transposition);
                    return true;
                case Property::instrument_keep_octave_in_concert:
                    f(d.keep_octave_in_concert);
                    return true;
                case Property::instrument_ranges:
                    f(d.ranges);
                    return true;
                case Property::instrument_key_signature_policy:
                    f(d.key_signature_policy);
                    return true;
                case Property::instrument_drum_kit:
                    f(d.drum_kit);
                    return true;
                case Property::instrument_tuning:
                    f(d.tuning);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, StaffData>) {
                switch (p) {
                case Property::staff_type:
                    f(d.type);
                    return true;
                case Property::staff_line_count:
                    f(d.line_count);
                    return true;
                case Property::staff_initial_clef:
                    f(d.initial_clef);
                    return true;
                case Property::staff_mirror_source:
                    f(d.mirror_source);
                    return true;
                case Property::staff_size_factor:
                    f(d.size_factor);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, FlowData>) {
                switch (p) {
                case Property::flow_title:
                    f(d.title);
                    return true;
                case Property::flow_subtitle:
                    f(d.subtitle);
                    return true;
                case Property::flow_number:
                    f(d.number);
                    return true;
                case Property::flow_players:
                    f(d.players);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, InstrumentChangeData>) {
                switch (p) {
                case Property::change_player:
                    f(d.player);
                    return true;
                case Property::change_position:
                    f(d.position);
                    return true;
                case Property::change_instrument:
                    f(d.instrument);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, DrumComponentData>) {
                switch (p) {
                case Property::component_name:
                    f(d.name);
                    return true;
                case Property::component_short_name:
                    f(d.short_name);
                    return true;
                case Property::component_category:
                    f(d.category);
                    return true;
                case Property::component_staff_position:
                    f(d.staff_position);
                    return true;
                case Property::component_notehead:
                    f(d.notehead);
                    return true;
                case Property::component_stem:
                    f(d.stem);
                    return true;
                case Property::component_default_voice:
                    f(d.default_voice);
                    return true;
                case Property::component_midi_note:
                    f(d.midi_note);
                    return true;
                case Property::component_shortcut:
                    f(d.shortcut);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, DrumVariantData>) {
                switch (p) {
                case Property::variant_name:
                    f(d.name);
                    return true;
                case Property::variant_notehead:
                    f(d.notehead);
                    return true;
                case Property::variant_articulation:
                    f(d.articulation);
                    return true;
                case Property::variant_midi_note:
                    f(d.midi_note);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, TuningData>) {
                switch (p) {
                case Property::tuning_strings:
                    f(d.strings);
                    return true;
                case Property::tuning_frets:
                    f(d.frets);
                    return true;
                case Property::tuning_capo:
                    f(d.capo);
                    return true;
                default:
                    return false;
                }
            } else if constexpr (std::is_same_v<T, ImportRecordData>) {
                switch (p) {
                case Property::import_source:
                    f(d.source);
                    return true;
                case Property::import_options:
                    f(d.options);
                    return true;
                case Property::import_app_version:
                    f(d.app_version);
                    return true;
                case Property::import_date:
                    f(d.date);
                    return true;
                default:
                    return false;
                }
            } else {
                return false; // drum kits have no settable properties
            }
        },
        data);
}

template <class Meta, class Project, class F>
bool with_root_field(Meta& m, Project& pr, Property p, F&& f) {
    switch (p) {
    case Property::score_title:
        f(m.title);
        return true;
    case Property::score_subtitle:
        f(m.subtitle);
        return true;
    case Property::score_composer:
        f(m.composer);
        return true;
    case Property::score_arranger:
        f(m.arranger);
        return true;
    case Property::score_lyricist:
        f(m.lyricist);
        return true;
    case Property::score_orchestrator:
        f(m.orchestrator);
        return true;
    case Property::score_copyright:
        f(m.copyright);
        return true;
    case Property::score_publisher:
        f(m.publisher);
        return true;
    case Property::score_opus:
        f(m.opus);
        return true;
    case Property::score_work_number:
        f(m.work_number);
        return true;
    case Property::score_dedication:
        f(m.dedication);
        return true;
    case Property::score_instructions:
        f(m.instructions);
        return true;
    case Property::score_creation_date:
        f(m.creation_date);
        return true;
    case Property::score_custom_fields:
        f(m.custom_fields);
        return true;
    case Property::project_composition_name:
        f(pr.composition_name);
        return true;
    case Property::project_tags:
        f(pr.tags);
        return true;
    case Property::project_category_hint:
        f(pr.category_hint);
        return true;
    default:
        return false;
    }
}

template <class V>
bool assign_from(V& field, const PropertyValue& value) {
    if (const V* v = std::get_if<V>(&value)) {
        field = *v;
        return true;
    }
    return false;
}

} // namespace

const PropertyInfo& property_info(Property property) noexcept {
    return table[static_cast<std::size_t>(property)];
}

core::Result<PropertyValue> get_property(const Score& score, Id id, Property property) noexcept {
    if (static_cast<std::size_t>(property) >= property_count) {
        return core::fail(detail::precondition("get_property"));
    }
    return detail::guarded<core::Result<PropertyValue>>(
        "get_property", [&]() -> core::Result<PropertyValue> {
            std::optional<PropertyValue> out;
            auto take = [&out](const auto& field) {
                out.emplace(std::in_place_type<std::remove_cvref_t<decltype(field)>>, field);
            };
            if (!id.is_valid()) {
                with_root_field(score.metadata(), score.project(), property, take);
            } else if (const Object* o = score.find(id)) {
                with_field(o->data, property, take);
            }
            if (!out) {
                return core::fail(detail::precondition_at("get_property", id));
            }
            return std::move(*out);
        });
}

bool write_property(ObjectData& data, Property property, const PropertyValue& value) {
    bool ok = false;
    const bool found =
        with_field(data, property, [&](auto& field) { ok = assign_from(field, value); });
    return found && ok;
}

bool write_root_property(ScoreMetadata& metadata, ProjectMetadata& project, Property property,
                         const PropertyValue& value) {
    bool ok = false;
    const bool found = with_root_field(metadata, project, property,
                                       [&](auto& field) { ok = assign_from(field, value); });
    return found && ok;
}

} // namespace jubelle::model
