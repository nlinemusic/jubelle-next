# T-M01-04o v0.7 blind classification set and sealed regression set (SPEC-906 v0.7 R-139, R-135, R-144)
**Branch:** `impl/m01-t04o-blind-set` from the reviewed T-M01-04n commit `3a143be` plus one coordinator commit (task file, SPEC-906 v0.7 approved copy, pins). **Authorised** by OD-926 and OD-927 (v0.7 approved). Read `tasks/README.md` and SPEC-906 **v0.7** in `specs/approved/` (§5.20 R-137..R-140, R-139 items 1 and 4–6, §5.21 R-142..R-145, §8, §9) first. You may read the scanner source and the calibration corpus.

**Owns:** `tools/simscan/` (a blind-set builder only), `tests/tools/simscan/` tests, a new folder `tests/tools/simscan/calibration/blind/BS-001/` (operator packages), PROVENANCE entries. **Never change** detection, plants of earlier records, controls (`negative/reimpl-gpt/` never edited) or targets.

**Do (seeded, reproducible, R-43):**
1. Build blind set **BS-001** per v0.7 R-139: every CAL-007 control candidate (all sets) mixed with at least as many planted copies (all types, including split-across-files, edited copies **without** a t-length identical stretch), plus the **exclusion pairs** of item 4 (fixed-alphabet vs optional layout; prescribed algorithm vs optional helper; technical term vs chosen identifier; required vs incidental order; stated vs unspecified tolerance; repeated choice), on both sides of t and 4t.
2. Build the **sealed regression set** of item 5 from previously caught plants (CAL-001..CAL-007).
3. Every item gets a neutral ID, our-side region, foreign-side region and the same kind of description; nothing in a package may reveal which items are controls, plants or pairs (no file names, seeds or paths that leak it).
4. Write **two separate operator packages** (`operator-A/`, `operator-B/`) with the same items in different seeded orders, each with a plain instruction sheet pointing to SPEC-906 v0.7 R-137/R-138 and an answer template.
5. Write the **answer key** only to `/home/claude/scan-ve/keys/BS-001-key.json` (outside the repository, which is public) and commit only its SHA-256 and the builder seed in `blind/BS-001/SEALED.md`.
6. Do not classify anything.

**Acceptance:** CI green; a test that rebuilding from the seed reproduces the packages and the key hash; a test that no package file contains a word revealing an item's origin; guard and `provenance.py check --tier pr` before each commit; **push your commits**. Trailers in the final paragraph: `Implements: SPEC-906-R-139, SPEC-906-R-135, SPEC-906-R-144`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-04o`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 20 lines: item counts by kind, the key hash, how each operator should be given its package.
