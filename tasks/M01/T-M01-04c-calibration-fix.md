# T-M01-04c Scanner calibration fix
**Branch:** `impl/m01-t04c-calfix` from the reviewed T-M01-04b commit `484761b`. **Owns:** `tools/simscan/`, `tests/tools/simscan/` except `calibration/negative/reimpl-s2/*.cpp` and `calibration/negative/reimpl/DESCRIPTIONS.md` (the independent controls must stay exactly as written). Read `tasks/README.md` first.

**Situation:** with the independent re-implementations from T-M01-04b (a different session, R-104 (a)), calibration fails on every seed: **T-CAL-6** (L-TOK 3 candidates in 745 negative-control lines = 4.03/1,000 against 0.5; other lanes 0) and, on seed 2 only, the **canary** (T-CAN). All other targets pass.

**Do:**
1. Find out which control files and regions produce the L-TOK candidates, and why (shared idiom, short algorithm shapes, normalisation, candidate rule).
2. Find and fix the cause of the seed-2 canary miss. A canary miss is a scanner defect, never a tuning matter.
3. Fix T-CAL-6 only by means the specification provides: the lane parameters and candidate-rule numbers that SPEC-906-R-71/R-72 mark as proposals to be confirmed by calibration (R-109), and the boilerplate part of the commons filter (R-76 (c)) written from general programming knowledge. **Never** edit, exclude or special-case the negative controls, and never add anything to the filter that is derived from the controls' specific code rather than from a general idiom. Every other target (recall, localisation, below-k, host-code false positives, canary, validator, self-recall) must still pass on seeds 1 to 4.
4. If T-CAL-6 cannot be met without breaking another target, stop and report the trade-off with figures instead of choosing. That is a decision for the owner.
5. Record the chosen parameters and filter version as the specification requires; update the expected-failure marking and the comment above `test_T906_CAL_every_target_met` to match the result; add T-M01-04b's history entry to `calibration/PROVENANCE.json` (its commits `91270d3` and `484761b`: manifest edit and removal of the two old re-implementation files).

**Report:** cause of each candidate and of the canary miss, each change with its reason, calibration results per target and seed, `[confirm]` items, CI run and final hash.
