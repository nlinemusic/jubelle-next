# Claude review handoff: T-M01-06 exploratory model implementation

**Branch:** `impl/m01-t06-model-structure`  
**Current head:** `42e3b713eb0d7d564de75a066dcbf8b9320afe07`  
**Base/task:** T-M01-06, SPEC-001 v0.5, base `ae01f97` as stated in the task  
**Status:** Exploratory implementation only. It has NOT been compiled, tested, sanitizer-checked, clean-room checked, or accepted. Do not assume it builds.

## Work added in this session

The following commits are stacked on the existing feature branch; no merge or PR was created:

- `71002a0` — strengthened score validation for mirror staff sources, duplicate voices, irregular event duration, visible spaces and duplicate chord pitches; added tests.
- `a14efb8` — added immutable `add_instrument`, `add_staff`, `add_cell`, `replace_voice_items`, and `remove_player` operations with full-score validation and snapshot-preservation tests.
- `46eccc8` — added meter group/value types, exact meter-duration calculation, flow meter maps, default 4/4 maps for new scores, meter/bar consistency checks, `Position`, and position validation.
- `6f88ac1` — added `add_flow` and `remove_instrument` lifecycle operations.
- `81423c0` — made flow participation explicit for cells and added immutable `set_flow_participation`.
- `42e3b71` — tightened meter validation, staff-shift target checks, staff size-factor checks, tuning-offset range checks and written-spelling override consistency; added tests.

## New public model operations

See `src/model/include/jubelle/model/operations.h`:
- `meter_bar_duration`
- `validate_position`
- `add_flow`
- `set_flow_participation`
- `remove_instrument`
- `add_instrument`
- `add_staff`
- `add_cell`
- `replace_voice_items`
- `remove_player`
- Existing `make_score`, `add_player`, `append_bar`

Operations use persistent-vector path-copying and return a new `Score`. Full validation is run before returning a changed score. `add_cell` allocates fresh event/note IDs. `replace_voice_items` expects callers to supply IDs allocated by the score and validates the resulting snapshot.

## Immediate review / likely blockers

1. **Compile and test first.** No local toolchain or GitHub Actions execution was available in this session. Run the task's configured CMake build and `jubelle_model_tests`; report exact errors before extending features.
2. Check whether the new public `meter_bar_duration` wrapper and internal helper have correct linkage and whether the model code compiles with the repository's compiler/warning policy.
3. Check all tests in `tests/model/model_structure_test.cpp`, especially the tests that construct scores manually, and ensure all cells' player IDs are present in `flow.participating_players`.
4. Review `replace_voice_items`: it does not yet implement the full SPEC-001-R-209 identity/delete-reference semantics or expose a formal ID allocation transaction. It only replaces the event sequence and validates the resulting score.
5. Review deletion operations against the full §6.3 policies. `remove_player` and `remove_instrument` currently remove owned cells and the player participation entries (for player deletion), but the model does not yet contain instrument-change maps, ties, attachments, spanners, or reverse-reference indexes.
6. Meter support is partial: no local meter timelines, no full additive/interchangeable display behavior, no meter-change mutation, no derived prefix-sum index, and no Position-to-flow-time / flow-time-to-Position conversions.
7. The model still lacks major §5.5–§5.7 data: player groups, instrument range overrides, drum-kit definitions/components/variants, tablature tunings, clef timelines, tuplets and nested tuplets, grace groups, tremolos, tie references, note accidental/notehead/visibility/playback fields, and extension stores.
8. Validator coverage is partial. Missing/deferred checks include meter/key start-state (key map not yet modeled), local meter alignment, tuplets, grace notes, tie invariants, string/fret assignment, drum-kit component references, and full cross-staff/active-instrument rules.
9. Property-based tests (10^5 operation sequences), equality/canonical dump tests, inverse primitive tests, sanitizer/TSan presets, and performance benchmarks are not implemented.
10. The task's provenance rules have not been satisfied: no `cleanroom_guard.py` or `provenance.py check --tier pr` was run; commit trailers required by the task were not added. The new per-unit JSON records are exploratory. Root `PROVENANCE.md` is outside the task's owned paths and needs the coordinator to add its rows and SHA-256 records.

## Suggested next development pass

- First build and fix every compiler/test failure.
- Add explicit API for allocating IDs in a working score snapshot; make `replace_voice_items` reject foreign/unallocated IDs and implement R-209 identity semantics.
- Implement remove-bar / remove-flow policies only after their reference semantics are represented.
- Add local meter timelines and meter-change operations; then tuplets, grace groups, tremolos and complete note data.
- Extend tests by invariant ID for every newly implemented field/operation, then add seeded 10^5-operation property tests.

**Do not merge this branch or represent it as accepted/clean-room verified.**