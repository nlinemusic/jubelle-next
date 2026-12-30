"""Blind set BS-003 and regression set RS-003 under SPEC-906 v0.9
(R-137 CT-3 counting rules item 10; R-139 items 1, 4, 5 and 6; R-140
items 1 (l) and 3; R-144).

A seeded builder (R-43) built on ssblind and ssblind08 (imported and
unchanged, so that BS-001 and BS-002 still rebuild byte for byte). From one
seed it builds, reproducibly:

* the blind set BS-003 (R-139 items 1 and 4): every negative-control
  candidate of the calibration in force, at least as many newly drawn
  planted copies (R-144: a new seed; no fragment of an earlier plant draw,
  of BS-001 or of BS-002), and the pair groups of ssblind_pairs09: every
  pair kind of v0.8 (X1, X2, X3, the counting unit, CT-5A) on new
  material, the ordinary-convergence groups of v0.9 (OC-1, OC-2 (i) to
  (iii), OC-3; the type-1 guard at t - 1 and t; words of our description
  and of the corpus side's), and the items for the automatic reviews of
  R-140 item 1 (l);
* every item carries our side's job and the corpus side's job, as in v0.8;
* the regression set RS-003 (R-139 item 5) for the comparison of v0.9 with
  v0.8: every item of BS-002 (its planted copies, controls and pair items)
  and the planted copies and pair items of BS-001 as RS-002 showed them,
  each with the same text as before under a new ID;
* two operator packages with the same blind items in different seeded
  orders and a regression package, each with an instruction sheet, an
  answer template and reference/: the whole of REF-002 (and, in the
  regression package, REF-001 for the v0.8 run), to which assemble() adds
  SPEC-906 v0.9 at hand-over (R-140 item 3); and the answer key, written
  only outside the repository; its SHA-256 and the seed go into SEALED.md.

The builder reads the calibration corpus, the calibration record, the
approved SPEC-906 and the reference sets; it changes no detection,
parameter, filter, plant of an earlier record, control, target, earlier
blind set or reference set, and classifies nothing.

Run: python3 tools/blindset/ssblind09.py --out DIR --key FILE [--seed N]
Hand-over of one package: python3 tools/blindset/ssblind09.py --assemble operator-A --out EMPTY_DIR
"""
import argparse
import hashlib
import json
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import ssblind as B  # noqa: E402  (also puts tools/simscan on the path)
import ssblind08 as P  # noqa: E402
import sscalib  # noqa: E402
from ssblind_pairs09 import PAIRS as PAIRS09  # noqa: E402

ROOT = B.ROOT
BUILDER_VERSION = "1.0"
SET_ID = "BS-003"
REGRESSION_ID = "RS-003"
DEFAULT_SEED = 2026123001
CALIBRATION_IN_FORCE = "CAL-007"
SPEC = "SPEC-906 v0.9"
PREVIOUS_RULES = "SPEC-906 v0.8"
REFERENCE_SET = "REF-002"
PREVIOUS_REFERENCE_SET = "REF-001"
SPEC_FILE = P.SPEC_FILE
SPEC_SHA256 = "0a61787b981351b408c7b19c83120e52f75124c90e5a2efee27fde8a88b17f6e"
SPEC_IN_PACKAGE = P.SPEC_IN_PACKAGE
PACKAGES = ("operator-A", "operator-B", "regression")
# R-144 fragment rule against the planted fragments of the earlier blind
# sets (BS-001, BS-002): never the same fragment, never inside or around
# one, and at most this share of a fresh fragment's lines inside them.
# [confirm] SPEC-906-R-144: no-overlap, as BS-002 applied it to BS-001,
# cannot be met here (see MAX_EARLIER_SHARE's note in PROVENANCE.json).
MAX_EARLIER_SHARE = (2, 3)


# ---------------------------------------------------------------- fragments already used
class EarlierFragments:
    """Planted fragments of every earlier draw, as (source, first line, last
    line). A fresh fragment is refused when it is identical to any of them
    (the earlier calibration plant draws, BS-001 and BS-002), when it lies
    inside or around a fragment of an earlier blind set, or when more than
    MAX_EARLIER_SHARE of its lines lie in fragments of the earlier blind
    sets."""

    def __init__(self):
        self.exact = set()
        self.blind_by_src = {}

    def add(self, rel, a, b, blind=False):
        self.exact.add((rel, a, b))
        if blind:
            self.blind_by_src.setdefault(rel, []).append((a, b))

    def share(self, rel, a, b):
        """(lines of a..b inside earlier blind fragments, lines of a..b)."""
        covered = set()
        for x, y in self.blind_by_src.get(rel, ()):
            covered.update(range(max(a, x), min(b, y) + 1))
        return len(covered), b - a + 1

    def __contains__(self, frag):
        rel, a, b = frag
        if frag in self.exact:
            return True
        for x, y in self.blind_by_src.get(rel, ()):
            if (x <= a and b <= y) or (a <= x and y <= b):
                return True
        inside, n = self.share(rel, a, b)
        num, den = MAX_EARLIER_SHARE
        return inside * den > n * num


# ---------------------------------------------------------------- pair groups
def pair_items09(corpus, pairs=PAIRS09):
    t = corpus.params.t
    items = []
    for pr in pairs:
        far = [[x.text for x in B.code_tokens(pr["far"])]]
        far_fi = B.E.FileInfo("far.cpp", pr["far"].encode("utf-8"), corpus.params, corpus.hasher, corpus.commons)
        for member, planted, parts, expected, shared, tests in pr["members"]:
            parts = [x.rstrip("\n") for x in parts]
            spans, type1 = B.measure_parts(parts, far)
            items.append({
                "origin": "exclusion-pair", "lane": "L-TOK", "parts": parts, "description": None, "ours": None,
                "description_text": pr["description"], "ours_text": pr["ours"] or pr["description"],
                "far_text": pr["far"].rstrip("\n"),
                "far_marked": sorted(B.kgram_lines(corpus, parts, far_fi)), "spans": spans, "type1": type1,
                "key": {"pair": pr["name"], "exclusion": pr["exclusion"], "theme": pr["theme"],
                        "reference_items": list(pr["ref"]), "job_relation": pr["relation"],
                        "member": member, "counted_choice_shared": shared, "tests": tests,
                        "planted_copy": planted, "expected_class": expected,
                        "band": B._band(sum(spans), t), "planned_band": pr["band"],
                        "type1_below_t": max(type1) < t},
            })
    return items


# ---------------------------------------------------------------- the earlier blind sets
def earlier_sets(cal_dir):
    """BS-002 and RS-002 rebuilt by ssblind08 from BS-002's seed: their
    files, their key and the rendered text of every item by ID."""
    files, key, _, sha = P.build(cal_dir, P.DEFAULT_SEED)
    text = {}
    for label, order in (("operator-A", key["orders"]["operator-A"]), ("regression", key["regression"]["order"])):
        for k, iid in enumerate(order, 1):
            text[iid] = files[f"{label}/items/{k:03d}.md"]
    return key, sha, text


def regression_items(key08, text08):
    """RS-003 (R-139 item 5, v0.9 against v0.8): every BS-002 item, and the
    BS-001 planted copies and pair items as RS-002 showed them (RS-002's
    negative-control items are BS-002 controls too, so they are not
    repeated). Each keeps its text; only the ID line changes."""
    out = []
    for e in key08["items"]:
        out.append(({"previous_set": "BS-002", "bs002_id": e["id"], "previous_item_sha256": e["item_sha256"]}, e))
    for e in key08["regression"]["items"]:
        if e["origin"] == "negative-control":
            continue
        out.append(({"previous_set": "RS-002", "rs002_id": e["id"], "previous_item_sha256": e["item_sha256"]}, e))
    items = []
    for link, e in out:
        prev = e["id"]
        body = text08[prev]
        head = f"# Item {prev}\n"
        if not body.startswith(head):
            raise ValueError(f"{prev}: unexpected item text")
        entry = {k: v for k, v in e.items() if k not in ("id", "item_sha256")}
        entry.update(link)
        items.append((body[len(head):], entry))
    return items


# ---------------------------------------------------------------- packages
INSTRUCTIONS = """# Classification package {label}

This package holds {n} items for classification under {spec}. Work from this
package only: its items, and the reference material in reference/
(SPEC-906 v0.9 and the whole of reference set REF-002, R-140 item 3). Do not
open the project repository, any other package or any other material, and
do not communicate with any other operator about these items until every
answer has been handed in.

## What each item is

Each file under items/ is one candidate: a region of our code (one part, or
two parts in two different files of ours) and the corpus-side function or
block it matched, with the matched lines marked *. The lane, the span and
the longest type-1 stretch were measured by the tooling (R-137 Rules); do
not judge them again. Each item carries two plain-language descriptions,
each to be quoted verbatim:

- our side's job: the quoted text that CT-5 and the CT-3 counting rules
  use (counting rule 10 included), and our side's description for CT-5A
  (R-137, R-139 item 1);
- the corpus side's job: the description of the corpus-side function, the
  corpus side's description for CT-5A.

The two descriptions may be the same text or different texts; that says
nothing about an item. Where a record needs a description ID (CT-5, CT-5A,
counting rule 10), use the item's ID.

## The reference set

reference/REF-002/ is the reference set in force (R-140 item 3). Read
reference/REF-002/E00-how-to-use.md, INDEX.md, VERSION, CHECK.md, VERIFY-1.md
and VERIFY-2.md first. An X1, X2 or X3 exclusion may cite a reference-set
item (by entry and item, for example REF-002/E03-D1, with the source and
section it names) only when the item is **citable**: its own line states
`citable`, and the exclusion rests on a citation of it marked `[verified]`.
A citation marked `title-only`, `unverified`, `paid-only`, `[verified-1]`,
`[verify-failed-2]` or `[verify citation]`, or carrying no mark, supports
nothing, and an item marked `not citable`, and every optional (On) item,
supports no exclusion: the feature is counted. An X2 or X3 exclusion may
otherwise cite only a source admitted under R-76 (b) or (e), and only
within the item's defining operations or convention. Any other citation is
void and the feature is counted. Record the reference-set version (REF-002)
in every entry.

## What to do

1. Classify every item by the tests of R-137 of SPEC-906 v0.9, in the order
   CT-1 to CT-7 (CT-4 before CT-5, CT-5A and CT-6), applying the CT-3
   counting rules (X1 to X3; items 1 to 10, with the ordinary-convergence
   rules OC-1 to OC-3 of item 10 and its conditions (a) to (h)) and the
   Rules paragraph (the type-1 review; `unsure`).
2. Record, for every item, the evidence that R-138 requires (in the answer
   file, one entry per item, the fields of the template), including every
   counted decision with its kinds, occurrences, our lines and its reason;
   every excluded feature with its exclusion and its REF-002 item or other
   admitted source; every feature not counted under item 10 with its rule
   and case, the quoted words or stated range and the item's ID; the
   unique decision total, the counts by kind, the number of features not
   counted under item 10, and the class the item would have with every
   such feature counted; for CT-5, the mapping to the quoted words and the
   alternatives considered; for CT-5A, both quoted descriptions, the
   inputs, result and rule of each with the quoted words, and the job
   relation found (same, related or different) with the case that decided
   it.
3. Where the rules make a classification disputed (an `unsure` answer, for
   example where CT-5A finds the jobs related; a type-1 stretch of at least
   t with F0 or F1; an exclusion of the kind of counting rule 9; and the
   automatic reviews of R-140 item 1 (l): a class that item 10 lowers, and
   an F0 reached only because item 10 removed the last otherwise countable
   choice), record the class you would propose, mark the entry `disputed`
   and name the reviews in "dispute_grounds"; do not resolve it yourself
   (R-140).
4. Work through the items in the order of the file names. Hand in the
   completed answer file to the coordinator; keep no other copy.

Items are independent: classify each on its own evidence. Two items may
show the same corpus-side function; that says nothing about either.

## Files

- items/NNN.md: the items, in the order you should take them.
- ANSWERS-TEMPLATE.json: one entry per item, in the same order; fill it in.
- reference/: SPEC-906 v0.9 (reference/specs/) and reference set REF-002
  (reference/REF-002/), unchanged copies.
"""

REGRESSION_NOTE = """
## Rules version

The coordinator tells you which version of the classification tests to
apply: SPEC-906 v0.8 or v0.9 (R-139 item 5). Write it in the "rules" field
at the top of the answer file and in every entry, and the reference set you
used in "reference_set_version".

- Under v0.9, follow this sheet as written, with REF-002.
- Under v0.8, apply v0.8's R-137 and R-138 from the copy of SPEC-906 v0.8
  that the coordinator gives you, with reference set REF-001
  (reference/REF-001/, an unchanged copy) instead of REF-002, and v0.8's
  reading of its marks: an item supports an exclusion only through a
  citation of it with neither a `[verify citation]` mark nor `paid-only`.
  Counting rule 10 and the "item10" fields of the template are not used.
"""


def answers_template(order, label, rules, refset):
    entries = []
    for iid in order:
        entries.append({
            "item": iid,
            "tests": {"CT-1": "", "CT-2": "", "CT-3": "", "CT-4": "", "CT-5": "", "CT-5A": "", "CT-6": "",
                      "CT-7": ""},
            "ct2_source": "",
            "ct3": {"unique_decision_total": None, "by_kind": {k: 0 for k in "abcdefg"},
                    "decisions": [], "excluded": [], "groups": [], "counted_in_doubt": [],
                    "item10_not_counted": [], "item10_not_counted_total": None,
                    "class_with_item10_features_counted": ""},
            "ct5": {"quoted_text": "", "description_id": "", "mapping": [], "alternatives_considered": [],
                    "order_record": []},
            "ct5a": {"ours": {"quoted": "", "inputs": "", "result": "", "rule": ""},
                     "corpus_side": {"quoted": "", "inputs": "", "result": "", "rule": ""},
                     "relation": "", "deciding_case": ""},
            "exclusion_changed_eligibility": "",
            "item10_rules_changed_eligibility": [],
            "class": "",
            "reason_code": "",
            "disputed": False,
            "dispute_grounds": [],
            "reference_set_version": refset,
            "operator": "",
            "date": "",
            "blind": True,
            "rules": rules,
        })
    return {"package": label, "rules": rules, "reference_set_version": refset, "entries": entries}


def reference_files(root, sets):
    """reference/REF-nnn/ of a package: the whole of each reference set
    named, copied unchanged. SPEC-906 v0.9 is added at hand-over by
    assemble(), not committed in the packages: PV-11 accepts the
    specification's quoted licence wording and sample notice only under
    specs/approved/."""
    out = {}
    for ref_id in sets:
        ref = os.path.join(root, "reference-set", ref_id)
        for name in sorted(os.listdir(ref)):
            with open(os.path.join(ref, name), encoding="utf-8", newline="") as f:
                out[f"reference/{ref_id}/{name}"] = f.read()
    return out


def assemble(label, set_dir, dest, root=ROOT):
    """Copies package 'label' (operator-A, operator-B or regression) of the
    committed set into dest and adds reference/specs/ with the approved
    copy of SPEC-906 v0.9, checked against its pinned SHA-256 (R-140 item
    3: every operator is given SPEC-906 v0.9 and the whole of REF-002).
    Returns the number of files written."""
    if label not in PACKAGES:
        raise ValueError(f"no package {label}")
    files = {}
    base = os.path.join(set_dir, label)
    for dp, _, fs in os.walk(base):
        for f in fs:
            full = os.path.join(dp, f)
            with open(full, encoding="utf-8", newline="") as fh:
                files[os.path.relpath(full, base).replace(os.sep, "/")] = fh.read()
    with open(os.path.join(root, SPEC_FILE), "rb") as f:
        data = f.read()
    if hashlib.sha256(data).hexdigest() != SPEC_SHA256:
        raise ValueError("the approved SPEC-906 copy is not v0.9 as pinned")
    files[SPEC_IN_PACKAGE] = data.decode("utf-8")
    if os.path.exists(dest) and os.listdir(dest):
        raise ValueError(f"{dest} is not empty")
    B.write(files, dest)
    return len(files)


def _package(rendered, order, label, spec, rules, refset, refs, note=""):
    files = {}
    for k, iid in enumerate(order, 1):
        files[f"items/{k:03d}.md"] = rendered[iid]
    files["INSTRUCTIONS.md"] = INSTRUCTIONS.format(label=label, n=len(order), spec=spec) + note
    files["ANSWERS-TEMPLATE.json"] = json.dumps(answers_template(order, label, rules, refset), indent=1) + "\n"
    files.update(refs)
    return files


SEALED = """# {set}: sealed key

The answer key of blind set {set} and of regression set {reg} (which item
is which, the expected classes of the pair groups and the rule and case
each tests, and the earlier item each regression item re-presents) is kept
outside this repository, which is public. It is opened only after every
item has been classified and recorded by every operator (SPEC-906 v0.9
R-139 items 1, 4, 5 and 6).

- Key file: {set}-key.json (not committed)
- Key SHA-256: `{sha}`
- Builder: tools/blindset/ssblind09.py, version {version}
- Builder seed: {seed}
- Calibration in force: {cal}
- Rules: SPEC-906 v0.9; reference set in force: {ref} (in every package)
- Blind set: {n} items, the same in operator-A/ and operator-B/ (different orders)
- Regression set: {nreg} items, in regression/ (v0.8 against v0.9)

The planted copies of the blind set are newly drawn under this seed: none
is a fragment of an earlier plant draw, of BS-001 or of BS-002, none lies
inside or around a fragment of BS-001 or BS-002, and at most {share} of
any one's lines lie in such fragments; the pair groups are new material
(R-144). Rebuilding from the seed reproduces every file of this folder
except PROVENANCE.json, and the key with this SHA-256:

    python3 tools/blindset/ssblind09.py --seed {seed} --out DIR --key FILE

Each operator receives only the copy of one package folder (operator-A/,
operator-B/ or regression/), never this file, the seed, the builder or the
key. Hand a package over as assembled by

    python3 tools/blindset/ssblind09.py --assemble operator-A --out EMPTY_DIR

which adds the approved copy of SPEC-906 v0.9 under reference/specs/
(checked against its pinned SHA-256); REF-002 is already in reference/
(and REF-001 too in regression/, for the v0.8 run). For regression/ under
v0.8 the coordinator also gives SPEC-906 v0.8.
"""


def _seed_is_new(seed):
    earlier = {B.DEFAULT_SEED, P.DEFAULT_SEED}
    earlier |= {sscalib.plant_seed(s, space) for space, s in B.EARLIER_DRAWS}
    return seed not in earlier


def build(cal_dir, seed=DEFAULT_SEED, root=ROOT):
    """Builds everything from the seed. Returns (files {relative path:
    text} of the committed folder, key dict, key text, key SHA-256)."""
    if not _seed_is_new(seed):
        raise ValueError("R-144: the seed of an earlier blind set or plant draw cannot be reused")
    key08, sha08, text08 = earlier_sets(cal_dir)
    corpus = B.Corpus(cal_dir)
    t = corpus.params.t
    with open(os.path.join(cal_dir, "records", CALIBRATION_IN_FORCE + ".json"), encoding="utf-8") as f:
        record = json.load(f)
    rng_plants = random.Random(f"{SET_ID}:{seed}:plants")
    rng_ours = random.Random(f"{SET_ID}:{seed}:ours")
    rng_ids = random.Random(f"{SET_ID}:{seed}:ids")
    rng_order = random.Random(f"{SET_ID}:{seed}:order")

    controls = B.control_items(corpus, record)
    earlier_ids = {(e["path"], e["lane"], tuple(e["lines"])): e for e in key08["items"]
                   if e["origin"] == "negative-control"}
    for it in controls:
        k = it["key"]
        e = earlier_ids[(k["path"], k["lane"], tuple(k["lines"]))]
        k["bs001_id"], k["bs002_id"] = e["bs001_id"], e["id"]

    used = EarlierFragments()
    for _, _, _, truth in B.earlier_draws(corpus):
        for rec in truth:
            if "source_lines" in rec:
                used.add(rec["source"], rec["source_lines"][0], rec["source_lines"][1])
    blind_sources = {"BS-001": key08["regression"]["items"], "BS-002": key08["items"]}
    for name, entries in sorted(blind_sources.items()):
        for e in entries:
            if e["origin"] == "planted-copy":
                used.add(e["source"], e["source_lines"][0], e["source_lines"][1], blind=True)
    plants = B.fresh_plants(corpus, rng_plants, used)
    for it in plants:
        a, b = it["key"]["source_lines"]
        inside, n = used.share(it["key"]["source"], a, b)
        it["key"]["lines_in_earlier_blind_fragments"] = [inside, n]
    presented_elsewhere = P.assign_ours(corpus, controls, plants, rng_ours)
    pairs = pair_items09(corpus)
    blind = controls + plants + pairs
    P.complete_marks(corpus, blind)
    ids = B._ids(rng_ids, "BS3", len(blind))
    by_id = dict(zip(ids, blind))
    order_a = sorted(ids)
    rng_order.shuffle(order_a)
    order_b = sorted(ids)
    rng_order.shuffle(order_b)

    reg = regression_items(key08, text08)
    reg_ids = B._ids(rng_ids, "RS3", len(reg))
    reg_by_id = dict(zip(reg_ids, reg))
    reg_order = sorted(reg_ids)
    rng_order.shuffle(reg_order)

    rendered = {iid: P.render_item(corpus, it, iid, t) for iid, it in sorted(by_id.items())}
    rendered.update({iid: f"# Item {iid}\n" + body for iid, (body, _) in sorted(reg_by_id.items())})
    refs = reference_files(root, [REFERENCE_SET])
    files = {}
    for label, order in (("operator-A", order_a), ("operator-B", order_b)):
        for rel, text in _package(rendered, order, f"{SET_ID} {label}", SPEC, "SPEC-906 v0.9, R-137 and R-138",
                                  REFERENCE_SET, refs).items():
            files[f"{label}/{rel}"] = text
    reg_refs = reference_files(root, [REFERENCE_SET, PREVIOUS_REFERENCE_SET])
    for rel, text in _package(rendered, reg_order, REGRESSION_ID, "the rules version named below", "", "",
                              reg_refs, REGRESSION_NOTE).items():
        files[f"regression/{rel}"] = text

    def key_entry(iid, it):
        e = {"id": iid, "origin": it["origin"], "lane": it["lane"], "parts": len(it["parts"]),
             "span_tokens": sum(it["spans"]), "longest_type1_tokens": max(it["type1"]),
             "type1_at_least_t": max(it["type1"]) >= t, "description": it["description"],
             "our_description": it["ours"],
             "descriptions_differ": (it.get("ours_text") or it["ours"]) != (it.get("description_text")
                                                                            or it["description"]),
             "item_sha256": hashlib.sha256(rendered[iid].encode("utf-8")).hexdigest()}
        e.update(it["key"])
        return e

    def reg_entry(iid, entry):
        e = {"id": iid, "item_sha256": hashlib.sha256(rendered[iid].encode("utf-8")).hexdigest()}
        e.update(entry)
        return e

    def counts(entries):
        c = {}
        for e in entries:
            k = e["origin"]
            if e["origin"] == "planted-copy":
                k += ":" + e["kind"]
            elif e["origin"] == "exclusion-pair":
                planted = e.get("planted_copy", e.get("expected_class") != "F0")
                k += ":" + e["exclusion"] + ":" + ("planted" if planted else "honest")
            c[k] = c.get(k, 0) + 1
        return dict(sorted(c.items()))

    items = [key_entry(iid, by_id[iid]) for iid in sorted(by_id)]
    reg_entries = [reg_entry(iid, reg_by_id[iid][1]) for iid in sorted(reg_by_id)]
    key = {
        "set": SET_ID,
        "builder": "ssblind09",
        "builder_version": BUILDER_VERSION,
        "seed": seed,
        "spec": SPEC,
        "reference_set": REFERENCE_SET,
        "t": t,
        "calibration_in_force": CALIBRATION_IN_FORCE,
        "earlier_sets_rebuilt": {"BS-002": {"seed": P.DEFAULT_SEED, "key_sha256": sha08}},
        "plants_fresh": {"rule": "R-144", "new_seed": seed,
                         "earlier_fragments_excluded": len(used.exact),
                         "earlier_draws": [f"space {sp} seed {s}" for sp, s in B.EARLIER_DRAWS]
                         + [f"{B.SET_ID} seed {B.DEFAULT_SEED}", f"{P.SET_ID} seed {P.DEFAULT_SEED}"],
                         "fragment_rule": "not identical to a fragment of an earlier calibration plant draw, of "
                                          "BS-001 or of BS-002; not inside or around a fragment of BS-001 or "
                                          "BS-002; at most {}/{} of its lines inside fragments of BS-001 or "
                                          "BS-002".format(*MAX_EARLIER_SHARE),
                         "pair_material": "new (ssblind_pairs09); none of BS-001's or BS-002's pair material"},
        "presented_under_another_description": presented_elsewhere,
        "items": items,
        "orders": {"operator-A": order_a, "operator-B": order_b},
        "counts": counts(items),
        "regression": {
            "set": REGRESSION_ID,
            "previous_rules": PREVIOUS_RULES,
            "revised_rules": SPEC,
            "reference_sets": {"previous": PREVIOUS_REFERENCE_SET, "revised": REFERENCE_SET},
            "contents": "every BS-002 item (planted copies, negative controls, pair items) and the BS-001 "
                        "planted copies and pair items as RS-002 showed them; same text, new IDs",
            "items": reg_entries,
            "order": reg_order,
            "counts": counts(reg_entries),
        },
    }
    key_text = json.dumps(key, indent=1, sort_keys=True) + "\n"
    key_sha = hashlib.sha256(key_text.encode("utf-8")).hexdigest()
    files["SEALED.md"] = SEALED.format(set=SET_ID, reg=REGRESSION_ID, seed=seed, sha=key_sha, version=BUILDER_VERSION,
                                       n=len(blind), nreg=len(reg), cal=CALIBRATION_IN_FORCE, ref=REFERENCE_SET,
                                       share="{} in {}".format(*MAX_EARLIER_SHARE))
    return files, key, key_text, key_sha


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--cal", default=os.path.join(ROOT, "tests", "tools", "simscan", "calibration"))
    ap.add_argument("--seed", type=int, default=DEFAULT_SEED)
    ap.add_argument("--out", required=True, help="folder receiving the packages and SEALED.md (with --assemble: "
                                                 "the empty folder receiving one ready package)")
    ap.add_argument("--key", help="file receiving the answer key (outside the repository)")
    ap.add_argument("--assemble", metavar="PACKAGE",
                    help="hand-over: copy one package (operator-A, operator-B or regression) of the committed set, "
                         "adding SPEC-906 v0.9 under reference/specs/")
    ap.add_argument("--set-dir", default=os.path.join(ROOT, "tests", "tools", "simscan", "blind", SET_ID))
    a = ap.parse_args(argv)
    if a.assemble:
        n = assemble(a.assemble, a.set_dir, a.out)
        print(f"{n} files written to {a.out}")
        return 0
    if not a.key:
        ap.error("--key is required to build")
    files, _, key_text, key_sha = build(a.cal, a.seed)
    B.write(files, a.out)
    os.makedirs(os.path.dirname(os.path.abspath(a.key)), exist_ok=True)
    with open(a.key, "w", encoding="utf-8", newline="\n") as f:
        f.write(key_text)
    print(f"{len(files)} files written to {a.out}; key SHA-256 {key_sha}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
