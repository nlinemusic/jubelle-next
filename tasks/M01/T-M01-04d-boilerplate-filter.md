# T-M01-04d General programming-pattern exclusions (commons filter, R-76 (c))
**Branch:** `impl/m01-t04d-boilerplate` from the reviewed T-M01-04c commit `ae01f97`. **Owns:** `tools/simscan/commons/` (boilerplate list and its version), the filter-version and calibration-record fields that a filter change requires (R-109, R-110), and the provenance records for these. Read `tasks/README.md` first.

**Owner decision OD-912, option (b).** The scanner's calibration misses T-CAL-6 (false positives on independent re-implementations, SPEC-906 §8) while every detection target and the canary pass. You write the **boilerplate part of the commons filter** that SPEC-906-R-76 (c) provides: "a boilerplate list written by an ENV-I session from general programming knowledge (include guards, trivial accessors, common loop shapes)". You work **independently**: you must not know which code is flagged.

**Strict reading limits (stricter than the preamble; they take priority):**
- You may read: `tasks/README.md`, this file, SPEC-906 in `specs/approved/`, `tools/simscan/` (source, `commons/`, `--help`) and `tests/tools/simscan/test_simscan.py`.
- **Never open, list or search anything under `tests/tools/simscan/calibration/`** (pseudo-foreign code, canary, controls, re-implementations, descriptions, manifest), any `PROVENANCE.json` note about calibration results, `tasks/REVIEWED.md`, or earlier task files `tasks/M01/T-M01-04b*` and `T-M01-04c*`. Never run the scanner against individual calibration files or print candidate locations; run only `simscan.py calibrate` and read its summary figures (per-target results and counts).
- Never derive a filter entry from a calibration result. Write the list first, commit it, then calibrate.

**Do:**
1. From general programming knowledge only, write a list of everyday C++ (and, where the filter supports them, Python/CMake) idioms that are not evidence of copying: common container idioms, standard loop and search shapes, standard sort/compare patterns, RAII and accessor boilerplate, standard encodings and arithmetic helpers that have one natural form, and similar. Aim for breadth across common programming, not any particular domain. Write each entry as general code in the filter's existing format, with a one-line reason. **Commit the list before any calibration run** (this commit is the evidence of independence).
2. Bump the filter version as the specification requires.
3. Run the calibration on seeds 1 to 4. Change **no** lane parameter (k, t, R_min, g), no tokenizer, no candidate rule, no test, and nothing under `calibration/`.
4. Report, per seed: every target's result, with L-TOK false positives in the negative controls, false positives on host code, recall per transformation, localisation, below-k reports, canary detection, validator, self-recall.
5. If every target passes on every seed, update the expected-failure marking of `test_T906_CAL_every_target_met` and record the calibration as R-110 requires. If any target fails (including if the filter lowers recall), **stop and report the measured figures**; do not iterate on the list after seeing results. File-specific exemptions are forbidden.

**Report:** the list's commit hash (before calibration), number of entries by category, results per target and seed, `[confirm]` items, CI run and final hash.
