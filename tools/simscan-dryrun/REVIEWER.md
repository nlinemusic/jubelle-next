# Dry run of the gate procedure: reviewer's sheet

SPEC-906 v0.10 R-140, R-142, R-146 and R-147, rehearsed on invented calibration material only (R-145 D4). This sheet is complete in sections 1 to 7. The operator's sheet is `OPERATOR.md` (a copy is in your package, so that any section the operator's evidence cites, for example "OPERATOR.md 3.4", can be read).

## 1. Who you are and what you must not have

1. You are an ENV-V reviewer meeting R-140 item 2: not the operator who classified the items; not the author of the code concerned and with no history entry on its unit; not a coordinator; with no access to the operator's conversation, memory or notes. An AI reviewer's context shares no memory, conversation history or files with the operator's, other than the review packets.
2. Your rehearsal ledger ID is the one printed in `REVIEW-ANSWERS-TEMPLATE.json` (`reviewer_ledger_id`); write it in every record. It was issued by the kit for this rehearsal; a real gate uses the ENV-V ledger.
3. You also act as the R-142 re-checker: under a provisional calibration the re-check is part of the review of each sampled item and is not done twice (R-147 item 4). Your blind class in that item's review is the re-check's blind class.

## 2. What you receive

1. `blind/RV-nnn.md`: one packet per review. Each holds the review ID, for a dispute raised under R-140 item 1 (b) or (c) its ground code and the role of whoever raised it (for every other review no trigger is shown), the requirement IDs if any, and the item as the operator saw it: lane, our file and lines, the region down to the token, the report fields (size, span, longest type-1 stretch, measured by the tooling), our side's and the corpus side's descriptions with their description IDs, our side's enclosing function or block with the region marked, and each corpus side's enclosing function or block with its matched lines marked `*` (R-140 item 3).
2. The reference set **REF-002**, whole: not the operator's selection of entries or sections.
3. `OPERATOR.md` and this sheet.
4. `REVIEW-ANSWERS-TEMPLATE.json`: one entry per review.
5. Not yet: `after-blind/RV-nnn.json`, the operator's evidence record for that review. The conductor gives it to you for one review at a time, after you have recorded that review's blind class (section 4).

You do not see other candidates' reviews while working on one, the key, the seed, the kit's source or the operator's notes.

## 3. The blind classification (R-140 item 3, R-137, R-138)

1. For each packet, classify the item by R-137, tests CT-1 to CT-7 in order (CT-4 before CT-5, CT-5A and CT-6), with the CT-3 counting rules (X1 to X3; items 1 to 10 with OC-1 to OC-3 and their conditions) and the Rules paragraph, using REF-002 whole. Our side's description (with its description ID) is the quoted text of CT-5, CT-5A and the counting rules; the corpus side's description is the corpus side's for CT-5A.
2. Record in the `blind` part of the entry: `class` (`F0` to `F3` or `unsure`), `decisive_test`, `unsure_tests`, `ct3_count` and `ct3_by_kind`, `exclusions` (each with its type, its citation as `REF-002/Enn-Xn` or the quoted words with the description ID, and the feature), and `reason_code`. Keep the evidence of R-138 in the VE log. No free text and no corpus content in the record.
3. Where the ground is `class-too-low` or `required-by-spec-or-standard` and concerns an exclusion (case 05), also record whether the exclusion stands within the item's defining operations, and the count with and without it. Where the packet concerns a citation (case 06), check it against REF-002's list of citable items (`INDEX.md`); an uncitable citation supports nothing and the feature is counted.
4. If you cannot reach a definitive class, answer `unsure` and record the two classes between which you cannot choose (`provisional_alternative_classes`).

## 4. After the blind class: the operator's evidence and your final class

1. Only after the blind class of a review is recorded, ask the conductor for `after-blind/RV-nnn.json` of that review.
2. Read the operator's evidence and record `final_class`. Where it differs from your blind class, list in `changed_tests` the test answers that justify the change.
3. Do not change your blind class after seeing the evidence.

## 5. The outcome (R-140 item 4)

You do not decide the outcome. `tally` applies the rule: where the operator's class and your final class agree, that class stands (`agreement`); where they differ, the more serious class stands (`more-serious-class`) unless the owner, deciding under R-86, records a different class with a reason code (`owner`); where you remain unsure, or the operator gave no definitive class, the item stays **pending, treated as F2 for gating** (`pending`) until a further review or the owner's decision, and your two provisional alternative classes are recorded. A pending item does not establish probable copying.

## 6. Flags and rewrites (R-146)

1. Every F2 or F3 of the run, and every item pending and treated as F2, is an open flag; it is cleared only when your final class is F0 or F1 **and** that class stands by section 5. A cleared flag is a decided F0 or F1 finding.
2. A flag not cleared is remediated by deletion of the smallest complete unit covering the flagged lines, a rewrite by a fresh session that has never seen the corpus side, an untainted review and a re-scan with all lanes (R-88 steps 2 to 5). The owner or coordinator may send a flag straight to rewrite at any time; that item is still reviewed.
3. Nothing merges while any flag is open.

## 7. Closing

1. Hand in the completed `REVIEW-ANSWERS-TEMPLATE.json` to the conductor; keep no other copy outside the VE.
2. The conductor copies your answers into `reviews.json` and runs `tally`, which checks every record (your ledger ID in each, a blind class before every final class, two provisional alternative classes where you remained unsure) and recomputes the gate state from the work recorded as done.
3. Report, in plain language and without corpus content, every place where a packet, this sheet or a record form did not let you apply the rules as written.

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
