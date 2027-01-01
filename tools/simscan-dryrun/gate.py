"""VE-only queue and decision reducer. Nothing returned here is an export packet."""
from collections import Counter
from gate_input import boundary
from copy import deepcopy
import hashlib
import json
import random
import re

import dryrun as kit
import gate_rules as rules

LOW = ("F0", "F1")
HIGH = ("F2", "F3", "pending", "unsure")
TRIGGERS = "abcghijkl"
FIELDS = ("lane", "size", "size_unit", "similarity_pct", "span_tokens",
          "longest_type1_tokens", "type1_at_least_t", "rule")
COUNTS = """calibration_items calibration_items_correct represented represented_same
disputes_opened f0_population f0_rechecked f0_recheck_changed type1_reviews
exclusion_reviews unsure_referrals reviewer_unsure unrelated_job_f0 unrelated_job_reviews
reference_entry_reviews ordinary_convergence_reviews f2f3_reviews f2f3_cleared
f2f3_rewritten provisional_reviews""".split()


def digest(obj):
    return hashlib.sha256(json.dumps(obj, sort_keys=True, allow_nan=False).encode()).hexdigest()


def block(text, first, last, lang):
    lines = text.split("\n")
    if not 1 <= first <= last <= len(lines):
        raise ValueError("invalid packet region")
    a, b, uncertain = rules.boundary_lines(text, first, last, lang, kit.enclosing_unit)
    return {"text": "\n".join(lines[a-1:b]), "region": [first-a+1, last-a+1],
            "classification_region": [1, b-a+1], "boundary_review": uncertain}


@boundary
def packet(candidate, ours, counterpart, pins, standards, commons, ground):
    """Arguments ours and counterpart are (text, first, last, language).
    Pins are the pinned text and requirement IDs. Never copy operator answers.
    """
    if not pins.get("text") or not pins.get("requirements"):
        raise ValueError("missing specification")
    return dict(fields={k: candidate[k] for k in FIELDS}, ours=block(*ours),
                counterpart=block(*counterpart), pins=deepcopy(pins), standards=standards,
                commons=commons, ground=None, reference="REF-002")


def inject(ix, subject, hasher, commons, probes, seed):
    """Draw pre-existing calibration pairs only. Scan each on an isolated overlay.
    Each pool row supplies subject bytes, counterpart bytes and a language suffix.
    """
    rng = random.Random(f"overlay-{seed}")
    seen = set()
    for kind in ("control", "plant"):
        drawn = 0
        for row in rng.sample(probes[kind], len(probes[kind])):
            data, twin, suffix = row
            if data in seen:
                continue
            path = "probe." + suffix
            if path in subject.files:
                raise ValueError("overlay path collision")
            files = dict(subject.files)
            files[path] = data
            overlay, fid = kit.ssrun.index_copy_with_twin(ix, path, twin, hasher, commons)
            scanner = kit.E.Scanner(overlay, hasher, commons)
            found, _, info = scanner.scan_file(path, files[path])
            hits = [c for c in found if fid in c.fids]
            if not hits:
                continue
            candidate = rng.choice(hits)
            scanner.measure(candidate, info)
            result = kit.ssrun.RunResult()
            result.candidates = [candidate]
            yield kind, kit.ssrun.candidates_record(result, overlay)[0], data, twin
            seen.add(data)
            drawn += 1
            if drawn == 2:
                break
        if drawn != 2:
            raise ValueError("insufficient detected calibration pairs")


@boundary
def queue(real, mixed, previous, seed):
    """real: ID -> packet. previous: ID -> (R-94 binding, class).
    Reclassify even remembered candidates. Draw repeats only from unchanged bindings.
    Keep the returned key apart from the operator view.
    """
    rng = random.Random(f"queue-{seed}")
    entries = [("real", i, p) for i, p in sorted(real.items())]
    if Counter(k for k, p in mixed) != {"plant": 2, "control": 2}:
        raise ValueError("need two controls and two copies")
    entries.extend((k, None, p) for k, p in mixed)
    eligible = [i for i in sorted(real) if i in previous and previous[i][1] in LOW
                and previous[i][0] == digest(real[i])]
    n = min(len(eligible), 20, max(5, (len(eligible)+9)//10))
    entries.extend(("repeat", i, real[i]) for i in rng.sample(eligible, n))
    rng.shuffle(entries)
    view, key = {}, {}
    for j, (kind, i, p) in enumerate(entries):
        q = f"Q-{j:06d}"
        view[q] = deepcopy(p)
        key[q] = (kind, i, previous[i][1] if kind == "repeat" else None)
    return view, key


def eligible(person, operator):
    return (person.get("id") and person["id"] != operator and person.get("env") == "ENV-V"
            and person.get("history") == [] and person.get("coordinator") is False
            and person.get("isolated") is True and person.get("reference") == "REF-002")


@boundary
def disclose(packet, operator, person, blind, answer):
    """Persist the blind record first, then release evidence within the VE."""
    if not eligible(person, operator) or not evidence(blind) or blind.get("packet") != digest(packet):
        raise ValueError("independent blind record required")
    return {"blind_sha256": digest(blind), "operator_evidence": deepcopy(answer)}


def evidence(row):
    tests = row.get("tests")
    reasons = kit.ssreport.REASONS + ("unrelated-job", "convergent-required-shape")
    return (row.get("class") in LOW + HIGH and row.get("reason") in reasons
            and isinstance(tests, dict) and set(tests) == {*kit.ssreport.TEST_IDS, "CT5A"}
            and all(v in kit.ssreport.TEST_ANSWERS for v in tests.values())
            and any(v != "not-applied" for v in tests.values()))


def complete(packet, operator, answer, review):
    blind, final = review.get("blind", {}), review.get("final", {})
    explicit = {t for t in ("b", "c") if answer.get("triggers", {}).get(t)}
    if explicit or review.get("trigger") in ("b", "c"):
        if explicit != {review.get("trigger")} or review.get("ground") not in kit.GROUNDS:
            return False
        packet = rules.reviewer_packet(packet, review["trigger"], review.get("ground"))
    return (eligible(review.get("person", {}), operator) and evidence(answer)
            and evidence(blind) and evidence(final)
            and "unsure" not in final["tests"].values()
            and blind.get("packet") == digest(packet) and review.get("blind_sha256") == digest(blind)
            and review.get("answer_sha256") == digest(answer))


def reviewed(packet, operator, answer, review):
    final = review.get("final", {})
    if not complete(packet, operator, answer, review):
        return None
    proposed, decision = answer.get("class"), final["class"]
    if decision not in LOW:
        return None
    owner = review.get("owner", {})
    if owner:
        if owner.get("class") not in LOW or not owner.get("reason") or not owner.get("record"):
            return None
        return owner["class"]
    uncertain = any(packet.get(k, {}).get("boundary_review") for k in ("ours", "counterpart"))
    if (proposed in LOW and not uncertain and not answer.get("triggers", {}).get("a")
            and "unsure" not in answer.get("tests", {}).values()):
        return max(proposed, decision)
    return None


def rewritten(record, run_id, finding):
    rescan = record.get("rescan", {})
    return (record.get("finding") == finding and record.get("chosen_by") in ("owner", "coordinator")
            and re.fullmatch("[0-9a-f]{40}", record.get("deletion", ""))
            and record.get("unit") and record.get("session") and record.get("env") == "ENV-I"
            and record.get("reviewer") and record["reviewer"] != record["session"]
            and all(record.get(k) is True for k in ("fresh", "historyless", "template", "review_clean"))
            and record.get("taint") == [] and rescan.get("run_id") and rescan["run_id"] != run_id
            and rescan.get("unit") == record["unit"] and rescan.get("all_lanes") is True
            and rescan.get("validated") is True and isinstance(rescan.get("classes"), list)
            and all(c in LOW for c in rescan["classes"]))


@boundary
def reduce_gate(view, key, answers, reviews, rewrites, *, operator, run_id, seed, first,
                provisional, history, blind_rules="0.9"):
    if blind_rules not in ("0.9", "0.10"):
        raise ValueError("unknown calibration classification rules")
    accused = classified = 0
    if not operator or set(view) != set(key) or set(answers) - set(view):
        raise ValueError("invalid queue")
    kinds = Counter(k for k, _, _ in key.values())
    real_ids = [i for k, i, _ in key.values() if k == "real"]
    if (kinds["control"] != 2 or kinds["plant"] != 2 or len(set(real_ids)) != len(real_ids)
            or set(kinds) - {"real", "control", "plant", "repeat"}
            or set(rewrites) - set(real_ids) or set(reviews) - set(view)):
        raise ValueError("inconsistent queue key")
    counts = dict.fromkeys(COUNTS, 0)
    counts["reference_set_version"] = "REF-002"
    classes, needed, cleared, discrepancies = {}, {}, {}, set()
    for q, (kind, i, old) in key.items():
        a = answers.get(q, {})
        c = a.get("class", "pending")
        if c not in LOW + HIGH:
            raise ValueError("invalid class")
        classes[q] = c
        reasons = set()
        flags = a.get("triggers", {})
        if not evidence(a) or set(flags) != set(TRIGGERS) or any(type(v) != bool for v in flags.values()):
            reasons.add("missing")
        reasons.update(k for k in TRIGGERS if flags.get(k))
        reasons.update(rules.referrals(a, blind_rules))
        if a.get("oc_exclusions") and view[q]["fields"]["type1_at_least_t"]:
            reasons.add("missing")
        if any(view[q].get(side, {}).get("boundary_review") for side in ("ours", "counterpart")):
            reasons.add("a")
        if "unsure" in a.get("tests", {}).values():
            reasons.add("a")
        if c in HIGH or "a" in reasons:
            reasons.add("m")
        if provisional:
            reasons.add("n")
        if view[q]["fields"]["type1_at_least_t"] and c in LOW:
            reasons.add("e")
        if kind != "real":
            repeat = kind == "repeat"
            counts["represented" if repeat else "calibration_items"] += 1
            if kind == "control" and c in ("F0", "F1", "F2", "F3"):
                classified += 1
                accused += int(c in ("F2", "F3"))
            if (c == old if repeat else c in (LOW if kind == "control" else ("F2", "F3"))):
                counts["represented_same" if repeat else "calibration_items_correct"] += 1
            elif not (kind == "control" and c in ("F2", "F3")):
                discrepancies.add(q)
                reasons.add("d")
        needed[q] = reasons
        cleared[q] = reviewed(view[q], operator, a, reviews.get(q, {}))
    population = kit.f0_population(classes, {q: p["fields"] for q, p in view.items()})
    sample = kit.recheck_sample(population, seed, first)
    counts["f0_population"] = len(population)
    cascade = any(key[q][0] != "repeat" for q in discrepancies)
    sampled = set(sample)
    for q in sample:
        needed[q].add("recheck")
        review = reviews.get(q, {})
        blind = review.get("blind", {}).get("class")
        final = review.get("final", {}).get("class")
        # R-142(4) also applies when the reviewer changes a blind F0
        # after disclosure, or another dispute remains unresolved.
        if (blind and blind != "F0") or final in ("F2", "F3"):
            needed[q].add("f")
            discrepancies.add(q)
            cascade |= not cleared[q]
        if (needed[q] - {"recheck"} and (not cleared[q] or "missing" in needed[q])):
            cascade = True
    decisions, pending, routes = {}, [], {}
    for q, reasons in needed.items():
        kind, i, old = key[q]
        if cascade and classes[q] in LOW:
            reasons.add("cascade")
        rv = reviews.get(q, {})
        final = rv.get("final", {}).get("class")
        good = cleared[q]
        if "missing" in reasons:
            good = None
        done = complete(view[q], operator, answers.get(q, {}), rv)
        if kind != "real" and final in ("F2", "F3"):
            # A resolved calibration discrepancy never becomes a real finding.
            good = done and "missing" not in reasons
        if kind in ("plant", "control"):
            if classes[q] in ("pending", "unsure"):
                good = None
            if kind == "plant" and classes[q] in LOW:
                # A second dismissal cannot explain a missed known copy.
                record = rv.get("investigation")
                if final not in ("F2", "F3") or not isinstance(record, str) or not record.strip():
                    good = None
        if q in sampled and good:
            counts["f0_rechecked"] += 1
            counts["f0_recheck_changed"] += int(good != "F0")
        counts["disputes_opened"] += int(bool(reasons - {"recheck"}))
        counts["unsure_referrals"] += int("a" in reasons or classes[q] == "unsure")
        counts["reviewer_unsure"] += int(final == "unsure")
        counts["unrelated_job_f0"] += int("j" in reasons)
        if done:
            for name, triggers in (("type1", "e"), ("exclusion", "ghi"), ("unrelated_job", "j"),
                                   ("reference_entry", "k"), ("ordinary_convergence", "l"),
                                   ("provisional", "n"), ("f2f3", "m")):
                counts[name+"_reviews"] += int(not reasons.isdisjoint(triggers) and kind == "real")
        if kind == "real" and i in rewrites:
            if ("missing" not in reasons and rewritten(rewrites[i], run_id, i) and (not provisional or done)
                    and ("m" in reasons or done and final in HIGH)):
                routes[i] = "rewritten"
                counts["f2f3_rewritten"] += 1
            else:
                pending.append(q)
        elif reasons and not good:
            pending.append(q)
        elif kind == "real":
            decisions[i] = good or classes[q]
            if "m" in reasons:
                routes[i] = "cleared"
                counts["f2f3_cleared"] += 1
    drift = bool(discrepancies and history and history[-1]["discrepancies"])
    result = dict(run_id=run_id, first=first, provisional=provisional, real_ids=sorted(real_ids),
                consistency=counts, reviews={q: sorted(r) for q, r in needed.items() if r},
                pending=sorted(pending), decisions=decisions, routes=routes, history=history,
                discrepancies=len(discrepancies), notify_owner=drift)
    result["rescans"] = sorted({rewrites[i]["rescan"]["run_id"]
                                for i, route in routes.items() if route == "rewritten"})
    result["blind_rules"] = blind_rules
    result["control_false_alarms"] = dict(accused=accused, classified=classified)
    return result
