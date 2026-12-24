// jubelle_editing: note-input context lookups (T-M02-03).
#pragma once

#include "input_internal.h"

namespace jubelle::editing::input::detail {

// The caret's place: the flow's bar map, the caret's flow time, the staff,
// its instrument and timeline.
struct Here {
    model::BarMap bars = model::BarMap();
    Rational t;
    const model::StaffData* staff = nullptr;
    const model::InstrumentData* instrument = nullptr;
    Id instrument_id;
    Id timeline;
};
core::Result<Here, CommandFailure> here(const Score& s, const InputData& in) noexcept;

// A position for a flow time (the last bar's start at the flow's end).
model::Anchor anchor_at(const model::BarMap& bars, Rational t);

// The displayed key (written key on transposed views, M R-111) and clef at t.
model::KeySignature displayed_key(const Score& s, const InputData& in, const Here& h, Rational t);
model::Clef clef_at(const Score& s, const InputData& in, const Here& h, Rational t);
// The pitch on the middle line of a staff under a clef (R-033).
model::SpelledPitch middle_line(const model::Clef& clef);

// SPEC-021-R-009: displayed pitch <-> concert pitch.
// [confirm] R-009: active octave lines are not removed (the octave-line
// lookup is the spanner commands' task); no written spelling override is
// stored, because the spelled transposition is exact and SPEC-040-R-33's
// derivation is not implemented yet.
core::Result<model::SpelledPitch> to_concert(const model::SpelledPitch& displayed, const InputData& in,
                                             const Here& h) noexcept;
core::Result<model::SpelledPitch> to_displayed(const model::NoteData& n, const InputData& in, const Here& h) noexcept;
// C-1 .. G9 (M INV-025).
bool in_range(const model::SpelledPitch& concert);

std::vector<Id> event_notes(const Score& s, Id event);
Id event_of_note(const Score& s, Id note);
// The notes a pitch command acts on: in input mode the last added note
// (last_note_only) or the last entered event's notes; else the selected
// notes and the notes of selected events.
std::vector<Id> target_notes(const Score& s, const Selection& sel, const InputData& in, bool last_note_only);
std::vector<Id> target_events(const Score& s, const Selection& sel, const InputData& in);
// Every note of the tie chain through `note`, in order.
std::vector<Id> tie_chain(const Score& s, Id note);
bool has_incoming_tie(const Score& s, Id note);
// Equal semitone pitch (pitched) or equal component and variant (M INV-026).
bool same_sound(const model::NoteData& a, const model::NoteData& b);

// Adds the displayed location of time t (R-011).
CommandFailure located(CommandFailure f, const Score& s, const InputData& in, Rational t);

// Every staff of the score in player, instrument and staff order.
std::vector<Id> all_staves(const Score& s);

} // namespace jubelle::editing::input::detail
