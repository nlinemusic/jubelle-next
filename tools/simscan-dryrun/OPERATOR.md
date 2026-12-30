# Dry run of the gate procedure: instruction sheet

SPEC-906 v0.10 R-145 D4 (the table-top of T-906-26, run in the real VE). The rehearsal follows section 7.3 step by step **on invented calibration material only**: the "subject" is a small set of host files with planted copies and honest re-implementations from `tests/tools/simscan/calibration`, and the "corpus" is the pseudo-foreign calibration corpus. Nothing is run against the real corpus, and the real corpus is not loaded until the rehearsal's records are committed.

## 1. Roles

| Role | Who (R-124, R-140 item 2) | Does |
|---|---|---|
| Operator | the dedicated ENV-V operator of the gate | runs the kit, classifies the queue, records evidence |
| Reviewer | an ENV-V entry meeting R-140 item 2 (not the operator; no history on the units; no access to the operator's notes) | the reviews of cases 01, 02, 03, 05, 07, 08, 09 and 12 |
| Re-checker | as the reviewer (R-142 item 2) | case 04 |
| Coordinator | not an operator (R-124) | passes templated dispute requests (R-140 item 1 (c)); may send a flag straight to rewrite (R-146 item 2) |
| Owner | | decides where operator and reviewer differ, and unresolved items (R-86) |

The operator never sees the key (`KEYDIR`) until every item is classified and recorded.

## 2. Before starting (section 7.3 steps 1 to 3)

1. In the VE, with the repository at the commit to be rehearsed, run:
   `python3 tools/simscan-dryrun/dryrun.py build --out PKG --key-dir KEYDIR --seed N`
   (`N` is chosen by the tooling or the coordinator, never by the operator; record it in the VE log). `KEYDIR` holds the key, the VE-internal candidates record and the rehearsal subject; it stays with the tooling.
2. Commit `PKG/SEALED.md` (the key's SHA-256) **before** classification begins (R-139 item 1).
3. Check `PKG/checks/automated.json`: canary and split canary `detected`, index check `pass`, self-recall all found, `run_errors` empty, `report_validation_errors` empty, `measurements.all_agree` true, `r143.enforced` true. Any other value is a finding about the tooling: stop and report it; do not correct it by hand.
4. The calibration in force is CAL-008. It is **not passed**; R-147 item 1 is not yet met either (see `CAL-008.json` `provisional_status_r147`). A rehearsal may run on it; a real run may not.

## 3. Classifying the queue (section 7.3 step 4)

1. Classify every item in `PKG/operator/items/` by R-137 (CT-1 to CT-7 in order) with reference set **REF-002** (whole, `reference-set/REF-002/`), recording the evidence of R-138 in the VE log. Some items are calibration items mixed into the queue (R-139 item 2); they look like the others.
2. Fill a copy of `PKG/operator/ANSWERS-TEMPLATE.json`, one entry per item:
   - `class`: `F0`, `F1`, `F2`, `F3` or `unsure`;
   - `decisive_test`: the test that decided (`CT-1` to `CT-7`, or `CT-5A`);
   - `unsure_tests`: the tests answered `unsure`;
   - `ct3_count` and `ct3_by_kind` (`a` to `g`), counted by CT-3 counting rules item 5;
   - `exclusions`: one entry per feature not counted: `{"type": "X1|X2|X3|OC-1|OC-2 (i)|...", "citation": "REF-002/E03-D1" or the quoted words, "feature": "kind (d) order"}`;
   - `ct5_needs_exclusion`: `X2` or `X3` when CT-5 is `yes` only because that exclusion removed the last countable choice, else `null`;
   - `reason_code`: from Appendix B's vocabulary.
   No free text, no corpus content.
3. Do not look at `KEYDIR`, the seed or this kit's source while classifying.
4. Known limit of the rehearsal material `[confirm]`: plain-language descriptions exist only for the corpus functions that the honest re-implementations were written from, so an item without a description is more often a planted copy. Do not use the presence or absence of a description as evidence; where none is shown, CT-5 and CT-5A have no quoted behaviour and are answered `no`.

## 4. Re-check of F0 decisions (R-142)

When every item is classified, run
`python3 tools/simscan-dryrun/dryrun.py recheck --pkg PKG --answers ANSWERS.json --out RECHECK`.
The sample is every L-TOK and L-HASH F0 decision (first real gate: the whole population). `RECHECK/packets/` holds the items without the operator's class; they go to the re-checker by the route of R-140 item 2.

## 5. Opening the key and the cases (section 7.3 steps 4 to 7)

Run `python3 tools/simscan-dryrun/dryrun.py open --pkg PKG --key-dir KEYDIR --answers ANSWERS.json --out CASES`. It checks the key against `SEALED.md`, scores the mixed-in items and writes one folder per case, each with `CASE.md` (steps) and `record.json` (the record to complete):

| Case | Rehearses |
|---|---|
| 01-dispute | a dispute (R-140 items 1 to 5) |
| 02-misclassified-mixed-in | a misclassified mixed-in item (R-139 item 2), and the review of every F0 and F1 of the operator it triggers |
| 03-type1-automatic-review | a type-1 match of at least t tokens proposed F0 or F1 (R-137 Rules, R-140 item 1 (e)) |
| 04-independent-recheck | the blind re-check (R-142) |
| 05-disputed-exclusion | an exclusion disputed (R-140 item 1 (c)) |
| 06-citation-absent | an exclusion citing what REF-002 does not hold as citable (R-140 item 3): the feature is counted |
| 07-ct3-count-disagreement | a material disagreement over a CT-3 count (R-140 items 3 and 4) |
| 08-review-140-1g | the automatic review of R-140 item 1 (g) |
| 09-unresolved-review | a review that stays unresolved: pending, treated as F2 for gating (R-140 item 4) |
| 10-measurements | the tooling's span and longest type-1 measurements, checked independently (R-137 Rules) |
| 11-r143-enforcement | a filter entry of t tokens or more refused (R-143) |
| 12-r146-cycle | every open flag reviewed; one sent straight to rewrite: deletion of the enclosing unit, placeholder, re-scan (R-146) |

**Fixtures.** Where your answers do not produce a case (for example, no item answered `unsure`), the kit sets the case up with a value fixed in advance by the case (for example "the owner contests the class", or a proposed class of F0 on a designated mixed-in planted copy), labelled `rehearsal-injected` in the record and listed in `CASES/GATE-STATE.json`. A fixture is a rehearsal input, not a classification: never cite it as one, never copy it into the calibration record, and keep your own answer to that item unchanged in the VE log. Cases 07 and 09 depend on the reviewer's answer; their `CASE.md` says when the conductor enters the fixture.

## 6. Reviews

Each review runs as R-140 item 3 says: the reviewer receives our region and the corpus region with their enclosing function or block, the report fields, the description, REF-002 whole and the ground code; classifies **blind** (R-137, R-138); records `reviewer_blind_class`; only then sees the operator's evidence record and records `reviewer_final_class`, citing the test answers for any change. The outcome rule of R-140 item 4 applies. Every candidate of a run under a provisional calibration is reviewed (R-147 item 4); in the rehearsal, review at least the items named by the cases.

## 7. Closing

1. The gate status (section 7.3 steps 7 and 8, R-97) stays "matches under review" while any review or flag is open; nothing is merged meanwhile (R-146 item 5).
2. Commit, under `provenance/scan/dryrun/<date>/`: `SEALED.md`, `checks/automated.json`, `report/report.json`, the completed `record.json` of every case, `GATE-STATE.json` and the R-142 `SAMPLE.json`. Commit no key, no candidates record, no subject and no VE log (the VE log stays in the VE).
3. Report to the owner in plain language: which cases arose naturally and which by fixture, every place where the procedure or a record form did not work, and the time each step took.

## 8. Never

- Never load or scan the real corpus in the rehearsal, and never mix real corpus content into its material (R-108).
- Never change a detection setting, parameter, filter, plant, control or target to make a case occur or to make a check pass (R-135).
- Never treat a fixture, or anything else from the rehearsal, as a classification result or as evidence about the calibration.
