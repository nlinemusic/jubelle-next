# T-M01-11 Score generator and the M01 exit measurements (fresh implementation)
**Branch:** `impl/m01-t11-generator-bench` from the reviewed `cand/m01` commit `ef076ae` plus one coordinator commit. **Authorised** under OD-917/OD-922 (finish M01). Read `tasks/README.md` and the T-M01-06b..06h, 08a and T-M01-10 rows of `tasks/REVIEWED.md` first.

**Owns:** `tests/jg1/` (extend T-M01-08a's planning into real model documents), a new `bench/` folder (or `tests/bench/`) with its CMake entries, a new `tools/m01-report/` only if needed for the results file, PROVENANCE entries. **Do not edit** `src/` except adding a small public helper to the model **only if unavoidable** (report it); never change any test expectation or detection parameter.

**Do (M01 exit criteria, ROADMAP M01; SPEC-900 v0.6 budgets; BENCHMARKS-AND-TESTING §2.3):**
1. **Generator:** turn the JG1 plans into actual model documents, deterministically, for **ORCH-40×300** and **BB-18×200** (SPEC-900 Appendix A); same seed, byte-identical canonical dump (SPEC-001-R-208); every invariant holds under the full validator.
2. **10⁶ property sequences:** run 10⁶ random primitive-operation sequences preserving the invariants in Release, sharded so it fits CI time; record the count actually run.
3. **Snapshot cost:** a single-note edit on ORCH-40×300 must publish a snapshot in ≤ 50 µs (O(change)); measure median and p99; measure separately with the model's whole-document validation off and on, and report both (T-M02-02 found validation dominates).
4. **Model memory:** measure ORCH-40×300 against ARCHITECTURE §8.7's budget.
5. Write `M01-RESULTS.md` (in your owned folder): each criterion, measured value, machine, and pass/fail, honestly; a miss is reported as a miss.

**Acceptance:** CI green; guard and `provenance.py check --tier pr` before each commit; batched pushes. Trailers in the final paragraph: `Implements: SPEC-900-R-23, SPEC-900-R-25, …`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-11`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 25 lines with the measured numbers.
