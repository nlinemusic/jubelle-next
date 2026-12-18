// jubelle_model (T-M01-06c): property access for the time and content
// objects, used by the Set primitive's property table
// (organisation/property.cpp). Internal header, not installed.
#pragma once

#include "jubelle/model/organisation.h"
#include "jubelle/model/property.h"
#include "../jubelle/fields_internal.h" // T-M01-06g

#include <type_traits>

namespace jubelle::model::detail {

// Calls f(field&) for the field `p` names if `d` (one alternative of
// ObjectData) holds it; returns whether it did. Kinds without settable
// properties (drum kits) and properties of other kinds return false.
template <class T, class F>
bool with_extended_field(T& d, Property p, F&& f) {
    using D = std::remove_cvref_t<T>;
#define JM_FIELD(property, member)                                                                 \
    case Property::property:                                                               \
        f(d.member);                                                                               \
        return true
    if constexpr (std::is_same_v<D, BarData>) {
        switch (p) {
            JM_FIELD(bar_actual_duration, actual_duration);
            JM_FIELD(bar_irregular, irregular);
            JM_FIELD(bar_counts_for_numbering, counts_for_numbering);
            JM_FIELD(bar_numbering_restart, numbering_restart);
            JM_FIELD(bar_display_text, display_text);
            JM_FIELD(bar_section_start, section_start);
            JM_FIELD(bar_section_pause, section_pause);
            JM_FIELD(bar_end_barline, end_barline);
            JM_FIELD(bar_start_barline, start_barline);
            JM_FIELD(bar_start_repeat, start_repeat); // T-M01-06e
            JM_FIELD(bar_end_repeat, end_repeat);     // T-M01-06e
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, MeterChangeData>) {
        switch (p) {
            JM_FIELD(meter_position, position);
            JM_FIELD(meter_value, meter);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, StaffTimelineData>) {
        switch (p) {
            JM_FIELD(timeline_staff, staff);
            JM_FIELD(timeline_independent_barlines, independent_barlines);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, ClefChangeData>) {
        switch (p) {
            JM_FIELD(clef_position, position);
            JM_FIELD(clef_value, clef);
            JM_FIELD(clef_applies_to, applies_to);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, LocalMeterChangeData>) {
        switch (p) {
            JM_FIELD(local_meter_position, position);
            JM_FIELD(local_meter_value, meter);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, CellData>) {
        switch (p) {
            JM_FIELD(cell_bar, bar);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, VoiceData>) {
        switch (p) {
            JM_FIELD(voice_number, number);
            JM_FIELD(voice_stem, stem);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, EventData>) {
        switch (p) {
            JM_FIELD(event_variant, variant);
            JM_FIELD(event_value, value);
            JM_FIELD(event_bar_rest, bar_rest);
            JM_FIELD(event_explicit_duration, explicit_duration);
            JM_FIELD(event_visible, visible);
            JM_FIELD(event_cue, cue);
            JM_FIELD(event_stem, stem);
            JM_FIELD(event_beam, beam);
            JM_FIELD(event_feather, feather);
            JM_FIELD(event_staff_shift, staff_shift);
            JM_FIELD(event_rest_position, rest_position);
            JM_FIELD(event_tremolo, tremolo);
            JM_FIELD(event_colour, colour);
            JM_FIELD(event_generation_tag, generation_tag); // T-M01-06d
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TupletData>) {
        switch (p) {
            JM_FIELD(tuplet_actual, actual);
            JM_FIELD(tuplet_normal, normal);
            JM_FIELD(tuplet_unit, unit);
            JM_FIELD(tuplet_number, number);
            JM_FIELD(tuplet_bracket, bracket);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TremoloData>) {
        switch (p) {
            JM_FIELD(tremolo_strokes, strokes);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, GraceGroupData>) {
        switch (p) {
            JM_FIELD(grace_position, position);
            JM_FIELD(grace_kind, kind);
            JM_FIELD(grace_slur, slur_to_principal);
            JM_FIELD(grace_playback, playback);
            JM_FIELD(grace_playback_duration, playback_duration);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, NoteData>) {
        switch (p) {
            JM_FIELD(note_kind, kind);
            JM_FIELD(note_pitch, pitch);
            JM_FIELD(note_written_override, written_override);
            JM_FIELD(note_tuning_cents, tuning_cents);
            JM_FIELD(note_accidental, accidental);
            JM_FIELD(note_accidental_glyph, accidental_glyph);
            JM_FIELD(note_notehead, notehead);
            JM_FIELD(note_parenthesised, parenthesised);
            JM_FIELD(note_tie_target, tie_target);
            JM_FIELD(note_laissez_vibrer, laissez_vibrer);
            JM_FIELD(note_tie_from_elsewhere, tie_from_elsewhere);
            JM_FIELD(note_string, string_index);
            JM_FIELD(note_visible, visible);
            JM_FIELD(note_cue, cue);
            JM_FIELD(note_colour, colour);
            JM_FIELD(note_velocity, velocity);
            JM_FIELD(note_playback_skip, playback_skip);
            JM_FIELD(note_component, component);
            JM_FIELD(note_variant, variant);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, AttachmentData>) { // T-M01-06d
        switch (p) {
            JM_FIELD(attachment_content, content);
            JM_FIELD(attachment_position, position);
            JM_FIELD(attachment_voice, voice);
            JM_FIELD(attachment_placement, placement);
            JM_FIELD(attachment_visible, visible);
            JM_FIELD(attachment_layout_scope, layout_scope);
            JM_FIELD(attachment_colour, colour);
            JM_FIELD(attachment_playback, playback);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, SpannerData>) { // T-M01-06d
        switch (p) {
            JM_FIELD(spanner_content, content);
            JM_FIELD(spanner_ends, ends);
            JM_FIELD(spanner_scope, scope);
            JM_FIELD(spanner_staff, staff);
            JM_FIELD(spanner_voice, voice);
            JM_FIELD(spanner_placement, placement);
            JM_FIELD(spanner_visible, visible);
            JM_FIELD(spanner_layout_scope, layout_scope);
            JM_FIELD(spanner_colour, colour);
            JM_FIELD(spanner_playback, playback);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, MarkerData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(marker_position, position);
            JM_FIELD(marker_kind, kind);
            JM_FIELD(marker_label, label);
            JM_FIELD(marker_glyph, glyph);
            JM_FIELD(marker_text, text);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, JumpData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(jump_position, position);
            JM_FIELD(jump_kind, kind);
            JM_FIELD(jump_ending, ending);
            JM_FIELD(jump_target, target);
            JM_FIELD(jump_play_until, play_until);
            JM_FIELD(jump_continue_at, continue_at);
            JM_FIELD(jump_play_repeats, play_repeats);
            JM_FIELD(jump_play, play);
            JM_FIELD(jump_text, text);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TempoMarkData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(tempo_position, position);
            JM_FIELD(tempo_bpm, bpm);
            JM_FIELD(tempo_beat_unit, beat_unit);
            JM_FIELD(tempo_text, text);
            JM_FIELD(tempo_display, display);
            JM_FIELD(tempo_parenthesised, parenthesised);
            JM_FIELD(tempo_relative, relative);
            JM_FIELD(tempo_equation, equation);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TempoTrackData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(track_enabled, enabled);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TempoTakeData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(take_start, start);
            JM_FIELD(take_end, end);
            JM_FIELD(take_smoothing, smoothing);
            JM_FIELD(take_source, source);
            JM_FIELD(take_date, date);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TempoPointData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(point_position, position);
            JM_FIELD(point_bpm, bpm);
            JM_FIELD(point_transition, transition);
            JM_FIELD(point_shape, shape);
            JM_FIELD(point_pass, pass);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, SwingFeelData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(feel_name, name);
            JM_FIELD(feel_subdivision, subdivision);
            JM_FIELD(feel_fixed_ratio, fixed_ratio);
            JM_FIELD(feel_tempo_ratio, tempo_ratio);
            JM_FIELD(feel_roles, roles);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, SwingChangeData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(swing_change_position, position);
            JM_FIELD(swing_change_feel, feel);
            JM_FIELD(swing_change_players, players);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, SwingOverrideData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(swing_override_instrument, instrument);
            JM_FIELD(swing_override_feel, feel);
            JM_FIELD(swing_override_from, from);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, SwingMarkingData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(swing_marking_position, position);
            JM_FIELD(swing_marking_change, change);
            JM_FIELD(swing_marking_generated, generated);
            JM_FIELD(swing_marking_style, style);
            JM_FIELD(swing_marking_custom_text, custom_text);
            JM_FIELD(swing_marking_visible, visible);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, PlaybackSettingsData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(settings_default_feel, default_feel);
            JM_FIELD(settings_auto_marking, auto_marking);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, KeyChangeData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(key_position, position);
            JM_FIELD(key_value, key);
            JM_FIELD(key_cancellation, cancellation);
            JM_FIELD(key_written, written);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, LocalKeyChangeData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(local_key_position, position);
            JM_FIELD(local_key_value, key);
            JM_FIELD(local_key_cancellation, cancellation);
            JM_FIELD(local_key_yields, yields_to_global);
            JM_FIELD(local_key_written, written);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TextStyleData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(style_name, name);
            JM_FIELD(style_font_family, font_family);
            JM_FIELD(style_size, size);
            JM_FIELD(style_bold, bold);
            JM_FIELD(style_italic, italic);
            JM_FIELD(style_underline, underline);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, ChordConventionData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(convention_name, name);
            JM_FIELD(convention_symbols, symbols);
            JM_FIELD(convention_superscript, superscript_extensions);
            JM_FIELD(convention_parentheses, parenthesised_alterations);
            JM_FIELD(convention_alteration_order, alteration_order);
            JM_FIELD(convention_alt, use_alt);
            JM_FIELD(convention_handwritten, handwritten);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, TechniqueData>) { // T-M01-06e
        switch (p) {
            JM_FIELD(technique_identifier, identifier);
            JM_FIELD(technique_cancel_group, cancel_group);
            JM_FIELD(technique_name, name);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, LayoutData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(layout_name, name);
            JM_FIELD(layout_kind, kind);
            JM_FIELD(layout_players, players);
            JM_FIELD(layout_concert_pitch, concert_pitch);
            JM_FIELD(layout_hidden_flows, hidden_flows);
            JM_FIELD(layout_new_page_flows, new_page_flows);
            JM_FIELD(layout_page_setup, page_setup);
            JM_FIELD(layout_multibar_rests, multibar_rests);
            JM_FIELD(layout_bar_numbers, bar_numbers);
            JM_FIELD(layout_instrument_names, instrument_names);
            JM_FIELD(layout_system_item_players, system_item_players);
            JM_FIELD(layout_page_templates, page_templates);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, LayoutMarkData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(layout_mark_content, content);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, StaffOverrideData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(staff_override_staff, staff);
            JM_FIELD(staff_override_values, values);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, ElementOverrideData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(element_override_target, target);
            JM_FIELD(element_override_values, values);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, FrameData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(frame_kind, kind);
            JM_FIELD(frame_placement, placement);
            JM_FIELD(frame_size, size);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, FrameItemData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(frame_item_content, content);
            JM_FIELD(frame_item_placement, placement);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, CondensingSettingsData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(condensing_enabled, enabled);
            JM_FIELD(condensing_options, options);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, CondensingGroupData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(condensing_group_players, players);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, CondensingChangeData>) { // T-M01-06f
        switch (p) {
            JM_FIELD(condensing_change_position, position);
            JM_FIELD(condensing_change_end, end);
            JM_FIELD(condensing_change_group, group);
            JM_FIELD(condensing_change_players, players);
            JM_FIELD(condensing_change_action, action);
            JM_FIELD(condensing_change_overrides, overrides);
        default:
            return false;
        }
    } else if constexpr (std::is_same_v<D, JubelleData>) { // T-M01-06g
        return std::visit([&](auto& inner) { return with_jubelle_field(inner, p, f); }, content_of(d));
    } else {
        (void)p;
        (void)f;
        return false; // drum kits have no settable properties
    }
#undef JM_FIELD
}

} // namespace jubelle::model::detail
