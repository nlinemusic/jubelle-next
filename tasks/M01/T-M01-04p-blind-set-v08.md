# T-M01-04p v0.8 blind set BS-002 (SPEC-906 v0.8 R-139, R-140 item 3, R-144; CT-5A)
**Branch:** `impl/m01-t04p-blind-set-v08` from the reviewed T-M01-04o commit `efc83a6` plus one coordinator commit (task file, SPEC-906 v0.8 approved copy, pins, and a copy of reference set REF-001). **Authorised** by OD-926 and OD-931 (v0.8 approved). Read `tasks/README.md`, the T-M01-04o row of `tasks/REVIEWED.md`, and SPEC-906 **v0.8** in `specs/approved/` (§5.20 R-137 incl. CT-5A, R-138, R-139, R-140 item 3; §5.21) first. You may read the scanner, the blind-set builder (`tools/blindset/`) and the calibration corpus.

**Owns:** `tools/blindset/` (extend for v0.8), its tests, a new folder `tests/tools/simscan/blind/BS-002/`, PROVENANCE entries. **Never change** detection, earlier plants or records, BS-001, controls (never edit `negative/reimpl-gpt/`), targets, or REF-001.

**Do (seeded, reproducible):**
1. Build **BS-002** like BS-001 (all CAL-007 control candidates; at least as many **newly drawn** planted copies, no fragment from any earlier draw or from BS-001 (R-144); the exclusion pairs of R-139 item 4), plus what v0.8 adds: each item carries a plain description of **our** side's job as well as the foreign side's, for CT-5A; include CT-5A pairs (same job / related job / different job, with and without a counted choice).
2. Each operator package includes `reference/`: SPEC-906 v0.8 and the whole of REF-001 (copy it from `reference-set/REF-001/` on your branch), so X2/X3 exclusions can cite REF-001 entries; the instructions say that only REF-001 items without a `[verify citation]` mark and not `paid-only` may support an exclusion.
3. Two operator packages (`operator-A/`, `operator-B/`), different seeded orders; regression set **RS-002** (previously caught plants + controls) for the v0.7-vs-v0.8 comparison.
4. Answer key only to `/home/claude/scan-ve/keys/BS-002-key.json` (never committed); commit only its SHA-256 and the builder seed in `blind/BS-002/SEALED.md`.
5. Classify nothing.

**Acceptance:** CI green; rebuild-from-seed reproduces packages and key hash; no package word reveals an item's origin; guard and `provenance.py check --tier pr` before each commit; **push your commits**. Trailers in the final paragraph: `Implements: SPEC-906-R-139, SPEC-906-R-140, SPEC-906-R-144`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-04p`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 15 lines.
