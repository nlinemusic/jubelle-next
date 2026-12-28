"""Blind set BS-002 and regression set RS-002 under SPEC-906 v0.8
(R-139 items 1, 4, 5 and 6; R-140 item 3; R-144; CT-5A of R-137).

A seeded builder (R-43) built on ssblind (the v0.7 builder, imported and
unchanged, so that BS-001 still rebuilds byte for byte). From one seed it
builds, reproducibly:

* the blind set BS-002 (R-139 items 1 and 4): every negative-control
  candidate of the calibration in force, at least as many newly drawn
  planted copies (R-144: a new seed; no fragment of any earlier plant draw
  or of BS-001), and the v0.8 pair groups of ssblind_pairs08 (exclusion
  pairs for X1, X2, X3 and the counting unit, and the CT-5A groups);
* every item carries two descriptions (v0.8 R-139 item 1): our side's job
  (the quoted text of CT-5 and, as ours, of CT-5A) and the job of the
  corpus-side function it matches (the corpus side's description of
  CT-5A);
* the regression set RS-002 (R-139 item 5) for the comparison of v0.8 with
  v0.7: the planted copies and pair items of BS-001 (re-presented under new
  IDs, same code), mixed with negative-control items;
* two operator packages with the same blind items in different seeded
  orders, a regression package, each with an instruction sheet, an answer
  template and reference/: the whole of REF-001, to which assemble() adds
  SPEC-906 v0.8 at hand-over (R-140 item 3); and the answer key, written only outside the repository; its
  SHA-256 and the seed are written to SEALED.md.

The builder reads the calibration corpus, the calibration record, the
approved SPEC-906 and REF-001; it changes no detection, parameter, filter,
plant of an earlier record, control, target or reference set, and
classifies nothing.

Run: python3 tools/blindset/ssblind08.py --out DIR --key FILE [--seed N]
Hand-over of one package: python3 tools/blindset/ssblind08.py --assemble operator-A --out EMPTY_DIR
"""
import argparse
import hashlib
import json
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import ssblind as B  # noqa: E402  (also puts tools/simscan on the path)
import sscalib  # noqa: E402
import sstok  # noqa: E402
from ssblind_pairs08 import PAIRS as PAIRS08  # noqa: E402

ROOT = B.ROOT
BUILDER_VERSION = "1.0"
SET_ID = "BS-002"
REGRESSION_ID = "RS-002"
DEFAULT_SEED = 2026122801
CALIBRATION_IN_FORCE = "CAL-007"
SPEC = "SPEC-906 v0.8"
PREVIOUS_RULES = "SPEC-906 v0.7"
REFERENCE_SET = "REF-001"
SPEC_FILE = os.path.join("specs", "approved", "SPEC-906-provenance-and-similarity-scan.md")
SPEC_SHA256 = "ca9739d87c867b8b8a6d160799bf548de17b9dda23f883cb96ae44d4e527707b"
SPEC_IN_PACKAGE = "reference/specs/SPEC-906-provenance-and-similarity-scan.md"
REF_DIR = os.path.join("reference-set", REFERENCE_SET)
# The earlier blind set whose planted copies BS-002 may not reuse (R-144)
# and whose planted copies and pair items form the regression set.
PREVIOUS_SET = B.SET_ID
PREVIOUS_SEED = B.DEFAULT_SEED
REGRESSION_CONTROLS = 60


# ---------------------------------------------------------------- fragments already used
class UsedFragments:
    """Planted fragments already used, as (source, first line, last line).
    A fragment of an earlier blind set (BS-001) excludes every fragment
    that overlaps it; a fragment of an earlier calibration plant draw
    (every lane) excludes the identical fragment, as sscalib's R-144 check
    does (the description blocks are almost wholly covered by the earlier
    draws' fragments, so a no-overlap rule against them could not be met;
    overlaps with them are counted for the key)."""

    def __init__(self):
        self.exact = set()
        self.by_src = {}
        self.blind_by_src = {}

    def add(self, rel, a, b, blind=False):
        if (rel, a, b) not in self.exact:
            self.exact.add((rel, a, b))
            self.by_src.setdefault(rel, []).append((a, b))
        if blind:
            self.blind_by_src.setdefault(rel, []).append((a, b))

    def __contains__(self, frag):
        rel, a, b = frag
        return frag in self.exact or any(a <= y and b >= x for x, y in self.blind_by_src.get(rel, ()))

    def overlaps(self, rel, a, b):
        return any(a <= y and b >= x for x, y in self.by_src.get(rel, ()))


def previous_blind_set(corpus, controls, draws):
    """BS-001's planted copies and pair items, rebuilt exactly as ssblind
    1.0 builds them from BS-001's seed, with their BS-001 IDs."""
    excluded = set()
    for _, _, _, truth in draws:
        for rec in truth:
            if rec["lane"] == "L-TOK":
                excluded.add((rec["source"], rec["source_lines"][0], rec["source_lines"][1]))
    plants = B.fresh_plants(corpus, random.Random(f"{PREVIOUS_SET}:{PREVIOUS_SEED}:plants"), excluded)
    pairs = B.pair_items(corpus)
    blind = controls + plants + pairs
    ids = B._ids(random.Random(f"{PREVIOUS_SET}:{PREVIOUS_SEED}:ids"), "BS1", len(blind))
    for iid, it in zip(ids, blind):
        it.setdefault("previous_id", iid)
    return plants, pairs


# ---------------------------------------------------------------- our side's job
def _block_neighbour(corpus, n, rng):
    """Another description block of the same corpus file as block n (or,
    if the file has one block only, any other block)."""
    rel = corpus.blocks[n][0]
    same = [m for m, (r, _, _) in sorted(corpus.blocks.items()) if r == rel and m != n]
    return rng.choice(same or [m for m in sorted(corpus.blocks) if m != n])


def assign_ours(corpus, controls, plants, rng):
    """Our side's job (v0.8 R-139 item 1). A control is presented under the
    description it was written from; a planted copy under the description
    of the function it copies, except that the same share of planted copies
    as of controls whose two descriptions differ is presented under the
    description of a neighbouring function, so that a difference between
    the two descriptions says nothing about an item. [confirm] SPEC-906-R-139:
    'normally that of the function it copies' read as allowing this."""
    for it in controls:
        it["ours"] = it["key"]["own_description"]
    differ = sum(it["ours"] != it["description"] for it in controls)
    k = round(differ * len(plants) / max(1, len(controls)))
    chosen = set(rng.sample(range(len(plants)), k))
    for i, it in enumerate(plants):
        if i in chosen:
            it["ours"] = _block_neighbour(corpus, it["description"], rng)
            it["key"]["presented_under"] = "description of another function of the same corpus file"
        else:
            it["ours"] = it["description"]
            it["key"]["presented_under"] = "description of the function copied"
    return k


# ---------------------------------------------------------------- matched lines
def _longest_run_lines(parts, far_tokens):
    """Far-side lines of the longest run of consecutive normalised tokens
    (R-70 classes, as the lexer gives them) shared with one of our parts;
    the earliest such run on the far side when several are equally long."""
    fn = [x.norm for x in far_tokens]
    pos = {}
    for j, x in enumerate(fn):
        pos.setdefault(x, []).append(j)
    best, best_end = 0, -1
    for p in parts:
        prev = {}
        for x in (y.norm for y in B.code_tokens(p)):
            cur = {}
            for j in pos.get(x, ()):
                v = prev.get(j - 1, 0) + 1
                cur[j] = v
                if v > best or (v == best and j < best_end):
                    best, best_end = v, j
            prev = cur
    if best == 0:
        return []
    return sorted({far_tokens[j].line for j in range(best_end - best + 1, best_end + 1)})


def complete_marks(corpus, items):
    """The matched lines of every item follow one rule: the far-side lines
    covered by shared k-grams (ssblind.kgram_lines); where there are none,
    the far-side lines of the longest shared run of normalised tokens."""
    for it in items:
        if it["far_marked"]:
            it["key"]["mark_rule"] = "k-gram"
            continue
        if it.get("far_text") is not None:
            toks = B.code_tokens(it["far_text"])
        else:
            rel, a, b = corpus.blocks[it["description"]]
            toks = [x for x in sstok.lex(rel, corpus.text(rel)).tokens if a <= x.line <= b]
        it["far_marked"] = _longest_run_lines(it["parts"], toks)
        it["key"]["mark_rule"] = "longest normalised run"


# ---------------------------------------------------------------- pair groups
def pair_items08(corpus, pairs=PAIRS08):
    t = corpus.params.t
    items = []
    for pr in pairs:
        far = [[x.text for x in B.code_tokens(pr["far"])]]
        far_fi = B.E.FileInfo("far.cpp", pr["far"].encode("utf-8"), corpus.params, corpus.hasher, corpus.commons)
        for member, parts, expected, shared in pr["members"]:
            parts = [x.rstrip("\n") for x in parts]
            spans, type1 = B.measure_parts(parts, far)
            items.append({
                "origin": "exclusion-pair", "lane": "L-TOK", "parts": parts, "description": None, "ours": None,
                "description_text": pr["description"], "ours_text": pr["ours"] or pr["description"],
                "far_text": pr["far"].rstrip("\n"),
                "far_marked": sorted(B.kgram_lines(corpus, parts, far_fi)), "spans": spans, "type1": type1,
                "key": {"pair": pr["name"], "exclusion": pr["exclusion"], "theme": pr["theme"],
                        "reference_items": list(pr["ref"]), "job_relation": pr["relation"],
                        "member": member, "counted_choice_shared": shared,
                        "planted_copy": expected != "F0" and not expected.startswith("unsure"),
                        "expected_class": expected, "band": B._band(sum(spans), t),
                        "type1_below_t": max(type1) < t},
            })
    return items


def previous_pair_item(it):
    """A BS-001 pair item for the regression set: our side's job is the
    same text as the corpus side's (every BS-001 pair tested one exclusion
    on one job)."""
    it = dict(it)
    it["ours_text"] = it["description_text"]
    it["ours"] = None
    return it


# ---------------------------------------------------------------- rendering
def _desc_text(corpus, n, text):
    if text:
        return text, []
    body = corpus.descriptions[n]
    refs = sorted({int(x) for x in re.findall(r"\bentr(?:y|ies) (\d+)", body) if int(x) != n})
    return body, [(r, corpus.descriptions[r]) for r in refs]


def render_item(corpus, item, iid, t):
    ours, ours_refs = _desc_text(corpus, item["ours"], item.get("ours_text"))
    far_desc, far_refs = _desc_text(corpus, item["description"], item.get("description_text"))
    span, type1 = sum(item["spans"]), max(item["type1"])
    out = [f"# Item {iid}", "",
           f"- Lane: {item['lane']}",
           f"- Span, our side (normalised tokens, measured by the tooling): {span}",
           f"- Longest type-1 stretch (tokens, measured by the tooling): {type1}",
           f"- Type-1 stretch of at least t ({t} tokens): {'yes' if type1 >= t else 'no'}",
           f"- Our side: {len(item['parts'])} part{'s' if len(item['parts']) > 1 else ''}"
           + ("" if len(item["parts"]) == 1 else " (in two different files of ours)"), ""]
    if len(item["parts"]) > 1:
        for k, (s, ty) in enumerate(zip(item["spans"], item["type1"]), 1):
            out.insert(-1, f"- Part {k}: span {s}, longest type-1 stretch {ty}")
    out += ["## Our side's job (the quoted text of CT-5 and the CT-3 counting rules; ours for CT-5A)", "",
            "> " + ours, ""]
    for r, text in ours_refs:
        out += [f"Entry {r}, referred to above:", "", "> " + text, ""]
    out += ["## Corpus side's job (the corpus side's description for CT-5A)", "", "> " + far_desc, ""]
    for r, text in far_refs:
        out += [f"Entry {r}, referred to above:", "", "> " + text, ""]
    for k, part in enumerate(item["parts"], 1):
        lines = sscalib.dedent(B._shown_lines(part))
        while lines and not lines[-1].strip():
            lines.pop()
        while lines and not lines[0].strip():
            lines.pop(0)
        out += [f"## Our side, part {k} of {len(item['parts'])}", "", "```cpp"] + B._numbered(lines) + ["```", ""]
    far, marked = B._far(corpus, item)
    out += ["## Corpus side (the enclosing function or block; matched lines marked *)", "", "```cpp"]
    out += B._numbered(far, marked) + ["```", ""]
    return "\n".join(out)


INSTRUCTIONS = """# Classification package {label}

This package holds {n} items for classification under {spec}. Work from this
package only: its items, and the reference material in reference/
(SPEC-906 v0.8 and the whole of reference set REF-001, R-140 item 3). Do not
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
  use, and our side's description for CT-5A (R-137, R-139 item 1);
- the corpus side's job: the description of the corpus-side function, the
  corpus side's description for CT-5A.

The two descriptions may be the same text or different texts; that says
nothing about an item.

## The reference set

reference/REF-001/ is the reference set in force (R-140 item 3). Read
reference/REF-001/E00-how-to-use.md, INDEX.md, VERSION and CHECK.md first.
An X2 or X3 exclusion may cite only an item of REF-001 (by entry and item,
for example REF-001/E03-D1, with the source and section it names) or a
source admitted under R-76 (b) or (e), and only within the item's defining
operations or convention; an optional choice (an On item) stays counted.
Only REF-001 items without a `[verify citation]` mark and not `paid-only`
may support an exclusion: cite an item only through a citation of it that
carries neither mark; an item with no such citation supports no exclusion,
and the feature is counted. Any other citation for X2 or X3 is void and the
feature is counted. Record the reference-set version (REF-001) in every
entry.

## What to do

1. Classify every item by the tests of R-137 of SPEC-906 v0.8, in the order
   CT-1 to CT-7 (CT-4 before CT-5, CT-5A and CT-6), applying the CT-3
   counting rules (X1 to X3, items 1 to 9) and the Rules paragraph (the
   type-1 review; `unsure`).
2. Record, for every item, the evidence that R-138 requires (in the answer
   file, one entry per item, the fields of the template), including every
   counted decision with its kinds, occurrences, our lines and its reason,
   every excluded feature with its exclusion and its REF-001 item or other
   admitted source, the unique decision total and the counts by kind; for
   CT-5, the mapping to the quoted words and the alternatives considered;
   for CT-5A, both quoted descriptions, the inputs, result and rule of
   each with the quoted words, and the job relation found (same, related
   or different) with the case that decided it.
3. Where the rules make a classification disputed (an `unsure` answer, for
   example where CT-5A finds the jobs related; a type-1 stretch of at least
   t with F0 or F1; an exclusion of the kind of counting rule 9), record the
   class you would propose and mark the entry `disputed`; do not resolve it
   yourself (R-140).
4. Work through the items in the order of the file names. Hand in the
   completed answer file to the coordinator; keep no other copy.

Items are independent: classify each on its own evidence. Two items may
show the same corpus-side function; that says nothing about either.

## Files

- items/NNN.md: the items, in the order you should take them.
- ANSWERS-TEMPLATE.json: one entry per item, in the same order; fill it in.
- reference/: SPEC-906 v0.8 (reference/specs/) and reference set REF-001
  (reference/REF-001/), unchanged copies.
"""

REGRESSION_NOTE = """
## Rules version

The coordinator tells you which version of the classification tests to
apply: SPEC-906 v0.7 or v0.8 (R-139 item 5). Write it in the "rules" field
at the top of the answer file and in every entry.

- Under v0.8, follow this sheet as written.
- Under v0.7, apply v0.7's R-137 and R-138 from the copy of SPEC-906 v0.7
  and the reference set for v0.7 that the coordinator gives you, not
  reference/: the quoted text of CT-5 and the CT-3 counting rules is the
  corpus side's job (as v0.7 R-139 item 1 provides); our side's job, CT-5A
  and the "ct5a" fields of the template are not used.
"""


def answers_template(order, label, rules):
    entries = []
    for iid in order:
        entries.append({
            "item": iid,
            "tests": {"CT-1": "", "CT-2": "", "CT-3": "", "CT-4": "", "CT-5": "", "CT-5A": "", "CT-6": "",
                      "CT-7": ""},
            "ct2_source": "",
            "ct3": {"unique_decision_total": None, "by_kind": {k: 0 for k in "abcdefg"},
                    "decisions": [], "excluded": [], "groups": [], "counted_in_doubt": []},
            "ct5": {"quoted_text": "", "mapping": [], "alternatives_considered": [], "order_record": []},
            "ct5a": {"ours": {"quoted": "", "inputs": "", "result": "", "rule": ""},
                     "corpus_side": {"quoted": "", "inputs": "", "result": "", "rule": ""},
                     "relation": "", "deciding_case": ""},
            "exclusion_changed_eligibility": "",
            "class": "",
            "reason_code": "",
            "disputed": False,
            "dispute_grounds": [],
            "reference_set_version": REFERENCE_SET if rules else "",
            "operator": "",
            "date": "",
            "blind": True,
            "rules": rules,
        })
    return {"package": label, "rules": rules, "reference_set_version": REFERENCE_SET if rules else "",
            "entries": entries}


def reference_files(root):
    """reference/REF-001/ of every package: the whole of REF-001, copied
    unchanged. SPEC-906 v0.8 is added at hand-over by assemble(), not
    committed in the packages: PV-11 accepts the specification's quoted
    licence wording and sample notice only under specs/approved/."""
    out = {}
    ref = os.path.join(root, REF_DIR)
    for name in sorted(os.listdir(ref)):
        with open(os.path.join(ref, name), encoding="utf-8", newline="") as f:
            out[f"reference/{REFERENCE_SET}/{name}"] = f.read()
    return out


def assemble(label, set_dir, dest, root=ROOT):
    """Copies package 'label' (operator-A, operator-B or regression) of the
    committed set into dest and adds reference/specs/ with the approved
    copy of SPEC-906 v0.8, checked against its pinned SHA-256 (R-140 item
    3: every operator is given SPEC-906 v0.8 and the whole of REF-001).
    Returns the number of files written."""
    if label not in ("operator-A", "operator-B", "regression"):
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
        raise ValueError("the approved SPEC-906 copy is not v0.8 as pinned")
    files[SPEC_IN_PACKAGE] = data.decode("utf-8")
    if os.path.exists(dest) and os.listdir(dest):
        raise ValueError(f"{dest} is not empty")
    B.write(files, dest)
    return len(files)


def _package(rendered, order, label, spec, rules, refs, note=""):
    files = {}
    for k, iid in enumerate(order, 1):
        files[f"items/{k:03d}.md"] = rendered[iid]
    files["INSTRUCTIONS.md"] = INSTRUCTIONS.format(label=label, n=len(order), spec=spec) + note
    files["ANSWERS-TEMPLATE.json"] = json.dumps(answers_template(order, label, rules), indent=1) + "\n"
    files.update(refs)
    return files


SEALED = """# {set}: sealed key

The answer key of blind set {set} and of regression set {reg} (which item
is which, the expected classes of the pair groups, and the BS-001 item
each regression item re-presents) is kept outside this repository, which
is public. It is opened only after every item has been classified and
recorded by every operator (SPEC-906 v0.8 R-139 items 1, 4, 5 and 6).

- Key file: {set}-key.json (not committed)
- Key SHA-256: `{sha}`
- Builder: tools/blindset/ssblind08.py, version {version}
- Builder seed: {seed}
- Calibration in force: {cal}
- Rules: SPEC-906 v0.8; reference set in force: {ref} (in every package)
- Blind set: {n} items, the same in operator-A/ and operator-B/ (different orders)
- Regression set: {nreg} items, in regression/ (v0.7 against v0.8)

The planted copies of the blind set are newly drawn under this seed; no
planted fragment of an earlier plant draw or of BS-001 is used, and the
pair groups are new material (R-144). Rebuilding from the seed reproduces
every file of this folder except PROVENANCE.json, and the key with this
SHA-256:

    python3 tools/blindset/ssblind08.py --seed {seed} --out DIR --key FILE

Each operator receives only the copy of one package folder (operator-A/,
operator-B/ or regression/), never this file, the seed, the builder or the
key. Hand a package over as assembled by

    python3 tools/blindset/ssblind08.py --assemble operator-A --out EMPTY_DIR

which adds the approved copy of SPEC-906 v0.8 under reference/specs/
(checked against its pinned SHA-256); REF-001 is already in reference/.
"""


def build(cal_dir, seed=DEFAULT_SEED, root=ROOT):
    """Builds everything from the seed. Returns (files {relative path:
    text} of the committed folder, key dict, key text, key SHA-256)."""
    if seed == PREVIOUS_SEED:
        raise ValueError("R-144: the seed of an earlier blind set cannot be reused")
    corpus = B.Corpus(cal_dir)
    t = corpus.params.t
    with open(os.path.join(cal_dir, "records", CALIBRATION_IN_FORCE + ".json"), encoding="utf-8") as f:
        record = json.load(f)
    rng_plants = random.Random(f"{SET_ID}:{seed}:plants")
    rng_ours = random.Random(f"{SET_ID}:{seed}:ours")
    rng_reg = random.Random(f"{SET_ID}:{seed}:regression")
    rng_ids = random.Random(f"{SET_ID}:{seed}:ids")
    rng_order = random.Random(f"{SET_ID}:{seed}:order")

    controls = B.control_items(corpus, record)
    draws = B.earlier_draws(corpus)
    prev_plants, prev_pairs = previous_blind_set(corpus, controls, draws)
    for it in controls:
        it["key"]["bs001_id"] = it.pop("previous_id")

    used = UsedFragments()
    for _, _, _, truth in draws:
        for rec in truth:
            if "source_lines" in rec:
                used.add(rec["source"], rec["source_lines"][0], rec["source_lines"][1])
    for it in prev_plants:
        used.add(it["key"]["source"], it["key"]["source_lines"][0], it["key"]["source_lines"][1], blind=True)
    if any(sscalib.plant_seed(s, space) == seed for space, s in B.EARLIER_DRAWS):
        raise ValueError("R-144: the seed of an earlier plant draw cannot be reused")
    plants = B.fresh_plants(corpus, rng_plants, used)
    for it in plants:
        a, b = it["key"]["source_lines"]
        it["key"]["overlaps_an_earlier_fragment"] = used.overlaps(it["key"]["source"], a, b)
    presented_elsewhere = assign_ours(corpus, controls, plants, rng_ours)
    pairs = pair_items08(corpus)
    blind = controls + plants + pairs
    complete_marks(corpus, blind)
    ids = B._ids(rng_ids, "BS2", len(blind))
    by_id = dict(zip(ids, blind))
    order_a = sorted(ids)
    rng_order.shuffle(order_a)
    order_b = sorted(ids)
    rng_order.shuffle(order_b)

    # regression set (R-139 item 5): BS-001's planted copies and pair items,
    # same code, under new IDs, mixed with negative-control items.
    reg_prev = []
    for it in prev_plants:
        it = dict(it, key=dict(it["key"]))
        it["ours"] = it["description"]
        reg_prev.append(it)
    reg_prev += [previous_pair_item(it) for it in prev_pairs]
    for it in reg_prev:
        it["bs001_far_marked"] = list(it["far_marked"])
    complete_marks(corpus, reg_prev)
    reg_controls = [controls[i] for i in sorted(rng_reg.sample(range(len(controls)), REGRESSION_CONTROLS))]
    reg = reg_prev + reg_controls
    reg_ids = B._ids(rng_ids, "RS2", len(reg))
    reg_by_id = dict(zip(reg_ids, reg))
    reg_order = sorted(reg_ids)
    rng_order.shuffle(reg_order)

    rendered = {iid: render_item(corpus, it, iid, t) for iid, it in sorted(by_id.items())}
    rendered.update({iid: render_item(corpus, it, iid, t) for iid, it in sorted(reg_by_id.items())})
    refs = reference_files(root)
    files = {}
    for label, order in (("operator-A", order_a), ("operator-B", order_b)):
        for rel, text in _package(rendered, order, f"{SET_ID} {label}", SPEC, "SPEC-906 v0.8, R-137 and R-138",
                                  refs).items():
            files[f"{label}/{rel}"] = text
    for rel, text in _package(rendered, reg_order, REGRESSION_ID, "the rules version named below", "", refs,
                              REGRESSION_NOTE).items():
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
        if "previous_id" in it:
            e["bs001_id"] = it["previous_id"]
            v07 = dict(it, far_marked=it["bs001_far_marked"])
            e["bs001_item_sha256"] = hashlib.sha256(B.render_item(corpus, v07, it["previous_id"], t)
                                                    .encode("utf-8")).hexdigest()
        return e

    def counts(items):
        c = {}
        for it in items:
            k = it["origin"]
            if it["origin"] == "planted-copy":
                k += ":" + it["key"]["kind"]
            elif it["origin"] == "exclusion-pair":
                k += ":" + it["key"]["exclusion"] + ":" + it["key"]["expected_class"]
            c[k] = c.get(k, 0) + 1
        return dict(sorted(c.items()))

    key = {
        "set": SET_ID,
        "builder": "ssblind08",
        "builder_version": BUILDER_VERSION,
        "seed": seed,
        "spec": SPEC,
        "reference_set": REFERENCE_SET,
        "t": t,
        "calibration_in_force": CALIBRATION_IN_FORCE,
        "plants_fresh": {"rule": "R-144", "new_seed": seed,
                         "earlier_fragments_excluded": len(used.exact),
                         "earlier_draws": [f"space {sp} seed {s}" for sp, s in B.EARLIER_DRAWS]
                         + [f"{PREVIOUS_SET} seed {PREVIOUS_SEED}"],
                         "fragment_rule": "no overlap with a planted fragment of an earlier blind set (BS-001); "
                                 "not identical to a fragment of an earlier calibration plant draw",
                         "fresh_overlapping_an_earlier_fragment": sum(
                             it["key"]["overlaps_an_earlier_fragment"] for it in plants),
                         "pair_material": "new (ssblind_pairs08); none of BS-001's pair material"},
        "presented_under_another_description": presented_elsewhere,
        "items": [key_entry(iid, by_id[iid]) for iid in sorted(by_id)],
        "orders": {"operator-A": order_a, "operator-B": order_b},
        "counts": counts(blind),
        "regression": {
            "set": REGRESSION_ID,
            "previous_rules": PREVIOUS_RULES,
            "revised_rules": SPEC,
            "reference_sets": {"previous": "the RFC 4648 set used for BS-001", "revised": REFERENCE_SET},
            "items": [key_entry(iid, reg_by_id[iid]) for iid in sorted(reg_by_id)],
            "order": reg_order,
            "counts": counts(reg),
        },
    }
    key_text = json.dumps(key, indent=1, sort_keys=True) + "\n"
    key_sha = hashlib.sha256(key_text.encode("utf-8")).hexdigest()
    files["SEALED.md"] = SEALED.format(set=SET_ID, reg=REGRESSION_ID, seed=seed, sha=key_sha, version=BUILDER_VERSION,
                                       n=len(blind), nreg=len(reg), cal=CALIBRATION_IN_FORCE, ref=REFERENCE_SET)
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
                         "adding SPEC-906 v0.8 under reference/specs/")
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
