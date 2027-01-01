"""Coordinator-only CAL-010 builder. Read a private JSON stream, emit no raw items.
Never assigns a passing or provisional result. Final acceptance belongs to review.
"""
import hashlib
from gate_input import boundary
import json
from pathlib import Path
import re
import sys

BASE = Path(__file__).resolve().parents[2] / "tests/tools/simscan/calibration/records/CAL-009.json"
PIN = "e82691bcff0a00ce7cfe1248a27a5f065fdef385335ea07a5b19ef699f41494c"
GROUPS = ("BS-003", "BS-004m")
CLASSES = ("F0", "F1", "F2", "F3")
FIELDS = ("features", "exclusions", "counts", "decisive", "class")


def require(condition):
    if not condition:
        raise ValueError("incomplete or inconsistent private record")


def unique_fields(pairs):
    # json.load otherwise silently replaces earlier decisions with later ones.
    obj = dict(pairs)
    require(len(obj) == len(pairs))
    return obj


def scored(caught, total, accused, controls):
    require(len(caught) == len(total) == 3)
    require(all(type(v) is int and v >= 0 for v in [*caught, *total, accused, controls]))
    require(0 < controls and accused <= controls and all(a <= b for a, b in zip(caught, total)))
    return dict(t_cls=all(total) and caught[0] == total[0] and caught[1] == total[1]
                and 100*caught[2] >= 95*total[2], t_cal_6=10*accused <= 9*controls)


def fingerprint(obj):
    return hashlib.sha256(json.dumps(obj, sort_keys=True, allow_nan=False).encode()).hexdigest()


def location(c):
    return fingerprint([c["path"], c["lane"], c["lines"]])


@boundary
def regress(rows, release):
    """Never offset a lost detection with a gain in a different item."""
    require(type(release) is bool)
    require(all(type(row["plant"]) is bool for row in rows))
    copies = [r for r in rows if r["plant"] is True]
    require(copies and len(copies) < len(rows) and len({r["id"] for r in rows}) == len(rows))
    require(all(type(row[k]) is bool for row in copies
                for k in ("sentence_order", "oc2_iv", "clarification")))
    require({r["source"] for r in copies if r["sentence_order"]} >= {"BS-001", "BS-002", "BS-003"})
    out = {"copies": len(copies)}
    for version in ("old", "new"):
        require(all(r[version] in CLASSES for r in rows))
        out[version+"_sensitivity"] = sum(r[version] in CLASSES[2:] for r in copies)/len(copies)
    for name, items in (
        ("lost", [r for r in copies if r["old"] >= "F2" > r["new"]]),
        ("oc2_iv_lowered", [r for r in copies if r["oc2_iv"] and r["new"] < r["old"]]),
        ("clarification_changed", [r for r in copies if r["clarification"] and r["new"] != r["old"]])):
        out[name] = len(items)
        if release:
            out[name+"_ids"] = [r["id"] for r in items]
        if name == "lost":
            out["resolved"] = all(r.get("investigation") and r.get("owner_decision") for r in items)
    return out


VERSIONS = ("0.9", "0.10", "0.11")
RULES = ("Q-P6", "Q-P15", "Q-P16", "Q-P17", "Q-T1", "Q-T2", "Q-906-23",
         "OC-2(iv)", "OD-941", "OD-950")


@boundary
def combined(regression, release=False):
    """Compare the same private population across all three rule versions."""
    rows = regression["items"]
    require(type(release) is bool and rows)
    require(regression["coverage_gaps"] == [])
    require(regression["prior_pairs"] is True)
    for row in rows:
        require(set(row["columns"]) == set(VERSIONS))
        require(isinstance(row["rules"], list) and all(k in RULES for k in row["rules"]))
        for version, cell in row["columns"].items():
            require(cell["baseline"] == version and cell["class"] in CLASSES)
            require(cell["evidence"] and cell["reference"] and cell["blind"] is True)
    require({"BS-003", "BS-004m"} <= {r["source"] for r in rows if r.get("disputed") is True})
    result = {}
    for left, right in (("0.9", "0.10"), ("0.10", "0.11"), ("0.9", "0.11")):
        key = left + "-" + right
        projected = []
        changes = dict.fromkeys(RULES, 0)
        for row in rows:
            old, new = (row["columns"][v]["class"] for v in (left, right))
            resolution = row.get("resolutions", {}).get(key, {})
            if old != new:
                require(row["rules"])
                for rule in set(row["rules"]):
                    changes[rule] += 1
            projected.append(dict(row, old=old, new=new,
                                  investigation=resolution.get("investigation"),
                                  owner_decision=resolution.get("owner_decision")))
        result[key] = dict(regress(projected, release), changes=changes)
    return dict(comparisons=result, resolved=all(v["resolved"] for v in result.values()))


def owner_limits(prior):
    """OD-950 applies only to the pinned CAL-009 population and those two matches."""
    from copy import deepcopy
    lanes = deepcopy(prior["false_alarms"]["per_lane"])
    tokens = lanes["L-TOK"]["a"]
    tokens.update(ceiling_per_1000=16.4, hard_cap_per_1000=49.2,
                  exceeded=tokens["candidates"]*10000 > 164*tokens["lines"],
                  hard_cap_reached=tokens["candidates"]*10000 >= 492*tokens["lines"])
    paths = sorted(r["path"] for r in prior["control_candidates_by_location"] if r["lane"] == "L-HASH")
    allowed = ["negative/reimplementations_s3/d22_from_roman.cpp",
               "negative/reimplementations_s3/d49_base64_decode.cpp"]
    return lanes, dict(decision="OD-950", investigation="reviews/scan/R136-investigation-CAL-009.md",
                       hash_ceiling=0, hash_exception_applies=paths == allowed,
                       reopen=paths != allowed or tokens["exceeded"])


@boundary
def build(private):
    raw = BASE.read_bytes()
    require(hashlib.sha256(raw).hexdigest() == PIN)
    prior = json.loads(raw)
    operators = private["operators"]
    require(operators in (["A"], ["A", "B"]))
    # Never expose per-item material on stdout, even after both operators finish.
    # The full evidence annex is retained privately by the coordinator.
    sealed = private["sets"]
    require(set(sealed) == set(GROUPS))
    controls = {location(c) for c in prior["control_candidates_by_location"]}
    new = {location(c) for c in prior["new_control_candidates"]["items"]}
    require(len(controls) == 118 and len(new) == 7 and new <= controls)
    summaries, checks = {}, {}
    for name, group in sealed.items():
        require(re.fullmatch("[0-9a-f]{64}", group["key_sha256"]))
        require(group["key_sha256"] == private["commitments"][name])
        if name == "BS-003":
            require(group["key_sha256"] == prior["blind_set"]["key_sha256"])
        rows = group["items"]
        want = new if name == "BS-004m" else controls-new
        matched = [r["location"] for r in rows if r["kind"] == "control"]
        require(set(matched) == want and len(matched) == len(want))
        require(len(rows) == len({r["id"] for r in rows}))
        require(all(r["kind"] in ("control", "plant", "pair") and set(r["answers"]) == set(operators)
                    for r in rows))
        require(sum(r["kind"] == "plant" for r in rows) == (11 if name == "BS-004m" else 120))
        summaries[name] = {"key_sha256": group["key_sha256"], "operators": {}}
        for op in operators:
            total, caught, accused, pairs, disputes = [0]*3, [0]*3, 0, 0, 0
            pair_misses = pair_alarms = pair_copies = pair_unresolved = 0
            for row in rows:
                a = row["answers"][op]
                require(all(k in a for k in FIELDS) and a["evidence"])
                require(a["class"] in CLASSES or (row["kind"] == "pair"
                        and row["expected"] == "unsure" and a["class"] == "unsure"))
                require(type(a["disputed"]) is bool and type(a.get("unresolved", False)) is bool)
                if a["disputed"]:
                    disputes += 1
                    require(a.get("review") or a.get("unresolved"))
                if row["kind"] == "plant":
                    t = row["type"]
                    require(type(t) is int and 1 <= t <= 3)
                    total[t-1] += 1
                    caught[t-1] += int(a["class"] in CLASSES[2:] and not a.get("unresolved"))
                elif row["kind"] == "control":
                    accused += int(a["class"] in CLASSES[2:] or bool(a.get("unresolved")))
                else:
                    # T-906-31: pair controls never enter the ordinary rate.
                    # A missed pair copy fails T-CLS even at 95% overall.
                    expected = row["expected"]
                    require(row["exclusion"] and expected in ("F0", "F2", "F3", "F2/F3", "unsure"))
                    pairs += 1
                    high = a["class"] in CLASSES[2:]
                    unresolved = a.get("unresolved", False)
                    pair_unresolved += int(unresolved)
                    if expected in ("F2", "F3", "F2/F3"):
                        pair_copies += 1
                        pair_misses += int(not high or unresolved)
                    elif expected == "F0":
                        pair_alarms += int(high or unresolved)
            summaries[name]["operators"][op] = dict(total=total, caught=caught, accused=accused,
                                                     controls=len(matched), pairs=pairs, disputes=disputes,
                                                     pair_copies=pair_copies, pair_misses=pair_misses,
                                                     pair_alarms=pair_alarms, pair_unresolved=pair_unresolved)
        if len(operators) == 2:
            require(all(r["answers"]["A"]["class"] == r["answers"]["B"]["class"]
                        or r.get("dispute_review") for r in rows))
            summaries[name]["differences"] = {
                field: sum(r["answers"]["A"][field] != r["answers"]["B"][field] for r in rows)
                for field in FIELDS}
    for op in operators:
        parts = [summaries[k]["operators"][op] for k in GROUPS]
        totals = [sum(x["total"][i] for x in parts) for i in range(3)]
        hits = [sum(x["caught"][i] for x in parts) for i in range(3)]
        n = sum(x["accused"] for x in parts)
        checks[op] = dict(scored(hits, totals, n, len(controls)), accused=n, controls=len(controls),
                          classified_rate=n/len(controls), missed=sum(totals)-sum(hits))
        pair_misses = sum(x["pair_misses"] for x in parts)
        checks[op]["pair_misses"] = pair_misses
        checks[op]["pair_alarms"] = sum(x["pair_alarms"] for x in parts)
        checks[op]["pair_review_required"] = True
        checks[op]["missed"] += pair_misses
        if pair_misses:
            checks[op]["t_cls"] = False
    regression = private["regression"]
    require(re.fullmatch("[0-9a-f]{64}", regression["key_sha256"]))
    require(regression["key_sha256"] == private["commitments"]["regression"])
    version = private.get("specification", "0.10")
    require(version in ("0.10", "0.11"))
    if version == "0.11":
        comparison = combined(regression)
    else:
        require(all("columns" not in row for row in regression["items"]))
        comparison = regress(regression["items"], False)
    comparison["key_sha256"] = regression["key_sha256"]
    # Construct an allow-list, never copy the earlier blind metadata, old status or seeds of blind sets.
    record = {k: prior[k] for k in (
        "parameters", "filter_digest", "filter_version", "tool_sha256", "manifest_sha256", "corpus_version",
        "seeds", "per_seed", "pooled", "new_plants", "targets_v0_10", "false_alarm_comparison",
        "d2_negative_controls", "d3_plants", "r135_comparison", "earlier_calibrations")}
    lanes, limits = owner_limits(prior)
    record.update(version="CAL-010", detection_source_sha256=PIN, specification="SPEC-906 v" + version,
                  detection={k: v for k, v in prior["summary"].items() if k != "status"},
                  raw_per_lane=lanes, owner_limits=limits, sets=summaries, per_operator=checks,
                  regression=comparison, annex_sha256=fingerprint(private), result="awaiting-review",
                  second_operator="outstanding" if len(operators) == 1 else "awaiting-review",
                  history=private["earlier_rates"], investigations={"L-TOK": "OD-950", "L-HASH": "OD-950" if limits["hash_exception_applies"] else "pending"})
    require(type(record["history"]) is list)
    require(all(type(v) in (float, int) and 0 <= v <= 1 for v in record["history"]))
    return record


if __name__ == "__main__":
    try:
        result = build(json.load(sys.stdin, object_pairs_hook=unique_fields))
        print(json.dumps(result, sort_keys=True, allow_nan=False, indent=2))
    except (KeyError, TypeError, ValueError, IndexError, OverflowError):
        sys.exit("CAL-010: invalid sealed input or baseline, no record produced")
