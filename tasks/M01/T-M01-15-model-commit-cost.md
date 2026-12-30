# T-M01-15 Model commit cost and the incremental-validation cache (follow-up of T-M01-14 and T-M02-06)
**Branch:** `impl/m01-t15-commit-cost` from the reviewed T-M02-06 commit `3363895` (contains cand/m01 f9084a2 and T-M02-06) plus one coordinator commit. **Authorised** by OD-919 and OD-922. Read `tasks/README.md` and the T-M01-12, T-M01-13, T-M01-14 and T-M02-06 rows of `tasks/REVIEWED.md` first.

**Owns:** `src/model/` (behaviour-preserving changes only), `tests/model/` (new tests; earlier tests unedited), the benches, PROVENANCE entries. **Do not edit** `src/editing/` (except call sites needing a mechanical change, listed in the report), other modules, `tools/`, `.github/`, `specs/`, `tasks/`.

**Do:**
1. **Scoped validation for cell deletions.** Today any transaction that deletes a cell falls back to whole-document validation (about 130 ms of T-M02-06's 230 ms on BB-18×200 for R-210). Make incremental validation cover deletions, so the result always equals full validation (property-tested), and measure R-210 (target ≤ 30 ms p95) and `voice.move` on ORCH-40×300 (R-205, 1 ms p95).
2. **Bar map per snapshot.** The flow's bar map is rebuilt on every command (11 % of `voice.move`); keep it with the snapshot, structurally shared, rebuilt only for changed flows. Snapshot acquire must stay allocation-free and superseded-snapshot size within T-M01-13's figures.
3. **Cache bug hunt.** T-M02-06 once saw redo of a large paste fail in a long live session (fresh documents fine; both validators accept the result), suspected stale incremental-validation cache state. Write a long-session property test (≥ 10⁵ mixed edits and undo/redo on one document, Release, honouring `JUBELLE_PROPERTY_CASES`) that compares incremental and full validation after every step; fix what it finds, with a failing-first regression test.
4. Memory budget (≤ 120 MB, ≤ 800 B/event on ORCH) and canonical dumps (byte-identical) must stay as T-M01-13 left them.

**Acceptance:** all earlier tests pass; Linux CI 9/9; guard and `provenance.py check --tier pr` before each commit; push in stages. Trailers in the final paragraph: `Implements: …`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-15`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 20 lines with before/after figures.
