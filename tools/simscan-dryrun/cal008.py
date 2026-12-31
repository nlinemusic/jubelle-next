"""Calibration record CAL-008 (SPEC-906 v0.10 R-110 under R-145 D1 to D3,
R-105, R-136, R-139 item 1, R-147) and the facts for the re-derived L-TOK
ceiling (R-136 item 2).

The calibration pipeline is rerun exactly as for CAL-007
(sscalib.calibration_record: the earlier plant draw on seeds 1 to 8, the new
draw of R-144, plant seed space 2, on seeds 1 to 16, beside CAL-001 to
CAL-007). Nothing in the scanner, its parameters, filter, plants, controls or
targets is changed or chosen here. To that record this module adds what
version 0.10 asks of it:

- the blind result of BS-003, read from the coordinator's aggregate file
  (tests/tools/simscan/blind/BS-003/RESULT-aggregate.json): key hash, T-CLS,
  the T-CAL-6 share against its ceiling, and the review and rulings
  references; no per-item answer is in the repository and none is inferred;
- the provisional status of R-147 and the state of each precondition of
  R-145 (D1 to D4), as facts;
- the D2 count of control (a) lines, of lines never used before and of the
  control authors' history on the scanner, generator and filter units;
- the D3 count of planted copies per transformation and size band;
- the numbers for the owner's decision on the L-TOK ceiling (written in
  plain language to provenance/scan/calibration/CAL-008-ceiling-facts.md).
Nothing here classifies a candidate or decides a ceiling.

Run: python3 tools/simscan-dryrun/cal008.py --out RECORD.json --facts FACTS.md
"""
import argparse
import hashlib
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SIMSCAN = os.path.join(ROOT, "tools", "simscan")
sys.path.insert(0, SIMSCAN)

import ssengine as E  # noqa: E402
import sscalib  # noqa: E402

CAL = os.path.join(ROOT, "tests", "tools", "simscan", "calibration")
BS003 = os.path.join(ROOT, "tests", "tools", "simscan", "blind", "BS-003")
VERSION = "CAL-008"
DATE = "2026-12-30"
SPEC = "SPEC-906@0.10"
EARLIER = tuple(f"CAL-00{n}" for n in range(1, 8))
SEEDS = tuple(range(1, 9))
NEW_SEEDS = tuple(range(1, 17))
NEW_SPACE = 2

# R-145 D2 and D3
D2_MIN_LINES = 2000
D2_MIN_NEW_LINES = 300
D3_MIN_PLANTS = 10
# T-CAL-6 (SPEC-906 v0.10, section 8): the calibration does not pass if, for
# any operator, more than 90 % of the control candidates are classed F2 or F3.
T_CAL_6_CEILING_PCT = 90.0
# T-CLS (section 8): every type-1 and type-2 planted copy, and at least 95 %
# of type-3 ones, classed F2 or F3.
T_CLS_TYPE3_PCT = 95.0
# Units whose history the control authors must not appear in (R-145 D2: the
# scanner, generator and filter units). The scanner, the calibration
# generator and the commons filter are U-tool-simscan; the blind-set builder
# is a generator of calibration material; this kit is U-tool-simscan-dryrun.
TOOL_UNITS = ("tools/simscan/PROVENANCE.json", "tools/blindset/PROVENANCE.json",
              "tools/simscan-dryrun/PROVENANCE.json")
CONTROL_UNITS = {"reimplementations": "negative/reimpl-s2", "reimplementations_s3": "negative/reimpl-s3",
                 "reimplementations_gpt": "negative/reimpl-gpt"}
# Earlier blind results, as SPEC-906 v0.10 section 5.20 (background) and
# section 8 (T-CAL-6 reasoning) record them (operator A, provisional).
EARLIER_BLIND = [
    {"blind_set": "BS-001", "rules": "SPEC-906 v0.7", "plants_classed_f2_f3": 116, "plants": 120,
     "controls_classed_f2_f3": 98, "controls": 111, "source": "SPEC-906 v0.10 section 5.20, first blind run"},
    {"blind_set": "BS-002", "rules": "SPEC-906 v0.8", "plants_classed_f2_f3": 120, "plants": 120,
     "controls_classed_f2_f3": 91, "controls": 111, "source": "SPEC-906 v0.10 section 5.20, second blind run"},
]


def _load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def scanner_sources_sha256():
    """The SHA-256 of ssengine.tool_sha256 computed over the same files
    except this kit (dryrun/): equal to the tool hash of CAL-007 when the
    scanner's own sources and commons files are unchanged. tool_sha256 covers
    every .py file under tools/simscan, so adding this kit there changes it."""
    h = hashlib.sha256()
    for rel in sorted(E.walk_files(SIMSCAN)):
        if rel.startswith("dryrun/") or "__pycache__" in rel:
            continue
        if rel.endswith(".py") or rel.startswith("commons/"):
            with open(os.path.join(SIMSCAN, rel), "rb") as f:
                h.update(rel.encode() + b"\0" + hashlib.sha256(f.read()).digest())
    return h.hexdigest()


# ---------------------------------------------------------------- Poisson bounds (R-136 item 2)
def _poisson_cdf(n, m):
    term = total = math.exp(-m)
    for i in range(1, n + 1):
        term *= m / i
        total += term
    return total


def poisson_lower(n, alpha):
    """The mean m with P(X >= n | m) = alpha (0 for n = 0)."""
    if n == 0:
        return 0.0
    lo, hi = 0.0, float(n)
    for _ in range(200):
        mid = (lo + hi) / 2
        if 1.0 - _poisson_cdf(n - 1, mid) < alpha:
            lo = mid
        else:
            hi = mid
    return (lo + hi) / 2


def poisson_upper(n, alpha):
    """The mean m with P(X <= n | m) = alpha."""
    lo, hi = 0.0, 10.0 + 10.0 * n
    for _ in range(200):
        mid = (lo + hi) / 2
        if _poisson_cdf(n, mid) > alpha:
            lo = mid
        else:
            hi = mid
    return (lo + hi) / 2


def rate_facts(count, lines):
    per = lambda m: round(1000.0 * m / lines, 3) if lines else None  # noqa: E731
    return {"candidates": count, "lines": lines, "per_1000_lines": per(count),
            "one_sided_95_upper_per_1000": per(poisson_upper(count, 0.05)),
            "two_sided_95_lower_per_1000": per(poisson_lower(count, 0.025)),
            "two_sided_95_upper_per_1000": per(poisson_upper(count, 0.025))}


# ---------------------------------------------------------------- blind result (R-139 item 1, T-CLS, T-CAL-6)
def _type_of(kind):
    if kind.startswith("T1-"):
        return "type 1"
    if kind.startswith("T2-"):
        return "type 2"
    if kind.startswith("T3-"):
        return "type 3"
    return "R-103 item 4"


def blind_result(aggregate, sealed_text, control_locations):
    """BS-003's result from the aggregate file: counts only."""
    m = re.search(r"Key SHA-256: `([0-9a-f]{64})`", sealed_text)
    seed = re.search(r"Builder seed: (\d+)", sealed_text)
    in_force = re.search(r"Calibration in force: (CAL-\d+)", sealed_text)
    plants = {}
    for kind, classes in sorted(aggregate["plants_by_kind"].items()):
        n = sum(classes.values())
        caught = classes.get("F2", 0) + classes.get("F3", 0)
        plants[kind] = {"type": _type_of(kind), "items": n, "classes": dict(sorted(classes.items())),
                        "classed_f2_or_f3": caught}
    by_type = {}
    for v in plants.values():
        o = by_type.setdefault(v["type"], {"items": 0, "classed_f2_or_f3": 0})
        o["items"] += v["items"]
        o["classed_f2_or_f3"] += v["classed_f2_or_f3"]
    for ty, o in by_type.items():
        o["pct"] = round(100.0 * o["classed_f2_or_f3"] / o["items"], 1)
        # [confirm] T-CLS: R-103 item 4 plants (copied line runs) are held to
        # the type-1 and type-2 target (100 %), the stricter one.
        o["target_pct"] = T_CLS_TYPE3_PCT if ty == "type 3" else 100.0
        o["met"] = o["pct"] >= o["target_pct"]
    controls = {}
    for name, classes in sorted(aggregate["controls_by_set"].items()):
        controls[name] = {"items": sum(classes.values()), "classes": dict(sorted(classes.items())),
                          "classed_f2_or_f3": classes.get("F2", 0) + classes.get("F3", 0)}
    n_controls = sum(v["items"] for v in controls.values())
    accused = sum(v["classed_f2_or_f3"] for v in controls.values())
    ceiling_count = math.floor(T_CAL_6_CEILING_PCT / 100.0 * n_controls + 1e-9)
    pairs = {k: {"items": sum(v.values()), "classes": dict(sorted(v.items()))}
             for k, v in sorted(aggregate["pairs_by_kind"].items())}
    n_plants = sum(v["items"] for v in plants.values())
    t_cls = all(o["met"] for o in by_type.values())
    return {
        "blind_set": aggregate["blind_set"],
        "source": "tests/tools/simscan/blind/BS-003/RESULT-aggregate.json (the coordinator's aggregate result "
                  "after the R-140 review and the owner's rulings, OD-940, OD-941); counts only",
        "key_sha256": aggregate["key_sha256"],
        "key_sha256_in_sealed_md": m.group(1) if m else None,
        "key_sha256_agrees_with_sealed_md": bool(m) and m.group(1) == aggregate["key_sha256"],
        "builder_seed": int(seed.group(1)) if seed else None,
        "built_from_calibration": in_force.group(1) if in_force else None,
        "reference_set": "REF-002 (in every package; SEALED.md)",
        "rules": aggregate["rules"],
        "operators": aggregate["operators"],
        "operators_still_to_classify": ["B (non-Claude operator, package B; R-139 item 6, OD-928)"],
        "review_and_rulings": aggregate["review"],
        "per_item_results": "withheld until the non-Claude operator has classified package B (SPEC-906 v0.10 "
                            "section 5.20); no per-item answer is in this repository and none is inferred here",
        "t_cls": {"planted_copy_items": n_plants,
                  "classed_f2_or_f3": sum(v["classed_f2_or_f3"] for v in plants.values()),
                  "by_type": dict(sorted(by_type.items())), "by_kind": plants,
                  "met_by_operator_a": t_cls},
        "t_cal_6": {"rule": "SPEC-906 v0.10 section 8 and R-105 (3): the share of the blind set's control "
                            "candidates of (a) and (b) classed F2 or F3, a still-disputed one counted as F2; the "
                            "calibration does not pass if, for any operator, it exceeds 90 %",
                    "control_items": n_controls,
                    "control_items_equal_control_candidates_of_the_record": n_controls == len(control_locations),
                    "classed_f2_or_f3": accused,
                    "classified_false_alarm_pct": round(100.0 * accused / n_controls, 1),
                    "ceiling_pct": T_CAL_6_CEILING_PCT,
                    "ceiling_as_count": f"more than {ceiling_count} of {n_controls} does not pass",
                    "within_ceiling_operator_a": accused <= ceiling_count,
                    "disputed_counted_as_f2": "the aggregate lists final classes after the review and rulings; "
                                              "no item is recorded as still disputed",
                    "by_set": controls,
                    "earlier_calibrations": [dict(e, controls_pct=round(100.0 * e["controls_classed_f2_f3"]
                                                                        / e["controls"], 1))
                                             for e in EARLIER_BLIND]},
        "pair_items": {"rule": "R-139 item 4: scored and recorded pair by pair, not in the T-CAL-6 share; "
                               "their expected classes are in the sealed key, so whether each is right is not "
                               "in this repository",
                       "items": sum(v["items"] for v in pairs.values()), "by_kind": pairs},
        "regression_set": "RS-003 (R-139 item 5, v0.8 against v0.9): no result is in this repository",
    }


# ---------------------------------------------------------------- R-145 D2 and D3
def _histories(path):
    rec = _load(os.path.join(ROOT, path)) if os.path.isfile(os.path.join(ROOT, path)) else None
    if rec is None:
        return None, []
    # Earlier calibration records retain the prefix of an append-only tool
    # history even if a later session has a lexically earlier identifier.
    sessions = dict.fromkeys(h["session"] for h in rec.get("history", []))
    return rec["unit"], list(sessions) if path in TOOL_UNITS else sorted(sessions)


def d2_check(record, earlier):
    fa = record["false_alarms"]["per_lane"]["L-TOK"]
    sets = fa["sets"]
    rows, total, new = {}, 0, 0
    for name in sorted(CONTROL_UNITS):
        lines = sets[name]["lines"]
        first = None
        for e in earlier:
            es = e["false_alarms"]["per_lane"]["L-TOK"].get("sets")
            if es is not None and name in es:
                used = es[name]["lines"]
            elif es is None and name in ("reimplementations", "reimplementations_s3"):
                # CAL-001 to CAL-005 list no sets; their (a) was s2 and s3
                used = e["false_alarms"]["per_lane"]["L-TOK"]["a"]["lines"]
            else:
                used = 0
            if used and first is None:
                first = e["version"]
        unit, sessions = _histories(os.path.join("tests/tools/simscan/calibration", CONTROL_UNITS[name],
                                                 "PROVENANCE.json"))
        rows[name] = {"path": CONTROL_UNITS[name], "lines": lines, "first_used_in": first or VERSION,
                      "lines_never_used_before": 0 if first else lines, "unit": unit, "authors": sessions}
        total += lines
        new += rows[name]["lines_never_used_before"]
    tools = {}
    for p in TOOL_UNITS:
        unit, sessions = _histories(p)
        if unit:
            tools[unit] = sessions
    tool_sessions = {s for v in tools.values() for s in v}
    overlap = sorted({s for r in rows.values() for s in r["authors"]} & tool_sessions)
    prior_a = earlier[-1]["false_alarms"]["per_lane"]["L-TOK"]["a"]["lines"]
    return {
        "rule": "R-145 D2: at least 2,000 lines (non-blank physical lines examined by L-TOK, R-136 item 1) of "
                "control (a), of which at least 300 were never used in any calibration or tuning run before, "
                "written by sessions with no history entry on any scanner, generator or filter unit",
        "lines_of_control_a": total,
        "lines_of_control_a_in_the_calibration_in_force": prior_a,
        "minimum_lines": D2_MIN_LINES,
        "lines_met": total >= D2_MIN_LINES,
        "lines_short_by": max(0, D2_MIN_LINES - total),
        "lines_never_used_before": new,
        "minimum_new_lines": D2_MIN_NEW_LINES,
        "new_lines_met": new >= D2_MIN_NEW_LINES,
        "new_lines_short_by": max(0, D2_MIN_NEW_LINES - new),
        "per_set": rows,
        "new_lines_note": "a set's lines count as used before when an earlier committed record examined them "
                          "(CAL-001 to CAL-005 list no sets; their control (a) was s2 and s3, 4,443 lines; the "
                          "gpt set was first examined in CAL-006). The control files are unchanged since they "
                          "were committed (the record's per-set line counts equal CAL-007's). Uncommitted tuning "
                          "runs before CAL-001 (T-M01-04b to 04d) only add to the used lines",
        "authors_check": {
            "scanner_generator_filter_units": tools,
            "control_authors_with_history_there": overlap,
            "met": not overlap,
            "source": "the history entries of the unit records (PROVENANCE.json); provenance/sessions.json, "
                      "the session ledger of R-20, is not present yet (pre-baseline), so the check is made from "
                      "the unit records",
        },
        "met": total >= D2_MIN_LINES and new >= D2_MIN_NEW_LINES and not overlap,
        "gap_filled_here": False,
    }


def d3_check(record):
    def table(draw):
        bands = draw["plants"]["per_transformation_and_band"]
        rows = {k: {b: dict(v) for b, v in sorted(bs.items(), key=lambda kv: sscalib._band_key(kv[0]))}
                for k, bs in sorted(bands.items())}
        low = [(k, b, v["plants"]) for k, bs in rows.items() for b, v in bs.items() if v["plants"] < D3_MIN_PLANTS]
        minimum = min(v["plants"] for bs in rows.values() for v in bs.values())
        return rows, low, minimum
    earlier_rows, earlier_low, earlier_min = table(record)
    new_rows, new_low, new_min = table(record["new_plants"])
    eligible_low = []
    for k, bs in new_rows.items():
        for b, v in bs.items():
            e_old = earlier_rows.get(k, {}).get(b, {}).get("eligible", 0)
            if 0 < v["eligible"] < D3_MIN_PLANTS or 0 < e_old < D3_MIN_PLANTS:
                eligible_low.append({"transformation": k, "band": b, "eligible_earlier_draw": e_old,
                                     "eligible_new_draw": v["eligible"]})
    return {
        "rule": "R-145 D3, Q-906-19: at least 10 planted copies per transformation and size band of R-103, "
                "pooled over seeds",
        "earlier_draw": {"seeds": list(record["seeds"]), "minimum_per_transformation_and_band": earlier_min,
                         "bands_below_10": earlier_low},
        "new_draw": {"seeds": list(record["new_plants"]["seeds"]), "minimum_per_transformation_and_band": new_min,
                     "bands_below_10": new_low},
        "met": not earlier_low and not new_low,
        "short_by": 0 if not earlier_low and not new_low else
        max(D3_MIN_PLANTS - n for _, _, n in earlier_low + new_low),
        "recall_eligible_bands_with_fewer_than_10": eligible_low,
        "recall_eligible_note": "fact, not a D3 condition: a plant is counted in recall only at or above its "
                                "guarantee size (sscalib.eligible); in the bands listed fewer than 10 plants of one "
                                "draw were eligible (below the guarantee size the plants count toward T-CAL-7 "
                                "only)",
        "gap_filled_here": False,
    }


# ---------------------------------------------------------------- ceiling facts (R-136 item 2)
def ceiling_facts(record):
    fa = record["false_alarms"]["per_lane"]
    tok = fa["L-TOK"]
    out = {"lane": "L-TOK", "ceiling_in_force_per_1000": tok["a"]["ceiling_per_1000"],
           "ceiling_status": "provisional (R-136 item 2)", "hard_cap_per_1000": 3 * tok["a"]["ceiling_per_1000"],
           "seed_1": {}, "over_seeds": {}, "distinct_by_location": {}}
    for g in ("a", "b", "pooled"):
        out["seed_1"][g] = rate_facts(tok[g]["candidates"], tok[g]["lines"])
    for name, v in sorted(tok["sets"].items()):
        out["seed_1"]["set:" + name] = dict(rate_facts(v["candidates"], v["lines"]), authors=v["authors"])
    for draw_name, draw in (("earlier_draw", record), ("new_draw", record["new_plants"])):
        counts = {g: [s["false_alarms_per_lane"]["L-TOK"][g]["candidates"] for s in draw["per_seed"].values()]
                  for g in ("a", "b", "pooled")}
        out["over_seeds"][draw_name] = {g: {"min": min(c), "max": max(c), "seeds": len(c)} for g, c in counts.items()}
    locs = {}
    for draw in (record, record["new_plants"]):
        for c in draw["control_candidates_by_location"]:
            if c["lane"] == "L-TOK":
                locs[(c["path"], tuple(c["lines"]))] = c["control"]
    for g in ("a", "b"):
        n = sum(1 for v in locs.values() if v == g)
        out["distinct_by_location"][g] = rate_facts(n, tok[g]["lines"])
    out["distinct_by_location"]["pooled"] = rate_facts(len(locs), tok["pooled"]["lines"])
    out["proposed_by_default_rule"] = tok.get("proposed_ceiling_per_1000")
    out["l_tok_flags"] = {g: {"exceeded": tok[g]["exceeded"], "hard_cap_reached": tok[g]["hard_cap_reached"]}
                          for g in ("a", "b", "pooled")}
    out["other_lanes"] = {lane: {g: fa[lane][g]["candidates"] for g in ("a", "b", "pooled")}
                          for lane in ("L-TXT", "L-HASH", "L-ID")}
    return out


def facts_markdown(facts, record):
    a1 = facts["seed_1"]["a"]
    b1 = facts["seed_1"]["b"]
    p1 = facts["seed_1"]["pooled"]
    da = facts["distinct_by_location"]["a"]
    od = facts["over_seeds"]
    prop = facts["proposed_by_default_rule"] or {}
    lines = [
        "# CAL-008: facts for the owner's decision on the L-TOK false-alarm ceiling",
        "",
        "SPEC-906 v0.10 R-136 item 2. Written by session T-M01-04r from calibration record "
        "`tests/tools/simscan/calibration/records/CAL-008.json` (the numbers below are copied from it by "
        "`tools/simscan/dryrun/cal008.py`). **This file decides nothing.** The ceiling is the owner's to record, "
        "with these measurements, before any MILESTONE or RELEASE gate relies on CAL-008.",
        "",
        "## What is being decided",
        "",
        f"The scanner's token lane (L-TOK) has a tripwire: if honest practice code produces more than "
        f"{facts['ceiling_in_force_per_1000']:.1f} matches per 1,000 lines, an investigation is required, and at "
        f"{facts['hard_cap_per_1000']:.1f} (three times as many) gates are blocked until you decide. The "
        f"{facts['ceiling_in_force_per_1000']:.1f} was set provisionally from one early, unverified measurement. "
        "The specification says it expires at the first calibration with at least 2,000 lines of honest "
        "re-implementations, and a new value must then be proposed from that calibration's data, by default the "
        "upper end of the 95 % confidence range of the honest re-implementations' rate (one-sided, Poisson). "
        "It must not be set above 5.0 unless you record a reason that is not about the work of handling false "
        "alarms.",
        "",
        "## The measurements (matches found before any human judgement)",
        "",
        f"- **Honest re-implementations (control a):** {a1['candidates']} matches in {a1['lines']:,} lines, "
        f"which is **{a1['per_1000_lines']} per 1,000 lines** (seed 1 of the calibration). With 95 % confidence "
        f"the true rate is no higher than **{a1['one_sided_95_upper_per_1000']}** (one-sided), and lies between "
        f"{a1['two_sided_95_lower_per_1000']} and {a1['two_sided_95_upper_per_1000']} (two-sided).",
        f"- **Idiom code (control b):** {b1['candidates']} matches in {b1['lines']:,} lines "
        f"(one-sided 95 % upper bound {b1['one_sided_95_upper_per_1000']} per 1,000; the sample is small).",
        f"- **Both together (pooled):** {p1['candidates']} in {p1['lines']:,} lines, {p1['per_1000_lines']} per "
        f"1,000 (upper bound {p1['one_sided_95_upper_per_1000']}).",
        "",
        "By who wrote the honest code (informational; the ceiling applies to (a), (b) and pooled only):",
        "",
        "| Control set | Written by | Matches | Lines | Per 1,000 | One-sided 95 % upper |",
        "|---|---|---|---|---|---|",
    ]
    for name, v in sorted(facts["seed_1"].items()):
        if name.startswith("set:"):
            lines.append(f"| {name[4:]} | {v['authors']} | {v['candidates']} | {v['lines']:,} | "
                         f"{v['per_1000_lines']} | {v['one_sided_95_upper_per_1000']} |")
    lines += [
        "",
        "## How stable the numbers are",
        "",
        f"- The count for control (a) varies a little with the seed, because a match can join with a planted "
        f"copy of that seed: from {od['earlier_draw']['a']['min']} to {od['earlier_draw']['a']['max']} over the "
        f"{od['earlier_draw']['a']['seeds']} seeds of the earlier plant draw, and from "
        f"{od['new_draw']['a']['min']} to {od['new_draw']['a']['max']} over the {od['new_draw']['a']['seeds']} "
        "seeds of the new draw.",
        f"- Counting each distinct place once over all seeds and both draws gives {da['candidates']} matches in "
        f"control (a), {da['per_1000_lines']} per 1,000 (upper bound {da['one_sided_95_upper_per_1000']}). These "
        "are the control items of blind set BS-003.",
        "- The statistical bounds assume the matches occur independently. They do not: the honest versions were "
        "written from the same descriptions as the pseudo-foreign code and converge on the same shapes, and "
        "several sets were written by the same model family. The bounds are therefore narrower than the real "
        "uncertainty.",
        "",
        "## What the default rule gives",
        "",
        f"- The default rule (one-sided 95 % upper bound of control (a)'s rate) gives "
        f"**{prop.get('value')} per 1,000 lines**.",
        f"- That is about {round(prop.get('value', 0) / facts['ceiling_in_force_per_1000'], 1)} times the "
        f"provisional {facts['ceiling_in_force_per_1000']:.1f}. The specification forbids a value above 5.0 "
        "unless you record a reason that does not cite the work of handling false alarms.",
        f"- Against the provisional {facts['ceiling_in_force_per_1000']:.1f}, the measured "
        f"{a1['per_1000_lines']} {'exceeds' if facts['l_tok_flags']['a']['exceeded'] else 'does not exceed'} "
        f"the ceiling and {'reaches' if facts['l_tok_flags']['a']['hard_cap_reached'] else 'stays below'} the "
        f"hard cap ({facts['hard_cap_per_1000']:.1f}) for control (a); CAL-007 measured the same. (Counted once "
        f"per distinct place over all seeds, {da['per_1000_lines']} would be above the hard cap.) Exceeding the "
        "ceiling never fails the calibration and never leads to lower sensitivity: it requires an investigation "
        "(R-136 item 3, by the operator); reaching a hard cap also needs your decision. No investigation record "
        "is committed yet.",
        "- The 2,000-line condition of R-136 item 2 was first met by CAL-001 (4,443 lines of control (a)), whose "
        "record already proposed a re-derived value (13.993) by the same rule; R-145 D2 names the calibration "
        "that meets D2 as the one at which the provisional value expires. No owner decision on a re-derived "
        "value is recorded in this repository.",
        "",
        "## Other lanes (ceiling: any match at all)",
        "",
    ]
    for lane, v in facts["other_lanes"].items():
        lines.append(f"- {lane}: control (a) {v['a']}, control (b) {v['b']}, pooled {v['pooled']}"
                     + (" (exceeds the zero ceiling, so it counts as reaching the hard cap)" if v["pooled"] else ""))
    lines += [
        "",
        "## Things to know before deciding",
        "",
        "- None of the honest code's lines is new to this calibration: all 6,233 lines were examined by earlier "
        "calibrations (R-145 D2 asks for at least 300 never used before; short by 300). The measurement is "
        "therefore not an independent check of the earlier ones.",
        "- Since version 0.10 the classification share (T-CAL-6) is the gate on honest code; this raw rate is a "
        "tripwire for gross changes (a filter regression, a tokenizer fault, controls that were not independent), "
        "not a judgement of quality (R-136 reasoning).",
        "- Whatever the ceiling, no detection setting may be changed to reduce these numbers (R-135).",
        "",
    ]
    return "\n".join(lines)


# ---------------------------------------------------------------- the record
def preconditions(record, d2, d3, blind):
    return {
        "rule": "R-145: the first real run does not start, and no gate relies on it, until D1 to D4 exist and "
                "are committed",
        "D1": {"state": "partly in this record",
               "present": ["per-lane and per-transformation recall and localisation tables (pooled, per_seed, "
                           "new_plants)", "the seeds (seeds, plant_draw, new_plants.plant_seeds)",
                           "canary, split canary and T-CAN-2 (summary, per_seed)",
                           "per-control-type false-alarm counts and ceilings (false_alarms.per_lane)",
                           "the blind set's key hash and T-CLS result (blind_set)"],
               "missing": ["the class of every negative-control candidate with its evidence (R-110, R-138): "
                           "withheld until package B, not in the repository",
                           "every disputed classification with its review, item by item (R-110, R-140 item 5): "
                           "the aggregate gives counts only",
                           "the R-136 item 3 investigation record (ceiling exceeded, hard cap reached)"]},
        "D2": {"met": d2["met"], "lines": d2["lines_of_control_a"], "new_lines": d2["lines_never_used_before"],
               "new_lines_short_by": d2["new_lines_short_by"],
               "authors_independent": d2["authors_check"]["met"]},
        "D3": {"met": d3["met"], "minimum_earlier_draw": d3["earlier_draw"]["minimum_per_transformation_and_band"],
               "minimum_new_draw": d3["new_draw"]["minimum_per_transformation_and_band"]},
        "D4": {"met": False, "state": "the rehearsal kit is in tools/simscan/dryrun (T-M01-04r); the rehearsal "
                                      "itself has not been run in the VE and has produced no records"},
        "owner_decisions_outstanding": ["the L-TOK ceiling re-derived under R-136 item 2 "
                                        "(provenance/scan/calibration/CAL-008-ceiling-facts.md)",
                                        "the hard cap reached in "
                                        + ", ".join(sorted(l for l, v in record["false_alarms"]["per_lane"].items()
                                                           if any(v[g]["hard_cap_reached"]
                                                                  for g in ("a", "b", "pooled"))))
                                        + " (R-136 item 2)",
                                        "Q-906-22 (merging after a first real scan under a provisional calibration)"],
    }


def build(cal_dir=CAL):
    earlier = [_load(os.path.join(cal_dir, "records", f"{v}.json")) for v in EARLIER]
    rec = sscalib.calibration_record(cal_dir, seeds=SEEDS, version=VERSION, date=DATE, earlier=earlier,
                                     new_plant_space=NEW_SPACE, new_plant_seeds=NEW_SEEDS)
    prior = earlier[-1]
    rec["specification"] = SPEC
    rec["pipeline"] = ("rerun as for CAL-007 (sscalib.calibration_record, unchanged): earlier plant draw on seeds "
                       "1 to 8, new draw of R-144 (plant seed space 2) on seeds 1 to 16, beside CAL-001 to CAL-007")
    same_sources = scanner_sources_sha256() == prior["tool_sha256"]
    control_locs = {(c["path"], c["lane"], tuple(c["lines"])) for d in (rec, rec["new_plants"])
                    for c in d["control_candidates_by_location"]}
    prior_locs = {(c["path"], c["lane"], tuple(c["lines"])) for d in (prior, prior["new_plants"])
                  for c in d["control_candidates_by_location"]}
    rec["rerun_against_calibration_in_force"] = {
        "in_force": prior["version"],
        "tool_sha256_in_force": prior["tool_sha256"],
        "tool_sha256_this_record": rec["tool_sha256"],
        "scanner_sources_sha256_without_dryrun": scanner_sources_sha256(),
        "scanner_sources_unchanged": same_sources,
        "tool_sha256_note": "[confirm] ssengine.tool_sha256 covers every .py file under tools/simscan, so this "
                            "kit (tools/simscan/dryrun, T-M01-04r) changes the tool hash although no scanner "
                            "source or commons file changed; the hash over the same files without dryrun/ equals "
                            "the calibration in force's",
        "per_seed_figures_identical": all(rec["per_seed"][s]["per_transformation"] ==
                                          prior["per_seed"][s]["per_transformation"] for s in rec["per_seed"]),
        "new_draw_figures_identical": all(rec["new_plants"]["per_seed"][s]["per_transformation"] ==
                                          prior["new_plants"]["per_seed"][s]["per_transformation"]
                                          for s in rec["new_plants"]["per_seed"]),
        "control_candidates_identical": control_locs == prior_locs,
        "control_candidates": len(control_locs),
    }
    aggregate = _load(os.path.join(BS003, "RESULT-aggregate.json"))
    with open(os.path.join(BS003, "SEALED.md"), encoding="utf-8") as f:
        sealed = f.read()
    blind = blind_result(aggregate, sealed, control_locs)
    d2 = d2_check(rec, earlier)
    d3 = d3_check(rec)
    facts = ceiling_facts(rec)
    rec["blind_set"] = blind
    rec["classification"] = {
        "state": "classified blind by operator A (provisional, OD-928) as blind set BS-003, under SPEC-906 v0.9 "
                 "rules with REF-002; reviewed under R-140; unresolved items ruled by the owner (OD-941); "
                 "judged under the v0.10 T-CAL-6 (OD-940)",
        "per_candidate": "withheld until package B (SPEC-906 v0.10 section 5.20); counts in blind_set",
        "this_record_classifies": "nothing",
    }
    rec["d2_negative_controls"] = d2
    rec["d3_plants"] = d3
    rec["ceiling_facts"] = dict(facts, written_in="provenance/scan/calibration/CAL-008-ceiling-facts.md",
                                decision="the owner's (R-136 item 2); not made here")
    rec["r136"] = {
        "l_tok_ceiling": "5.0 per 1,000 lines, provisional; it expires at this calibration (at least 2,000 lines of "
                         "control (a)); the re-derived value is the owner's to record",
        "ceiling_exceeded": rec["false_alarms"]["ceiling_exceeded"],
        "hard_cap_reached": rec["false_alarms"]["hard_cap_reached"],
        "investigation": "required (R-136 item 3); carried out by the operator; no investigation record is "
                         "committed with this record",
        "gate_reliance": "no MILESTONE or RELEASE gate may rely on this calibration until the investigation is "
                         "complete and the owner has recorded his decisions (R-136 items 2 and 4)",
    }
    rec["preconditions_r145"] = preconditions(rec, d2, d3, blind)
    detect_ok = rec["summary"]["detection_targets_met_on_every_seed"] and \
        rec["summary"]["new_plants_detection_targets_met_on_every_seed"]
    can_ok = set(rec["summary"]["split_canary"].values()) == {"detected"} and \
        set(rec["summary"]["canary"].values()) == {"detected"}
    rec["provisional_status_r147"] = {
        "label_once_item_1_is_met": "provisional calibration: second operator outstanding",
        "is_provisional_calibration_now": False,
        "is_passed_calibration": False,
        "results_of_classifying_operators": {"T-CLS": blind["t_cls"]["met_by_operator_a"],
                                             "T-CAL-6 within ceiling": blind["t_cal_6"]["within_ceiling_operator_a"],
                                             "detection targets on every seed of both draws": detect_ok,
                                             "canary and split canary on every seed": can_ok},
        "conditions_of_r147_item_1_not_yet_met": [
            "R-145 D2 (lines never used before: short by %d)" % d2["new_lines_short_by"] if not d2["met"] else None,
            "R-145 D4 (the rehearsal has not been run)",
            "R-110 in full (per-candidate classes and evidence, item-by-item dispute records)",
            "R-136 (investigation incomplete; hard cap reached without an owner decision)",
            "R-139 item 5 (no regression-set result in the repository)"],
        "use": "only for the first real run and its re-scans (R-147 item 2), once every condition of item 1 is met",
    }
    rec["provisional_status_r147"]["conditions_of_r147_item_1_not_yet_met"] = [
        c for c in rec["provisional_status_r147"]["conditions_of_r147_item_1_not_yet_met"] if c]
    rec["targets_v0_10"] = {
        "T-CLS": "100 % of type-1 and type-2 planted copies and at least 95 % of type-3 ones classed F2 or F3",
        "T-CAL-6": "classified false-alarm share per operator; does not pass above 90 %",
        "note": "'targets' lists the calibration tooling's targets; its T-CAL-6 value (0.5 per 1,000) is the "
                "SPEC-906 0.3 raw-rate figure and is superseded (see notes)",
    }
    rec["summary"]["status"] = (
        "not passed; not yet a provisional calibration under R-147 item 1 (it would then be labelled "
        "'provisional calibration: second operator outstanding'); outstanding: "
        + "; ".join(rec["provisional_status_r147"]["conditions_of_r147_item_1_not_yet_met"]))
    rec["notes"].append("SPEC-906 v0.10 (T-M01-04r): T-CAL-6 is the classified false-alarm share of the blind "
                        "set's control candidates, recorded per operator with a 90 % ceiling (section 8, R-105 "
                        "(3)); the 0.4 to 0.9 condition that no control candidate is classed F2 or F3, quoted in "
                        "the first note, is superseded; the raw counts stay reported against R-136")
    rec["notes"].append("T-M01-04r: blind_set, classification, d2_negative_controls, d3_plants, ceiling_facts, "
                        "r136, preconditions_r145, provisional_status_r147 and rerun_against_calibration_in_force "
                        "are added by tools/simscan/dryrun/cal008.py to the record of sscalib.calibration_record; "
                        "the rest is that function's output, unchanged")
    return rec, facts


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", required=True)
    ap.add_argument("--facts", required=True)
    a = ap.parse_args(argv)
    rec, facts = build()
    with open(a.out, "w", encoding="utf-8") as f:
        f.write(E.dumps(rec))
    with open(a.facts, "w", encoding="utf-8") as f:
        f.write(facts_markdown(facts, rec))
    return 0


if __name__ == "__main__":
    sys.exit(main())
