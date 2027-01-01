# Dry run of the gate procedure: instruction sheet

SPEC-906 v0.10 R-145 D4 (the table-top of T-906-26, run in the real VE). The rehearsal follows section 7.3 step by step **on invented calibration material only**: the "subject" is a set of fresh host files, each holding one planted copy of a whole described function of the pseudo-foreign calibration corpus, and a few honest re-implementations from `tests/tools/simscan/calibration`; the "corpus" is the pseudo-foreign calibration corpus. Nothing is run against the real corpus, and the real corpus is not loaded until the rehearsal's records are committed.

This sheet is complete in sections 1 to 8. The reviewer's sheet is `REVIEWER.md` (sections 1 to 7). Evidence may cite this sheet by section and item, for example "OPERATOR.md 3.4".

## 1. Roles

| Role | Who (R-124, R-140 item 2) | Ledger ID in the rehearsal | Does |
|---|---|---|---|
| Operator | the dedicated ENV-V operator of the gate | issued by the kit: `key.json` `ledger_ids.operator`, also printed in `operator/README.md` | runs the kit, classifies the queue, records evidence |
| Reviewer | an ENV-V entry meeting R-140 item 2 (not the operator; no history on the units; no access to the operator's notes) | issued by the kit: `ledger_ids.reviewer`, printed in `reviews.json` | every review in `reviews.json`; also the R-142 re-check, which is part of the review (R-147 item 4) |
| Coordinator | not an operator (R-124) | | passes templated dispute requests (R-140 item 1 (c)); may send a flag straight to rewrite (R-146 item 2) |
| Owner | | `owner` | decides where operator and reviewer differ, and unresolved items (R-86) |
| Conductor | the person or session running the rehearsal (not the operator or reviewer) | | runs `open`, `review` and `tally`; enters the reviewer-dependent fixtures of cases 07 and 09 |

The operator never sees the key (`KEYDIR`) until every item is classified and recorded.

## 2. Before starting (section 7.3 steps 1 to 3)

1. In the VE, with the repository at the commit to be rehearsed, run:
   `python3 tools/simscan-dryrun/dryrun.py build --out PKG --key-dir KEYDIR --seed N`
   (`N` is chosen by the tooling or the coordinator, never by the operator; record it in the VE log). `KEYDIR` holds the key, the VE-internal candidates record and the rehearsal subject; it stays with the tooling.
2. Commit `PKG/SEALED.md` (the key's SHA-256) **before** classification begins (R-139 item 1).
3. Check `PKG/checks/automated.json`: canary and split canary `detected`, index check `pass`, self-recall all found, `run_errors` empty, `report_validation_errors` empty, `measurements.all_agree` true (the recount of `recount.py`, which shares no code with the scanner), `r143.enforced` true. Any other value is a finding about the tooling: stop and report it; do not correct it by hand.
4. The calibration in force for the rehearsal is CAL-008 (its controls do not include the gpt2 set, whose new candidates are classified blind in BS-004m and must not be seen here). It is **not passed**; R-147 item 1 is not yet met either. A rehearsal may run on it; a real run may not. Its blind set (BS-003) was classified under v0.9, so OC-2 (iv) is not applied (R-137 CT-3 counting rules item 10 (i)): orders it would excuse are counted.
5. Give the operator only `PKG/operator/` (items, `ANSWERS-TEMPLATE.json`, `README.md`, this sheet as `OPERATOR.md`) and reference set REF-002 whole (`reference-set/REF-002/`).

## 3. Classifying the queue (section 7.3 step 4)

1. Classify every item in `operator/items/` by R-137 (CT-1 to CT-7 in order) with reference set **REF-002** (whole), recording the evidence of R-138 in the VE log. Some items are calibration items mixed into the queue (R-139 item 2); they look like the others.
2. Each item states: the lane; our file and lines; the **region** as the tooling measured it, down to the token (a token region starts and ends at a line and column, and names its first and last token; a line marked `~` in the listing is in the region only from or up to that token); the size, span and longest type-1 stretch measured by the tooling (do not judge them again); our side's description and the corpus side's description, each with its **description ID** (`DESC-nn`); our side's **enclosing function or block** with the region marked; and each corpus side's enclosing function or block with its matched lines marked `*`.
3. Our side's description is the quoted text of CT-5, CT-5A and the CT-3 counting rules (at calibration, R-137 CT-5); cite it by its description ID wherever a record needs a requirement or description ID (CT-5, CT-5A, counting rules items 7 and 10). The corpus side's description is the corpus side's for CT-5A. Every item has both.
4. Fill a copy of `operator/ANSWERS-TEMPLATE.json`, one entry per item:
   - `class`: `F0`, `F1`, `F2`, `F3` or `unsure`;
   - `decisive_test`: the test that decided (`CT-1` to `CT-7`, or `CT-5A`);
   - `unsure_tests`: the tests answered `unsure`;
   - `ct3_count` and `ct3_by_kind` (`a` to `g`), counted by CT-3 counting rules item 5;
   - `exclusions`: one entry per feature not counted: `{"type": "X1|X2|X3|OC-1|OC-2 (i)|...", "citation": "REF-002/E03-D1" or the quoted words with the description ID, "feature": "kind (d) order"}`;
   - `ct5_needs_exclusion`: `X2` or `X3` when CT-5 is `yes` only because that exclusion removed the last countable choice, else `null`;
   - `description_id`: our side's description ID as quoted (`DESC-nn`);
   - `reason_code`: from Appendix B's vocabulary.
   No free text, no corpus content.
5. Do not look at `KEYDIR`, the seed or this kit's source while classifying.
6. Where the rules make an item disputed (an `unsure` answer; a type-1 stretch of at least t with F0 or F1; counting rule 9 (a); the reviews of R-140 item 1 (l)), record the class you would propose (or `unsure`) and do not resolve it yourself: `open` lists every such review.

## 4. Re-check of F0 decisions (R-142)

When every item is classified, `python3 tools/simscan-dryrun/dryrun.py recheck --pkg PKG --answers ANSWERS.json --out RECHECK` writes `SAMPLE.json`: the population (every L-TOK and L-HASH F0 decision, mixed-in items included, since the re-checker cannot tell them apart) and the sample (first gate: the whole population). Under a provisional calibration the re-check is **part of the review** of each sampled item and is not done twice (R-147 item 4): the re-checker's blind class is the reviewer's blind class in that item's review (section 6).

## 5. Opening the key and the cases (section 7.3 steps 4 to 7)

Run `python3 tools/simscan-dryrun/dryrun.py open --pkg PKG --key-dir KEYDIR --answers ANSWERS.json --out CASES`. It checks the key against `SEALED.md`, scores the mixed-in items and writes:

- `CASES/reviews.json`: **one review per item** to be reviewed, listing every trigger that applies to it (R-140 item 1 (a) to (n), R-139 item 2, R-142); no item is reviewed twice;
- one folder per case with `CASE.md` (steps) and `record.json` (the record to complete), each pointing to the review it uses;
- `CASES/GATE-STATE.json`, whose counters show only work recorded as done.

| Case | Rehearses |
|---|---|
| 01-dispute | a dispute (R-140 items 1 to 5) |
| 02-misclassified-mixed-in | a misclassified mixed-in item (R-139 item 2), and the review of every F0 and F1 of the operator it triggers |
| 03-type1-automatic-review | a type-1 match of at least t tokens proposed F0 or F1 (R-137 Rules, R-140 item 1 (e)) |
| 04-independent-recheck | the blind re-check (R-142), as part of the review (R-147 item 4) |
| 05-disputed-exclusion | an exclusion disputed (R-140 item 1 (c)), with a ground that can change the class |
| 06-citation-absent | an exclusion citing what REF-002 does not hold as citable (R-140 item 3): the feature is counted and the count recomputed |
| 07-ct3-count-disagreement | a material disagreement over a CT-3 count (R-140 items 3 and 4) |
| 08-review-140-1g | the automatic review of R-140 item 1 (g), with every other trigger of the item listed |
| 09-unresolved-review | a review that stays unresolved: pending, treated as F2 for gating (R-140 item 4) |
| 10-measurements | the tooling's span and longest type-1 measurements, recounted independently (R-137 Rules) |
| 11-r143-enforcement | a filter entry of t tokens or more refused (R-143) |
| 12-r146-cycle | every open flag reviewed (F2, F3 and pending items of the run; mixed-in items excluded); one sent straight to rewrite: deletion of the smallest unit covering the flagged lines, placeholder, re-scan judged on those lines (R-146) |

**Fixtures.** Where the answers do not produce a case (for example, no item answered `unsure`), the kit sets the case up with a value fixed by the case (for example "the owner contests the class", or a proposed class of F0 on a mixed-in planted copy), labelled `rehearsal-injected` and listed in `GATE-STATE.json`. A fixture is kept in its own field: the operator's and the reviewer's real answers are never overwritten. Fixtures are chosen so that the case can occur and tests its rule: one item per fixture; a fixture class enters every list derived from it (for example an F0 fixture enters the R-142 population); a disputed exclusion has a ground that can change the class; an exclusion absent from REF-002 was not counted, so counting it changes the count; a count disagreement crosses a threshold; the R-140 item 1 (g) item has no type-1 stretch of t and no shared comment line. A fixture is a rehearsal input, not a classification: never cite it as one, never copy it into the calibration record, and keep your own answer to that item unchanged in the VE log. Cases 07 and 09 depend on the reviewer's answer; their `CASE.md` says when the conductor sets `fixture_entered`.

## 6. Reviews

Run `python3 tools/simscan-dryrun/dryrun.py review --pkg PKG --answers ANSWERS.json --cases CASES --out REVIEW`. It writes the reviewer's package: `REVIEWER.md`, this sheet, `blind/RV-nnn.md` (one packet per review: the item as the operator saw it and, for a dispute raised under R-140 item 1 (b) or (c), its ground code and the raiser's role (no trigger is shown for referrals and automatic reviews, since it could tell what kind of item it is), without the operator's class or evidence), `after-blind/RV-nnn.json` (the operator's evidence record, released for one review only after its blind class is recorded) and `REVIEW-ANSWERS-TEMPLATE.json`. Give the reviewer `REVIEW/` without `after-blind/`, and REF-002 whole. The reviewer follows `REVIEWER.md`. Every candidate of a run under a provisional calibration is reviewed (R-147 item 4); `reviews.json` lists them.

## 7. Closing

1. Copy the reviewer's answers into `reviews.json` (`reviewer_blind_class`, `reviewer_final_class`, `reviewer_ct3_count`, `reviewer_unsure`, `provisional_alternative_classes`), and the owner's decisions (`owner_class`, `owner_reason_code`) where needed; complete each case's `record.json`.
2. Run `python3 tools/simscan-dryrun/dryrun.py tally --cases CASES`. It checks every record form (ground or referral code from the lists, decider from `agreement`, `more-serious-class`, `owner`, `pending`; a reviewer ledger ID; a blind class before a final class; two provisional alternative classes when pending; an owner decision with a reason code), fills `outcome_class` and `decider` by R-140 item 4, the re-check results and case 07's `material`, and recomputes `GATE-STATE.json`. Any problem it prints is fixed in the records, never by editing its output.
3. The gate status (section 7.3 steps 7 and 8, R-97) stays "matches under review" while any review or flag is open; nothing is merged meanwhile (R-146 item 5).
4. Commit, under `tests/tools/simscan/dryrun-records/<date>/` (not `provenance/scan/`: that folder holds only scan records of real runs, which PV-02 checks against the report schema and PV-16 reads as gate results; a rehearsal record must never be read as one): `SEALED.md`, `checks/automated.json`, `report/report.json`, `reviews.json`, the completed `record.json` of every case, `GATE-STATE.json` and the R-142 `SAMPLE.json`. Commit no key, no candidates record, no subject and no VE log (the VE log stays in the VE).
5. Report to the owner in plain language: which cases arose naturally and which by fixture, every place where the procedure or a record form did not work, and the time each step took.

## 8. Never

- Never load or scan the real corpus in the rehearsal, and never mix real corpus content into its material (R-108).
- Never change a detection setting, parameter, filter, plant, control or target to make a case occur or to make a check pass (R-135).
- Never treat a fixture, or anything else from the rehearsal, as a classification result or as evidence about the calibration.

### W6 classification instructions

Use the smallest complete enclosing function or block for CT-3 and CT-5.
Keep the original matched span for token measurements. If a fragment or
crossing makes the boundary uncertain, flag it for review. Do not alter
the deletion unit. A shared comment with matching code contributes the
CT-4(a) sign only when the non-commons run itself reaches eight words or
50 characters after lowercasing and collapsing whitespace. Keep shorter
matches for CT-3(a). Apply other signs independently.

Record class_with_all_features when using ordinary convergence. Recompute
with all such features counted. A higher class triggers independent review.
The rehearsal retains the 0.9 classification baseline, so OC-2(iv) is
unavailable. Count an include header name as one token. In plain comments
read numbers as pp-numbers, use longest punctuation and treat quotes as
punctuation. Stop and report any disagreement with the independent recount.
