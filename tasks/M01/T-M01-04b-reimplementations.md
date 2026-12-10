# T-M01-04b Independent re-implementations for the scanner calibration
**Branch:** `impl/m01-t04b-reimpl` from the reviewed T-M01-04 commit `1b9abc5` (top of the reviewed stack). **Owns:** a new folder `tests/tools/simscan/calibration/negative/reimpl-s2/`, the `negative_controls` entry of `tests/tools/simscan/calibration/manifest.json`, and the removal of the old `negative/reimpl/` code files from the negative controls. Read `tasks/README.md` first.

**Why:** SPEC-906-R-104 (a) requires the re-implementations used as negative controls to be written by a **different session** from the one that wrote the pseudo-foreign code, given only plain-language descriptions. T-M01-04's own re-implementations do not meet that rule, and its calibration missed T-CAL-6. You are that different session.

**Strict reading limits for this task (in addition to the launch preamble):**
- You may read: `tasks/README.md`, this file, `tests/tools/simscan/calibration/negative/reimpl/DESCRIPTIONS.md`, the `negative_controls` entry of `manifest.json` (only that entry), SPEC-906 in `specs/approved/` (§5.15 and §8), and the command-line help of `tools/simscan/simscan.py`.
- **Never open, list or search** any other file under `tests/tools/simscan/calibration/` (the pseudo-foreign code, the canary, the idiom code, the stand-in dependency, the existing re-implementations), nor `tools/simscan/` source beyond `--help` output. You may remove the old re-implementation code files with `git rm` without opening them.

**Do:**
1. Write at least 10 re-implementations (more if DESCRIPTIONS.md describes more, up to all of them) in `negative/reimpl-s2/`, each written only from its description, in the language the description names (C++ unless stated). Write them as you naturally would; do not try to make them look different from anything.
2. Point the negative controls at `reimpl-s2/` instead of the old re-implementations (keep `DESCRIPTIONS.md` and the idiom controls unchanged). Add a unit provenance record for `reimpl-s2/` stating its session.
3. Run the calibration with seeds 1 to 4 exactly as the tool's help describes. **Do not change any scanner parameter, filter, threshold or other corpus file.** Report every target's result as measured, including any miss.
4. If every target is met, update the expected-failure marking of `test_T906_CAL_every_target_met` so the test is expected to pass; otherwise leave it.

**Report:** results per target and seed, which descriptions you implemented, `[confirm]` items, CI run and final hash.
