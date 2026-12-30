"""Calibration record CAL-009 (SPEC-906 v0.10 R-110 under R-145 D1 to D3,
R-104, R-105, R-136, R-139 item 1, R-147) with the new control set gpt2, and
the facts for the re-derived L-TOK ceiling (R-136 item 2).

CAL-009 is CAL-008 with control (a) enlarged by the set reimpl-gpt2
(CONTROLS-GPT-002, a fresh session of another model family, committed as
received, never used in a calibration before), listed in the calibration
manifest as 'reimplementations_gpt2'. The calibration pipeline is rerun as for
CAL-008 (sscalib.calibration_record: the earlier plant draw on seeds 1 to 8,
the new draw of R-144, plant seed space 2, on seeds 1 to 16, beside CAL-001
to CAL-008), with the scanner's own sources unchanged (tool_sha256 equal to
CAL-007's now that the dry-run kit is outside tools/simscan).

The calibration tooling reads only the control sets of its table
sscalib.CONTROL_KEYS (s2, s3, gpt, idioms); a set the manifest lists beyond
them is not read. Changing that table would change the scanner's tool hash,
so this builder extends the table for the duration of its own run only
(control_sets_of_the_manifest), with every set the manifest lists and the
table does not, as control (a), and restores it afterwards. [confirm] Nothing
in detection, its parameters, the filter, the plants, the other controls or
the targets is changed or chosen here.

To that record this module adds, as cal008.py did for CAL-008:
- the new control candidates (those of no earlier record, by location, lane
  and span), listed for blind classification and not classified;
- BS-003's blind result, read from the coordinator's aggregate file, counts
  only (BS-003 was built from CAL-007's control candidates; the new ones are
  not in it);
- the D2 check with numbers (lines, lines never used before, the control
  authors' history on the scanner, generator and filter units) and D3;
- the provisional status of R-147 and what still blocks it, as facts;
- the numbers for the owner's L-TOK ceiling decision (written in plain
  language to provenance/scan/calibration/CAL-009-ceiling-facts.md).
Nothing here classifies a candidate or decides a ceiling.

Run: python3 tools/simscan-dryrun/cal009.py --out RECORD.json --facts FACTS.md
"""
import argparse
import contextlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import cal008 as C  # noqa: E402
from cal008 import E, sscalib  # noqa: E402

ROOT = C.ROOT
CAL = C.CAL
BS003 = C.BS003
VERSION = "CAL-009"
DATE = "2026-12-30"
SPEC = C.SPEC
EARLIER = tuple(f"CAL-00{n}" for n in range(1, 9))
SEEDS = C.SEEDS
NEW_SEEDS = C.NEW_SEEDS
NEW_SPACE = C.NEW_SPACE
# The control sets added in this record: key -> (control, authors, unit directory).
# reimpl-gpt2 is CONTROLS-GPT-002: a fresh session of another model family.
ADDED_SETS = {"reimplementations_gpt2": ("a", "other-model", "negative/reimpl-gpt2")}
CONTROL_UNITS = dict(C.CONTROL_UNITS, **{k: v[2] for k, v in ADDED_SETS.items()})
TOOL_UNITS = C.TOOL_UNITS
FACTS_PATH = "provenance/scan/calibration/CAL-009-ceiling-facts.md"


def _manifest(cal_dir=CAL):
    return C._load(os.path.join(cal_dir, "manifest.json"))


@contextlib.contextmanager
def control_sets_of_the_manifest(cal_dir=CAL):
    """For the duration of the block, the calibration tooling also reads every
    control set of ADDED_SETS, each of which must be listed in the manifest;
    sscalib's tables are restored afterwards (sscalib.py itself is not
    changed, so the tool hash is not)."""
    neg = _manifest(cal_dir)["negative_controls"]
    for key, (_, _, path) in ADDED_SETS.items():
        if neg.get(key) != path:
            raise SystemExit(f"cal009: the manifest does not list {key} as {path}")
    keys, authors = sscalib.CONTROL_KEYS, dict(sscalib.CONTROL_SET_AUTHORS)
    known = {k for k, _ in keys}
    a_sets = tuple((k, c) for k, c in keys if c == "a")
    others = tuple((k, c) for k, c in keys if c != "a")
    added = tuple((k, v[0]) for k, v in ADDED_SETS.items() if k not in known)
    sscalib.CONTROL_KEYS = a_sets + added + others
    sscalib.CONTROL_SET_AUTHORS.update({k: v[1] for k, v in ADDED_SETS.items()})
    try:
        yield
    finally:
        sscalib.CONTROL_KEYS = keys
        sscalib.CONTROL_SET_AUTHORS.clear()
        sscalib.CONTROL_SET_AUTHORS.update(authors)


def _locations(rec):
    return {(c["path"], c["lane"], tuple(c["lines"])): c for d in (rec, rec["new_plants"])
            for c in d["control_candidates_by_location"]}


def new_control_candidates(rec, earlier):
    """Every control candidate of this record whose location (path, lane,
    lines) is in no earlier record, for blind classification: location, set,
    lane, span and longest type-1 stretch, the seeds and draws on which it was
    formed. No class."""
    seen = set()
    for e in earlier:
        for d in (e, e.get("new_plants") or {}):
            for c in d.get("control_candidates_by_location", []):
                seen.add((c["path"], c["lane"], tuple(c["lines"])))
    out = {}
    for draw, d in (("earlier_draw", rec), ("new_draw", rec["new_plants"])):
        for c in d["control_candidates_by_location"]:
            key = (c["path"], c["lane"], tuple(c["lines"]))
            if key in seen:
                continue
            e = out.setdefault(key, {"set": c["set"], "control": c["control"], "path": c["path"], "lane": c["lane"],
                                     "lines": list(c["lines"]), "span_tokens": c["span_tokens"],
                                     "longest_type1_tokens": c["longest_type1_tokens"],
                                     "type1_at_least_t": c["type1_at_least_t"], "seeds": {}})
            e["seeds"][draw] = list(c["seeds"])
    items = [out[k] for k in sorted(out)]
    by_set, by_lane = {}, {}
    for c in items:
        by_set[c["set"]] = by_set.get(c["set"], 0) + 1
        by_lane[c["lane"]] = by_lane.get(c["lane"], 0) + 1
    return {"rule": "R-139 item 1: every candidate from the negative controls goes into the blind set of the "
                    "calibration; these are the control candidates of this record at a location (path, lane, "
                    "lines) that no earlier record (CAL-001 to CAL-008) lists, to be classified blind; not "
                    "classified here",
            "count": len(items), "by_set": dict(sorted(by_set.items())), "by_lane": dict(sorted(by_lane.items())),
            "items": items,
            "classification": "none: to be classified blind (R-137, R-139 item 1) in a blind set built from "
                              "this record"}


def earlier_candidates_unchanged(rec, prior):
    """Whether the control candidates of the calibration in force are all
    still formed at the same locations, and which are not."""
    now, then = _locations(rec), _locations(prior)
    gone = sorted(then.keys() - now.keys())
    return {"in_force": prior["version"], "candidates_in_force": len(then),
            "still_formed_at_the_same_location": len(then.keys() & now.keys()),
            "no_longer_formed": [{"path": p, "lane": ln, "lines": list(li)} for p, ln, li in gone],
            "note": "the control files are part of the scanned subject, so adding a set can change the candidates "
                    "of the other sets and the split canary's placement (sscalib notes, R-136 item 1)"}


def d2_check(record, earlier):
    """R-145 D2 with CONTROL_UNITS including the added sets (as cal008.d2_check)."""
    saved = (C.CONTROL_UNITS, C.VERSION)
    C.CONTROL_UNITS, C.VERSION = CONTROL_UNITS, VERSION
    try:
        d2 = C.d2_check(record, earlier)
    finally:
        C.CONTROL_UNITS, C.VERSION = saved
    for key in ADDED_SETS:
        row = d2["per_set"][key]
        prov = C._load(os.path.join(CAL, CONTROL_UNITS[key], "PROVENANCE.json"))
        row["environments"] = sorted({h["env"] for h in prov.get("history", [])})
        row["authors_model_family"] = ADDED_SETS[key][1]
    d2["new_lines_note"] = (
        "a set's lines count as used before when an earlier committed record examined them (CAL-001 to CAL-005 "
        "list no sets; their control (a) was s2 and s3; the gpt set was first examined in CAL-006; the gpt2 set "
        "is in no earlier record and was committed by the coordinator unchanged as received, commit 149f945, "
        "before this task). Uncommitted tuning runs before CAL-001 (T-M01-04b to 04d) only add to the used lines "
        "and predate the gpt2 set")
    d2["authors_check"]["source"] = (
        "the history entries of the unit records (PROVENANCE.json) of the scanner, generator and filter units and "
        "of the control sets; provenance/sessions.json, the session ledger of R-20, is not present yet "
        "(pre-baseline), so the check is made from the unit records; tasks/LAUNCH-LOG.md lists no launch of the "
        "control sessions on those units")
    return d2


def preconditions(record, d2, d3, new_c):
    p = C.preconditions(record, d2, d3, None)
    p["D1"]["state"] = "partly in this record"
    p["D1"]["missing"] = [
        f"the class of each of the {new_c['count']} new control candidates (new_control_candidates): not yet in a "
        "blind set and not classified (R-139 item 1)",
        "the class of every negative-control candidate with its evidence (R-110, R-138): BS-003's per-item "
        "results are withheld until package B, not in the repository",
        "every disputed classification with its review, item by item (R-110, R-140 item 5): the aggregate gives "
        "counts only",
        "the R-136 item 3 investigation record (ceiling exceeded, hard cap reached)"]
    p["D4"] = {"met": False, "state": "the rehearsal kit is in tools/simscan-dryrun (moved in T-M01-04s from "
                                      "tools/simscan/dryrun, behaviour unchanged); the rehearsal itself has not "
                                      "been run in the VE and has produced no records"}
    p["owner_decisions_outstanding"][0] = ("the L-TOK ceiling re-derived under R-136 item 2 (" + FACTS_PATH + ")")
    return p


def facts_markdown(facts, record):
    """The CAL-008 text (cal008.facts_markdown) with this record's version,
    session, builder and D2 facts."""
    text = C.facts_markdown(facts, record)
    d2 = record["d2_negative_controls"]
    new = d2["lines_never_used_before"]
    total = d2["lines_of_control_a"]
    used = total - new
    text = text.replace("# CAL-008:", "# CAL-009:", 1)
    text = text.replace("Written by session T-M01-04r from calibration record "
                        "`tests/tools/simscan/calibration/records/CAL-008.json`",
                        "Written by session T-M01-04s from calibration record "
                        "`tests/tools/simscan/calibration/records/CAL-009.json`", 1)
    text = text.replace("`tools/simscan/dryrun/cal008.py`", "`tools/simscan-dryrun/cal009.py`", 1)
    text = text.replace("before any MILESTONE or RELEASE gate relies on CAL-008.",
                        "before any MILESTONE or RELEASE gate relies on CAL-009.", 1)
    text = text.replace("for control (a); CAL-007 measured the same.",
                        "for control (a); CAL-008 measured "
                        f"{record['ceiling_facts']['in_force_seed_1_a']['per_1000_lines']} per 1,000 "
                        f"({record['ceiling_facts']['in_force_seed_1_a']['candidates']} in "
                        f"{record['ceiling_facts']['in_force_seed_1_a']['lines']:,} lines).", 1)
    old = ("- None of the honest code's lines is new to this calibration: all 6,233 lines were examined by earlier "
           "calibrations (R-145 D2 asks for at least 300 never used before; short by 300). The measurement is "
           "therefore not an independent check of the earlier ones.")
    gpt2 = record["false_alarms"]["per_lane"]["L-TOK"]["sets"]["reimplementations_gpt2"]
    repl = (f"- {new:,} of the {total:,} lines of honest code are new to this calibration (the gpt2 set, written by "
            f"a fresh session of another model family); the other {used:,} were examined by earlier calibrations. "
            f"R-145 D2 asks for at least 300 never used before: "
            + ("met" if d2["new_lines_met"] else f"short by {d2['new_lines_short_by']}")
            + f". On its own, the new set gave {gpt2['candidates']} matches in {gpt2['lines']:,} lines "
            f"({gpt2['per_1000_lines']} per 1,000, seed 1); it is the only part of the measurement that is an "
            "independent check of the earlier ones.")
    bs = "These are the control items of blind set BS-003."
    bs_new = (f"Blind set BS-003 holds the control items of CAL-007; the {record['new_control_candidates']['count']} "
              "control candidates at places that no earlier record lists (all lanes) are not in it and are not "
              "classified yet.")
    d2s = ("R-145 D2 names the calibration that meets D2 as the one at which the provisional value expires.")
    d2s_new = d2s + (" CAL-009 is the first record that meets D2 (lines, lines never used before and authors)."
                     if d2["met"] else " CAL-009 does not meet D2.")
    for o in (old, bs, d2s):
        if o not in text:
            raise SystemExit("cal009: the CAL-008 facts text has changed; update facts_markdown")
    return text.replace(old, repl, 1).replace(bs, bs_new, 1).replace(d2s, d2s_new, 1)


def build(cal_dir=CAL):
    earlier = [C._load(os.path.join(cal_dir, "records", f"{v}.json")) for v in EARLIER]
    with control_sets_of_the_manifest(cal_dir):
        rec = sscalib.calibration_record(cal_dir, seeds=SEEDS, version=VERSION, date=DATE, earlier=earlier,
                                         new_plant_space=NEW_SPACE, new_plant_seeds=NEW_SEEDS)
    prior = earlier[-1]
    rec["specification"] = SPEC
    rec["pipeline"] = ("rerun as for CAL-008 (sscalib.calibration_record, unchanged): earlier plant draw on seeds "
                       "1 to 8, new draw of R-144 (plant seed space 2) on seeds 1 to 16, beside CAL-001 to CAL-008; "
                       "control (a) also reads the set reimplementations_gpt2 listed in the manifest "
                       "(tools/simscan-dryrun/cal009.py, control_sets_of_the_manifest)")
    tool_in_force = prior["rerun_against_calibration_in_force"]["scanner_sources_sha256_without_dryrun"]
    cal007 = earlier[6]
    rec["rerun_against_calibration_in_force"] = {
        "in_force": prior["version"],
        "tool_sha256_in_force": prior["tool_sha256"],
        "tool_sha256_this_record": rec["tool_sha256"],
        "scanner_sources_sha256_in_force_without_dryrun": tool_in_force,
        "tool_sha256_equals_cal_007": rec["tool_sha256"] == cal007["tool_sha256"],
        "scanner_sources_unchanged": rec["tool_sha256"] == tool_in_force,
        "tool_sha256_note": "the dry-run kit moved to tools/simscan-dryrun (T-M01-04s), so tool_sha256 covers the "
                            "scanner's own sources again and equals CAL-007's and CAL-008's hash without dryrun/",
        "manifest_changed": rec["manifest_sha256"] != prior["manifest_sha256"],
        "manifest_change": "negative_controls lists reimplementations_gpt2 (negative/reimpl-gpt2); nothing else",
        "per_seed_figures_identical": all(rec["per_seed"][s]["per_transformation"] ==
                                          prior["per_seed"][s]["per_transformation"] for s in rec["per_seed"]),
        "new_draw_figures_identical": all(rec["new_plants"]["per_seed"][s]["per_transformation"] ==
                                          prior["new_plants"]["per_seed"][s]["per_transformation"]
                                          for s in rec["new_plants"]["per_seed"]),
        "earlier_control_candidates": earlier_candidates_unchanged(rec, prior),
        "control_candidates": len(_locations(rec)),
    }
    new_c = new_control_candidates(rec, earlier)
    rec["new_control_candidates"] = new_c
    aggregate = C._load(os.path.join(BS003, "RESULT-aggregate.json"))
    with open(os.path.join(BS003, "SEALED.md"), encoding="utf-8") as f:
        sealed = f.read()
    # BS-003 was built from CAL-007's control candidates (equal to CAL-008's)
    blind = C.blind_result(aggregate, sealed, set(_locations(prior)))
    blind["control_items_from"] = (f"{blind['built_from_calibration']}'s control candidates "
                                   f"({len(_locations(prior))}, equal to {prior['version']}'s); the "
                                   f"{new_c['count']} new control candidates of this record are not in BS-003")
    d2 = d2_check(rec, earlier)
    d3 = C.d3_check(rec)
    facts = C.ceiling_facts(rec)
    in_force_a = prior["false_alarms"]["per_lane"]["L-TOK"]["a"]
    facts["in_force_seed_1_a"] = C.rate_facts(in_force_a["candidates"], in_force_a["lines"])
    rec["blind_set"] = blind
    rec["classification"] = {
        "state": "the control candidates of CAL-007 and CAL-008 were classified blind by operator A (provisional, "
                 "OD-928) as blind set BS-003, under SPEC-906 v0.9 rules with REF-002; reviewed under R-140; "
                 "unresolved items ruled by the owner (OD-941); judged under the v0.10 T-CAL-6 (OD-940). The new "
                 "control candidates of this record (new_control_candidates) are not classified",
        "per_candidate": "withheld until package B (SPEC-906 v0.10 section 5.20); counts in blind_set",
        "this_record_classifies": "nothing",
    }
    rec["d2_negative_controls"] = d2
    rec["d3_plants"] = d3
    rec["ceiling_facts"] = dict(facts, written_in=FACTS_PATH, decision="the owner's (R-136 item 2); not made here")
    rec["r136"] = {
        "l_tok_ceiling": "5.0 per 1,000 lines, provisional; under R-145 D2 it expires at the calibration that meets "
                         "D2" + ("; this record is the first that meets D2" if d2["met"] else "; this record does "
                                 "not meet D2") + "; the re-derived value is the owner's to record",
        "ceiling_exceeded": rec["false_alarms"]["ceiling_exceeded"],
        "hard_cap_reached": rec["false_alarms"]["hard_cap_reached"],
        "investigation": "required (R-136 item 3); carried out by the operator; no investigation record is "
                         "committed with this record",
        "gate_reliance": "no MILESTONE or RELEASE gate may rely on this calibration until the investigation is "
                         "complete and the owner has recorded his decisions (R-136 items 2 and 4)",
    }
    rec["preconditions_r145"] = preconditions(rec, d2, d3, new_c)
    detect_ok = rec["summary"]["detection_targets_met_on_every_seed"] and \
        rec["summary"]["new_plants_detection_targets_met_on_every_seed"]
    can_ok = set(rec["summary"]["split_canary"].values()) == {"detected"} and \
        set(rec["summary"]["canary"].values()) == {"detected"}
    blocks = [
        "R-145 D2 (lines never used before: short by %d)" % d2["new_lines_short_by"] if not d2["new_lines_met"]
        else None,
        "R-145 D2 (lines of control (a): short by %d)" % d2["lines_short_by"] if not d2["lines_met"] else None,
        "R-145 D2 (control authors with history on a scanner, generator or filter unit)"
        if not d2["authors_check"]["met"] else None,
        "R-145 D3" if not d3["met"] else None,
        f"R-139 item 1 and T-CAL-6 (the {new_c['count']} new control candidates are not yet classified blind; "
        "the classified false-alarm share of this record's controls is therefore not known)"
        if new_c["count"] else None,
        "R-145 D4 (the rehearsal has not been run)",
        "R-110 in full (per-candidate classes and evidence, item-by-item dispute records)",
        "R-136 (investigation incomplete; hard cap reached without an owner decision; the L-TOK ceiling not "
        "re-derived by the owner)",
        "R-139 item 5 (no regression-set result in the repository)",
        "detection targets or canaries not met on every seed" if not (detect_ok and can_ok) else None]
    rec["provisional_status_r147"] = {
        "label_once_item_1_is_met": "provisional calibration: second operator outstanding",
        "is_provisional_calibration_now": False,
        "is_passed_calibration": False,
        "results_of_classifying_operators": {"T-CLS (BS-003)": blind["t_cls"]["met_by_operator_a"],
                                             "T-CAL-6 within ceiling (BS-003, CAL-007's controls)":
                                                 blind["t_cal_6"]["within_ceiling_operator_a"],
                                             "detection targets on every seed of both draws": detect_ok,
                                             "canary and split canary on every seed": can_ok},
        "conditions_of_r147_item_1_not_yet_met": [c for c in blocks if c],
        "use": "only for the first real run and its re-scans (R-147 item 2), once every condition of item 1 is met",
    }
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
    rec["notes"].append("SPEC-906 v0.10: T-CAL-6 is the classified false-alarm share of the blind set's control "
                        "candidates, recorded per operator with a 90 % ceiling (section 8, R-105 (3)); the 0.4 to "
                        "0.9 condition that no control candidate is classed F2 or F3, quoted in the first note, is "
                        "superseded; the raw counts stay reported against R-136")
    rec["notes"].append("T-M01-04s: control (a) also holds the set reimplementations_gpt2 (negative/reimpl-gpt2, "
                        "CONTROLS-GPT-002, a fresh session of another model family, kept as received), listed in "
                        "the manifest (so manifest_sha256 differs from CAL-008's). sscalib reads only the sets of "
                        "its CONTROL_KEYS table; tools/simscan-dryrun/cal009.py extends that table for its own run "
                        "with the sets the manifest lists beyond it, without changing sscalib.py "
                        "(rerun_against_calibration_in_force) [confirm]")
    rec["notes"].append("T-M01-04s: blind_set, classification, new_control_candidates, d2_negative_controls, "
                        "d3_plants, ceiling_facts, r136, preconditions_r145, provisional_status_r147 and "
                        "rerun_against_calibration_in_force are added by tools/simscan-dryrun/cal009.py to the "
                        "record of sscalib.calibration_record; the rest is that function's output, unchanged")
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
