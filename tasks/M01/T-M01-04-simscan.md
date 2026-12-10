# T-M01-04 The similarity scanner (our own)
**Branch:** `impl/m01-t04-simscan` from the reviewed T-M01-03 commit `eebb7d7` (top of the reviewed stack). **Owns:** `tools/simscan/`, `tests/tools/simscan/` (including the invented calibration corpus). Read `tasks/README.md` first.

**Owner decision OD-902:** our own scanner, built from SPEC-906's methods; no GPL scanning tools. **You write the scanner only. You never see, fetch or use the comparison corpus (MuseScore or any other program's code) and never run a real scan;** a separate operator does that in an isolated environment (SPEC-906 §5.10, OD-903).

**Specs:** SPEC-906 §5.11 (detection lanes, normalisation, thresholds), §5.12 (what the scan may report: locations in our code only, fixed fields), §5.15 (self-test and calibration with an **invented** "foreign" corpus and planted copies), §5.16 (winnowing: Schleimer, Wilkerson and Aiken 2003, and the other public techniques), R-66 (written without access to the corpus), R-71 (fingerprints), §8 targets, §9 tests.

**Do:** a Python 3 tool (standard library only, unless the task is amended) implementing the L-TOK lane (normalised C++ tokens, k-grams, winnowing) and the L-TXT, L-HASH and L-ID lanes as specified; report output limited to the §5.12 fields; the calibration suite from §5.15 using only code you invent.

**Acceptance:** calibration recall and false-positive targets met on the invented corpus; the report never contains corpus text (a test plants unique strings in the invented corpus and checks they never appear in output); guard clean.
