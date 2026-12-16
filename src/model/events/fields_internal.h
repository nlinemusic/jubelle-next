// jubelle_model (T-M01-06c): property access for the time and content
// objects, used by the Set primitive's property table
// (organisation/property.cpp). Internal header, not installed.
#pragma once

#include "jubelle/model/organisation.h"
#include "jubelle/model/property.h"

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
    } else {
        (void)p;
        (void)f;
        return false; // drum kits have no settable properties
    }
#undef JM_FIELD
}

} // namespace jubelle::model::detail
