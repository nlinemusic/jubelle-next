# T-M01-04q v0.9 blind set BS-003 (SPEC-906 v0.9 R-137 CT-3 item 10, R-139, R-140 item 3, R-144)
**Branch:** `impl/m01-t04q-blind-set-v09` from the reviewed T-M01-04p commit `38cfef6` plus one coordinator commit (task file, SPEC-906 v0.9 approved copy, pins, and a copy of reference set REF-002). **Authorised** by OD-926 and OD-932 (v0.9 approved). Read `tasks/README.md`, the T-M01-04p row of `tasks/REVIEWED.md`, and SPEC-906 **v0.9** in `specs/approved/` (§5.20 R-137 incl. CT-5A, R-138, R-139, R-140 item 3; §5.21) first. You may read the scanner, the blind-set builder (`tools/blindset/`) and the calibration corpus.

**Owns:** `tools/blindset/` (extend for v0.8), its tests, a new folder `tests/tools/simscan/blind/BS-003/`, PROVENANCE entries. **Never change** detection, earlier plants or records, BS-001, BS-002, controls (never edit `negative/reimpl-gpt/`), targets, or REF-002.

**Do (seeded, reproducible):**
1. Build **BS-003** like BS-002 (all CAL-007 control candidates; at least as many **newly drawn** planted copies, no fragment from any earlier draw, BS-001 or BS-002 (R-144); every pair kind of R-139 item 4), plus what v0.9 adds: self-test pairs for each ordinary-convergence part OC-1, OC-2, OC-3 of CT-3 counting rule item 10, "counted" and "not counted", at spans below t, between t and 4t and above 4t, and with identical stretches of t − 1 and exactly t (R-137 calibration additions); items that test the two new automatic reviews of R-140 item 1 (l).
2. Each operator package includes `reference/`: SPEC-906 v0.9 and the whole of REF-002 (copy it from `reference-set/REF-002/` on your branch); the instructions state v0.9's rule on which reference items are citable (`[verified]` only).
3. Two operator packages (`operator-A/`, `operator-B/`), different seeded orders; regression set **RS-003** (previously caught plants, the BS-002 controls and pairs) for the v0.8-vs-v0.9 comparison (R-139 item 5).
4. Answer key only to `/home/claude/scan-ve/keys/BS-003-key.json` (never committed); commit only its SHA-256 and the builder seed in `blind/BS-003/SEALED.md`.
5. Classify nothing.

**Acceptance:** CI green; rebuild-from-seed reproduces packages and key hash; no package word reveals an item's origin; guard and `provenance.py check --tier pr` before each commit; **push your commits**. Trailers in the final paragraph: `Implements: SPEC-906-R-137, SPEC-906-R-139, SPEC-906-R-140, SPEC-906-R-144`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-04q`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 15 lines.
