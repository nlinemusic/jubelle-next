# T-M01-04g Plant configuration and first full calibration record (SPEC-906 v0.5 R-145 D1 and D3, R-110)
**Branch:** `impl/m01-t04g-calibration` from the reviewed T-M01-04f commit `cad0509` plus one coordinator commit. **Authorised** under OD-917/OD-919/OD-920. Read `tasks/README.md` and SPEC-906 v0.5 in `specs/approved/` (§5.15, §5.20, §5.21, §8, §9) first. You may read the scanner source (`tools/simscan/`) and the whole calibration corpus.

**Owns:** `tools/simscan/` **only** for (a) reading the new manifest key `reimplementations_s3` and the new foreign project `pseudo-gamma` into the calibration, and (b) plant generation counts and split-across-files plants; the calibration params file only for plant counts; `tests/tools/simscan/` tests; a new calibration record file under `tests/tools/simscan/calibration/records/` (R-110); the PROVENANCE history entries of the units you change.

**Never change:** any detection parameter (k, t, R_min, g, containment, L-TXT/L-HASH/L-ID thresholds), normalisation, the commons filter, any §8 target, or any existing corpus or control file. R-135: nothing you do may lower recall, localisation or canary results; if a change would, stop and report.

**Do:**
1. Make the calibration include control (a) `reimpl-s2` **and** `reimpl-s3`, the idiom controls (b), and foreign projects including `pseudo-gamma`.
2. Configure plant generation so that, pooled over seeds 1 to 4, there are **at least 10 planted copies per transformation and size band**, including at least 2 type-1/type-2 and 2 type-3 split-across-files plants (R-145 D3), plus the split canary (R-141).
3. Run the calibration for seeds 1 to 4 and write the **R-110 record**: per lane and transformation, recall and localisation with plant counts; the canary and split canary; and the raw false-alarm candidate counts, lines and rates per lane, reported **separately for (a), (b) and pooled** (R-136, v0.5). Lines are non-blank physical lines (Q-906-17).
4. Do **not** classify any candidate (that is the isolated operator's job, R-137/R-139). List candidates only by ID and location.
5. Update the expected-failure marking of the "every target met" test only if every detection target is met; report every miss as measured.

**Acceptance:** CI green; guard clean; `provenance.py check --tier pr` 0 failed before each commit; batched pushes. Trailers in the final paragraph: `Implements: SPEC-906-R-110, SPEC-906-R-136, SPEC-906-R-141, SPEC-906-R-145`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-04g`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 30 lines: every target per seed as measured; plant counts per transformation and band; false-alarm counts and rates for (a), (b), pooled per lane, against the v0.5 ceilings and hard cap; files changed and why.
