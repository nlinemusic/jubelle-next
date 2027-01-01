"""VE redaction for R-87/140/146. Construct, never copy, outward fields."""
from datetime import date
from gate_input import boundary
from dryrun import ssreport as R
from gate import LOW, HIGH, complete, rewritten, reviewed, uncertain

GROUNDS = set("""independently-written-from-spec required-by-spec-or-standard registered-dependency
class-too-low other-evidence unsure discrepancy type1-review recheck-differs last-choice-excluded
grouping-lowers-class defect-excluded unrelated-job-review new-reference-entry
ordinary-convergence-review f2f3-review provisional-review""".split())
ROLES = set("""operator owner implementer reviewer consistency-check type1-rule f0-recheck exclusion-rule
job-rule reference-entry-rule ordinary-convergence-rule f2f3-review provisional-calibration""".split())


def check(ok):
    if not ok:
        raise ValueError("invalid decision record")


@boundary
def finding(candidate, report, number, answer, actor, review, rewrite, packet, ledger, dates, *, subject_lines):
    """IDs, dates, actor and remediation metadata come from coordinator records.
    Ground and raised_by must be supplied explicitly. Do not infer Q-P15.
    """
    run = report["run_id"]
    lines = candidate["lines"]
    check(len(lines) == 2 and all(type(v) is int for v in lines)
          and 1 <= lines[0] <= lines[1] <= subject_lines.get(candidate["path"], 0))
    check(R.RE_RUN.fullmatch(run) and type(number) is int and 1 <= number <= 999)
    check(actor in ledger and answer["class"] in LOW+HIGH)
    check(answer["reason"] in R.REASONS + ("unrelated-job", "convergent-required-shape"))
    for day in dates.values():
        check(date.fromisoformat(day).isoformat() == day)
    tests = {k: answer["tests"][k] for k in (*R.TEST_IDS, "CT5A")}
    check(all(v in R.TEST_ANSWERS for v in tests.values()))
    check(any(v != "not-applied" for v in tests.values()))
    row = dict(id=f"F-{run}-{number:03d}", run_id=run, commit=report["subject"]["commit"],
               path=candidate["path"], lines=candidate["lines"], lane=candidate["lane"],
               group=sorted(set(candidate["groups"]) & set(R.GROUPS)), operator=actor,
               classified_on=dates["classified"], reason=answer["reason"], tests=tests,
               dispute=None, route=None, decider="owner", date=dates["decided"])
    check(row["group"] and row["lane"] in R.LANES_ALL)
    proposal = answer["class"]
    decision = proposal
    if review:
        check(complete(packet, actor, answer, review))
        person = review["person"]["id"]
        check(person in ledger and review["raised_by"] in ROLES and review["ground"] in GROUNDS)
        decider = review["decider"]
        check(decider in (person, actor, "owner"))
        alternatives = review.get("alternatives", [])
        check(isinstance(alternatives, list) and all(c in R.CLASSES for c in alternatives))
        exclusion = review.get("exclusion_changed")
        check(exclusion in (None, "X2", "X3", "OC"))
        decision = reviewed(packet, actor, answer, review)
        if (proposal in HIGH or uncertain(packet, answer)) and decision:
            check(decider == "owner")
            row["route"] = "cleared"
        row["decider"] = decider
        row["dispute"] = dict(raised_by=review["raised_by"], ground=review["ground"],
                              reviewer=person, raised_on=dates["raised"], operator_class=proposal,
                              reviewer_blind_class=review["blind"]["class"],
                              reviewer_final_class=review["final"]["class"], outcome_class=decision,
                              decider=decider, resolved_on=dates["decided"],
                              exclusion_changed=exclusion, alternatives=alternatives)
    if rewrite:
        check(rewritten(rewrite, run, candidate["id"]))
        check(rewrite["session"] in ledger and rewrite["reviewer"] in ledger)
        check(R.RE_RUN.fullmatch(rewrite["rescan"]["run_id"]))
        decision = proposal if proposal in HIGH else review["final"]["class"]
        check(decision in HIGH)
        row.update(route="rewritten", deletion=rewrite["deletion"], rewrite_session=rewrite["session"],
                   rewrite_reviewer=rewrite["reviewer"], rescan=rewrite["rescan"]["run_id"],
                   closure_date=dates["closed"])
    else:
        check(decision in LOW)
    # Ordinary F0/F1 decisions stay in the VE, including routine rechecks.
    check(row["route"] in ("cleared", "rewritten"))
    row["class"] = decision
    return row
