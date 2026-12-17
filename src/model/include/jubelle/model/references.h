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
    // T-M01-06d.
    lyric_extender,      // lyric syllable -> the last event of its melisma
    fretboard_chord,     // fretboard diagram -> the chord symbol at its position
    spanner_start_note,  // note-anchored spanner -> its start note
    spanner_end_note,    // note-anchored spanner -> its end note
    spanner_start_event, // event-anchored spanner -> its start event
    spanner_end_event,   // event-anchored spanner -> its end event
    spanner_staff,       // staff- or voice-scoped time-anchored spanner -> its staff
    cue_player,          // cue -> its source player
    cue_instrument,      // cue -> its source instrument
    cue_staff,           // cue -> its source staff
    // T-M01-06e.
    jump_target,               // jump -> its target marker (Segno-type)
    jump_play_until,           // jump -> its play-until marker (Fine, To Coda, Segno-type)
    jump_continue_at,          // jump -> its continue-at marker (Coda)
    tempo_reference,           // relative tempo mark -> the earlier mark it takes
    swing_change_feel,         // positional swing change -> custom swing feel
    swing_change_players,      // positional swing change -> each player it is restricted to
    swing_override_instrument, // per-instrument swing override -> its instrument
    swing_override_feel,       // per-instrument swing override -> custom swing feel
    swing_marking_change,      // swing marking -> its positional swing change (source)
    settings_default_feel,     // playback settings -> the score default custom feel
    key_written_instrument,    // global key change -> each instrument with a written-key override
    passage_instrument,        // playback passage (spanner) -> its instrument
};
inline constexpr std::size_t ref_field_count =
    static_cast<std::size_t>(RefField::passage_instrument) + 1;

// SPEC-001-R-161. Only the policies used by reference fields are listed;
// clip belongs to time-anchored ranges, which are not reference fields
// (T-M01-06d: plan_delete_bars clips them). retarget_nearest was added by
// T-M01-06d for the ends of note- and event-anchored spanners.
enum class DeletePolicy : std::uint8_t { cascade, nullify, forbid, retarget_nearest };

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
// T-M01-06d:
// - lyric_extender: nullify (SPEC-001-R-161, "lyric extender end (extender
//   reverts to none)"); copy: drop when the end event is outside the
//   fragment [confirm] (R-164 names no policy).
// - fretboard_chord: nullify (SPEC-001-R-161, "chord symbol <-> fretboard
//   link"); copy: drop outside the fragment [confirm].
// - spanner_start_note, spanner_end_note, spanner_start_event,
//   spanner_end_event: retarget_nearest (SPEC-001-R-161, "spanner end
//   note/event"): the end moves to the nearest surviving event of the same
//   staff and voice number within the original span, else cascade; a
//   spanner whose both ends are deleted is deleted (cascade). Copy: drop
//   outside the fragment, and a spanner that loses an end is not pasted
//   [confirm] (R-164 names no policy; a spanner needs both ends).
// - spanner_staff: cascade (the spanner goes with its staff) [confirm];
//   copy: rebind (R-164 "staff").
// - cue_player, cue_instrument, cue_staff: cascade (a cue without its source
//   shows nothing) [confirm]; copy: rebind (R-164 "instrument, staff").
// T-M01-06e:
// - jump_target, jump_play_until, jump_continue_at: forbid (SPEC-001-R-161,
//   "a navigation marker referenced by a jump": the command deletes or
//   retargets the jump first); copy: rebind, and a jump that loses a marker
//   reference is not pasted [confirm] (R-164 names no policy).
// - tempo_reference: nullify; the mark becomes absolute at the referenced
//   mark's tempo (as SPEC-001-R-211 says for moved marks) [confirm]; copy:
//   drop (the pasted mark becomes absolute) [confirm].
// - swing_change_feel, swing_override_feel, settings_default_feel: forbid
//   (SPEC-001-R-161, "a swing feel ... in use"); copy: keep (R-164, "swing
//   feel"), with the value check of SPEC-001-R-217.
// - swing_change_players: nullify (the player is removed from the set); a
//   change left with no player is deleted (cascade), since an empty set
//   means "all players" [confirm]; copy: rebind.
// - swing_override_instrument: cascade (the override goes with its
//   instrument) [confirm]; copy: rebind, and an override that loses its
//   instrument is not pasted.
// - swing_marking_change: cascade (a marking without its source would be
//   plain text, SPEC-001-R-107) [confirm]; copy: rebind, and a marking that
//   loses its source is not pasted [confirm].
// - key_written_instrument: nullify (the override entry is removed)
//   [confirm]; copy: rebind (an unmapped entry is dropped).
// - passage_instrument: cascade (a playback passage is scoped to one
//   instrument, SPEC-001-R-136; like the playback setup of a deleted
//   instrument, R-161) [confirm]; copy: rebind, and a passage that loses its
//   instrument is not pasted.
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
