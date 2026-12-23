# T-M01-04i Scanner tooling: public-standard filter sources, R-143 length bound, span and type-1 measurement; CAL-003 (OD-925)
**Branch:** `impl/m01-t04i-tooling` from the reviewed T-M01-04h commit `a9c3c99` plus one coordinator commit. **Authorised** by OD-925. Read `tasks/README.md`, SPEC-906 v0.5 in `specs/approved/` (§5.11 R-70, R-76; §5.20 R-137, R-138; §5.21 R-143, R-144; §8) and the investigation summary below first. You may read the scanner source and the calibration corpus.

**Investigation facts (INV-001):** (1) no R-76 (b) public-standard source is loaded; the two base-64 alphabets (RFC 4648 §4 Table 1, §5 Table 2) and one-entry-per-line tables fixed by a standard fire L-TXT/L-HASH; (2) R-143 is not implemented (`Commons.add_file` adds boilerplate without a length bound or a recorded maximum length; some entries exceed t); (3) no tooling computes the span and the longest type-1 stretch that R-137/R-138 require; (4) `#include` header names normalise to ID, creating 2 candidates and stretching 9 regions.

**Owns:** `tools/simscan/`, `tests/tools/simscan/` tests, a new folder `tests/tools/simscan/calibration/standards/` for R-76 (b) source material (write the RFC 4648 alphabets and value tables **from the RFC's published text yourself**, cite section numbers, no other standard unless it covers a listed candidate), a new record `calibration/records/CAL-003.json`, PROVENANCE entries for what you change.

**Do:**
1. Load R-76 (b) public-standard sources into the commons filter from `standards/`, each entry recorded with its source and section.
2. Implement R-143: every R-76 (c) entry has a maximum token length below t; a calibration with a longer entry ends `error`; record each entry's length.
3. Compute, for every candidate, the **span** and the **longest type-1 stretch** in normalised tokens, as R-137 defines them, and put them in the record and the report.
4. **Do not change** R-70 normalisation (the `#include` effect is reported, not fixed; if you believe a fix is needed, describe it in your report only).
5. Run seeds 1 to 4 and write CAL-003 with the full R-110 content. **R-135:** every recall, localisation, canary and split-canary figure must be equal or better than CAL-002 on every seed; if not, do not commit the change, stop and report. Do not classify candidates.

**Acceptance:** CI green; guard clean and `provenance.py check --tier pr` 0 failed before each commit. Trailers in the final paragraph: `Implements: SPEC-906-R-76, SPEC-906-R-137, SPEC-906-R-138, SPEC-906-R-143, SPEC-906-R-110`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-04i`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 20 lines: figures CAL-002 vs CAL-003 per seed; candidates removed and why; span/type-1 of the remaining candidates.
