// jubelle_model: reference fields with their target kinds and policies
// (SPEC-001-R-159, R-161, R-164).
#include "jubelle/model/references.h"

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
            }
        },
        data);
    return out;
}

} // namespace jubelle::model
