"""R-97/147. Adapter around the pinned engine. No new scanner source or thresholds."""
from datetime import datetime, timezone
from copy import deepcopy
import json

import gate
from dryrun import E, ssrun, ssreport, sscalib

LABEL = "provisional calibration: second operator outstanding"
REQUIRED = ("D1", "D2", "D3", "D4", "detection", "t_cls", "t_cal_6", "investigations",
            "owner_ceilings", "regression", "reference_checked", "pairs")


def preflight(cal, context, ix, today):
    """Raise before detection. Context is supplied by the coordinator, never triage."""
    if not all(cal.get("checks", {}).get(k) is True for k in REQUIRED):
        raise ValueError("incomplete calibration, investigation or R-145 preconditions")
    if cal.get("filter_version") != ix.filter_version:
        raise ValueError("filter version mismatch")
    problems = ssrun.calibration_problems(cal, ix.params, ix.commons.digest(), today)
    if cal.get("result") == "provisional":
        if (cal.get("second_operator") != "outstanding" or cal.get("label") != LABEL
                or context.get("kind") not in ("first", "remediation")
                or context.get("prior_gates") != 0):
            raise ValueError("R-147 provisional scope")
        if context["kind"] == "remediation" and not (
                context.get("first_run") and context.get("finding") in context.get("first_flags", [])
                and context.get("first_calibration") == cal["version"]):
            raise ValueError("unlinked remediation")
        # Handle only the old binary result diagnostic. Keep every binding check.
        problems.remove("calibration did not pass")
    elif cal.get("result") != "pass" or cal.get("second_operator") != "passed":
        raise ValueError("no usable calibration")
    if problems or datetime.fromisoformat(cal["date"]).date() > today:
        raise ValueError(problems or "future calibration")
    if context.get("kind") not in ("first", "remediation", "later"):
        raise ValueError("unknown gate")


def scan(ix, subject, digests, pool, seed, cal, context, today=None):
    today = today or datetime.now(timezone.utc).date()
    preflight(cal, context, ix, today)
    hasher = E.Hasher(ix.params.hash_seed)
    run = ssrun.run_scan(ix, hasher, ix.commons, subject, digests, pool, seed, seed,
                         cal, today, check_calibration=False)
    run.split_canary, _ = sscalib.split_canary(ix, hasher, ix.commons, subject, pool, seed)
    if run.split_canary != "detected":
        run.errors.append("split canary missed")
    run.context = deepcopy(context)
    run.date = today
    return run


def package_b(previous, caught, total, accused, controls):
    """Return coordinator obligations. This function never promotes a calibration."""
    if not (all(type(n) is int for n in (caught, total, accused, controls))
            and 0 <= caught <= total and 0 <= accused <= controls and min(controls, total) > 0):
        raise ValueError("invalid operator counts")
    failed = caught != total or 10*accused > 9*controls
    return {"notify_owner": failed, "invalidated": failed,
            "reclassify": sorted(k for k, v in previous.items() if v in gate.LOW) if failed else []}


def finish(run, ix, subject, reduction, *, run_id, gate_id, commit, manifest, manifest_sha256,
           previous_report_sha256=None):
    cal, context = run.calibration, run.context
    preflight(cal, context, ix, run.date)
    provisional = cal["result"] == "provisional"
    real = {c["id"] for c in ssrun.candidates_record(run, ix)}
    decisions = reduction["decisions"]
    rewritten = {i for i, route in reduction["routes"].items() if route == "rewritten"}
    if set(decisions) - real or rewritten - real or any(c not in gate.LOW for c in decisions.values()):
        raise ValueError("foreign or invalid decision")
    triage = {i: {"decided_class": c} for i, c in decisions.items()}
    report = ssreport.build_report(run, ix, subject, run_id=run_id, gate=gate_id, commit=commit,
                                   corpus_version=manifest["corpus_version"], manifest_sha256=manifest_sha256,
                                   triage=triage, previous_report_sha256=previous_report_sha256)
    report["calibration"]["result"] = cal["result"]
    report["split_canary"] = run.split_canary
    counts = report["consistency"] = deepcopy(reduction["consistency"])
    outstanding = set(context["reclassify"]) - set(context["blindly_reclassified"])
    # A rewritten subject requires its own report for the replacement commit.
    if run.errors or run.split_canary != "detected":
        report["status"] = "not run"
    elif (outstanding or reduction["pending"] or context["other_open_flags"] or
          counts["f0_rechecked"] != counts["f0_population"] and context["kind"] == "first"
          or provisional and counts["provisional_reviews"] != len(real)
          or not context.get("owner_batch")):
        report["status"] = "matches under review"
    line = f'{run_id} {report["status"]}' + (" — " + LABEL if provisional else "")
    expected = ssreport.expected_values(subject, ix.params, manifest_sha256, ix.filter_version)
    validate(report, cal, counts, subject.line_counts(), manifest["projects"], expected)
    return report, line


def validate(report, cal, counts, lines, projects, expected):
    """Validate extensions independently, then check the entire old schema without
    ever substituting a passed calibration for a provisional one."""
    base = deepcopy(report)
    result = base["calibration"]["result"]
    if result not in ("pass", "provisional") or base["calibration"] != {
            k: cal[k] for k in ("version", "date", "result")}:
        raise ValueError("calibration label or binding")
    c = base.pop("consistency")
    if (set(c) != set(gate.COUNTS) | {"reference_set_version"} or c != counts or
            c["reference_set_version"] != "REF-002" or
            any(type(c[k]) is not int or c[k] < 0 for k in gate.COUNTS) or
            c["calibration_items"] != 4 or c["calibration_items_correct"] > 4 or
            c["represented_same"] > c["represented"] or c["represented"] > 20):
        raise ValueError("invalid consistency record")
    split = base.pop("split_canary")
    if split not in ("detected", "missed") or split == "missed" and base["status"] != "not run":
        raise ValueError("split canary")
    if result == "provisional":
        if cal.get("label") != LABEL or cal.get("second_operator") != "outstanding":
            raise ValueError("unlabelled calibration")
        if base["status"] == "no match":
            sr = base["self_recall"]
            if (base["findings"] or base["canary"] != "detected" or base["index_check"] != "pass"
                    or not sr["sampled"] or sr["found"] != sr["sampled"]
                    or c["provisional_reviews"] != sum(v["candidates"] for v in base["counts"].values())):
                raise ValueError("incomplete provisional run")
            # Legacy validator cannot represent a provisional no-match.
            base["status"] = "matches under review"
        base["calibration"]["result"] = "fail"
    errors = ssreport.validate_text(json.dumps(base, allow_nan=False), lines, projects, expected=expected)
    if errors:
        raise ValueError(errors)


def committed_record(report, cal, context, *, merge_decision=None):
    """Coordinator side only, after R-80. Attach no VE text or candidate identifiers."""
    if report["calibration"]["result"] != cal["result"]:
        raise ValueError("wrong calibration")
    clean = report["status"] == "no match"
    evidence = {k: cal["checks"][k] for k in ("D1", "D2", "D3", "D4", "investigations")}
    evidence.update(result=cal["result"], kind=context["kind"], validated=True,
                    reviews_complete=clean, owner_batch=bool(context.get("owner_batch")),
                    open_flags=[] if clean and not context["other_open_flags"] else ["unresolved"],
                    reclassify=[] if set(context["reclassify"]) <= set(context["blindly_reclassified"])
                    else ["required"])
    if cal["result"] == "provisional":
        evidence["label"] = LABEL
        evidence["first_finding"] = bool(context.get("finding"))
        if merge_decision == "OD-940":
            evidence["merge_decision"] = merge_decision
    return dict(report, gate_evidence=evidence)
