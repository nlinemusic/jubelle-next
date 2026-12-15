# Claude review handoff: T-M01-06 exploratory model implementation

**Branch:** `impl/m01-t06-model-structure`  
**Current head:** `9cc1605955aa6587cf4c9567bf463061bb010592`  
**Task:** T-M01-06, SPEC-001 v0.5  
**Status:** Exploratory implementation only. It has NOT been compiled, tested, sanitizer-checked, clean-room checked, or accepted. Do not assume it builds.

## Work completed in this session

The work is stacked on the existing feature branch. No merge, PR, or change to `main` was made.

- Strengthened structural validation: global ID uniqueness, mirror-staff source constraints, duplicate cell keys, duplicate flow participants, flow participation ownership, voice number uniqueness/range, bar duration sums, chord emptiness and duplicate pitches, space visibility, irregular event duration, bar-rest exclusivity, staff-shift targets, pitch spelling and tuning-offset bounds.
- Added immutable operations: `allocate_ids`, `add_player`, `add_instrument`, `add_staff`, `add_flow`, `set_flow_participation`, `add_cell`, `replace_voice_items`, `append_bar`, `remove_instrument`, and `remove_player`.
- Added exact meter groups, beat grouping, meter maps, default 4/4 opening meter, same-duration global meter changes, and Position validation.
- Added drum-kit/component/variant and tablature-tuning data structures and basic reference validation for percussion and tablature staves/notes.
- Changed custom metadata fields to explicit ordered name/value pairs.
- Added tests for the new operations, invariants, and snapshot immutability.
- Added this handoff. The per-unit provenance record must be written by the coordinator, not this implementation session.

## Commit stack created by this session

- `71002a0` — strengthened score invariants and tests.
- `a14efb8` — immutable player/instrument/staff/cell operations, voice replacement, player deletion.
- `46eccc8` — meter and Position data/validation.
- `6f88ac1` — flow and instrument lifecycle operations.
- `81423c0` — flow participation setter and strict cell participation invariant.
- `42e3b71` — note, staff-shift and meter invariant tightening.
- `d0a4009` — exploratory provenance records and initial handoff.
- `0049e88` — corrected participation-specific invariant test setup and duplicate-cell test.
- `52f121d` — mirror-source reference remapping when inserting instrument subtrees.
- `5978457` — mirror-source remapping test.
- `50006b0` — immutable ID reservation.
- `087b792` — same-duration global meter-change operation.
- `ea11ba7` — drum-kit, tablature-tuning and percussion references.
- `ff0dd52` — range and library value validation.
- `d4c9af7` — custom metadata field and staff insertion tests.
- `1254a7e` — default-constructible neutral pitch/interval values.
- `9cc1605` — drum-kit and tablature library lifecycle operations.

## Immediate review blockers

1. **Build and run the tests first.** No local compiler/toolchain or GitHub Actions execution was available. The push returned no workflow runs. Run the configured CMake build and `jubelle_model_tests`; fix all compile/test failures before adding more code.
2. Review the new `Meter`, `MeterGroup`, `MeterChange`, `Position`, `DrumKit`, `DrumKitComponent`, `TablatureTuning` and related fields against SPEC-001 v0.5, including enum ranges and exact defaults.
3. Check `meter_bar_duration` and `set_meter_at_bar` carefully, especially open meters, additive/interchangeable groups, changes at the first bar, and changes inserted between existing meter changes.
4. Check the new tests. In particular, the original voice-number tests were adjusted to include participating players so they exercise the intended invariant rather than failing on cell ownership first.
5. `replace_voice_items` is not yet a complete SPEC-001-R-209 implementation. It validates the new score and allows surviving IDs, but does not produce a primitive/change summary, apply all on-delete reference policies, or prove that new IDs were allocated by the destination document. `allocate_ids` now provides an immutable reservation mechanism but still needs to be integrated with a formal transaction layer.
6. `remove_player` and `remove_instrument` remove owned cells and update player participation where applicable, but complete §6.3 policies cannot be implemented until instrument changes, attachments, ties, spanners, linked passages, reverse references and other referenced objects exist.
7. Meter support is partial: no local meter timelines, key map, clef timelines, meter changes with re-barring, O(log B) prefix-sum index, or Position/flow-time conversions.
8. Other missing §5.5–§5.7 data includes player groups, full catalogue/range semantics, instrument-change maps, clef timelines, tuplet containers/nesting, grace groups, tremolos, tie references, note accidental/notehead/visibility/playback properties, and extension stores. The current unpitched component reference is an ID, but full kit import/export and playback semantics remain deferred.
9. Full invariant coverage is not present. In particular, active-instrument constraints, all reference policies, written pitch edge cases, fret derivation, tuplets, grace notes, ties, and the full score-wide ownership/reference graph remain incomplete.
10. Property tests for 10^5 seeded operation sequences, canonical equality/dump tests, inverse primitive tests, sanitizers/TSan, and performance benchmarks are not implemented.
11. Task process gates are still outstanding: no `cleanroom_guard.py`, `provenance.py check --tier pr`, compiler, tests, sanitizer, or CI run was performed. Commits do not have the task-mandated Claude coauthor trailer; do not add a fabricated trailer. The coordinator must update `src/model/PROVENANCE.json`, create `tests/model/PROVENANCE.json`, and update root `PROVENANCE.md` with the required hashes and attribution. ENV-I must not author those records.

## Recommended next actions for Claude

1. Build the branch and fix every compiler/test failure.
2. Review the diff against the exact approved SPEC-001 v0.5 text; reduce or correct any unsupported assumptions.
3. Implement the missing score-model fields and invariants in §5.1–§5.7, especially clef timelines, tuplets, grace groups, ties, and instrument-specific ranges.
4. Complete primitive semantics (Create/Delete/Set/Move/ReplaceItems/AllocateIds), inverse records, delete policies, canonical equality and deterministic dump.
5. Add seeded property tests (at least 10^5 sequences), then run all required CI/sanitizer presets and process gates.

**Do not merge this branch or represent it as accepted or clean-room verified.**