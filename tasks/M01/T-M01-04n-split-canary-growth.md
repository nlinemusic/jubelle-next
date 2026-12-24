# T-M01-04n Split-canary insertion check and 4g region growth (SPEC-906 v0.5 R-141, R-106, R-135)
**Branch:** `impl/m01-t04n-canary-4g` from the reviewed T-M01-04m commit `f7d6f2a` plus one coordinator commit. **Authorised** by OD-926. Read `tasks/README.md`, the T-M01-04h, 04k and 04m rows of `tasks/REVIEWED.md`, and SPEC-906 v0.5 (`specs/approved/`) §5.11, §5.15, §8 first. You may read the scanner source and corpus.

**Fact (CAL-006, new plant draws):** the split canary is missed on seeds 6 and 7: one part (in a control file) is located exactly; the other (in a host file) gets an L-TOK region running 5 and 10 host lines past the part. T-M01-04h's insertion check places parts only where no boundary k-gram can match the twin, but T-M01-04k widened region growth from 3g to 4g, which the check does not account for.

**Owns:** `tools/simscan/` (canary placement and its check only), `tests/tools/simscan/` tests, record `calibration/records/CAL-007.json`, PROVENANCE entries. **Never** relax R-106's exact-location criterion, change detection or growth, plants, targets or controls, or touch `negative/reimpl-gpt/`.

**Do:** make the canary's insertion check consistent with the scanner's actual region growth (4g for R-72 regions, 3g for the split rule), so a part is placed only where the expected location is well-defined; explain the root cause. Run seeds 1–8 for both plant draws and seeds 9–16 for the new draw, and write CAL-007. R-135: no figure lower than CAL-006 for any seed and draw; the split canary must be detected everywhere. Do not classify candidates.

**Acceptance:** CI green; guard and `provenance.py check --tier pr` before each commit; **push your commits**. Trailers in the final paragraph: `Implements: SPEC-906-R-141, SPEC-906-R-106, SPEC-906-R-110`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-04n`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 15 lines.
