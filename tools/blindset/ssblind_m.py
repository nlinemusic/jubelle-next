"""Mini blind set BS-004m under SPEC-906 v0.10: the new negative-control
candidates of calibration record CAL-009, classified blind (R-145 D1;
R-137, R-138, R-139 item 1, R-144).

A seeded builder (R-43) built on ssblind, ssblind08 and ssblind09 (imported
and unchanged, so that BS-001 to BS-003 still rebuild byte for byte). From
one seed it builds, reproducibly:

* every new control candidate that CAL-009 lists for blind classification
  (its 'new_control_candidates': the seven L-TOK candidates of the gpt2
  set, h04, h15, h19, h20, h21, h26 and h29), each with the corpus-side
  block it matches and the description it was written from;
* newly drawn planted copies (R-144: a new seed; none identical to, inside
  or around a fragment of an earlier calibration draw, of BS-001, BS-002 or
  BS-003, or of the plants of the D4 rehearsal of 30 Dec 2026; at most 2 in
  3 of a fragment's lines inside such fragments), more than the controls
  and at least 10 (R-139 item 1), covering types 1, 2 and 3, two of them
  split across files, at sizes chosen so that no field an operator sees
  separates the controls from the copies: one part each (as every control
  has) except the split copies, spans between t and 4t and above 4t as the
  controls have, type-1 stretches below and above t as the controls have,
  and the same share of copies as of controls presented under a
  description other than the one of the function matched;
* one operator package with an instruction sheet, an answer template and
  reference/REF-002 whole, to which assemble() adds SPEC-906 v0.10 at
  hand-over (R-140 item 3); and the answer key, written only outside the
  repository; its SHA-256 and the seed go into SEALED.md.

[confirm] T-M01-04t "the pair kinds needed to keep it blind": read as the
plant kinds and presentation variants above, so that no visible field
separates the controls from the copies; no R-139 item 4 pair groups are
included (BS-003's planted pair members appeared in an earlier blind set,
R-144, and new pair material must come from a session with no history on
the scanner, generator or filter units).

The builder reads the calibration corpus, the calibration records, the
approved SPEC-906 and the reference set; it changes no detection,
parameter, filter, plant of an earlier record, control, target, earlier
blind set or reference set, and classifies nothing.

Run: python3 tools/blindset/ssblind_m.py --out DIR --key FILE [--seed N]
Hand-over: python3 tools/blindset/ssblind_m.py --assemble --out EMPTY_DIR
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
import ssblind08 as P  # noqa: E402
import ssblind09 as Q  # noqa: E402
import sscalib  # noqa: E402
import sstok  # noqa: E402

ROOT = B.ROOT
BUILDER_VERSION = "1.0"
SET_ID = "BS-004m"
DEFAULT_SEED = 2026123041
CALIBRATION_IN_FORCE = "CAL-009"
SPEC = "SPEC-906 v0.10"
REFERENCE_SET = "REF-002"
SPEC_FILE = P.SPEC_FILE
SPEC_SHA256 = "d0f626d1640a67638782d858789fa863b98c03ef29e7fe54e2d70f6f061024f1"
SPEC_IN_PACKAGE = P.SPEC_IN_PACKAGE
PACKAGE = "operator-A"
# The D4 rehearsal of 30 Dec 2026 (tests/tools/simscan/dryrun-records/
# 2026-12-30): its plants were drawn by sscalib.build_subject with this plant
# seed, excluding the calibration draws; an operator and a reviewer saw them.
D4_REHEARSAL_PLANT_SEED = 2026123100 + 801271524
# Fresh plants: (transformation, number, size targets in normalised tokens).
PLANT_PLAN = (
    ("T1-verbatim", 2, (50, 70)),
    ("T1-layout", 1, (70,)),
    ("T2-rename-consistent", 2, (70, 120)),
    ("T2-literals-types", 1, (70,)),
    ("T3-10", 2, (120,)),
    ("T3-20", 1, (120, 200)),
    ("T3-split-files", 2, (160, 180)),
)


# ---------------------------------------------------------------- the new control candidates
def _gpt2_description(path):
    m = re.match(r"^h(\d+)_", os.path.basename(path))
    if not m:
        raise ValueError(f"{path}: not a gpt2 control file")
    return int(m.group(1))


def new_control_items(corpus, record):
    """Every new control candidate of the record (CAL-009
    'new_control_candidates'), as ssblind.control_items shows a control: its
    region, the corpus-side block holding most of its matched lines, its
    own description (the gpt2 file hNN was written from description NN)."""
    sets = sscalib.control_sets(corpus.cal_dir, corpus.manifest)
    cpp_fids = [i for i, f in enumerate(corpus.ix.files) if sstok.language_of(f["path"]) == "cpp"]
    items = []
    for c in sorted(record["new_control_candidates"]["items"], key=lambda x: (x["path"], x["lines"])):
        key, rel = c["path"].split("/")[1], c["path"].split("/", 2)[2]
        a, b = c["lines"]
        with open(os.path.join(corpus.cal_dir, sets[key], rel), "rb") as f:
            region = "\n".join(f.read().decode("utf-8").split("\n")[a - 1:b])
        per_block = {}
        for n, (rel_c, ba, bb) in sorted(corpus.blocks.items()):
            lines = corpus.marks([region], rel_c, ba, bb)
            if lines:
                per_block[n] = lines
        hit_files = [corpus.ix.files[fid]["path"] for fid in cpp_fids
                     if B.kgram_lines(corpus, [region], corpus.file_info(corpus.ix.files[fid]["path"]),
                                      corpus.scanner._corpus_positions(fid))]
        own = _gpt2_description(c["path"])
        if per_block:
            desc = max(sorted(per_block), key=lambda n: len(per_block[n]))
            marked, rule = per_block[desc], "matched-block"
        else:
            desc, marked, rule = own, [], "own-description-block"
        far = [corpus.corpus_texts(r) for r in hit_files] or [corpus.corpus_texts(corpus.blocks[desc][0])]
        spans, type1 = B.measure_parts([region], far)
        items.append({
            "origin": "negative-control", "lane": c["lane"], "parts": [region], "description": desc,
            "far_marked": marked, "spans": spans, "type1": type1,
            "key": {"control_set": c["set"], "control": c["control"], "path": c["path"], "lines": [a, b],
                    "lane": c["lane"], "own_description": own, "matched_description": desc,
                    "description_rule": rule, "record": CALIBRATION_IN_FORCE,
                    "record_span_tokens": c.get("span_tokens"),
                    "record_longest_type1_tokens": c.get("longest_type1_tokens")},
        })
    return items


# ---------------------------------------------------------------- fragments already used (R-144)
def used_fragments(corpus, cal_dir):
    """ssblind09.EarlierFragments holding every earlier plant fragment: the
    calibration draws, BS-001 and BS-002 (rebuilt from BS-002's seed),
    BS-003 (rebuilt from its sealed seed) and the D4 rehearsal's plants. The
    blind sets' and the rehearsal's fragments also exclude any fragment
    inside or around them. Returns (fragments, the keys' SHA-256 found)."""
    used = Q.EarlierFragments()
    for _, _, _, truth in B.earlier_draws(corpus):
        for rec in truth:
            if "source_lines" in rec:
                used.add(rec["source"], rec["source_lines"][0], rec["source_lines"][1])
    key08, sha08, _ = Q.earlier_sets(cal_dir)
    for e in key08["items"] + key08["regression"]["items"]:
        if e["origin"] == "planted-copy":
            used.add(e["source"], e["source_lines"][0], e["source_lines"][1], blind=True)
    _, key09, _, sha09 = Q.build(cal_dir, Q.DEFAULT_SEED)
    for e in key09["items"]:
        if e["origin"] == "planted-copy":
            used.add(e["source"], e["source_lines"][0], e["source_lines"][1], blind=True)
    frags, _ = sscalib.earlier_fragments(cal_dir, corpus.manifest, corpus.params, corpus.hasher, corpus.commons)
    space2 = set()
    for s in range(1, 17):
        _, truth, _ = sscalib.build_subject(cal_dir, corpus.manifest, corpus.params, corpus.hasher, corpus.commons,
                                            sscalib.plant_seed(s, 2), exclude=frags)
        space2 |= {(r["source"], r["source_lines"][0], r["source_lines"][1]) for r in truth if r["lane"] == "L-TOK"}
    _, truth, _ = sscalib.build_subject(cal_dir, corpus.manifest, corpus.params, corpus.hasher, corpus.commons,
                                        D4_REHEARSAL_PLANT_SEED, exclude=frags | space2)
    d4 = 0
    for rec in truth:
        if "source_lines" in rec and rec["lane"] == "L-TOK":
            used.add(rec["source"], rec["source_lines"][0], rec["source_lines"][1], blind=True)
            d4 += 1
    return used, {"BS-002": sha08, "BS-003": sha09, "d4_rehearsal_fragments": d4}


def draw_plants(corpus, rng, used, plan=PLANT_PLAN, tries=12):
    """ssblind.fresh_plants for each transformation of the plan in turn,
    retried (with the same seeded generator) when a draw runs out of
    attempts; each kept fragment is added to 'used', so no fragment is drawn
    twice."""
    plants = []
    for kind, n, targets in plan:
        for attempt in range(tries):
            try:
                got = B.fresh_plants(corpus, rng, used, plan=((kind, n, targets),))
                break
            except RuntimeError:
                if attempt == tries - 1:
                    raise
        for it in got:
            a, b = it["key"]["source_lines"]
            used.add(it["key"]["source"], a, b)
        plants += got
    return plants


# ---------------------------------------------------------------- package
INSTRUCTIONS = """# Classification package {label}

This package holds {n} items for classification under {spec}. Work from this
package only: its items, and the reference material in reference/
(SPEC-906 v0.10 and the whole of reference set REF-002, R-140 item 3). Do
not open the project repository, any other package or any other material,
and do not communicate with anyone about these items until every answer
has been handed in.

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
counting rules 7 and 10), use the item's ID.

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

1. Classify every item by the tests of R-137 of SPEC-906 v0.10, in the
   order CT-1 to CT-7 (CT-4 before CT-5, CT-5A and CT-6; CT-5A only when
   CT-5 is no, CT-6 only when both are no), applying the CT-3 counting
   rules (X1 to X3; items 1 to 10, with the ordinary-convergence rules OC-1,
   OC-2 (i) to (iv) and OC-3 of item 10 and its conditions (a) to (i)) and
   the Rules paragraph (the type-1 review; `unsure`).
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
   automatic reviews of R-140 item 1 (l)), record the class you would
   propose, mark the entry `disputed` and name the reviews in
   "dispute_grounds"; do not resolve it yourself (R-140).
4. Work through the items in the order of the file names. Hand in the
   completed answer file to the coordinator; keep no other copy.

Items are independent: classify each on its own evidence. Two items may
show the same corpus-side function; that says nothing about either.

## Files

- items/NNN.md: the items, in the order you should take them.
- ANSWERS-TEMPLATE.json: one entry per item, in the same order; fill it in.
- reference/: SPEC-906 v0.10 (reference/specs/, added at hand-over) and
  reference set REF-002 (reference/REF-002/), unchanged copies.
"""

SEALED = """# {set}: sealed key

The answer key of the mini blind set {set} (which item is which, and for
each planted copy the fragment and transformation it was drawn with) is
kept outside this repository, which is public. It is opened only after
every item has been classified and recorded (SPEC-906 v0.10 R-139 item 1).

- Key file: {set}-key.json (not committed)
- Key SHA-256: `{sha}`
- Builder: tools/blindset/ssblind_m.py, version {version}
- Builder seed: {seed}
- Calibration in force: {cal} (the set holds every new control candidate it
  lists for blind classification, mixed with newly drawn planted copies)
- Rules: {spec}; reference set in force: {ref} (in the package)
- Items: {n}, in {package}/

The planted copies are newly drawn under this seed (R-144): none is a
fragment of an earlier calibration plant draw, of BS-001, BS-002 or
BS-003, or of the D4 rehearsal of 30 Dec 2026; none lies inside or around
a fragment of those blind sets or of the rehearsal; and at most 2 in 3 of
any one's lines lie in such fragments. Rebuilding from the seed reproduces
every file of this folder except PROVENANCE.json, and the key with this
SHA-256:

    python3 tools/blindset/ssblind_m.py --seed {seed} --out DIR --key FILE

The operator receives only a copy of {package}/, never this file, the seed,
the builder or the key. Hand it over as assembled by

    python3 tools/blindset/ssblind_m.py --assemble --out EMPTY_DIR

which adds the approved copy of SPEC-906 v0.10 under reference/specs/
(checked against its pinned SHA-256); REF-002 is already in reference/.
"""


def assemble(set_dir, dest, root=ROOT):
    """Copies the package of the committed set into dest and adds
    reference/specs/ with the approved copy of SPEC-906 v0.10, checked
    against its pinned SHA-256. Returns the number of files written."""
    files = {}
    base = os.path.join(set_dir, PACKAGE)
    for dp, _, fs in os.walk(base):
        for f in fs:
            full = os.path.join(dp, f)
            with open(full, encoding="utf-8", newline="") as fh:
                files[os.path.relpath(full, base).replace(os.sep, "/")] = fh.read()
    with open(os.path.join(root, SPEC_FILE), "rb") as f:
        data = f.read()
    if hashlib.sha256(data).hexdigest() != SPEC_SHA256:
        raise ValueError("the approved SPEC-906 copy is not v0.10 as pinned")
    files[SPEC_IN_PACKAGE] = data.decode("utf-8")
    if os.path.exists(dest) and os.listdir(dest):
        raise ValueError(f"{dest} is not empty")
    B.write(files, dest)
    return len(files)


def _seed_is_new(seed):
    earlier = {B.DEFAULT_SEED, P.DEFAULT_SEED, Q.DEFAULT_SEED}
    earlier |= {sscalib.plant_seed(s, space) for space, s in B.EARLIER_DRAWS}
    return seed not in earlier


def build(cal_dir, seed=DEFAULT_SEED, root=ROOT):
    """Builds everything from the seed. Returns (files {relative path: text}
    of the committed folder, key dict, key text, key SHA-256)."""
    if not _seed_is_new(seed):
        raise ValueError("R-144: the seed of an earlier blind set or plant draw cannot be reused")
    corpus = B.Corpus(cal_dir)
    t = corpus.params.t
    with open(os.path.join(cal_dir, "records", CALIBRATION_IN_FORCE + ".json"), encoding="utf-8") as f:
        record = json.load(f)
    rng_plants = random.Random(f"{SET_ID}:{seed}:plants")
    rng_ours = random.Random(f"{SET_ID}:{seed}:ours")
    rng_ids = random.Random(f"{SET_ID}:{seed}:ids")
    rng_order = random.Random(f"{SET_ID}:{seed}:order")

    controls = new_control_items(corpus, record)
    used, earlier_keys = used_fragments(corpus, cal_dir)
    plants = draw_plants(corpus, rng_plants, used)
    for it in plants:
        a, b = it["key"]["source_lines"]
        it["key"]["lines_in_earlier_blind_fragments"] = list(used.share(it["key"]["source"], a, b))
    presented_elsewhere = P.assign_ours(corpus, controls, plants, rng_ours)
    blind = controls + plants
    P.complete_marks(corpus, blind)
    ids = B._ids(rng_ids, "BS4", len(blind))
    by_id = dict(zip(ids, blind))
    order = sorted(ids)
    rng_order.shuffle(order)
    rendered = {iid: P.render_item(corpus, it, iid, t) for iid, it in sorted(by_id.items())}
    files = {}
    for k, iid in enumerate(order, 1):
        files[f"{PACKAGE}/items/{k:03d}.md"] = rendered[iid]
    files[f"{PACKAGE}/INSTRUCTIONS.md"] = INSTRUCTIONS.format(label=f"{SET_ID} {PACKAGE}", n=len(order), spec=SPEC)
    files[f"{PACKAGE}/ANSWERS-TEMPLATE.json"] = json.dumps(
        Q.answers_template(order, f"{SET_ID} {PACKAGE}", "SPEC-906 v0.10, R-137 and R-138", REFERENCE_SET),
        indent=1) + "\n"
    for rel, text in Q.reference_files(root, [REFERENCE_SET]).items():
        files[f"{PACKAGE}/{rel}"] = text

    def key_entry(iid, it):
        e = {"id": iid, "origin": it["origin"], "lane": it["lane"], "parts": len(it["parts"]),
             "span_tokens": sum(it["spans"]), "longest_type1_tokens": max(it["type1"]),
             "type1_at_least_t": max(it["type1"]) >= t, "band": B._band(sum(it["spans"]), t),
             "description": it["description"], "our_description": it["ours"],
             "descriptions_differ": it["ours"] != it["description"],
             "item_sha256": hashlib.sha256(rendered[iid].encode("utf-8")).hexdigest()}
        e.update(it["key"])
        return e

    items = [key_entry(iid, by_id[iid]) for iid in sorted(by_id)]
    counts = {}
    for e in items:
        k = e["origin"] + (":" + e["kind"] if e["origin"] == "planted-copy" else "")
        counts[k] = counts.get(k, 0) + 1
    key = {
        "set": SET_ID, "builder": "ssblind_m", "builder_version": BUILDER_VERSION, "seed": seed, "spec": SPEC,
        "reference_set": REFERENCE_SET, "t": t, "calibration_in_force": CALIBRATION_IN_FORCE,
        "purpose": "R-145 D1: the new control candidates of CAL-009 classified blind under this version's rules",
        "earlier_sets_rebuilt": earlier_keys,
        "plants_fresh": {"rule": "R-144", "new_seed": seed, "earlier_fragments_excluded": len(used.exact),
                         "fragment_rule": "not identical to a fragment of an earlier calibration plant draw, of "
                                          "BS-001, BS-002 or BS-003, or of the D4 rehearsal; not inside or around "
                                          "a fragment of those blind sets or of the rehearsal; at most {}/{} of "
                                          "its lines inside them".format(*Q.MAX_EARLIER_SHARE)},
        "blindness": {"pair_groups": "none (see the builder's [confirm])",
                      "controls_descriptions_differ": sum(e["descriptions_differ"] for e in items
                                                          if e["origin"] == "negative-control"),
                      "plants_presented_under_another_description": presented_elsewhere},
        "items": items, "order": order, "counts": dict(sorted(counts.items())),
    }
    key_text = json.dumps(key, indent=1, sort_keys=True) + "\n"
    key_sha = hashlib.sha256(key_text.encode("utf-8")).hexdigest()
    files["SEALED.md"] = SEALED.format(set=SET_ID, seed=seed, sha=key_sha, version=BUILDER_VERSION,
                                       cal=CALIBRATION_IN_FORCE, spec=SPEC, ref=REFERENCE_SET, n=len(blind),
                                       package=PACKAGE)
    return files, key, key_text, key_sha


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--cal", default=os.path.join(ROOT, "tests", "tools", "simscan", "calibration"))
    ap.add_argument("--seed", type=int, default=DEFAULT_SEED)
    ap.add_argument("--out", required=True, help="folder receiving the package and SEALED.md (with --assemble: "
                                                 "the empty folder receiving the ready package)")
    ap.add_argument("--key", help="file receiving the answer key (outside the repository)")
    ap.add_argument("--assemble", action="store_true",
                    help="hand-over: copy the package of the committed set, adding SPEC-906 v0.10")
    ap.add_argument("--set-dir", default=os.path.join(ROOT, "tests", "tools", "simscan", "blind", SET_ID))
    a = ap.parse_args(argv)
    if a.assemble:
        n = assemble(a.set_dir, a.out)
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
