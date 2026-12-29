// jubelle_editing: editing existing music (SPEC-021 section 9), T-M02-05.
//
// The commands of section 9 act on the selection (section 6) and change
// music that is already in the score: durations (9.1), delete (9.2), time
// shifting with the ripple boundary (9.3), voices (9.4), chords and notes
// (9.5), ties (9.6), tuplets (9.7), grace notes (9.8), beams (9.9) and event
// markings (9.10). Every command is a pure core (SPEC-021 E1, R-002) that
// proposes primitives with the decomposition of SPEC-021-R-201: rhythm
// changes are written through the rhythm notation engine (section 8,
// T-M02-02) as ReplaceItems per touched cell; kept objects that change cell
// or voice are relocated with Move first (R-231); markings, beams and
// properties are Create, Delete and Set primitives. The pipeline stages are
// those of note input (T-M02-03): the rhythm tidy and the tie repair.
//
// Command IDs and parameters are listed in edit_commands.cpp.
// [confirm] The command IDs and label keys are this task's; the command
// registry's naming list is a later interface task's.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/editing/command.h"
#include "jubelle/editing/note_input.h"
#include "jubelle/model/score.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace jubelle::editing::edit {

using core::Id;
using core::Rational;

// SPEC-021-R-083: where time shifting stops.
enum class RippleBoundary : std::uint8_t { next_resting_bar, end_of_flow };

// The preferences section 9 reads (SPEC-021-R-060, R-083): "rippleBoundary"
// = "nextRestingBar" (default, [confirm] Q-21-08) | "endOfFlow", and the
// note-input preferences ("insertScope", "secondaryVoiceFill",
// "appendBarsAtEnd").
struct Preferences {
    RippleBoundary ripple = RippleBoundary::next_resting_bar;
    input::Preferences input;
    static Preferences from_preferences(const std::map<std::string, std::string>& preferences);
};

// SPEC-021-R-018: the principal events of a range selection whose onset
// lies in [start, end) on its staves, in time order, then staff order, then
// voice. [confirm] SPEC-021-R-020: the selection value has no filter yet;
// every voice and every category is included.
std::vector<Id> range_events(const model::Score& score, const Selection& range);

// The ripple boundary (SPEC-021-R-083) of a shift starting at flow time t in
// the given (staff, voice) scope: the flow time of the first bar start at or
// after the bar after t whose bar is silent in every voice of the scope and
// at which [boundary, boundary + absorb) is silent; the flow's end if there
// is none (or for end_of_flow).
struct ScopeVoice {
    Id staff;
    std::int64_t voice = 1;
    friend bool operator==(const ScopeVoice&, const ScopeVoice&) = default;
};
core::Result<Rational> ripple_boundary(const model::Score& score, Id flow, const std::vector<ScopeVoice>& scope,
                                       Rational t, Rational absorb, RippleBoundary preference) noexcept;

// Every command of section 9.
std::vector<CommandInfo> commands();
core::Result<void> register_commands(CommandRegistry& registry);

// The pipeline stages these commands rely on (the rhythm tidy and the tie
// repair of note input, input::stages()).
PipelineStages stages();

} // namespace jubelle::editing::edit
