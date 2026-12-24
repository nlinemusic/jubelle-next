// jubelle_editing: note input (SPEC-021 section 7) with the parts of the
// selection model it needs (section 6), T-M02-03.
//
// Note input is a headless input state machine in the edit layer (R-026):
// every key press of a note-input session is a command (registered here)
// whose core reads the input state and returns primitives, a new selection
// and a new input state. The state travels in the pipeline's InputState
// (its `state` text is this module's encoding). Music is written through
// the rhythm notation engine (section 8, T-M02-02): overwrite entry uses
// rhythm::plan_write, entry inside tuplets and insert-mode entry use the
// same notate stage on the tuplet's content or the shifted voice.
//
// Device input (MIDI, on-screen keyboard and fretboard) is engine-side
// only: the application turns device events into these commands (R-056 to
// R-058); nothing here talks to a device.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/editing/command.h"
#include "jubelle/editing/rhythm.h"
#include "jubelle/model/score.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace jubelle::editing::input {

using core::Id;
using core::Rational;

// --- Input preferences (SPEC-021-R-060) ---------------------------------------------

enum class InsertScope : std::uint8_t { voice, staff, selected_staves };
enum class AppendBars : std::uint8_t { ask, always, never };

// The only way workflow profiles change input behaviour (E9, INV-12).
// Keys and values as R-060 names them ("accidentalTarget" = "next" | "last",
// on/off for the switches); unknown keys are ignored and malformed values
// keep the Jubelle default. [confirm] R-060's defaults are provisional.
struct Preferences {
    bool accidental_target_last = false;      // accidentalTarget: next (default) | last
    bool duration_key_first = true;           // durationKeyFirst
    bool space_enters_rest = false;           // spaceEntersRest
    bool letter_uses_bar_accidentals = false; // letterUsesBarAccidentals
    bool secondary_fill_spaces = false;       // secondaryVoiceFill: rests | spaces
    InsertScope insert_scope = InsertScope::voice; // insertScope: voice | staff | selected
    bool auto_advance_after_chord_add = false;     // autoAdvanceAfterChordAdd
    bool rest_entry_keeps_caret = false;           // restEntryKeepsCaret
    std::int64_t midi_chord_window_ms = 0;         // midiChordWindowMs, 0..200
    bool play_note_on_entry = true;                // playNoteOnEntry (playback's; carried only)
    bool tie_extends_in_input = true;              // tieExtendsInInput
    AppendBars append_bars_at_end = AppendBars::never; // appendBarsAtEnd: ask | always | never

    static Preferences from_preferences(const std::map<std::string, std::string>& preferences);
};

// --- The input state (SPEC-021-R-026) -------------------------------------------------

enum class Mode : std::uint8_t { step_overwrite, step_insert, repitch, realtime };

struct GraceMode {
    model::GracePosition position = model::GracePosition::before;
    model::GraceKind kind = model::GraceKind::acciaccatura;
    model::NoteValue value{core::BaseValue::eighth, 0};
    friend bool operator==(const GraceMode&, const GraceMode&) = default;
};

struct InputData {
    bool active = false;
    Mode mode = Mode::step_overwrite;
    // The caret: flow, staff, voice (1-8) and Position.
    Id flow;
    Id staff;
    std::int64_t voice = 1;
    Id bar;
    Rational offset;
    // The tuplet context: the open tuplets the caret is inside, innermost
    // last; the remaining space of each is derived from the document.
    std::vector<Id> tuplets;
    // The current duration (notated value and dots, M R-035).
    model::NoteValue duration{core::BaseValue::quarter, 0};
    std::optional<GraceMode> grace;
    bool chord = false; // the next pitch adds to the last-entered chord
    // Pending modifiers for the next entered event.
    std::optional<Rational> pending_accidental;
    bool pending_tie = false;
    bool pending_rest = false;
    std::optional<std::int64_t> pending_dots;
    // [confirm] SPEC-021-R-026: pending articulations and spanners built by
    // entry (slur, hairpin, octave line in progress) need the attachment and
    // spanner commands (sections 16, 17); they are carried, not applied.
    std::vector<std::string> pending_articulations;
    std::vector<Id> open_spanners;
    // The octave reference: the displayed pitch of the last entered or
    // selected note on this staff.
    std::optional<model::SpelledPitch> octave_reference;
    // The last entered event and its last added note (R-040, R-034, R-035).
    Id last_event;
    Id last_note;
    // R-063: the user chose a voice explicitly in this input session.
    bool voice_chosen = false;
    // R-056: MIDI keys held now, and the chord being collected.
    std::vector<std::int64_t> midi_held;
    std::vector<std::int64_t> midi_chord;
    // [confirm] SPEC-021-R-009: whether the active layout shows concert
    // pitch; the layout belongs to the view, so the application sets it.
    bool concert_view = true;

    friend bool operator==(const InputData&, const InputData&) = default;
};

// The pipeline's InputState carries the encoded InputData.
InputState to_state(const InputData& data);
InputData from_state(const InputState& state); // a default (inactive) state if empty or damaged
std::string encode(const InputData& data);
std::optional<InputData> decode(const std::string& text);

// --- Pitch helpers (SPEC-021-R-009, R-033, R-036, R-037, R-039) -----------------------

// The alteration a key signature gives a letter (displayed key).
Rational key_alteration(const model::KeySignature& key, model::Letter letter);

// R-033: the octave of a typed letter nearest (within three diatonic steps)
// to the reference.
std::int32_t octave_for(model::Letter letter, const model::SpelledPitch& reference);

// R-036: the spelling of a chromatic step up (+1) or down (-1) in a key.
core::Result<model::SpelledPitch> chromatic_step(const model::SpelledPitch& pitch, int direction,
                                                 const model::KeySignature& key) noexcept;

// R-039: a spelled interval from its diatonic number (1 = unison, 8 =
// octave) and quality ("perfect", "major", "minor", "augmented",
// "diminished").
std::optional<model::SpelledInterval> interval_of(std::int64_t number, const std::string& quality);

// R-056 / §12.6: the spelling of a MIDI note in a key.
// [confirm] SPEC-021 §12.6 (automatic spelling) is a later task's; this is
// the provisional rule of Q-21-20 moved to the key: diatonic notes take the
// key's spelling, the others are spelled as the raised first and fourth
// and the lowered third, sixth and seventh degrees of the key's major tonic.
core::Result<model::SpelledPitch> spell_midi(std::int64_t note, const model::KeySignature& key) noexcept;

// --- Selection (SPEC-021 section 6, as note input needs it) ---------------------------

// R-022 (part): single selection, add to / remove from / toggle in a list.
Selection select_single(Id id);
Selection add_to_list(const Selection& selection, Id id);
Selection remove_from_list(const Selection& selection, Id id);
Selection toggle_in_list(const Selection& selection, Id id);

// R-024: the selection remapped against a new snapshot. `replaced` maps a
// deleted element to the one that replaced it at the same time (for
// example the rest left behind), if the command knows it.
Selection remap(const Selection& selection, const model::Score& score,
                const std::map<Id, Id>& replaced = {});

// R-025: the status-bar description of a selection, plain language and
// without IDs ("3 notes, 1 rest"; "Piano · C4 · quarter · voice 1 · bar 2,
// beat 3"). `concert_view` as in InputData.
std::string describe_selection(const Selection& selection, const model::Score& score,
                               bool concert_view = true);

// --- Commands --------------------------------------------------------------------------

// Every note-input command (IDs "input.*", "note.*", "tuplet.*", "grace.*",
// "midi.*", "rest.*"); parameters as documented in note_input.cpp.
// [confirm] The command IDs and label keys are this task's; the command
// registry's naming list is a later interface task's.
std::vector<CommandInfo> commands();
core::Result<void> register_commands(CommandRegistry& registry);

// The pipeline stages note input relies on: the rhythm tidy with the
// explicit rests of rest entry (R-061, R-075) and the tie repair of the
// reference-repair stage (R-049).
rhythm::ExplicitRests explicit_rests();
Stage tie_repair_stage();
PipelineStages stages();

} // namespace jubelle::editing::input
