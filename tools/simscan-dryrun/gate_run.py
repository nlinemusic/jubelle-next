"""R-97/147. Adapter around the pinned engine. No new scanner source or thresholds."""
from datetime import datetime, timezone
from gate_input import boundary
from copy import deepcopy
import json
import hashlib

import gate
from cal010 import scored
from dryrun import E, ssrun, ssreport, sscalib

LABEL = "provisional calibration: second operator outstanding"
REQUIRED = ("D1", "D2", "D3", "D4", "detection", "t_cls", "t_cal_6", "investigations",
            "owner_ceilings", "regression", "reference_checked", "pairs")


@boundary
def preflight(cal, context, ix, today):
    """Raise before detection. Context is supplied by the coordinator, never triage."""
    for name, obj, fields in (
            ("calibration", cal, "version date result checks filter_version filter_digest parameters tool_sha256 second_operator"),
            ("context", context, "kind prior_gates reclassify blindly_reclassified other_open_flags owner_batch")):
        if not isinstance(obj, dict):
            raise ValueError(f"{name} must be a record")
        for field in fields.split():
            if field not in obj:
                raise ValueError(f"{name} requires {field}")
    if (type(context["prior_gates"]) is not int or context["prior_gates"] < 0
            or type(context["owner_batch"]) is not bool
            or any(not isinstance(context[k], list)
                   for k in ("reclassify", "blindly_reclassified", "other_open_flags"))):
        raise ValueError("invalid gate count, batch decision or obligation list")
    if not all(cal.get("checks", {}).get(k) is True for k in REQUIRED):
        raise ValueError("incomplete calibration, investigation or R-145 preconditions")
    if cal.get("filter_version") != ix.filter_version or ix.commons_digest != ix.commons.digest():
        raise ValueError("filter version mismatch")
    problems = ssrun.calibration_problems(cal, ix.params, ix.commons.digest(), today)
    if cal.get("result") == "provisional":
        if (cal.get("second_operator") != "outstanding" or cal.get("label") != LABEL
                or context.get("kind") not in ("first", "remediation")
                or context.get("prior_gates") != 0):
            raise ValueError("R-147 provisional scope")
        if context["kind"] == "remediation":
            first, finding = context.get("first_run"), context.get("finding")
            flags = context.get("first_flags")
            if not (isinstance(first, str) and ssreport.RE_RUN.fullmatch(first)
                    and isinstance(finding, str) and ssreport.RE_FINDING.fullmatch(finding)
                    and finding.startswith(f"F-{first}-") and not finding.endswith("-000")
                    and isinstance(flags, list) and finding in flags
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


def _inputs(subject, cal, context):
    # Archive hashes and the in-scope file set are distinct. Bind both so
    # editing loaded bytes cannot retain an earlier archive's clean result.
    files = [(p, hashlib.sha256(data).hexdigest()) for p, data in sorted(subject.files.items())]
    scope = {k: context.get(k) for k in ("kind", "prior_gates", "first_run", "finding",
                                         "first_flags", "first_calibration")}
    return gate.digest([subject.snapshot_sha256, files, cal, scope])


def _check_inputs(run, subject):
    if run.input_digest != _inputs(subject, run.calibration, run.context):
        raise ValueError("scan subject, calibration or scope changed")


@boundary
def scan(ix, subject, digests, pool, seed, cal, context, today=None):
    today = today or datetime.now(timezone.utc).date()
    preflight(cal, context, ix, today)
    hasher = E.Hasher(ix.params.hash_seed)
    binding = _inputs(subject, cal, context)
    run = ssrun.run_scan(ix, hasher, ix.commons, subject, digests, pool, seed, seed,
                         cal, today, check_calibration=False)
    run.split_canary, _ = sscalib.split_canary(ix, hasher, ix.commons, subject, pool, seed)
    if run.split_canary != "detected":
        run.errors.append("split canary missed")
    run.calibration = deepcopy(cal)
    run.queue_digest = run.tally_digest = run.report_digest = None
    run.context = deepcopy(context)
    run.input_digest = binding
    run.date = today
    return run


def package_b(previous, caught, total, accused, controls, *, pair_misses):
    """Return coordinator obligations. This function never promotes a calibration."""
    if type(pair_misses) is not int or pair_misses < 0:
        raise ValueError("invalid pair misses")
    failed = not all(scored(caught, total, accused, controls).values()) or pair_misses > 0
    return {"notify_owner": failed, "invalidated": failed,
            "reclassify": sorted(k for k, v in previous.items() if v in gate.LOW) if failed else []}


@boundary
def finish(run, ix, subject, reduction, *, run_id, gate_id, commit, manifest, manifest_sha256,
           previous_report_sha256=None):
    run.report_digest = None
    if run.tally_digest != gate.digest(reduction):
        raise ValueError("unbound review tally")
    _check_inputs(run, subject)
    cal, context = run.calibration, run.context
    preflight(cal, context, ix, run.date)
    if context["kind"] == "remediation" and context.get("first_run") == run_id:
        raise ValueError("remediation requires a distinct run")
    provisional = cal["result"] == "provisional"
    lanes = {c["id"]: c["lane"] for c in ssrun.candidates_record(run, ix)}
    real = set(lanes)
    if (reduction["run_id"] != run_id or reduction["first"] != (context["kind"] == "first")
            or reduction["provisional"] != provisional or reduction["real_ids"] != sorted(real)):
        raise ValueError("triage not bound to this run and population")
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
    if any(run.coverage[lane]["files_examined"] + len(run.coverage[lane]["files_skipped"]) !=
           len(subject.files) for lane in E.REQUIRED_LANES):
        raise ValueError("partial coverage")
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
    # Only aggregate ordinary dismissals leave the verification environment.
    run.private_counts = {lane: dict(F0=0, F1=0) for lane in report["counts"]}
    for candidate, decision in decisions.items():
        if candidate not in reduction["routes"]:
            run.private_counts[lanes[candidate]][decision] += 1
    run.closure = None
    if (rewritten and not reduction["pending"] and not outstanding and context["owner_batch"]
            and not context["other_open_flags"] and not run.errors
            and report["status"] == "matches under review"
            and rewritten == real - set(decisions)
            and len(report["findings"]) == len(rewritten)
            and len(reduction.get("rescans", [])) == 1
            and (not provisional or counts["provisional_reviews"] == len(real))):
        run.closure = reduction["rescans"][0]
    run.report_digest = _report_binding(run, report)
    return report, line


def _report_binding(run, report):
    """VE-only link to the latest successful validation, never part of the export."""
    return gate.digest([report, run.calibration, run.context, run.tally_digest, run.private_counts, run.closure])


@boundary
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


@boundary
def committed_record(run, report, *, merge_decision=None):
    """Coordinator side only, after R-80. Attach no VE text or candidate identifiers."""
    report = deepcopy(report)
    if not getattr(run, "report_digest", None) or run.report_digest != _report_binding(run, report):
        raise ValueError("report or coordinator evidence changed since validation")
    cal, context = run.calibration, run.context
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
    evidence["private_counts"] = deepcopy(run.private_counts)
    if run.closure:
        if not ssreport.RE_RUN.fullmatch(run.closure) or run.closure == report["run_id"]:
            raise ValueError("invalid replacement run")
        evidence.update(closed_by=run.closure, open_flags=[])
    return dict(report, gate_evidence=evidence)


@boundary
def prepare(run, ix, subject, probes, packet_for, previous, seed):
    """VE boundary. packet_for(candidate, subject_bytes, counterpart_bytes) supplies
    the pinned unit metadata and matched block coordinates from the VE.
    Never serialize this return value as one object for the operator.
    """
    run.queue_digest = run.tally_digest = run.report_digest = None
    if run.errors or run.split_canary != "detected":
        raise ValueError("cannot triage a failed run")
    _check_inputs(run, subject)
    real = {}
    records = ssrun.candidates_record(run, ix)
    for row, candidate in zip(records, sorted(run.candidates, key=lambda c: c.key()), strict=True):
        real[row["id"]] = packet_for(row, subject.files[row["path"]],
                                    [ix.read(i) for i in sorted(candidate.fids)])
    mixed = []
    hasher = E.Hasher(ix.params.hash_seed)
    for kind, row, ours, twin in gate.inject(ix, subject, hasher, ix.commons, probes, seed):
        mixed.append((kind, packet_for(row, ours, [twin])))
    for item in list(real.values()) + [p for _, p in mixed]:
        if (set(item) != {"fields", "ours", "counterpart", "pins", "standards", "commons",
                         "ground", "reference"} or set(item["fields"]) != set(gate.FIELDS)
                or item["ground"] is not None or item["reference"] != "REF-002"):
            raise ValueError("non-neutral packet")
    view, key = gate.queue(real, mixed, previous, seed)
    run.queue_digest = gate.digest([view, key])
    return view, key


@boundary
def tally(run, view, key, answers, reviews, rewrites, *, operator, run_id, recheck_seed, history):
    run.tally_digest = run.report_digest = None
    if gate.digest([view, key]) != run.queue_digest:
        raise ValueError("changed queue or key")
    result = gate.reduce_gate(view, key, answers, reviews, rewrites, operator=operator,
                              run_id=run_id, seed=recheck_seed, first=run.context["kind"] == "first",
                              provisional=run.calibration["result"] == "provisional", history=history,
                              blind_rules=run.calibration.get("blind_rules", "0.9"))
    run.tally_digest = gate.digest(result)
    return result
