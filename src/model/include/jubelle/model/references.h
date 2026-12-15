// jubelle_model: the reference fields of the organisation objects, each with
// its declared target kind (SPEC-001-R-159), its on-delete policy
// (SPEC-001-R-161) and its copy policy (SPEC-001-R-164).
#pragma once

#include "jubelle/model/organisation.h"

#include <span>
#include <vector>

namespace jubelle::model {

enum class RefField : std::uint8_t {
    group_members,       // player group -> player (each member)
    instrument_drum_kit, // instrument -> drum kit
    instrument_tuning,   // instrument -> tablature tuning
    staff_mirror_source, // mirror staff -> its source staff
    flow_players,        // flow -> player taking part (each)
    change_player,       // instrument change -> player
    change_instrument,   // instrument change -> instrument
    // T-M01-06c.
    timeline_staff, // staff timeline -> its staff
    cell_bar,       // cell -> its bar
    note_tie,       // note -> the note its tie goes to
    note_component, // unpitched note -> drum component
    note_variant,   // unpitched note -> drum variant
};
inline constexpr std::size_t ref_field_count = static_cast<std::size_t>(RefField::note_variant) + 1;

// SPEC-001-R-161. Only the policies used by this task's fields are listed;
// retarget-nearest and clip belong to time-anchored data (T-M01-06c onwards).
enum class DeletePolicy : std::uint8_t { cascade, nullify, forbid };

// SPEC-001-R-164.
enum class CopyPolicy : std::uint8_t { keep, rebind, drop };

struct RefFieldInfo {
    RefField field;
    ObjectKind owner;
    ObjectKind target;
    DeletePolicy on_delete;
    CopyPolicy on_copy;
    const char* name;
};

// The declared policies (SPEC-001-R-161, R-164). SPEC-001's tables name none
// of these fields, so each choice is marked [confirm]:
// - group_members: nullify (the player is removed from the group; a group
//   left with no members and no subgroups is deleted, cascade); copy: rebind.
// - instrument_drum_kit, instrument_tuning: forbid (E-REFERENCED: the
//   command must first change or delete the instruments using the kit or
//   tuning, as for a drum component used by notes); copy: keep, with the
//   value check of SPEC-001-R-217, else copied by value (SPEC-001-R-165).
// - staff_mirror_source: cascade (a mirror staff cannot exist without its
//   source, SPEC-001-R-020); copy: rebind, and drop when the source is not
//   in the fragment and not mapped (the pasted staff is then a plain staff).
// - flow_players: nullify (the player no longer takes part); copy: rebind.
// - change_player, change_instrument: cascade (the change record goes with
//   the player or instrument it names); copy: rebind (a change whose player
//   or instrument cannot be rebound is dropped).
// T-M01-06c:
// - timeline_staff: cascade (a staff's timelines, with their cells, go with
//   the staff); copy: rebind. [confirm] not named by SPEC-001-R-161.
// - cell_bar: cascade (SPEC-001-R-162 item 1, cells of deleted bars); copy:
//   rebind (R-164 lists "staff, voice" for rebind; a cell's bar is read the
//   same way) [confirm].
// - note_tie: nullify (SPEC-001-R-161, "tie target (tie removed)"); copy:
//   drop (R-164, "tie to a note outside the fragment").
// - note_component, note_variant: forbid (SPEC-001-R-161, "a drum-kit
//   component used by notes"; the variant read the same way [confirm]);
//   copy: rebind (R-164 "drum component by stem-export category and name
//   when pasting into another kit"; the paste command supplies the mapping,
//   else the reference is dropped and the paste reports an unmapped note)
//   [confirm] R-164 also allows `keep` within the same instrument; the
//   paste's rebind map expresses that by mapping the component to itself.
// Anchors (SPEC-001-R-038: the bar of an instrument change's, meter
// change's or clef change's position) are not reference fields: they are
// resolved through the bar map and checked by SPEC-001-INV-013, and the
// deletion of bars moves them (SPEC-001-R-211, jubelle/model/time.h).
// [confirm] SPEC-001-R-160 asks for referrer lookup in time proportional to
// the number of referrers; for anchors, bar deletion scans the anchored
// objects of the one flow instead.
const RefFieldInfo& ref_field_info(RefField field) noexcept;

// One outgoing reference of an object.
struct OutgoingRef {
    RefField field;
    Id target;
    friend constexpr bool operator==(OutgoingRef, OutgoingRef) noexcept = default;
};

// The non-null outgoing references of an object's data, in field order.
std::vector<OutgoingRef> references_of(const ObjectData& data);

} // namespace jubelle::model
