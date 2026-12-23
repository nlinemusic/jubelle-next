# T-M01-04k Report validator leak (T-VAL) and seed-7 localisation (SPEC-906 v0.5 R-107, R-80, T-CAL-5)
**Branch:** `impl/m01-t04k-validator` from the reviewed T-M01-04j commit `0ec7911` plus one coordinator commit. **Authorised** by OD-926 ("resolve ... scanner tooling gaps"). Read `tasks/README.md` and SPEC-906 v0.5 in `specs/approved/` (§5.10 isolation, §5.12 what the scan may report, R-80, R-107, §8 T-VAL and T-CAL-5) first. You may read the scanner source and the calibration corpus.

**Facts (T-M01-04j's extra check on seeds 5–8):** (1) **T-VAL fails on all of seeds 5–8**: the report validator's self-test accepted a planted leak, so foreign text could leave the isolated environment in a report. This is the most important item: the validator is the last guard of isolation. (2) Seed 7 localisation 94.48 % against the 95 % target (pre-existing).

**Owns:** `tools/simscan/`, `tests/tools/simscan/` tests, a new record `calibration/records/CAL-005.json` (seeds 1–8), PROVENANCE entries.

**Do:** (1) find exactly which planted leak shapes the validator accepts on seeds 5–8 and make the validator **stricter** so every planted leak is refused on seeds 1–16; add a regression test per shape; never relax what it refuses today. (2) Find why seed 7 localisation is below 95 % and improve localisation without lowering any other figure; if it can only be done by narrowing detection, stop and report instead. (3) Run seeds 1–8 and write CAL-005. **R-135:** no recall, localisation, canary or split-canary figure lower than CAL-004 on any seed 1–4. Report false-alarm counts honestly. Do not classify candidates.

**Acceptance:** CI green; guard clean and `provenance.py check --tier pr` 0 failed before each commit; **push your commits**. Trailers in the final paragraph: `Implements: SPEC-906-R-80, SPEC-906-R-107, SPEC-906-R-110`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-04k`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 20 lines.
