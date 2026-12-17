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
    // T-M01-06f.
    layout_players,             // custom or full-score layout -> each player shown
    layout_part_player,         // part layout -> its player
    layout_hidden_flows,        // layout -> each flow not shown
    layout_new_page_flows,      // layout -> each flow starting on a new page
    layout_system_item_players, // layout -> each player above which system items show
    layout_template_style,      // layout page template run -> its text style
    mark_bar,                   // layout mark -> its bar (a range: its start bar)
    mark_end_bar,               // layout mark (a range) -> its end bar
    mark_staff,                 // layout mark (spacer, visibility) -> its staff
    staff_override_staff,       // staff override -> its staff
    override_element,           // element override -> its element or derived key's source
    frame_bar,                  // frame placed before a bar -> that bar
    frame_flow,                 // frame at a flow's start or end -> that flow
    frame_item_style,           // frame text run -> its text style
    condensing_group_players,   // condensing group -> each player
    condensing_change_group,    // condensing change -> its group
    condensing_change_players,  // condensing change -> each player of its set
    run_style,                  // attachment text run -> its text style (R-073)
    chord_convention,           // chord symbol -> its display convention (R-078)
    // T-M01-06g.
    passage_staff,                     // linked passage -> its staff
    correspondence_leader,             // follower -> a leader event of its correspondence
    correspondence_follower,           // follower -> a follower event of its correspondence
    own_mark_element,                  // follower -> an own-marked element (event, note, attachment, spanner)
    guessed_note,                      // follower -> a pitch-guessed note
    dismissal_element,                 // dismissal -> an element of its finding (any kind)
    style_library,                     // style setting -> a text style or chord convention
    rule_group,                        // engraving rule -> the player group of its scope
    rule_instrument,                   // engraving rule -> the instrument of its scope
    rule_layouts,                      // engraving rule -> each layout of its explicit layout set
    rule_library,                      // engraving rule value -> a text style or chord convention
    generation_melody_staff,           // generation record -> its melody staff
    generation_target_staff,           // generation record -> a target staff
    generation_chord_source,           // generation record -> a chord-symbol source staff
    playback_setup_instrument,         // playback setup -> its instrument
    stem_export_instrument,            // stem-export setup -> its instrument
    stem_export_component,             // stem-export group -> a drum component
    articulation_playback_instrument,  // instrument-level playback settings -> the instrument
    attachment_layouts,                // attachment -> each layout of its explicit layout set (R-064)
    spanner_layouts,                   // spanner -> each layout of its explicit layout set (R-064)
};
inline constexpr std::size_t ref_field_count =
    static_cast<std::size_t>(RefField::spanner_layouts) + 1;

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

// Whether a reference of `field` may point to an object of `kind`: the
// declared target kind, or (T-M01-06f) any kind for override_element, whose
// `target` in the table is meaningless (an element override's element or
// derived-key source, SPEC-001-R-121, R-213).
// T-M01-06g: also any kind for dismissal_element; an event, note,
// attachment or spanner for own_mark_element; a text style or chord
// convention for style_library and rule_library.
bool ref_target_accepts(RefField field, ObjectKind kind) noexcept;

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
// T-M01-06f:
// - layout_players: nullify (the player is no longer shown; SPEC-001-R-112
//   "full score: all players"); layout_part_player: cascade (a part layout
//   is removed with its player, R-112). Copy: rebind.
// - layout_hidden_flows, layout_new_page_flows, layout_system_item_players:
//   nullify (the entry is removed) [confirm]; copy: rebind.
// - layout_template_style, frame_item_style, run_style: forbid
//   (SPEC-001-R-161, "a ... text style in use"); copy: keep (R-164 "text
//   style").
// - chord_convention: forbid [confirm] (R-161 names no policy; a convention
//   in use is treated like a text style in use, so that no chord symbol
//   changes its look silently); copy: keep (R-164 "chord convention").
// - mark_bar, mark_end_bar: cascade. plan_delete_bars first moves breaks and
//   multi-bar-rest breaks (R-162 item 3) and clips ranges (R-119 `clip`);
//   what still refers to a deleted bar (width factors, system visibility
//   overrides: R-119 `cascade`; staff spacers [confirm]) goes with it.
//   Copy: rebind.
// - mark_staff, staff_override_staff: cascade (R-161: staff visibility
//   ranges and system visibility overrides of a deleted staff; spacers and
//   staff overrides read the same way [confirm]); copy: rebind.
// - override_element: cascade (R-121, R-161 "element overrides"; R-213 for
//   derived keys); any kind; copy: rebind.
// - frame_bar: cascade after plan_delete_bars moved the frame [confirm];
//   frame_flow: cascade (the frame goes with its flow) [confirm]. Copy:
//   rebind.
// - condensing_group_players, condensing_change_players: nullify (the
//   player is removed; a group left with fewer than 2 players, or a change
//   left with no player, is deleted) [confirm]; copy: rebind.
// - condensing_change_group: cascade (the change goes with its group)
//   [confirm]; copy: rebind.
// The layout IDs of attachments' and spanners' explicit layout sets
// (SPEC-001-R-064, nullify) are reference fields from T-M01-06g
// (attachment_layouts, spanner_layouts, below).
// T-M01-06g (SPEC-001 section 5.15; SPEC-141-R-08 for the linked-passage
// fields):
// - passage_staff: cascade the passage, then group repair (SPEC-141-R-08,
//   R-15: a deleted leader passage promotes the first remaining follower in
//   score order; a group left without followers is deleted); copy: drop.
// - correspondence_leader, correspondence_follower, own_mark_element,
//   guessed_note: SPEC-141-R-08 "cascade the entry / the mark / the ID" and
//   "nullify (remove the ID from the entry's list)" act on entries inside
//   the follower, not on the follower: declared nullify, and the nullify
//   step removes the entry, mark or ID (an entry left with no follower
//   event is removed); copy: drop. own_mark_element accepts an event, note,
//   attachment or spanner (ref_target_accepts).
// - dismissal_element: cascade (SPEC-001-R-142, R-161 "dismissals"); any
//   element kind; copy: drop (R-164 "proofread dismissals").
// - style_library, rule_library: forbid (R-161 "a ... text style in use";
//   a convention in use likewise, as chord_convention); copy: keep. Either
//   accepts a text style or a chord convention.
// - rule_group, rule_instrument: cascade (a rule whose scope object is
//   deleted no longer applies to anything) [confirm]; copy: rebind.
// - rule_layouts, attachment_layouts, spanner_layouts: nullify (the layout
//   ID is removed from the explicit set; an empty set is kept and applies to
//   no layout, R-064, R-145, OD-912, OD-913); copy: rebind.
// - generation_melody_staff: cascade [confirm]; generation_target_staff:
//   nullify (the target range is removed) [confirm];
//   generation_chord_source: nullify; copy: rebind.
// - playback_setup_instrument, stem_export_instrument,
//   articulation_playback_instrument: cascade (R-161 "the playback setup and
//   stem-export setup of a deleted instrument"; the instrument level of
//   articulation playback likewise [confirm]); copy: rebind.
// - stem_export_component: nullify (the component is removed from its
//   group; a group left empty is removed) [confirm]; copy: rebind.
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
