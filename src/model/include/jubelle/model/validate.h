// jubelle_model: the invariant checker for the organisation objects
// (SPEC-001 section 7, the full validator of SPEC-001-R-181 for this task's
// objects).
//
// Checked here (T-M01-06b): SPEC-001-INV-001, INV-002, INV-003, INV-004,
// INV-005, INV-006 (the parts that do not need bars or events), INV-007 (the
// source rule; mirror staves have no cells until T-M01-06c adds cells),
// INV-008 (the player part), INV-009 (for the rationals stored here) and
// INV-025 (for the concert pitches stored here: tuning strings and
// instrument ranges); and SPEC-001-R-014 (player groups of adjacent players),
// which has no invariant number of its own [confirm].
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"

#include <span>
#include <vector>

namespace jubelle::model {

// One violated invariant, at one object (Id() = the Score root).
struct Violation {
    core::StaticText invariant; // e.g. "SPEC-001-INV-005"
    Id object;
    core::StaticText what; // short developer description, never shown to the user
};

// Every violation in the document, in a deterministic order (by invariant
// in the order listed above, then by the object table's order).
[[nodiscard]] core::Result<std::vector<Violation>> find_violations(const Score& score) noexcept;

// Success, or model.E-INVARIANT naming the first violation's invariant (as
// the parameter "invariant") and object (as the context) (SPEC-001-R-179).
[[nodiscard]] core::Result<void> validate(const Score& score) noexcept;

// The invariant labels this validator checks, in its order.
std::span<const core::StaticText> checked_invariants() noexcept;

// The pitch range of SPEC-001-INV-025: C-1 to G9 by spelling, semitone 0 to
// 127, alteration in [-3, +3].
bool concert_pitch_in_range(const SpelledPitch& pitch) noexcept;

} // namespace jubelle::model
