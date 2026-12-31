# T-M02-07: the two selection implementations, and a proposed reconciliation

Prepared by the T-M02-07 integration agent (ENV-I) for the coordinator. Proposal only: neither implementation was changed in meaning or removed in T-M02-07.

## 1. What is on the branch

| | `src/editing` (Claude, T-M02-01..06) | `src/selection` (Astra T-M02-03-selection and slices; Dot's filters) |
|---|---|---|
| Value type | `editing::Selection` (`selection.h`): plain struct `{kind none/single/list/range, ids, flow, start/end RangeEnd{bar, offset}, staves}`, equality-comparable, freely constructible | `selection::Selection`: immutable value made only by `selection::Index` (private constructor), carries document ID, revision, view ID, anchor, `Range{flow, start/end Anchor, staves, anchor/active ends, anchor/active staff, Filter}` |
| Filter | `clipboard.h` `SelectionFilter` (voices 1–8, R-020 categories), passed beside the selection to copy/paste/edit commands (`[confirm] SPEC-021-R-021`: filter is view state) | `selection::Filter` (8-voice bitset, 16 categories, presets) stored inside the range |
| Operations | `note_input.h`: `select_single`, `add_to_list`, `remove_from_list`, `toggle_in_list`, `remap`, `describe_selection`; `restorable` for history; `edit_existing.h` range enumeration for edits | `Index`: `single`, `list`, `make_range`, `add/remove/toggle`, `change_filter`, `extend`, `extend_staff`, `to_list/to_range`, `enumerate`, `describe`, `tie_chain`, remap against a new snapshot, query `evaluate`/`apply`/`scan` (Find and Select), seeds |
| Used by | the command pipeline (`CommandResult::selection_after`), history steps (`selection before/after`, SPEC-020-R-04 item 4), note input, edit and clipboard commands | nothing outside `src/selection` and its tests yet |
| Requirements | SPEC-021 §6: R-017, R-018, R-020, R-021, R-022 (part), R-024, R-025; R-013 / SPEC-020-R-04 via `restorable` | SPEC-023 §5.1–§5.10: R-04..R-07, R-09, R-10, R-12, R-13, R-17, R-19..R-22, R-24, R-31..R-49 (part), R-51..R-75, R-81..R-90, R-164..R-166 (provisional slice, see `src/selection/README.md`) |

## 2. Where they overlap
- **The value itself.** Both define "a selection is none / single / list / range" (SPEC-021-R-017 = SPEC-023-R-05). SPEC-023-R-05 adds revision, view, anchor and active ends; the editing struct has none of these, so it cannot meet SPEC-023-R-07 (anchor kept), R-24 (stale-revision guard) or R-25 (one value per view).
- **Range enumeration** (SPEC-021-R-018/R-019 = SPEC-023-R-12a): implemented twice (`edit_existing.h` principal events; `Index::enumerate`). Dot's `SPEC-023 R-81 R-87 inner-note pitch order` test checks the selection side against SPEC-021-R-018 order; the editing side has its own tests.
- **List operations and remapping** (SPEC-021-R-022, R-024 = SPEC-023-R-15..R-21): two implementations. The editing `remap` takes successor hints (`replaced` map); `Index` remaps by IDs and positions. Their rules for a partly missing list may differ (editing: filtered, marked `[confirm] SPEC-021-R-013`).
- **Filter** (SPEC-021-R-020/R-021 = SPEC-023 §5.4): two types with the same content; categories enumerated separately.
- **Status-bar description** (SPEC-021-R-025): `describe_selection` and `Index::describe`.
- **Serial form** (SPEC-023-R-129/R-130): neither implements it yet; the editing header notes it is deferred to the SPEC-023 work.

## 3. What each covers that the other does not
- Only `src/editing`: integration with commands and history, `restorable` (undo never blocked by a stale selection), successor hints from commands, use in note input / paste destinations.
- Only `src/selection`: SPEC-023 query engine (criteria C1–C23 so far incl. Dot's five filters), Find next/previous, seeds, tie chains, extend by event/bar/flow edge, staff extension, layout/view awareness (real staves, visible staves, R-06, R-22), revision guard.

## 4. Proposed reconciliation (for a later task; owner/coordinator decision)
1. **One value type: SPEC-023's `selection::Selection`.** It is the superset required by SPEC-023-R-05 and is immutable (R-09). SPEC-023-R-02 places selection operations in the engine's editing layer; keep the code in `src/selection` as its own unit and let `src/editing` depend on it (no reverse dependency).
2. **Adapter stage first, no behaviour change.** Add conversion functions `editing::Selection <-> selection::Selection` (given an `Index` for the snapshot) and switch the command pipeline and history to store `selection::Selection` with its R-129 serial form once that exists. Keep `editing::Selection` as a deprecated alias until all call sites move.
3. **Single implementations of the shared rules:** range enumeration (SPEC-021-R-018/R-019), list operations, remap (merge the successor-hint input of the editing `remap` into `Index` remapping, SPEC-023-R-18), description (R-025) and the filter type. Each move is checked by running both test suites against the single implementation; where they disagree (e.g. partly missing list), raise a `[confirm]` to the owner instead of choosing.
4. **Ownership.** Per the owner's split in `tasks/README.md`, the SPEC-023 engine and its complex parts are Astra's and the simple filters and independent tests Dot's; the editing-side switch (pipeline, history, note input, clipboard) touches Claude's `src/editing`. Suggested order: (a) Astra or coordinator task for the R-129 serial form; (b) coordinator task for the adapter and pipeline switch; (c) removal of the duplicate editing functions after both suites pass.
5. **Performance budget.** `Index::build` currently scans the whole score (`for_each_object`); the editing functions are O(selection). Before the pipeline uses `Index` on every commit, measure against SPEC-023-R-23 (remap O(selection + change)) and SPEC-021-R-214.
