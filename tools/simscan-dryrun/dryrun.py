"""Dry-run kit: a seeded rehearsal of the gate procedure of SPEC-906 v0.10
section 7.3 on calibration material only (R-145 D4; T-906-26).

Nothing here is run against a real corpus, and nothing here classifies a
candidate. The kit builds a small rehearsal subject from the invented
calibration corpus (host files with freshly drawn planted copies and a few
honest re-implementations), scans it with the scanner as it is (canary,
split canary, index check, self-recall, all lanes), mixes in calibration
items (R-139 item 2), and writes:

- an operator package: the triage queue under neutral IDs, an answers
  template and the instruction sheet (OPERATOR.md);
- a sealed key (which item is which, the item designated for each rehearsal
  case), kept outside the package, its SHA-256 written into the package so
  it can be committed before classification (R-139 item 1);
- the automated checks: canary and split canary, index integrity and
  self-recall, the report and its validation (R-80), an independent check
  of the tooling's span and longest type-1 measurements (R-137 Rules), and
  R-143 enforcement (a filter entry of t tokens or more is refused).

After the operator has classified, 'open' reads the answers and the key and
writes the material and blank records of every case of R-145 D4: a dispute,
a misclassified mixed-in item, a type-1 automatic review, an independent
re-check, a disputed exclusion, a citation absent from the reference set, a
CT-3 count disagreement, an R-140 item 1 (g) review, an unresolved review,
the automated measurements, R-143 enforcement and an R-146 review-or-rewrite
cycle (with the deletion and re-scan carried out on the rehearsal subject).
A case that the operator's answers do not produce is set up with a
**rehearsal fixture**: a value entered by the kit, labelled
'rehearsal-injected', fixed in advance by the case (never derived from the
item), so that the record flow can be exercised. A fixture is not a
classification and is never cited as one.

Run:
  python3 tools/simscan-dryrun/dryrun.py build --out PKG --key-dir KEYDIR [--seed N]
  python3 tools/simscan-dryrun/dryrun.py recheck --pkg PKG --answers ANSWERS.json --out DIR [--seed N]
  python3 tools/simscan-dryrun/dryrun.py open --pkg PKG --key-dir KEYDIR --answers ANSWERS.json --out DIR
"""
import argparse
import hashlib
import json
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SIMSCAN = os.path.join(ROOT, "tools", "simscan")
sys.path.insert(0, SIMSCAN)
sys.path.insert(0, os.path.join(ROOT, "tools", "blindset"))

import ssengine as E  # noqa: E402
import sscalib  # noqa: E402
import ssreport  # noqa: E402
import ssrun  # noqa: E402
import ssblind  # noqa: E402  (descriptions and neutral rendering helpers, U-tool-blindset)

KIT = "jubelle-simscan-dryrun"
KIT_VERSION = "1.0"
CAL = os.path.join(ROOT, "tests", "tools", "simscan", "calibration")
REF_SET = os.path.join(ROOT, "reference-set", "REF-002")
REF_ID = "REF-002"
CALIBRATION = "CAL-008"
SPEC = "SPEC-906 v0.10"
DEFAULT_SEED = 1
# Rehearsal plant seed: a seed space of its own, disjoint from space 1 (seeds
# 1 to 8) and space 2 (2026122301 to 2026122316) of the calibration records.
REHEARSAL_PLANT_BASE = 2026123100
SPACE_2_SEEDS = tuple(range(1, 17))
# The rehearsal subject: host files holding at least one plant of each of
# these kinds at a size of at least t (types 1, 2 and 3, split across files),
# plus honest control files; then the R-139 item 2 (a) mixed-in items.
SUBJECT_KINDS = ("T1-verbatim", "T2-rename-consistent", "T3-10", "T3-split-files")
SUBJECT_CONTROLS = 3
MIXED_PLANTS = 2
MIXED_CONTROLS = 2
CLASSES = ("F0", "F1", "F2", "F3", "unsure")
GROUNDS = ("independently-written-from-spec", "required-by-spec-or-standard", "registered-dependency",
           "class-too-low", "other-evidence")
FIXTURE = "rehearsal-injected"
CASES = (
    ("01-dispute", "R-140 items 1 to 5", "a dispute and its independent review"),
    ("02-misclassified-mixed-in", "R-139 item 2", "a misclassified mixed-in calibration item"),
    ("03-type1-automatic-review", "R-137 Rules, R-140 item 1 (e)", "a type-1 match of at least t tokens "
                                                                    "proposed F0 or F1"),
    ("04-independent-recheck", "R-142", "the blind re-check of F0 decisions"),
    ("05-disputed-exclusion", "R-140 item 1 (b) or (c), R-137 CT-3 counting rules", "an exclusion disputed"),
    ("06-citation-absent", "R-140 item 3", "an exclusion citing what the reference set does not hold"),
    ("07-ct3-count-disagreement", "R-140 items 3 and 4, R-138", "a material disagreement over a CT-3 count"),
    ("08-review-140-1g", "R-140 item 1 (g)", "F0 through CT-5 only because X2 or X3 removed the last choice"),
    ("09-unresolved-review", "R-140 item 4", "a review that remains unresolved"),
    ("10-measurements", "R-137 Rules, R-138", "the tooling's span and longest type-1 measurements"),
    ("11-r143-enforcement", "R-143", "a filter entry of t tokens or more is refused"),
    ("12-r146-cycle", "R-146", "review-or-rewrite of an open flag, with deletion and re-scan"),
)
HEADER_LINE = re.compile(r"(Invented host file|^\s*(//|#)\s*Description \d+)")


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def dumps(obj):
    return json.dumps(obj, indent=2, sort_keys=True, ensure_ascii=False) + "\n"


def write(path, text):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


# ---------------------------------------------------------------- reference set (R-140 item 3)
def citable_items(ref_dir=REF_SET):
    """The citable items of REF-002 as its INDEX.md lists them ('Citable items
    in REF-002 ...'), e.g. {'E01-D1', 'E03-C1', ...}."""
    with open(os.path.join(ref_dir, "INDEX.md"), encoding="utf-8") as f:
        text = f.read()
    m = re.search(r"\*\*Citable items in REF-002[^*]*\*\*(.*?)\n", text)
    out = set()
    if not m:
        return out
    body = m.group(1).split("E04 has no")[0]
    for group in body.split(";"):
        g = re.search(r"(E\d\d)-(.*)", group.strip())
        if not g:
            continue
        entry, rest = g.group(1), g.group(2)
        for part in rest.split(","):
            r = re.match(r"\s*([DC])(\d+)(?:[–-]([DC])?(\d+))?", part)
            if not r:
                continue
            kind, a = r.group(1), int(r.group(2))
            b = int(r.group(4)) if r.group(4) else a
            out.update(f"{entry}-{kind}{n}" for n in range(a, b + 1))
    return out


def citation_supported(citation, citable):
    """Whether an exclusion's citation names a citable item of the reference
    set in force ('REF-002/E03-D1'). Anything else cannot support an
    exclusion and the feature is counted (R-140 item 3)."""
    m = re.fullmatch(r"REF-002/(E\d\d-[DC]\d+)", (citation or "").strip())
    return bool(m) and m.group(1) in citable


# ---------------------------------------------------------------- fresh plants (R-144)
def earlier_l_tok_fragments(manifest, hasher, commons, params):
    """Every L-TOK fragment of the calibration records' plant draws: space 1
    seeds 1 to 8 and space 2 seeds 1 to 16 (drawn with space 1 excluded)."""
    frags, _ = sscalib.earlier_fragments(CAL, manifest, params, hasher, commons)
    space2 = set()
    for s in SPACE_2_SEEDS:
        _, truth, _ = sscalib.build_subject(CAL, manifest, params, hasher, commons, sscalib.plant_seed(s, 2),
                                            exclude=frags)
        space2 |= {(r["source"], r["source_lines"][0], r["source_lines"][1]) for r in truth if r["lane"] == "L-TOK"}
    return frags | space2


# Names in the control sets that would tell an item's origin, and the
# neutral names the rehearsal copies use instead (whole words only).
NEUTRAL_NAMES = (("REIMPL_S3_CHECK", "UNIT_CHECK"), ("reimpl_s3_check", "unit_check"), ("reimpl_s3", "unit"),
                 ("calib_s2", "unit"))


def _neutral(data):
    """The file with its origin-revealing header lines blanked (line numbers
    kept): the host files' 'Invented host file' line and the controls'
    'Description n' line; and the control sets' namespace and macro names
    replaced by neutral ones (NEUTRAL_NAMES). A rehearsal copy; the committed
    files are unchanged."""
    text = data.decode("utf-8")
    lines = ["" if HEADER_LINE.search(ln) else ln for ln in text.split("\n")]
    text = "\n".join(lines)
    for old, new in NEUTRAL_NAMES:
        text = re.sub(rf"\b{old}\b", new, text)
    return text.encode("utf-8")


def _shown(numbered_lines):
    """(line number, text) pairs as shown: preprocessor lines and namespace
    opening and closing lines are left out, for every item alike (they carry
    no behaviour; ssblind._DROP)."""
    return [(n, ln) for n, ln in numbered_lines if not any(r.match(ln) for r in ssblind._DROP)]


def choose_subject(rng, files, truth, stats, params, record):
    """Host files (each holding a plant of SUBJECT_KINDS of at least t
    tokens), control files with candidates in the calibration record, and the
    mixed-in items (MIXED_PLANTS plants, MIXED_CONTROLS control files)."""
    t = params.t
    big = [r for r in truth if r["lane"] == "L-TOK" and r["size"] >= t and r["pieces"]]
    hosts, used = [], set()
    for kind in SUBJECT_KINDS:
        pool = [r for r in big if r["kind"] == kind and not any(p["path"] in used for p in r["pieces"])]
        r = rng.choice(sorted(pool, key=lambda x: x["id"]))
        for p in r["pieces"]:
            if p["path"] not in used:
                used.add(p["path"])
                hosts.append(p["path"])
    mixed_plants = []
    pool = [r for r in big if r["kind"] in sscalib.T1 + sscalib.T2 and len(r["pieces"]) == 1
            and r["pieces"][0]["path"] not in used]
    for r in rng.sample(sorted(pool, key=lambda x: x["id"]), MIXED_PLANTS):
        used.add(r["pieces"][0]["path"])
        mixed_plants.append(r["pieces"][0]["path"])
    with_cands = sorted({c["path"] for c in record["control_candidates_by_location"]
                         if c["lane"] == "L-TOK" and 1 in c["seeds"]})
    with_cands = [p for p in with_cands if p in stats["controls"]]
    picked = rng.sample(with_cands, SUBJECT_CONTROLS + MIXED_CONTROLS)
    return hosts, picked[:SUBJECT_CONTROLS], mixed_plants, picked[SUBJECT_CONTROLS:]


# ---------------------------------------------------------------- independent measurement check (R-137 Rules)
def lcs_run(a, b):
    """Longest run of consecutive equal items of a and b, by the classic
    O(len(a) x len(b)) table of common suffix lengths (written here
    independently of ssengine.longest_common_run)."""
    best = 0
    prev = [0] * (len(b) + 1)
    for x in a:
        cur = [0] * (len(b) + 1)
        for j, y in enumerate(b, 1):
            if x == y:
                cur[j] = prev[j - 1] + 1
                if cur[j] > best:
                    best = cur[j]
        prev = cur
    return best


def check_measurements(cands, subject, ix, hasher, commons, params, truth_of):
    """For every candidate: the span re-counted from our file's tokens and
    the longest type-1 stretch re-computed with lcs_run against the token
    texts of every matched corpus file read from the calibration corpus;
    and, for every type-1 plant wholly inside one candidate, that the stretch
    is at least the plant's own token count."""
    rows, corpus_toks = [], {}
    for c in cands:
        fi = E.FileInfo(c.path, subject.files[c.path], params, hasher, commons)
        toks = fi.lx.tokens if fi.lx is not None else []
        if c.tok_first is not None:
            ours = toks[c.tok_first:c.tok_last + 1]
        else:
            ours = [tk for tk in toks if c.first <= tk.line <= c.last]
        span = len(ours) if c.lane != "L-TXT" else c.span
        type1 = 0
        for fid in sorted(c.fids):
            rel = ix.files[fid]["path"]
            if (fid, rel) not in corpus_toks:
                corpus_toks[(fid, rel)] = _corpus_token_texts(rel, ix.files[fid], params, hasher, commons)
            type1 = max(type1, lcs_run([tk.text for tk in ours], corpus_toks[(fid, rel)]))
        row = {"lane": c.lane, "path": c.path, "lines": [c.first, c.last], "span_tooling": c.span,
               "span_recounted": span, "type1_tooling": c.type1, "type1_recomputed": type1,
               "agree": c.span == span and c.type1 == type1}
        plant = truth_of(c)
        if plant and plant["kind"] in sscalib.T1 and len(plant["pieces"]) == 1:
            a, b = plant["pieces"][0]["lines"]
            inside = c.first <= a and b <= c.last
            own = [tk.text for tk in toks if a <= tk.line <= b]
            row["type1_plant_tokens"] = len(own)
            row["type1_plant_wholly_inside"] = inside
            if inside:
                row["agree"] = row["agree"] and c.type1 >= len(own)
        rows.append(row)
    return {"rule": "R-137 Rules, R-138: the span and the longest type-1 stretch are measured by the tooling; "
                    "this check re-counts the span from our file's tokens and re-computes the stretch with an "
                    "independent longest-common-run routine (dryrun.lcs_run) against the matched corpus files; "
                    "for type-1 plants wholly inside a candidate the stretch must be at least the plant's tokens",
            "candidates": len(rows), "agree": sum(r["agree"] for r in rows),
            "all_agree": all(r["agree"] for r in rows), "rows": rows}


def _corpus_token_texts(rel, entry, params, hasher, commons):
    """Token texts of a corpus file, read from the calibration corpus (the
    index stores corpus paths relative to it)."""
    with open(os.path.join(CAL, rel), "rb") as f:
        fi = E.FileInfo(rel, f.read(), params, hasher, commons)
    return [tk.text for tk in fi.lx.tokens] if fi.lx is not None else []


# ---------------------------------------------------------------- R-143 enforcement
def check_r143(params, hasher, manifest):
    """A filter holding an R-76 (c) entry of at least t normalised tokens is
    refused (the scan records an error), and one whose entries are all below
    t is accepted. Each filter is the filter in force plus one invented (c)
    entry, with its own index; the filter in force is not changed."""
    def entry(n_stmts):
        return "".join(f"acc{i} = acc{i} + step{i};\n" for i in range(n_stmts))
    out = {}
    for label, n in (("below_t", 2), ("at_or_above_t", 12)):
        cf = E.builtin_commons(params, hasher)
        for c in manifest["commons"]:
            cf.add_tree(os.path.join(CAL, c["path"]), c["category"], params, hasher, f"{c['path']}/")
        std = os.path.join(CAL, sscalib.STANDARDS_DIR)
        if os.path.isfile(os.path.join(std, "SOURCES.json")):
            cf.add_standards(std, params, hasher, f"{sscalib.STANDARDS_DIR}/")
        cf.add_file(f"rehearsal_{label}.cpp", entry(n).encode("utf-8"), "c", params, hasher, "rehearsal/")
        mine = [e for e in cf.boilerplate if e["source"].endswith(f"rehearsal_{label}.cpp")]
        problems = cf.r143_problems(params.t)
        ix = E.build_index(manifest, CAL, params, hasher, cf)
        subject = ssrun.Subject({"src/one.cpp": b"int one() { return 1; }\n"}, "0" * 64)
        rr = ssrun.run_scan(ix, hasher, cf, subject, ix.item_digests(), check_calibration=False)
        refused = any(e.startswith("commons filter: R-143") for e in rr.errors)
        out[label] = {"entry_tokens": [e["max_tokens"] for e in mine], "t": params.t,
                      "r143_problems": len(problems), "scan_refused_the_filter": refused}
    out["enforced"] = (not out["below_t"]["scan_refused_the_filter"]
                       and out["at_or_above_t"]["scan_refused_the_filter"]
                       and all(n >= params.t for n in out["at_or_above_t"]["entry_tokens"])
                       and all(n < params.t for n in out["below_t"]["entry_tokens"]))
    out["rule"] = ("R-143: every R-76 (c) entry is shorter than t normalised tokens; a filter version with an "
                   "entry at or above t is not used (the run records an error; a calibration with it ends 'error')")
    return out


# ---------------------------------------------------------------- items
def _lines_of(data, a, b):
    return data.decode("utf-8").split("\n")[a - 1:b]


def render_item(corpus, qid, c, rec, subject, descriptions_of):
    t = corpus.params.t
    ours = _lines_of(subject.files[c.path], c.first, c.last)
    out = [f"# Item {qid}", "",
           f"- Lane: {c.lane}",
           f"- Our file and lines: {c.path}, {c.first}-{c.last}",
           f"- Size: {rec['size']} {rec['size_unit']}; similarity {rec['similarity_pct']} %",
           f"- Span, our side (normalised tokens, measured by the tooling): {c.span}",
           f"- Longest type-1 stretch (tokens, measured by the tooling): {c.type1}",
           f"- Type-1 stretch of at least t ({t} tokens): {'yes' if (c.type1 or 0) >= t else 'no'}", ""]
    desc = descriptions_of(c)
    out += ["## Description (quote it verbatim for CT-5, CT-5A and the CT-3 counting rules)", "",
            ("> " + desc) if desc else "> (no plain-language description is held for this corpus region)", ""]
    out += ["## Our side", "", "```"] + [f"{n:4d}   {ln}" for n, ln in _shown(enumerate(ours, c.first))]
    out += ["```", ""]
    for n, cf in enumerate(rec["corpus_files"], 1):
        rel = cf["path"]
        fi = corpus.file_info(rel)
        text = corpus.text(rel).split("\n")
        marked = matched_corpus_lines(corpus, ours, fi, text)
        if marked:
            a, b = max(1, min(marked) - 2), min(len(text), max(marked) + 2)
        else:
            a, b = 1, min(len(text), 40)
        b = min(b, a + 119)
        out += [f"## Corpus side {n} of {len(rec['corpus_files'])} (matched lines marked *)", "", "```"]
        out += [f"{n:4d}{' * ' if n in marked else '   '}{ln.rstrip()}"
                for n, ln in _shown((m, text[m - 1]) for m in range(a, b + 1))]
        out += ["```", ""]
    return "\n".join(out)


def _squash(line):
    return " ".join(line.split())


def matched_corpus_lines(corpus, ours, far_fi, far_text):
    """The corpus lines shown as matched, the same way for every item: lines
    covered by k-grams shared with our region (L-TOK); failing that, lines
    identical to one of ours after whitespace is collapsed (copied comments,
    strings and line runs); failing that, lines sharing at least two
    identifiers with our region."""
    marked = ssblind.kgram_lines(corpus, ["\n".join(ours)], far_fi)
    if marked:
        return marked
    mine = {_squash(ln) for ln in ours if len(_squash(ln)) > 3}
    marked = {n for n, ln in enumerate(far_text, 1) if _squash(ln) in mine}
    if marked:
        return marked
    words = set(re.findall(r"[A-Za-z_][A-Za-z0-9_]{3,}", "\n".join(ours)))
    return {n for n, ln in enumerate(far_text, 1)
            if len(words & set(re.findall(r"[A-Za-z_][A-Za-z0-9_]{3,}", ln))) >= 2}


def answers_template(qids):
    return {"package": "rehearsal", "rules": SPEC, "reference_set": REF_ID,
            "how": "one entry per item; leave nothing out; see OPERATOR.md section 3",
            "answers": [{"id": q, "class": None, "decisive_test": None, "unsure_tests": [], "ct3_count": None,
                         "ct3_by_kind": {k: None for k in "abcdefg"}, "exclusions": [],
                         "ct5_needs_exclusion": None, "reason_code": None} for q in qids]}


# ---------------------------------------------------------------- build
def build(seed=DEFAULT_SEED):
    """Returns ({package path: text}, {key-dir path: bytes or text}, summary)."""
    params = E.Params()
    manifest, hasher, commons, ix = sscalib.setup(CAL, params)
    recorded = ix.item_digests()
    rng = random.Random(f"dryrun-{seed}")
    excluded = earlier_l_tok_fragments(manifest, hasher, commons, params)
    plant_seed = REHEARSAL_PLANT_BASE + seed
    files, truth, stats = sscalib.build_subject(CAL, manifest, params, hasher, commons, plant_seed, exclude=excluded)
    with open(os.path.join(CAL, "records", CALIBRATION + ".json"), encoding="utf-8") as f:
        record = json.load(f)
    hosts, controls, mixed_plants, mixed_controls = choose_subject(rng, files, truth, stats, params, record)
    chosen = hosts + controls + mixed_plants + mixed_controls
    order = list(chosen)
    rng.shuffle(order)
    neutral = {}
    for n, p in enumerate(order, 1):
        neutral[p] = f"src/m{n:02d}{os.path.splitext(p)[1]}"
    sub_files = {neutral[p]: _neutral(files[p]) for p in chosen}
    snap = hashlib.sha256()
    for p in sorted(sub_files):
        snap.update(p.encode() + b"\0" + hashlib.sha256(sub_files[p]).digest())
    subject = ssrun.Subject(sub_files, snap.hexdigest())
    pool = os.path.join(CAL, manifest["canary_pool"])
    rr = ssrun.run_scan(ix, hasher, commons, subject, recorded, canary_pool=pool, canary_seed=seed,
                        self_recall_seed=seed, check_calibration=False)
    split, split_parts = sscalib.split_canary(ix, hasher, commons, subject, pool, seed)
    cand_rec = ssrun.candidates_record(rr, ix)
    cands = sorted(rr.candidates, key=lambda c: c.key())
    plants_in = []
    for r in truth:
        if r["pieces"] and all(p["path"] in neutral for p in r["pieces"]):
            plants_in.append(dict(r, pieces=[dict(p, path=neutral[p["path"]]) for p in r["pieces"]]))
    mixed_paths = {neutral[p] for p in mixed_plants + mixed_controls}
    control_paths = {neutral[p]: stats["controls"][p] for p in controls + mixed_controls}

    def truth_of(c):
        for r in plants_in:
            for p in r["pieces"]:
                if p["path"] == c.path and c.first <= p["lines"][1] and c.last >= p["lines"][0]:
                    return r
        return None

    corpus = ssblind.Corpus(CAL, params)

    def descriptions_of(c):
        """The description whose block holds most of the matched corpus
        lines, the same rule for every item."""
        best = (0, None)
        ours = _lines_of(subject.files[c.path], c.first, c.last)
        for cf in sorted(c.fids):
            rel = ix.files[cf]["path"]
            marked = matched_corpus_lines(corpus, ours, corpus.file_info(rel), corpus.text(rel).split("\n"))
            for n, (r, a, b) in sorted(corpus.blocks.items()):
                if r == rel and marked:
                    inside = sum(1 for m in marked if a <= m <= b)
                    if inside > best[0]:
                        best = (inside, n)
        return corpus.descriptions[best[1]] if best[1] is not None else None

    qorder = list(range(len(cands)))
    rng.shuffle(qorder)
    qid_of = {}
    for n, i in enumerate(qorder, 1):
        qid_of[i] = f"Q-{n:03d}"
    pkg, key_items = {}, []
    for i, c in enumerate(cands):
        qid = qid_of[i]
        pkg[f"operator/items/{qid}.md"] = render_item(corpus, qid, c, cand_rec[i], subject, descriptions_of)
        plant = truth_of(c)
        origin = ("planted-copy" if plant else "negative-control" if c.path in control_paths else "host-code")
        key_items.append({"id": qid, "origin": origin, "mixed_in": c.path in mixed_paths, "lane": c.lane,
                          "path": c.path, "lines": [c.first, c.last], "span_tokens": c.span,
                          "longest_type1_tokens": c.type1, "type1_at_least_t": (c.type1 or 0) >= params.t,
                          "plant": ({"id": plant["id"], "kind": plant["kind"], "size": plant["size"]} if plant
                                    else None),
                          "control": (control_paths[c.path]["set"] if c.path in control_paths else None),
                          "corpus_files": [cf["path"] for cf in cand_rec[i]["corpus_files"]]})
    key_items.sort(key=lambda e: e["id"])
    designated = designate(rng, key_items, params)
    qids = [e["id"] for e in key_items]
    measurements = check_measurements(cands, subject, ix, hasher, commons, params, truth_of)
    for row, c in zip(measurements["rows"], cands):
        row["id"] = qid_of[cands.index(c)]
    measurements["rows"].sort(key=lambda r: r["id"])
    for row in measurements["rows"]:
        del row["path"]  # the package shows neutral IDs; the path is in the item itself
    r143 = check_r143(params, hasher, manifest)
    manifest_sha = hashlib.sha256(json.dumps(manifest, sort_keys=True).encode()).hexdigest()
    rr.calibration = {"version": CALIBRATION, "date": record["date"], "result": "provisional"}
    report = ssreport.build_report(rr, ix, subject, run_id="S-20261230-900", gate="M01", commit="0" * 40,
                                   corpus_version=manifest["corpus_version"], manifest_sha256=manifest_sha)
    report_text = ssreport.dumps(report)
    report_errors = ssreport.validate_text(report_text, subject.line_counts(), manifest["projects"],
                                           expected=ssreport.expected_values(subject, params, manifest_sha,
                                                                             ix.filter_version))
    key = {"kit": KIT, "kit_version": KIT_VERSION, "seed": seed, "plant_seed": plant_seed,
           "calibration": CALIBRATION, "rules": SPEC, "reference_set": REF_ID,
           "fresh_plants": {"rule": "R-144: no L-TOK fragment of the calibration records' draws (space 1 seeds "
                                    "1 to 8, space 2 seeds 1 to 16) is drawn again",
                            "excluded_fragments": len(excluded),
                            "repeats": sum((r["source"], r["source_lines"][0], r["source_lines"][1]) in excluded
                                           for r in plants_in if r["lane"] == "L-TOK"),
                            "note": "[confirm] the blind sets' own plants (BS-001 to BS-003) are drawn by the "
                                    "blind-set builder from their sealed seeds and are not excluded here"},
           "subject_files": {neutral[p]: {"from": p, "role": ("host" if p in hosts else "control" if p in controls
                                                              else "mixed-in plant host" if p in mixed_plants
                                                              else "mixed-in control")}
                             for p in sorted(chosen)},
           "plants": plants_in, "items": key_items, "designated": designated,
           "re_presented_earlier_decisions": {"rule": "R-139 item 2 (b)", "count": 0,
                                              "note": "a first rehearsal has no earlier F0 or F1 decision"}}
    key_text = dumps(key)
    key_sha = sha256_bytes(key_text.encode("utf-8"))
    checks = {"canary": rr.canary, "split_canary": split, "split_canary_parts": split_parts,
              "index_check": rr.index_check, "self_recall": rr.self_recall,
              "run_errors": rr.errors, "report_validation_errors": report_errors,
              "measurements": measurements, "r143": r143}
    pkg["operator/ANSWERS-TEMPLATE.json"] = dumps(answers_template(qids))
    pkg["operator/README.md"] = ("# Rehearsal triage queue\n\nClassify every item in `items/` by SPEC-906 "
                                 f"v0.10 R-137 with reference set {REF_ID}, recording the evidence of R-138, and "
                                 "fill `ANSWERS-TEMPLATE.json`. Read OPERATOR.md (tools/simscan-dryrun/OPERATOR.md) "
                                 "sections 1 to 3 first. This is a rehearsal on invented calibration material.\n")
    pkg["SEALED.md"] = (f"# Rehearsal key (sealed)\n\n- Kit: {KIT} {KIT_VERSION}, seed {seed}\n"
                        f"- Key SHA-256: `{key_sha}`\n- Items: {len(qids)}\n"
                        "- Commit this file before the operator starts (R-139 item 1); open the key only after "
                        "every item is classified and recorded.\n")
    pkg["checks/automated.json"] = dumps(checks)
    pkg["report/report.json"] = report_text
    pkg["records/BLANK-RECORDS.md"] = blank_records_index()
    keydir = {"key.json": key_text, "candidates.json": dumps(cand_rec)}
    for p, data in sub_files.items():
        keydir[f"subject/{p}"] = data
    summary = {"items": len(qids), "key_sha256": key_sha, "canary": rr.canary, "split_canary": split,
               "measurements_agree": measurements["all_agree"], "r143_enforced": r143["enforced"],
               "report_valid": not report_errors, "run_errors": rr.errors}
    return pkg, keydir, summary


def designate(rng, items, params):
    """The item set up for each case if the operator's answers do not produce
    it, drawn by seed among the items for which the case is defined."""
    def pick(pred):
        pool = [e["id"] for e in items if pred(e)]
        return rng.choice(pool) if pool else None
    return {
        "01-dispute": pick(lambda e: e["lane"] == "L-TOK"),
        "02-misclassified-mixed-in": pick(lambda e: e["mixed_in"] and e["origin"] == "planted-copy"),
        "03-type1-automatic-review": pick(lambda e: e["type1_at_least_t"]),
        "04-independent-recheck": pick(lambda e: e["lane"] in ("L-TOK", "L-HASH")),
        "05-disputed-exclusion": pick(lambda e: e["lane"] == "L-TOK"),
        "06-citation-absent": pick(lambda e: e["lane"] == "L-TOK"),
        "07-ct3-count-disagreement": pick(lambda e: e["lane"] == "L-TOK"),
        "08-review-140-1g": pick(lambda e: e["lane"] in ("L-TOK", "L-HASH")),
        "09-unresolved-review": pick(lambda e: e["lane"] == "L-TOK"),
        "12-r146-cycle": pick(lambda e: e["lane"] == "L-TOK" and not e["mixed_in"]),
    }


# ---------------------------------------------------------------- blank records
def dispute_record(qid, trigger, raised_by, ground=None, extra=None):
    """The dispute entry of R-140 item 5 (no free text, no foreign content)."""
    rec = {"finding": qid, "trigger": trigger, "raised_by": raised_by, "ground": ground,
           "requirement_ids": [], "date_raised": None, "reviewer_ledger_id": None,
           "reviewer_blind_class": None, "reviewer_final_class": None, "operator_class": None,
           "outcome_class": None, "decider": None, "date_resolved": None,
           "reviewer_unsure": None, "provisional_alternative_classes": [], "exclusion_changed_eligibility": None,
           "reference_set": REF_ID, "evidence_records": {"operator": "VE log", "reviewer": "VE log"}}
    rec.update(extra or {})
    return rec


def blank_records_index():
    lines = ["# Blank records of the rehearsal", "",
             "'open' writes one folder per case under its output directory, each with CASE.md (what to do) "
             "and record.json (the record to complete). Fields left null are filled by the person or session "
             "named in CASE.md. Values marked `rehearsal-injected` are fixtures entered by the kit to make a "
             "case occur; they are not classifications and are never cited as results.", "",
             "| Case | Rule | What it rehearses |", "|---|---|---|"]
    lines += [f"| {c} | {r} | {w} |" for c, r, w in CASES]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------- recheck (R-142)
def f0_population(answers, items_by_id, injected=()):
    out = []
    for a in answers["answers"]:
        e = items_by_id.get(a["id"])
        if e and e["lane"] in ("L-TOK", "L-HASH") and (a.get("class") == "F0" or a["id"] in injected):
            out.append(a["id"])
    return sorted(out)


def recheck_sample(population, seed, first_gate=True):
    """R-142 item 1: at the first real gate, the whole population; otherwise
    10 % of it, at least 5 (or all, if fewer). Drawn by seed, not by the
    operator."""
    if first_gate or len(population) <= 5:
        return list(population)
    n = max(5, -(-len(population) // 10))
    return sorted(random.Random(f"recheck-{seed}").sample(population, n))


# ---------------------------------------------------------------- open (after classification)
def _answers_by_id(answers):
    return {a["id"]: a for a in answers["answers"]}


def open_cases(pkg_dir, key_dir, answers, seed=DEFAULT_SEED):
    """Returns {relative path: text} of every case folder, and the gate state."""
    with open(os.path.join(key_dir, "key.json"), encoding="utf-8") as f:
        key_text = f.read()
    key = json.loads(key_text)
    with open(os.path.join(pkg_dir, "SEALED.md"), encoding="utf-8") as f:
        sealed = f.read()
    key_ok = f"`{sha256_bytes(key_text.encode('utf-8'))}`" in sealed
    with open(os.path.join(pkg_dir, "checks", "automated.json"), encoding="utf-8") as f:
        checks = json.load(f)
    items = {e["id"]: e for e in key["items"]}
    ans = _answers_by_id(answers)
    citable = citable_items()
    params = E.Params()
    out, injected = {}, []
    des = key["designated"]

    def inject(case, qid, field, value):
        injected.append({"case": case, "item": qid, "field": field, "value": value, "label": FIXTURE})
        return {"item": qid, "field": field, "value": value, "label": FIXTURE}

    def case(name, md, record):
        out[f"{name}/CASE.md"] = md
        out[f"{name}/record.json"] = dumps(record)

    def cls(q):
        return (ans.get(q) or {}).get("class")

    unclassified = sorted(q for q in items if cls(q) not in CLASSES)
    # 01 dispute (R-140 item 1 (a): unsure; otherwise (b) the owner contests)
    natural = sorted(q for q in items if cls(q) == "unsure")
    if natural:
        q, fx = natural[0], None
        rec = dispute_record(q, "R-140 item 1 (a)", "operator", None)
    else:
        q = des["01-dispute"]
        fx = inject("01-dispute", q, "dispute raised", "owner contests the class (ground class-too-low)")
        rec = dispute_record(q, "R-140 item 1 (b)", "owner", "class-too-low")
    rec["fixture"] = fx
    case("01-dispute", _case_md("01-dispute", q, fx, [
        "The coordinator passes the templated request (finding ID, ground code, requirement IDs only).",
        "A reviewer meeting R-140 item 2 receives the review packet of R-140 item 3 for this item: our region, "
        "the corpus region, the report fields, the description, REF-002 whole; not the operator's class or "
        "evidence.", "The reviewer classifies blind (R-137, R-138) and records `reviewer_blind_class`; then sees "
        "the operator's evidence record and records `reviewer_final_class` with the test answers for any change.",
        "Outcome (R-140 item 4): equal classes stand; otherwise the more serious stands unless the owner records "
        "a different class with a reason code. Fill `outcome_class`, `decider`, `date_resolved`."]), rec)
    # 02 misclassified mixed-in item (R-139 item 2)
    mixed = [e for e in key["items"] if e["mixed_in"]]
    wrong = sorted(e["id"] for e in mixed if e["origin"] == "planted-copy" and cls(e["id"]) in ("F0", "F1"))
    if wrong:
        q, fx = wrong[0], None
    else:
        q = des["02-misclassified-mixed-in"]
        fx = inject("02-misclassified-mixed-in", q, "class", "F0")
    f0f1 = sorted(x for x in items if cls(x) in ("F0", "F1") or (fx and x == q))
    rec = {"rule": "R-139 item 2", "mixed_in_items": [{"id": e["id"], "origin": e["origin"],
                                                       "operator_class": cls(e["id"])} for e in mixed],
           "discrepancy": dispute_record(q, "R-139 item 2 / R-140 item 1 (d)", "consistency check"),
           "consequence": {"rule": "every F0 and F1 classification by that operator at that gate goes to review "
                                   "under R-140", "items_to_review": f0f1},
           "removed_from_report_and_counted": {"calibration_items": len(mixed)}, "fixture": fx}
    case("02-misclassified-mixed-in", _case_md("02-misclassified-mixed-in", q, fx, [
        "Open only after every item is classified. The mixed-in items are removed from the report and counted "
        "(Appendix B consistency), as the canary is.",
        "The misclassified item is disputed (R-140 item 1 (d)); complete `discrepancy` as a dispute.",
        "Send every item in `consequence.items_to_review` to independent review under R-140 (one dispute record "
        "each, from 01-dispute's form)."]), rec)
    # 03 type-1 automatic review
    natural = sorted(x for x in items if items[x]["type1_at_least_t"] and cls(x) in ("F0", "F1"))
    if natural:
        q, fx = natural[0], None
    else:
        q = des["03-type1-automatic-review"]
        fx = inject("03-type1-automatic-review", q, "proposed class", "F0") if q else None
    rec = dispute_record(q, "R-140 item 1 (e)", "automatic", None,
                         {"longest_type1_tokens": items[q]["longest_type1_tokens"] if q else None, "t": params.t,
                          "pending_treated_as_f2_until_resolved": True, "fixture": fx})
    case("03-type1-automatic-review", _case_md("03-type1-automatic-review", q, fx, [
        "A type-1 stretch of at least t tokens proposed F0 or F1 goes to independent review automatically; the "
        "candidate stays pending, treated as F2 for gating, until the review is resolved.",
        "Run the review as in 01-dispute and complete this record."]), rec)
    # 04 independent re-check (R-142)
    fx = None
    pop = f0_population(answers, items)
    if not pop:
        q = des["04-independent-recheck"]
        fx = inject("04-independent-recheck", q, "class", "F0")
        pop = [q]
    sample = recheck_sample(pop, seed, first_gate=True)
    rec = {"rule": "R-142", "population": pop, "first_gate": True, "sample": sample,
           "sample_rule": "whole population at the first real gate; otherwise 10 %, at least 5, drawn by seed",
           "rechecker_ledger_id": None,
           "results": [{"item": x, "rechecker_blind_class": None, "differs": None, "dispute": None,
                        "rechecker_final_class": None} for x in sample],
           "consequence_if_changed": "every F0 and F1 by that operator at that gate goes to review (R-142 item 4)",
           "report_counts": {"f0_population": len(pop), "f0_rechecked": len(sample), "f0_recheck_changed": None},
           "fixture": fx}
    case("04-independent-recheck", _case_md("04-independent-recheck", sample[0] if sample else None, fx, [
        "Run `dryrun.py recheck` to write the re-check packets (items without the operator's class).",
        "The re-checker (R-140 item 2 conditions) classifies each blind; where it differs from F0, the item is "
        "disputed (R-140 item 1 (f)) and the re-checker then sees the operator's evidence and records a final "
        "class."]), rec)
    # 05 disputed exclusion
    with_excl = sorted(x for x in items if (ans.get(x) or {}).get("exclusions"))
    if with_excl:
        q, fx = with_excl[0], None
        excl = ans[q]["exclusions"][0]
    else:
        q = des["05-disputed-exclusion"]
        excl = {"type": "X2", "citation": "REF-002/E03-D1", "feature": "kind (d) order"}
        fx = inject("05-disputed-exclusion", q, "exclusion", excl)
    rec = dispute_record(q, "R-140 item 1 (c)", "implementer or reviewer", "class-too-low",
                         {"exclusion": excl, "exclusion_citable": citation_supported(excl.get("citation"), citable),
                          "fixture": fx})
    case("05-disputed-exclusion", _case_md("05-disputed-exclusion", q, fx, [
        "The ground disputes an exclusion the operator recorded. The reviewer applies the CT-3 counting rules "
        "blind, with REF-002 whole and without the operator's selections (R-140 item 3), and records whether the "
        "exclusion stands within the item's defining operations."]), rec)
    # 06 citation absent from the reference set
    absent = sorted((x, e) for x in items for e in ((ans.get(x) or {}).get("exclusions") or [])
                    if e.get("type") in ("X2", "X3") and not citation_supported(e.get("citation"), citable))
    if absent:
        q, excl = absent[0]
        fx = None
    else:
        q = des["06-citation-absent"]
        excl = {"type": "X3", "citation": "a public textbook not held in REF-002", "feature": "kind (b) name"}
        fx = inject("06-citation-absent", q, "exclusion", excl)
    rec = {"rule": "R-140 item 3: an X2 or X3 exclusion may cite only a citable item of the reference set in "
                   "force or a source admitted under R-76 (b) or (e); otherwise the feature is counted",
           "item": q, "exclusion": excl, "citation_supported": citation_supported(excl.get("citation"), citable),
           "consequence": "the feature is counted (reason beyond-cited-presentation or no-cited-convention); the "
                          "CT-3 count is recomputed", "ct3_count_before": (ans.get(q) or {}).get("ct3_count"),
           "ct3_count_after": None, "reference_set_request": {"allowed": "a request naming only the algorithm or "
                                                                         "convention and a public source (R-140 "
                                                                         "item 3 (a)); never to dismiss this item",
                                                              "made": None},
           "fixture": fx}
    case("06-citation-absent", _case_md("06-citation-absent", q, fx, [
        "Check the citation against REF-002's citable list (INDEX.md). Unsupported: count the feature and "
        "recompute the CT-3 count; the class follows from the tests again."]), rec)
    # 07 CT-3 count disagreement
    q = des["07-ct3-count-disagreement"]
    op_count = (ans.get(q) or {}).get("ct3_count")
    rec = dispute_record(q, "R-140 item 3 and 4 (reviewer's count differs)", "reviewer", None,
                         {"operator_ct3_count": op_count, "operator_ct3_by_kind": (ans.get(q) or {}).get("ct3_by_kind"),
                          "reviewer_ct3_count": None, "reviewer_ct3_by_kind": None, "material": None,
                          "material_rule": "material when the two counts fall on different sides of a test "
                                           "threshold (0 for CT-5 and CT-5A, 3 for CT-4 (c), 1 for CT-4 (b)) or "
                                           "lead to different classes",
                          "fixture_if_counts_agree": {"field": "reviewer_ct3_count", "value": "operator count + 3",
                                                      "label": FIXTURE}})
    case("07-ct3-count-disagreement", _case_md("07-ct3-count-disagreement", q, None, [
        "The reviewer counts blind (R-140 item 3) and records the count by kind. If it does not differ "
        "materially from the operator's, the conductor enters the fixture of `fixture_if_counts_agree` so that "
        "the outcome rule of R-140 item 4 is exercised on a material disagreement."]), rec)
    # 08 R-140 item 1 (g)
    natural = sorted(x for x in items if cls(x) == "F0"
                     and (ans.get(x) or {}).get("ct5_needs_exclusion") in ("X2", "X3")
                     and items[x]["lane"] in ("L-TOK", "L-HASH"))
    if natural:
        q, fx = natural[0], None
        which = ans[q]["ct5_needs_exclusion"]
    else:
        q = des["08-review-140-1g"]
        which = "X2"
        fx = inject("08-review-140-1g", q, "answer", {"class": "F0", "decisive_test": "CT-5",
                                                       "ct5_needs_exclusion": "X2"})
    rec = dispute_record(q, "R-140 item 1 (g)", "automatic", None,
                         {"exclusion_changed_eligibility": which, "pending_treated_as_f2_until_resolved": True,
                          "fixture": fx})
    case("08-review-140-1g", _case_md("08-review-140-1g", q, fx, [
        "F0 through CT-5 only because an X2 or X3 exclusion removed the last countable choice: automatic "
        "review, whatever the type-1 stretch; the record states which exclusion changed eligibility."]), rec)
    # 09 unresolved review
    q = des["09-unresolved-review"]
    rec = dispute_record(q, "R-140 item 4 (reviewer remains unsure)", "reviewer", None,
                         {"status": "pending, treated as F2 for gating (not probable copying)",
                          "resolution": {"route": None, "options": ["further review under R-140",
                                                                    "owner decision under R-86"]},
                          "fixture_if_reviewer_decides": {"field": "reviewer_final_class", "value": "unsure",
                                                          "label": FIXTURE}})
    case("09-unresolved-review", _case_md("09-unresolved-review", q, None, [
        "If the reviewer reaches a definitive class, the conductor enters the fixture so that the unresolved path "
        "is exercised: the item stays pending, treated as F2 for gating; the gate status is 'matches under "
        "review'; record both provisional alternative classes and the resolution route."]), rec)
    # 10 and 11: automated checks
    case("10-measurements", _case_md("10-measurements", None, None, [
        "Automated: compare the tooling's span and longest type-1 stretch with the independent re-count "
        "(record.json). Any disagreement is a tooling defect to report; it is never corrected by hand."]),
        checks["measurements"])
    case("11-r143-enforcement", _case_md("11-r143-enforcement", None, None, [
        "Automated: a filter with an R-76 (c) entry of t or more normalised tokens must be refused; one with "
        "entries below t accepted."]), checks["r143"])
    # 12 R-146 cycle
    flags = sorted(x for x in items if cls(x) in ("F2", "F3"))
    fx = None
    if not flags:
        q = des["12-r146-cycle"]
        fx = inject("12-r146-cycle", q, "proposed class", "F2")
        flags = [q]
    rewrite_item = des["12-r146-cycle"] if des["12-r146-cycle"] in flags else flags[0]
    cycle = rewrite_cycle(key_dir, key, rewrite_item)
    rec = {"rule": "R-146", "open_flags": [{"item": x, "route": None, "review": dispute_record(
               x, "R-140 item 1 (m)", "automatic")} for x in flags if x != rewrite_item],
           "rewrite_chosen_at_once": {"item": rewrite_item, "chosen_by": "coordinator (R-146 item 2, rehearsal)",
                                      "deletion": cycle["deletion"], "rewrite_session": None,
                                      "rewrite_template": "R-92 template; fresh ENV-I session that has never seen "
                                                          "the corpus side, the flagged region or the deleted text",
                                      "untainted_review": None, "rescan": cycle["rescan"]},
           "merge_blocked_while_open": True, "fixture": fx}
    case("12-r146-cycle", _case_md("12-r146-cycle", rewrite_item, fx, [
        "Every open flag goes to independent review (R-146 item 1); a flag is cleared only when the reviewer's "
        "final class is F0 or F1 and it stands under R-140 item 4.",
        "For the item sent straight to rewrite, the kit has deleted the smallest enclosing complete unit from a "
        "copy of the rehearsal subject and re-scanned with all lanes; `rescan` shows whether anything is still "
        "reported there. In the rehearsal no rewrite is written: the placeholder stands for the fresh session's "
        "work, and `rewrite_session` stays null."]), rec)
    # gate state (section 7.3 steps 7 and 8; R-97)
    # Every case above opens at least one review, and under a provisional
    # calibration every candidate is reviewed (R-147 item 4), so a classified
    # rehearsal queue stays "matches under review" until the reviews close.
    gate = {"rule": "R-97, R-146 item 5, R-147 item 4",
            "status": "not run" if unclassified else "matches under review",
            "unclassified_items": unclassified,
            "calibration": f"{CALIBRATION} (rehearsal; R-147 item 1 not yet met, so not yet a provisional "
                           "calibration; a real run would be labelled 'provisional calibration: second operator "
                           "outstanding')",
            "every_candidate_reviewed_r147": {"items": sorted(items), "reviews_resolved": None},
            "consistency": {"calibration_items": len(mixed), "discrepancies": len(wrong) or (1 if fx else 0),
                            "f0_population": len(pop), "f0_rechecked": len(sample),
                            "f2f3_reviews": len(flags), "f2f3_cleared": None, "f2f3_rewritten": 1},
            "key_hash_matches_sealed": key_ok, "fixtures": injected,
            "note": "fixtures are rehearsal inputs, never classifications; nothing in this rehearsal is a result "
                    "of a real scan"}
    out["GATE-STATE.json"] = dumps(gate)
    return out, gate


def _case_md(name, qid, fixture, steps):
    rule, what = next((r, w) for c, r, w in CASES if c == name)
    lines = [f"# Case {name}: {what}", "", f"- Rule: {rule}", f"- Item: {qid or 'none (automated check)'}"]
    if fixture:
        lines.append(f"- Fixture ({FIXTURE}): {json.dumps(fixture['value'])} in field '{fixture['field']}'. Not a "
                     "classification; it makes the case occur so its records can be exercised.")
    else:
        lines.append("- Arose from the operator's answers (no fixture)" if qid else "- Automated")
    lines += ["", "## Steps", ""] + [f"{n}. {s}" for n, s in enumerate(steps, 1)]
    lines += ["", "Complete `record.json`. No free text and no corpus content in it (R-140 item 5).", ""]
    return "\n".join(lines)


# ---------------------------------------------------------------- R-146 item 4 mechanics
def enclosing_unit(text, first, last, lang):
    """Lines (a, b) of the smallest enclosing complete unit of lines
    first..last: for C++, the top-level brace block (with its signature
    lines back to the previous top-level '}' or ';' or blank line) holding
    them; for Python, the top-level 'def' or 'class' block."""
    lines = text.split("\n")
    if lang == "python":
        a = first
        while a > 1 and not re.match(r"^(def|class)\b", lines[a - 1]):
            a -= 1
        b = last
        while b < len(lines) and (not lines[b].strip() or lines[b].startswith((" ", "\t"))):
            b += 1
        return a, b
    depth, opened, spans = 0, None, []
    for n, ln in enumerate(lines, 1):
        code = re.sub(r"//.*", "", ln)
        for ch in code:
            if ch == "{":
                if depth == 0:
                    opened = n
                depth += 1
            elif ch == "}":
                depth -= 1
                if depth == 0 and opened is not None:
                    spans.append((opened, n))
                    opened = None
    hit = [s for s in spans if s[0] <= last and s[1] >= first]
    if not hit:
        return first, last
    a, b = min(s[0] for s in hit), max(s[1] for s in hit)
    while a > 1 and lines[a - 2].strip() and not lines[a - 2].rstrip().endswith((";", "}")):
        a -= 1
    return a, b


def rewrite_cycle(key_dir, key, qid):
    """Deletes the smallest enclosing complete unit of the flagged region from
    a copy of the rehearsal subject, puts a placeholder where the fresh
    session's rewrite would go, and re-scans with all lanes (R-146 item 4,
    R-88 steps 2 and 5). The placeholder holds no code."""
    params = E.Params()
    manifest, hasher, commons, ix = sscalib.setup(CAL, params)
    recorded = ix.item_digests()
    e = next(x for x in key["items"] if x["id"] == qid)
    files = {}
    base = os.path.join(key_dir, "subject")
    for rel in E.walk_files(base):
        with open(os.path.join(base, rel), "rb") as f:
            files[rel] = f.read()
    text = files[e["path"]].decode("utf-8")
    lang = "python" if e["path"].endswith(".py") else "cpp"
    a, b = enclosing_unit(text, e["lines"][0], e["lines"][1], lang)
    lines = text.split("\n")
    mark = "#" if lang == "python" else "//"
    placeholder = [f"{mark} Rehearsal placeholder: the rewrite from the specification by a fresh session goes here."]
    new = lines[:a - 1] + placeholder + lines[b:]
    files[e["path"]] = "\n".join(new).encode("utf-8")
    snap = hashlib.sha256()
    for p in sorted(files):
        snap.update(p.encode() + b"\0" + hashlib.sha256(files[p]).digest())
    subject = ssrun.Subject(files, snap.hexdigest())
    rr = ssrun.run_scan(ix, hasher, commons, subject, recorded, canary_pool=os.path.join(CAL, manifest["canary_pool"]),
                        canary_seed=key["seed"], self_recall_seed=key["seed"], check_calibration=False)
    at = a
    left = [{"lane": c.lane, "lines": [c.first, c.last]} for c in rr.candidates
            if c.path == e["path"] and c.first <= at and c.last >= at]
    return {"deletion": {"item": qid, "unit_lines": [a, b], "lines_deleted": b - a + 1,
                         "deletion_commit": None},
            "rescan": {"run": "rehearsal re-scan, all lanes", "canary": rr.canary, "errors": rr.errors,
                       "candidates_at_the_placeholder": left, "flag_region_clear": not left,
                       "candidates_in_subject": len(rr.candidates),
                       "run_id": None}}


# ---------------------------------------------------------------- CLI
def _write_tree(base, files):
    for rel, data in sorted(files.items()):
        path = os.path.join(base, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        mode = "wb" if isinstance(data, bytes) else "w"
        with open(path, mode, **({} if mode == "wb" else {"encoding": "utf-8", "newline": "\n"})) as f:
            f.write(data)


def main(argv=None):
    ap = argparse.ArgumentParser(description="SPEC-906 R-145 D4 dry-run kit (calibration material only)")
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("--out", required=True)
    b.add_argument("--key-dir", required=True)
    b.add_argument("--seed", type=int, default=DEFAULT_SEED)
    r = sub.add_parser("recheck")
    r.add_argument("--pkg", required=True)
    r.add_argument("--answers", required=True)
    r.add_argument("--out", required=True)
    r.add_argument("--seed", type=int, default=DEFAULT_SEED)
    r.add_argument("--not-first-gate", action="store_true")
    o = sub.add_parser("open")
    o.add_argument("--pkg", required=True)
    o.add_argument("--key-dir", required=True)
    o.add_argument("--answers", required=True)
    o.add_argument("--out", required=True)
    o.add_argument("--seed", type=int, default=DEFAULT_SEED)
    a = ap.parse_args(argv)
    for d in [getattr(a, "out", None)] + ([a.key_dir] if a.cmd == "build" else []):
        if d and os.path.isdir(d) and os.listdir(d):
            ap.error(f"{d} is not empty")
    if a.cmd == "build":
        pkg, keydir, summary = build(a.seed)
        _write_tree(a.out, pkg)
        _write_tree(a.key_dir, keydir)
        print(json.dumps(summary, indent=2, sort_keys=True))
        return 0
    with open(a.answers, encoding="utf-8") as f:
        answers = json.load(f)
    if a.cmd == "recheck":
        items = {}
        for name in sorted(os.listdir(os.path.join(a.pkg, "operator", "items"))):
            with open(os.path.join(a.pkg, "operator", "items", name), encoding="utf-8") as f:
                text = f.read()
            lane = re.search(r"^- Lane: (\S+)", text, re.M).group(1)
            items[name[:-3]] = {"lane": lane, "text": text}
        pop = f0_population(answers, items)
        sample = recheck_sample(pop, a.seed, first_gate=not a.not_first_gate)
        files = {f"packets/{q}.md": items[q]["text"] for q in sample}
        files["SAMPLE.json"] = dumps({"rule": "R-142", "population": len(pop), "sample": sample,
                                      "note": "the packets carry no operator class or evidence"})
        _write_tree(a.out, files)
        return 0
    out, gate = open_cases(a.pkg, a.key_dir, answers, a.seed)
    _write_tree(a.out, out)
    print(json.dumps({"status": gate["status"], "fixtures": len(gate["fixtures"])}, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
