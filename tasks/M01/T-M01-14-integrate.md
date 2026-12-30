# T-M01-14 Integration into the M01 candidate, and fixes found in review
**Branch:** `impl/m01-t14-integrate` from the reviewed T-M02-05 commit `bef4a39` (contains T-M01-12, T-M01-13 and T-M02-01..05) plus one coordinator commit. A local branch `cand-m01` in your clone holds the current candidate `ef076ae` (the cross-platform fixes: MSVC portability, macOS scheduler, Windows name length, ASan timeouts). **Authorised** by OD-919 and OD-922. Read `tasks/README.md` and the T-M01-13 and T-M02-05 rows of `tasks/REVIEWED.md` first.

**Do:**
1. Merge local `cand-m01` into your branch (a normal merge commit; this is the only merge you may make). Resolve conflicts keeping both sides' meaning; record each non-trivial resolution in the commit message.
2. **Windows build:** fix MSVC C4459 at `src/model/include/jubelle/model/organisation.h` (`ObjectRef::visit_impl`, local `table` hides a global; rename) and anything else MSVC reports; `tests/platform/file_test.cpp` `geteuid` should already be fixed by the merge; confirm.
3. **Debug CI over the 30-minute limit** (also on unchanged code): make the Linux Debug job fit with margin without dropping any test, e.g. parallel ctest, a raised job timeout (at most 60 min) or both; no test may be skipped or reduced in Debug.
4. **T-M02-03 `grace.add` undo bug:** it builds the subtree out of canonical order, so undo fails when the event already has attachments. Fix it, add a failing-first regression test, and let T-M02-05's property test add grace notes through the real command again.
5. **`voice.move` latency:** bring p95 on ORCH-40×300 to R-205's 1 ms if it can be done inside `src/editing` without changing meaning; if not, measure and explain.
6. Run the manual Windows/macOS workflow yourself is not possible; the coordinator dispatches it. Get Linux CI fully green (9/9).

**Owns:** whatever the merge touches; `src/editing/`, `tests/editing/`, `src/model/include/jubelle/model/organisation.h` (the rename only), `.github/workflows/ci-linux.yml` and `CMakePresets.json` (item 3 only), PROVENANCE entries. **Never** change test expectations or case counts except the T-M02-05 property test's grace-note workaround (item 4), detection, `tools/simscan`, `specs/`, `tasks/`.

**Acceptance:** merge done; all earlier tests pass; Linux CI 9/9 green; guard and `provenance.py check --tier pr` before each commit; push in stages. Trailers in the final paragraph: `Implements: …` (for the fixes), `Authored-In: ENV-I`, `Jubelle-Session: T-M01-14`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 25 lines.
