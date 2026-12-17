// jubelle_model (T-M01-06g): property access for the Jubelle-specific
// records (SPEC-001 section 5.15), used by the Set primitive's property table
// through with_extended_field (events/fields_internal.h). Internal header,
// not installed.
#pragma once

#include "jubelle/model/organisation.h"
#include "jubelle/model/property.h"

#include <type_traits>

namespace jubelle::model::detail {

// The data types of the T-M01-06g kinds.
template <class D>
inline constexpr bool is_jubelle_data =
    std::is_same_v<D, LinkGroupData> ||
    std::is_same_v<D, LinkPassageData> ||
    std::is_same_v<D, LinkFollowerData> ||
    std::is_same_v<D, TimelineMarkerData> ||
    std::is_same_v<D, DismissalData> ||
    std::is_same_v<D, StyleData> ||
    std::is_same_v<D, EngravingRuleData> ||
    std::is_same_v<D, AppliedStyleData> ||
    std::is_same_v<D, GenerationRecordData> ||
    std::is_same_v<D, PlaybackSetupData> ||
    std::is_same_v<D, StemExportData> ||
    std::is_same_v<D, ArticulationPlaybackData>;

// Calls f(field&) for the field `p` names if `d` holds it; returns whether
// it did.
template <class T, class F>
bool with_jubelle_field(T& d, Property p, F&& f) {
    using D = std::remove_cvref_t<T>;
#define JM_JFIELD(property, member)                                                                \
    case Property::property:                                                                       \
        f(d.member);                                                                               \
        return true
    if constexpr (std::is_same_v<D, LinkGroupData>) {
        switch (p) {
            JM_JFIELD(link_group_categories, categories);
            JM_JFIELD(link_group_restored_from, restored_from);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, LinkPassageData>) {
        switch (p) {
            JM_JFIELD(link_passage_staff, staff);
            JM_JFIELD(link_passage_voices, voices);
            JM_JFIELD(link_passage_start, start);
            JM_JFIELD(link_passage_end, end);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, LinkFollowerData>) {
        switch (p) {
            JM_JFIELD(link_follower_categories, categories);
            JM_JFIELD(link_follower_pitch, pitch);
            JM_JFIELD(link_follower_correspondence, correspondence);
            JM_JFIELD(link_follower_own_marks, own_marks);
            JM_JFIELD(link_follower_guessed_notes, guessed_notes);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TimelineMarkerData>) {
        switch (p) {
            JM_JFIELD(timeline_marker_name, name);
            JM_JFIELD(timeline_marker_position, position);
            JM_JFIELD(timeline_marker_colour, colour);
            JM_JFIELD(timeline_marker_comment, comment);
            JM_JFIELD(timeline_marker_created, created);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, DismissalData>) {
        switch (p) {
            JM_JFIELD(dismissal_check, check);
            JM_JFIELD(dismissal_check_version, check_version);
            JM_JFIELD(dismissal_elements, elements);
            JM_JFIELD(dismissal_position, position);
            JM_JFIELD(dismissal_kind, kind);
            JM_JFIELD(dismissal_fingerprint, fingerprint);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, StyleData>) {
        switch (p) {
            JM_JFIELD(style_settings, settings);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, EngravingRuleData>) {
        switch (p) {
            JM_JFIELD(rule_scope, scope);
            JM_JFIELD(rule_target, target);
            JM_JFIELD(rule_setting, setting);
            JM_JFIELD(rule_value, value);
            JM_JFIELD(rule_enabled, enabled);
            JM_JFIELD(rule_layouts, layouts);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, AppliedStyleData>) {
        switch (p) {
            JM_JFIELD(applied_style_kind, kind);
            JM_JFIELD(applied_style_name, name);
            JM_JFIELD(applied_style_library_id, library_id);
            JM_JFIELD(applied_style_version, version);
            JM_JFIELD(applied_style_date, date);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, GenerationRecordData>) {
        switch (p) {
            JM_JFIELD(generation_technique, technique);
            JM_JFIELD(generation_options, options);
            JM_JFIELD(generation_melody, melody);
            JM_JFIELD(generation_targets, targets);
            JM_JFIELD(generation_chord_sources, chord_sources);
            JM_JFIELD(generation_rule_set_version, rule_set_version);
            JM_JFIELD(generation_created, created);
            JM_JFIELD(generation_report, report);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, PlaybackSetupData>) {
        switch (p) {
            JM_JFIELD(playback_setup_instrument, instrument);
            JM_JFIELD(playback_setup_source, source);
            JM_JFIELD(playback_setup_plugin_state, plugin_state);
            JM_JFIELD(playback_setup_mixer, mixer);
            JM_JFIELD(playback_setup_trim, trim);
            JM_JFIELD(playback_setup_bend_range, bend_range);
            JM_JFIELD(playback_setup_keyswitch_map, keyswitch_map);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, StemExportData>) {
        switch (p) {
            JM_JFIELD(stem_export_instrument, instrument);
            JM_JFIELD(stem_export_groups, groups);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, ArticulationPlaybackData>) {
        switch (p) {
            JM_JFIELD(articulation_playback_instrument, instrument);
            JM_JFIELD(articulation_playback_blocks, blocks);
            JM_JFIELD(articulation_playback_dynamic_levels, dynamic_levels);
            JM_JFIELD(articulation_playback_dynamic_trim, dynamic_trim);
        default:
            return false;
        }
    } else {
        (void)p;
        (void)f;
        return false;
    }
#undef JM_JFIELD
}

} // namespace jubelle::model::detail
