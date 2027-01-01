# T-M02-DOT-input-tie-locality — local note-entry tie reference repair

Owner authorized additional independently implementable performance tasks, 31 Dec 2026. Base `impl/m02-t08-base` exact 021289637ff63c33ab18b80129a9af13bfa3433e. Separate branch `impl/m02-dot-input-tie-locality`. Scope one production source (`src/editing/input_commands.cpp`), separate tests, test registration and provenance. No changes to paste, editing command pipeline, rhythm tidy, time insert, other branches or scanner. No legacy/competitor/comparison material; CLEANROOM.md and pinned approved-copy SPEC-021 v0.8 R-049, R-205, R-219; SPEC-001 v0.5 INV-026/INV-027. Existing proprietary licence and adopted Catch2 D-03; no dependency introduced.

## Investigation and safe change

The existing input reference-repair stage collects touched notes and incoming ties, then rebuilds the full `model::ContentIndex` for any nonempty candidate set. A note entry targeting an otherwise unrelated direct event in a dense bar can touch the incoming tie at its first event. Existing editing-only `bar_place`/`adjacent` helpers can find the direct note's precise bar-local time without the global index, but they are **not** generally equivalent to ContentIndex: their two-note tremolo placement differs (full member duration and same origin vs sequential half-duration); grace endpoint positions can coincide on a barline across bars. Do not use this local helper for those cases.

The input-only stage now takes the conservative local route only for both endpoints direct ordinary positive-duration voice items with no nesting, explicit duration or bar-rest in those voices, and in-bounds placement. Pitch and instrument checks, candidate set, iteration order, original primitive application remain. Any unsupported or failed placement uses the established whole-content index, constructed lazily once per stage. A pitch mismatch cannot require a time calculation. Cross-bar adjacency uses existing exact bar duration and flow order. Complex rhythm locality and global input.start index are deliberately deferred; no broader R-219 conformance is claimed.

## Correctness

One genuine Catch2 test source linked first to the exact unmodified optimized baseline, then to the same objects replacing only input_commands.cpp.o. 3,349 assertions in three cases passed on **both** baseline and patch. Independent ContentIndex time oracle, direct synthetic two-staff/two-voice score (248 candidate pairs), exact tuplets (triplet eighths), sequential two-note tremolo, before/after grace groups on a barline (110 candidate pairs), note-pitch changes on incoming cross-bar ties, actual input overwrite and exact undo/redo. Each candidate verifies correct retained/removed tie primitive, unchanged original score, model validation. No expectation changed; no defect in existing stage semantics found. The unrelated editing-local helper behavior for tremolo/grace remains unmodified.

Strict GNU C++20 Release `-O2 -DNDEBUG -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -DJUBELLE_SINGLE_THREAD=0 -DJUBELLE_SANITIZER_BUILD=0`, pinned genuine Catch2 v3.16.1 archive SHA-256 d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d. Shared baseline 88 exact-base module objects, test compiled once. 

## Actual phase-timed A/B

Identical original ORCH-like dense fixture (40 staves × 300 bars, 168,000 notes), staff 0 direct voice, bar index 148 event 9; not itself tied but same bar contains incoming tie. Real pipeline stage wrapper measures only reference-repair, and entry measures the actual note-entry key command, not input.start. Two warmups then 20 samples per binary, exclusive CPU timing window; nearest-rank statistics. Tests separately validate the changed note, full model validity, exact undo and redo. `JUBELLE_DOT_TIE_FULL=1 build-dot/{baseline,fixed} '[input-tie]' --reporter compact`, each passed 177 assertions.

| Measured phase | Baseline median / p95 / max | Patched median / p95 / max |
|---|---:|---:|
| Reference repair | 204.252 / 332.346 / 385.819 ms | 0.0416 / 0.1216 / 0.1627 ms |
| Complete note entry | 208.457 / 340.621 / 390.180 ms | 0.946 / 2.400 / 2.746 ms |

Measured note-entry p95 falls about 142× (99.3% reduction). Reference-repair was the dominant phase and the local path removes that global index in this fixture. This is a descriptive same-machine comparison, not SPEC-021-R-205 target-machine acceptance; p95 still above the specified 1 ms. Complex timing fallback, selected-event input.start, full RD-2/RD-3 scaling matrix, project Clang CI and native platforms remain unverified by these timings. Guard clean; PR provenance nine passes, nine expected skips. No merge or scan.
