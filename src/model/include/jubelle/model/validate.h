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

// --- Registered checkers (T-M01-06c) ---------------------------------------
//
// The checks of later tasks' objects are registered here, so that the full
// validator grows without changing the organisation checks above. A checker
// appends its violations, in a deterministic order, to `out`; it fails only
// for an internal reason (memory.E-NOMEM).
struct InvariantChecker {
    const char* name;                          // e.g. "time", for diagnostics
    std::span<const core::StaticText> labels;  // the invariant labels it reports
    core::Result<void> (*check)(const Score& score, std::vector<Violation>& out) noexcept;
};

// The registered checkers, in their fixed order (the registration list is
// src/model/events/registry.cpp).
std::span<const InvariantChecker> registered_checkers() noexcept;

// The full validator (SPEC-001-R-181): the organisation checks above, then
// every registered checker, in order. Transactions (SPEC-001-R-170), loading
// and saving use these.
// [confirm] find_violations() and validate() keep the organisation-only scope
// of T-M01-06b, whose tests build flows without bars (which SPEC-001-R-012
// forbids); the coordinator may later make them the full validator once
// those tests are brought up to date.
[[nodiscard]] core::Result<std::vector<Violation>> find_all_violations(const Score& score) noexcept;
[[nodiscard]] core::Result<void> validate_all(const Score& score) noexcept;

// Every invariant label the full validator checks: checked_invariants(),
// then each registered checker's labels not listed before.
std::vector<core::StaticText> all_checked_invariants();

// --- The complete validator (T-M01-06e) -------------------------------------
//
// find_all_violations, then the flow-start presence checks of T-M01-06e:
// the first bar of every flow has a global key (SPEC-001-INV-011, key part)
// and every flow has a tempo mark at its start (SPEC-001-INV-038).
// [confirm] SPEC-001-INV-011/INV-038 hold for every committed revision, so
// these belong in the full validator; validate_all keeps them out for now
// because the test fixtures of T-M01-06c and T-M01-06d (which this task may
// not edit) build flows with neither a key nor a tempo mark and require
// validate_all to pass. The coordinator may make validate_all run them once
// those fixtures add a key and a tempo mark at each flow start.
[[nodiscard]] core::Result<std::vector<Violation>>
find_complete_violations(const Score& score) noexcept;
[[nodiscard]] core::Result<void> validate_complete(const Score& score) noexcept;
// The labels of the flow-start presence checks (SPEC-001-INV-011,
// SPEC-001-INV-038).
std::span<const core::StaticText> flow_start_invariants() noexcept;

// --- The document validator (T-M01-06f) -------------------------------------
//
// find_complete_violations, then the layout presence checks of T-M01-06f:
// exactly one full-score layout and exactly one part layout per player
// (SPEC-001-INV-042, presence part), and the full score shows every player
// (SPEC-001-R-112, "full score: all players").
// [confirm] SPEC-001-INV-042 holds for every committed revision, so these
// belong in the full validator; validate_all and validate_complete keep them
// out for now because the test fixtures of T-M01-06b to T-M01-06e (which
// this task may not edit) build players without layouts and require those
// validators to pass. The consistency part of INV-042 (at most one full
// score, one part layout per player, part layouts with one player, no
// duplicates) is in validate_all. The coordinator may fold these checks into
// validate_all once the fixtures create their layouts.
[[nodiscard]] core::Result<std::vector<Violation>>
find_document_violations(const Score& score) noexcept;
[[nodiscard]] core::Result<void> validate_document(const Score& score) noexcept;
// The labels of the layout presence checks (SPEC-001-INV-042,
// SPEC-001-R-112).
std::span<const core::StaticText> layout_presence_invariants() noexcept;

// The pitch range of SPEC-001-INV-025: C-1 to G9 by spelling, semitone 0 to
// 127, alteration in [-3, +3].
bool concert_pitch_in_range(const SpelledPitch& pitch) noexcept;

} // namespace jubelle::model
