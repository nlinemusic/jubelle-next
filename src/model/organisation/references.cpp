// jubelle_model: reference fields with their target kinds and policies
// (SPEC-001-R-159, R-161, R-164).
#include "jubelle/model/references.h"

#include "../layouts/layouts_internal.h"

#include <array>

namespace jubelle::model {

namespace {

constexpr std::array<RefFieldInfo, ref_field_count> ref_table = {{
    {RefField::group_members, ObjectKind::player_group, ObjectKind::player, DeletePolicy::nullify,
     CopyPolicy::rebind, "group.members"},
    {RefField::instrument_drum_kit, ObjectKind::instrument, ObjectKind::drum_kit,
     DeletePolicy::forbid, CopyPolicy::keep, "instrument.drum_kit"},
    {RefField::instrument_tuning, ObjectKind::instrument, ObjectKind::tuning, DeletePolicy::forbid,
     CopyPolicy::keep, "instrument.tuning"},
    {RefField::staff_mirror_source, ObjectKind::staff, ObjectKind::staff, DeletePolicy::cascade,
     CopyPolicy::rebind, "staff.mirror_source"},
    {RefField::flow_players, ObjectKind::flow, ObjectKind::player, DeletePolicy::nullify,
     CopyPolicy::rebind, "flow.players"},
    {RefField::change_player, ObjectKind::instrument_change, ObjectKind::player,
     DeletePolicy::cascade, CopyPolicy::rebind, "instrument_change.player"},
    {RefField::change_instrument, ObjectKind::instrument_change, ObjectKind::instrument,
     DeletePolicy::cascade, CopyPolicy::rebind, "instrument_change.instrument"},
    // T-M01-06c.
    {RefField::timeline_staff, ObjectKind::staff_timeline, ObjectKind::staff,
     DeletePolicy::cascade, CopyPolicy::rebind, "timeline.staff"},
    {RefField::cell_bar, ObjectKind::cell, ObjectKind::bar, DeletePolicy::cascade,
     CopyPolicy::rebind, "cell.bar"},
    {RefField::note_tie, ObjectKind::note, ObjectKind::note, DeletePolicy::nullify,
     CopyPolicy::drop, "note.tie_target"},
    {RefField::note_component, ObjectKind::note, ObjectKind::drum_component,
     DeletePolicy::forbid, CopyPolicy::rebind, "note.component"},
    {RefField::note_variant, ObjectKind::note, ObjectKind::drum_variant, DeletePolicy::forbid,
     CopyPolicy::rebind, "note.variant"},
    // T-M01-06d.
    {RefField::lyric_extender, ObjectKind::attachment, ObjectKind::event, DeletePolicy::nullify,
     CopyPolicy::drop, "lyric.extender"},
    {RefField::fretboard_chord, ObjectKind::attachment, ObjectKind::attachment,
     DeletePolicy::nullify, CopyPolicy::drop, "fretboard.chord_symbol"},
    {RefField::spanner_start_note, ObjectKind::spanner, ObjectKind::note,
     DeletePolicy::retarget_nearest, CopyPolicy::drop, "spanner.start_note"},
    {RefField::spanner_end_note, ObjectKind::spanner, ObjectKind::note,
     DeletePolicy::retarget_nearest, CopyPolicy::drop, "spanner.end_note"},
    {RefField::spanner_start_event, ObjectKind::spanner, ObjectKind::event,
     DeletePolicy::retarget_nearest, CopyPolicy::drop, "spanner.start_event"},
    {RefField::spanner_end_event, ObjectKind::spanner, ObjectKind::event,
     DeletePolicy::retarget_nearest, CopyPolicy::drop, "spanner.end_event"},
    {RefField::spanner_staff, ObjectKind::spanner, ObjectKind::staff, DeletePolicy::cascade,
     CopyPolicy::rebind, "spanner.staff"},
    {RefField::cue_player, ObjectKind::spanner, ObjectKind::player, DeletePolicy::cascade,
     CopyPolicy::rebind, "cue.player"},
    {RefField::cue_instrument, ObjectKind::spanner, ObjectKind::instrument, DeletePolicy::cascade,
     CopyPolicy::rebind, "cue.instrument"},
    {RefField::cue_staff, ObjectKind::spanner, ObjectKind::staff, DeletePolicy::cascade,
     CopyPolicy::rebind, "cue.staff"},
    // T-M01-06e.
    {RefField::jump_target, ObjectKind::jump, ObjectKind::marker, DeletePolicy::forbid,
     CopyPolicy::rebind, "jump.target"},
    {RefField::jump_play_until, ObjectKind::jump, ObjectKind::marker, DeletePolicy::forbid,
     CopyPolicy::rebind, "jump.play_until"},
    {RefField::jump_continue_at, ObjectKind::jump, ObjectKind::marker, DeletePolicy::forbid,
     CopyPolicy::rebind, "jump.continue_at"},
    {RefField::tempo_reference, ObjectKind::tempo_mark, ObjectKind::tempo_mark,
     DeletePolicy::nullify, CopyPolicy::drop, "tempo.relative"},
    {RefField::swing_change_feel, ObjectKind::swing_change, ObjectKind::swing_feel,
     DeletePolicy::forbid, CopyPolicy::keep, "swing_change.feel"},
    {RefField::swing_change_players, ObjectKind::swing_change, ObjectKind::player,
     DeletePolicy::nullify, CopyPolicy::rebind, "swing_change.players"},
    {RefField::swing_override_instrument, ObjectKind::swing_override, ObjectKind::instrument,
     DeletePolicy::cascade, CopyPolicy::rebind, "swing_override.instrument"},
    {RefField::swing_override_feel, ObjectKind::swing_override, ObjectKind::swing_feel,
     DeletePolicy::forbid, CopyPolicy::keep, "swing_override.feel"},
    {RefField::swing_marking_change, ObjectKind::swing_marking, ObjectKind::swing_change,
     DeletePolicy::cascade, CopyPolicy::rebind, "swing_marking.change"},
    {RefField::settings_default_feel, ObjectKind::playback_settings, ObjectKind::swing_feel,
     DeletePolicy::forbid, CopyPolicy::keep, "settings.default_feel"},
    {RefField::key_written_instrument, ObjectKind::key_change, ObjectKind::instrument,
     DeletePolicy::nullify, CopyPolicy::rebind, "key.written.instrument"},
    {RefField::passage_instrument, ObjectKind::spanner, ObjectKind::instrument,
     DeletePolicy::cascade, CopyPolicy::rebind, "playback_passage.instrument"},
    // T-M01-06f.
    {RefField::layout_players, ObjectKind::layout, ObjectKind::player, DeletePolicy::nullify,
     CopyPolicy::rebind, "layout.players"},
    {RefField::layout_part_player, ObjectKind::layout, ObjectKind::player, DeletePolicy::cascade,
     CopyPolicy::rebind, "layout.part_player"},
    {RefField::layout_hidden_flows, ObjectKind::layout, ObjectKind::flow, DeletePolicy::nullify,
     CopyPolicy::rebind, "layout.hidden_flows"},
    {RefField::layout_new_page_flows, ObjectKind::layout, ObjectKind::flow, DeletePolicy::nullify,
     CopyPolicy::rebind, "layout.new_page_flows"},
    {RefField::layout_system_item_players, ObjectKind::layout, ObjectKind::player, DeletePolicy::nullify,
     CopyPolicy::rebind, "layout.system_item_players"},
    {RefField::layout_template_style, ObjectKind::layout, ObjectKind::text_style, DeletePolicy::forbid,
     CopyPolicy::keep, "layout.page_templates.style"},
    {RefField::mark_bar, ObjectKind::layout_mark, ObjectKind::bar, DeletePolicy::cascade,
     CopyPolicy::rebind, "layout_mark.bar"},
    {RefField::mark_end_bar, ObjectKind::layout_mark, ObjectKind::bar, DeletePolicy::cascade,
     CopyPolicy::rebind, "layout_mark.end_bar"},
    {RefField::mark_staff, ObjectKind::layout_mark, ObjectKind::staff, DeletePolicy::cascade,
     CopyPolicy::rebind, "layout_mark.staff"},
    {RefField::staff_override_staff, ObjectKind::staff_override, ObjectKind::staff, DeletePolicy::cascade,
     CopyPolicy::rebind, "staff_override.staff"},
    {RefField::override_element, ObjectKind::element_override, ObjectKind::event, DeletePolicy::cascade,
     CopyPolicy::rebind, "element_override.element"},
    {RefField::frame_bar, ObjectKind::frame, ObjectKind::bar, DeletePolicy::cascade,
     CopyPolicy::rebind, "frame.bar"},
    {RefField::frame_flow, ObjectKind::frame, ObjectKind::flow, DeletePolicy::cascade,
     CopyPolicy::rebind, "frame.flow"},
    {RefField::frame_item_style, ObjectKind::frame_item, ObjectKind::text_style, DeletePolicy::forbid,
     CopyPolicy::keep, "frame_item.style"},
    {RefField::condensing_group_players, ObjectKind::condensing_group, ObjectKind::player, DeletePolicy::nullify,
     CopyPolicy::rebind, "condensing_group.players"},
    {RefField::condensing_change_group, ObjectKind::condensing_change, ObjectKind::condensing_group, DeletePolicy::cascade,
     CopyPolicy::rebind, "condensing_change.group"},
    {RefField::condensing_change_players, ObjectKind::condensing_change, ObjectKind::player, DeletePolicy::nullify,
     CopyPolicy::rebind, "condensing_change.players"},
    {RefField::run_style, ObjectKind::attachment, ObjectKind::text_style, DeletePolicy::forbid,
     CopyPolicy::keep, "text_run.style"},
    {RefField::chord_convention, ObjectKind::attachment, ObjectKind::chord_convention, DeletePolicy::forbid,
     CopyPolicy::keep, "chord_symbol.convention"},
}};

void push(std::vector<OutgoingRef>& out, RefField field, Id target) {
    if (target.is_valid()) {
        out.push_back(OutgoingRef{field, target});
    }
}

} // namespace

const RefFieldInfo& ref_field_info(RefField field) noexcept {
    return ref_table[static_cast<std::size_t>(field)];
}

// T-M01-06f.
bool ref_target_accepts(RefField field, ObjectKind kind) noexcept {
    return field == RefField::override_element || ref_field_info(field).target == kind;
}

std::vector<OutgoingRef> references_of(const ObjectData& data) {
    std::vector<OutgoingRef> out;
    std::visit(
        [&out](const auto& d) {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, PlayerGroupData>) {
                for (Id m : d.members) {
                    push(out, RefField::group_members, m);
                }
            } else if constexpr (std::is_same_v<T, InstrumentData>) {
                push(out, RefField::instrument_drum_kit, d.drum_kit);
                push(out, RefField::instrument_tuning, d.tuning);
            } else if constexpr (std::is_same_v<T, StaffData>) {
                push(out, RefField::staff_mirror_source, d.mirror_source);
            } else if constexpr (std::is_same_v<T, FlowData>) {
                for (Id p : d.players) {
                    push(out, RefField::flow_players, p);
                }
            } else if constexpr (std::is_same_v<T, InstrumentChangeData>) {
                push(out, RefField::change_player, d.player);
                push(out, RefField::change_instrument, d.instrument);
                // d.position.bar is an anchor, resolved through the bar map
                // (T-M01-06c; see references.h).
            } else if constexpr (std::is_same_v<T, StaffTimelineData>) {
                push(out, RefField::timeline_staff, d.staff);
            } else if constexpr (std::is_same_v<T, CellData>) {
                push(out, RefField::cell_bar, d.bar);
            } else if constexpr (std::is_same_v<T, NoteData>) {
                push(out, RefField::note_tie, d.tie_target);
                push(out, RefField::note_component, d.component);
                push(out, RefField::note_variant, d.variant);
            } else if constexpr (std::is_same_v<T, AttachmentData>) { // T-M01-06d
                if (const auto* lyric = std::get_if<LyricSyllable>(&d.content)) {
                    push(out, RefField::lyric_extender, lyric->extender);
                } else if (const auto* diagram = std::get_if<FretboardDiagram>(&d.content)) {
                    push(out, RefField::fretboard_chord, diagram->chord_symbol);
                }
            } else if constexpr (std::is_same_v<T, SpannerData>) { // T-M01-06d
                if (d.ends.kind == AnchorKind::note) {
                    push(out, RefField::spanner_start_note, d.ends.start.element);
                    push(out, RefField::spanner_end_note, d.ends.end.element);
                } else if (d.ends.kind == AnchorKind::event) {
                    push(out, RefField::spanner_start_event, d.ends.start.element);
                    push(out, RefField::spanner_end_event, d.ends.end.element);
                }
                push(out, RefField::spanner_staff, d.staff);
                if (const auto* cue = std::get_if<Cue>(&d.content)) {
                    push(out, RefField::cue_player, cue->player);
                    push(out, RefField::cue_instrument, cue->instrument);
                    push(out, RefField::cue_staff, cue->staff);
                } else if (const auto* pp = std::get_if<PlaybackPassage>(&d.content)) {
                    push(out, RefField::passage_instrument, pp->instrument); // T-M01-06e
                }
            } else if constexpr (std::is_same_v<T, JumpData>) { // T-M01-06e
                push(out, RefField::jump_target, d.target);
                push(out, RefField::jump_play_until, d.play_until);
                push(out, RefField::jump_continue_at, d.continue_at);
            } else if constexpr (std::is_same_v<T, TempoMarkData>) { // T-M01-06e
                if (d.relative) {
                    push(out, RefField::tempo_reference, d.relative->mark);
                }
            } else if constexpr (std::is_same_v<T, SwingChangeData>) { // T-M01-06e
                push(out, RefField::swing_change_feel, d.feel.custom);
                for (Id p : d.players) {
                    push(out, RefField::swing_change_players, p);
                }
            } else if constexpr (std::is_same_v<T, SwingOverrideData>) { // T-M01-06e
                push(out, RefField::swing_override_instrument, d.instrument);
                push(out, RefField::swing_override_feel, d.feel.custom);
            } else if constexpr (std::is_same_v<T, SwingMarkingData>) { // T-M01-06e
                push(out, RefField::swing_marking_change, d.change);
            } else if constexpr (std::is_same_v<T, PlaybackSettingsData>) { // T-M01-06e
                push(out, RefField::settings_default_feel, d.default_feel.custom);
            } else if constexpr (std::is_same_v<T, KeyChangeData>) { // T-M01-06e
                for (const WrittenKeyOverride& w : d.written) {
                    push(out, RefField::key_written_instrument, w.instrument);
                }
            }
        },
        data);
    // T-M01-06f: layouts, condensing data, and the text-style and
    // convention references of attachments (nothing for other kinds).
    detail::for_each_layout_ref(data, [&out](RefField field, Id target) {
        push(out, field, target);
    });
    return out;
}

} // namespace jubelle::model
