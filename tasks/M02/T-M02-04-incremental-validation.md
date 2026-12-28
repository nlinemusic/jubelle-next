# T-M02-04 Incremental model validation, so edits meet ≤ 2 ms model work (fresh implementation)
**Branch:** `impl/m02-t04-incremental-validation` from the reviewed T-M02-03 commit `82c1b27` plus one coordinator commit. **Authorised** by OD-922. Read `tasks/README.md` and the T-M01-06b..06h, T-M02-01..03 rows of `tasks/REVIEWED.md` first.

**Fact:** T-M02-02 and T-M02-03 measured the full edit pipeline at 30–126 ms on an 18-staff × 200-bar score, almost all of it the model validating the **whole document** on every transaction. M02's exit criterion is edit-operation latency ≤ 2 ms of model work on ORCH-40×300.

**Owns:** `src/model/` validation and transaction-commit code (`validate.*`, the commit path of transactions, and any change-set bookkeeping they need), `tests/model/` (new tests only; existing tests stay unedited and must pass), `src/editing/` only to remove its own workarounds if any, PROVENANCE history entries. **Do not** weaken any invariant, remove any check, or change any test expectation.

**Do (SPEC-001 §7, §8.2, §8.6, §8.7; SPEC-002 §5.9 build flavours):**
1. Validate **incrementally**: after a transaction, check only the invariants that the change set can affect (objects touched, their owners, referrers via the reverse index, affected bar maps and timelines), with the same error results the full validator gives.
2. Keep the **full** validator: it stays available, runs in Debug and test builds after every transaction where SPEC-002 §5.9 says checking is on, and is the reference.
3. **Equivalence property test:** at least 10⁵ seeded transaction sequences over every primitive kind, comparing incremental against full validation after each step (same pass/fail and the same violations); include deliberately broken documents.
4. Measure edit latency on the largest available test score (ORCH-40×300 if T-M01-11's generator exists on your branch; otherwise build an equivalent and say so), median and p99, full pipeline and model work separately.

**Acceptance:** tests by requirement/invariant ID; equivalence test green in Release, Debug and sanitizer builds; CI green; latency reported honestly (≤ 2 ms model work is the target; a miss is reported). Guard and `provenance.py check --tier pr` before each commit; batched pushes. Trailers in the final paragraph: `Implements: SPEC-001-R-…, SPEC-002-R-…`, `Authored-In: ENV-I`, `Jubelle-Session: T-M02-04`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 25 lines.
