# WP-SCANNER-COMPLETION-001 • engineering hand-back

OD-949 assigns acceptance to Claude. Only independent VE sessions handle real material.
No external web sources, real corpus, blind sets or operator material used in this implementation.
No changes to the calibrated detection sources. SPEC-906 v0.10 and REF-002 apply.
These are Python interfaces for the coordinator and VE. The legacy scan CLI alone
does not run this procedure or authorize a merge.

## W1 and W2 • R-87, 88, 94, 97, 99, 139, 140, 142, 145, 146, 147

1. Supply the independently reviewed calibration, index, subject and recorded
   digests to `gate_run.scan`. It calls preflight before detection. The record
   needs the existing bindings, every check in `gate_run.REQUIRED`, and the
   independently determined result and second operator status. An outstanding
   second operator requires the exact R-147 label. The trusted coordinator
   supplies kind, prior gate count, prior open flags, reclassification obligations
   and first-run links for remediation. Do not derive these from operator inputs.
2. Inside the VE, `gate_run.prepare` accepts existing calibration pairs by kind
   (subject bytes, counterpart bytes, suffix), a private sampling seed, and a
   callback that binds matched regions to the correct specification pins,
   descriptions, standards and commons entries via `gate.packet`. The callback
   must handle all matched sides and withhold unsupported formats. Use only
   unchanged R-94 decisions in previous, keyed by candidate ID with packet
   digest and class. Only the neutral view goes to the operator. Keep the key,
   digests and seeds private. Log each step in the VE.
3. Supply complete R-138 evidence, including explicit booleans for triggers in
   `gate.TRIGGERS`. Use `gate_run.tally` to identify reviews and the separate
   R-142 sample. Give the independent reviewer only the relevant packet.
   Persist the blind answer and its packet digest before `gate.disclose`.
   Record the final evidence with both bindings and any individual owner
   decision. Repeat tally after reviews. Keep control alarm totals private.
   A prior rewrite needs a deletion, fresh historyless ENV-I session, R-92
   template, untainted review and a different successful all-lane scan. Never
   treat the deleted commit as the clean replacement.
4. Record the owner batch decision and any completed independent reclassification
   in the coordinator context of the run. Call `gate_run.finish` with the bound
   tally. Retain consistency history and act on notify_owner. Check the returned
   report and one-line status. `gate_records.finding` builds the restricted
   decision fields from the trusted run, original measured candidate, dates,
   ledger IDs and evidence. Never export packets, free text, or the private tally.
   Keep only cleared or rewritten findings in provenance/scan/findings.json (schema 1.0, findings array)
   and validated reports with `gate_run.committed_record(run, report)` evidence
   under their gate. Use the same in-memory run and the report returned by
   its latest successful finish. Changing coordinator evidence requires a new
   finish. Preparing again invalidates the tally. Retallying invalidates the
   old export, even when the new attempt fails. Record OD-940 explicitly for provisional merge eligibility.
   Run PV-16 at milestone or release tier. A green PR tier alone is insufficient.
5. When B finishes, `gate_run.package_b` expects caught and total vectors
   ordered by copy type, accused and control counts, and the separate
   pair_misses count. On failure invalidate
   the calibration, notify the owner and carry all returned decisions into
   the next independent reclassification. Never reuse a failed calibration.

## W3 • R-105, 110, 136, 139, 147

Run `python3 tools/simscan-dryrun/cal010.py < private.json > draft.json`
in isolated coordinator storage. Check exit status before using the draft.
The synthetic contract example is Builder.test_sealed in test_cal010.py.
Replace all sample fields with independently verified inputs. Commitments come
from the pre-classification record. Control location digests use cal010.location
on CAL-009 rows. The annex must include pair rows, disputes, independent
operator evidence, earlier rates and the sealed 0.9 to 0.10 regression set.
Keep that annex intact and private. The output records its digest and only
aggregates. Retain the complete annex as part of the private R-110 record.
Pair rows are separate from the ordinary totals. Supply an exclusion and an
expected class of F0, F2, F3, F2/F3 or unsure. Supply each item once. A
pair copy missed by an operator fails that operator's T-CLS check. Pair
control alarms are separate from the 118-control rate. The private annex
retains individual results. The draft always requires independent pair
review, including coverage, expected unsure cases and reference citations.
Never infer completeness from aggregate scores. Use JSON booleans for
dispute, unresolved and regression flags. Duplicate JSON keys are rejected.
After all operators finish, the coordinator can obtain the per-item regression
lists via regress(rows, True) inside the VE. The draft is always awaiting-review.
It cannot be used as a calibration by scan. Only the coordinator can complete
the date, investigation evidence, D4, reference and pair review, account for
outstanding operators, and authorize the result after independent acceptance.

## W4 • R-43, 139, 144

For future sets use the builder CLI, a new output directory and a new external
private key path. No seed argument. The key contains the secret seed. Publish
only the sanitized output. The historical build functions reproduce old fixtures
and their raw output is unsafe to publish. Old published seeds remain exposed.
The deterministic builder API and assembler are not publication interfaces.

## W5 • R-69, 127, 141

See T-SCAN-1.md for workload limitations, measurements and output digests.

## Acceptance still needed

Confirm the coordinator record mapping, VE packet callback, ledger independence
and redaction on rehearsal data before use. The Python boundary trusts coordinator
attestations and does not authenticate human identities. Do not take this branch as a calibration result
or authorization to run against the real corpus.

### OD-950 update

CAL-010 carries OD-950 and the R-136 investigation reference. The active
L-TOK control (a) limit is 16.4 per 1,000 lines. Only the two pinned CAL-009
L-HASH matches have an exception to the zero ceiling. Other historical
rate tables remain historical. The coordinator supplies BS-004m results.
A second GPT operator requires a fresh context with no Jubelle history.

### W6 implementation decisions for SPEC-906 v0.11

On 31 December 2026 the owner delegated the choice to Astra after receiving
the proposal at 417afd3. Astra adopted all eight clarifications for this
branch. The approved baseline remains SPEC-906 v0.10. This record does
not repin the specification, record independent acceptance or authorize a
real scan. Incorporate these decisions into the next specification revision
and verify the wording changes under R-139(5) before relying on them.

* Q-P6, R-139(2). Count an operator F2/F3 on a negative control once in
  the numerator and all F0 through F3 control answers in the denominator.
  Report both counts privately. No rate is defined for zero answers.
  Keep independent review, including provisional review. A false alarm alone
  does not trigger review of all low classifications. A missed plant does.
  Require an investigation reference and independent confirmation of the
  copy before closing that discrepancy. A second low decision leaves it open.
  No calibration item becomes a real finding. Unfinished answers stay open.
  The tally returns control_false_alarms with accused and classified counts.
  The coordinator must verify the private investigation reference in the
  review record. The tool checks its presence only.
* Q-P15. Store the fixed ground for (b)/(c) and stable referral codes for
  other triggers privately. Compare reviewer packets for identical input
  with different automatic triggers. They must be indistinguishable.
  Use gate_rules.reviewer_packet and bind the blind digest to that packet.
  Record trigger and ground for explicit b/c disputes. Never pass the
  coordinator's list of reasons to the reviewer.
* Q-P16. When exclusions apply, record both the chosen class and the class
  with all excluded features counted. A missing comparison blocks completion.
  Test a class change routes to (l). Pin the OC rule version to the calibration
  classification rules and record both version identifiers. Set blind_rules
  in the calibration to 0.9 (existing default) or 0.10. Record oc_exclusions
  as a list, empty if none. Supply class_with_all_features when nonempty.
* Q-P17. CT-4(a) requires the shared comment itself to qualify
  under R-73. Test one below, exactly at and one above the threshold with
  matching code. Preserve CT-3(a) consideration even below the threshold.
* Q-T1 and Q-T2. Require scanner and independent recount to agree on one
  header-name token in an include directive, ordinary comparison tokens
  elsewhere, and comment text with pp-numbers, longest punctuation and
  quotes treated as punctuation. Stop for R-135 review on divergence.
* Q-906-23. Use the smallest enclosing complete block or function covering
  the reported span consistently for CT-3 and CT-5 in all three roles.
  Test nested blocks, cross-block spans and incomplete fragments. Refer
  uncertain boundaries for review. Preserve R-88 deletion boundaries.
  Validate independently before adoption.
* Q-LOC. Keep rehearsals under tests/tools/simscan/dryrun-records.
  Check that a rehearsal for the same subject cannot satisfy PV-16.


### Independent review corrections

Pass subject_lines from the scanned subject to gate_records.finding.
Keep routine low decisions inside the VE. The bound export derives their
counts by lane and class from the private tally. PV-16 reconciles those
counts and each cleared flag with the report. A historical run can link
to one successful replacement run when every rewritten location is covered.
The original report remains under review and cannot authorize its own commit.
PV-16 checks the replacement and ledger before accepting the later commit.

The coordinator must rerun detection after a change to the subject, scope
or calibration. Recheck after supplying a missing investigation record.
Use a complete CT1 through CT7 and CT5A answer vector. A reviewer final
answer with outstanding uncertainty does not close a flag. When unrelated
functions share a boundary line, withhold the packet for isolated handling.

### Combined classification comparison

For the draft at 215892de only, supply specification "0.11" to the private
builder. The default remains "0.10". Do not send three-column rows to the
old path. The example in Builder.combined_annex uses synthetic inputs.

Keep a single row per item with columns keyed by 0.9, 0.10 and 0.11,
including the version, reference, evidence and blind classification. Tag
changes with rules from cal010.RULES. The coordinator verifies cohort
coverage, prior pairs, evidence, the sealed population and identity of
reused items. Record prior_pairs, disputed sources and coverage_gaps.
The builder rejects declared gaps. It cannot verify those attestations.
Each lost copy needs its own investigation and owner decision for each
comparison. Store these under resolutions using keys such as 0.9-0.10.

Only aggregate results leave the builder. Individual lists from combined
with release enabled stay private until all operators finish. An empty
loss list does not establish acceptance or replace fresh plants, the
independent run, or the D4 rehearsal.
