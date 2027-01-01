"""Dry-run kit: a seeded rehearsal of the gate procedure of SPEC-906 v0.10
section 7.3 on calibration material only (R-145 D4; T-906-26).

Nothing here is run against a real corpus, and nothing here classifies a
candidate. The kit builds a small rehearsal subject from the invented
calibration corpus (fresh host files, each holding one planted copy of a
whole described corpus function, and a few honest re-implementations),
scans it with the scanner as it is (canary, split canary, index check,
self-recall, all lanes), mixes in calibration items (R-139 item 2), and
writes:

- an operator package: the triage queue under neutral IDs (each item with
  our side's enclosing function or block, the region as the tooling
  measured it down to the token, the corpus side's enclosing function or
  block with its matched lines marked, and both descriptions with their
  description IDs), an answers template and the instruction sheet;
- a sealed key (which item is which, the items each rehearsal case may use),
  kept outside the package, its SHA-256 written into the package so it can
  be committed before classification (R-139 item 1);
- the automated checks: canary and split canary, index integrity and
  self-recall, the report and its validation (R-80), an independent recount
  of the tooling's span and longest type-1 measurements (recount.py, which
  shares no code with the scanner; R-137 Rules), and R-143 enforcement.

After the operator has classified, 'open' reads the answers and the key and
writes one review record per item to be reviewed (every trigger of R-140
item 1 that applies to it, so that no item is reviewed twice, R-147 item 4)
and the records of every case of R-145 D4. A case that the answers do not
produce is set up with a rehearsal fixture: a value entered by the kit,
labelled 'rehearsal-injected', kept in its own field beside the real
answers, chosen so that the case can actually occur and actually tests its
rule. 'review' writes the reviewer's package; 'tally' checks the completed
records and recomputes the gate state from the work recorded as done.

Run:
  python3 tools/simscan-dryrun/dryrun.py build --out PKG --key-dir KEYDIR [--seed N]
  python3 tools/simscan-dryrun/dryrun.py recheck --pkg PKG --answers ANSWERS.json --out DIR [--seed N]
  python3 tools/simscan-dryrun/dryrun.py open --pkg PKG --key-dir KEYDIR --answers ANSWERS.json --out CASES
  python3 tools/simscan-dryrun/dryrun.py review --pkg PKG --answers ANSWERS.json --cases CASES --out DIR
  python3 tools/simscan-dryrun/dryrun.py tally --cases CASES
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
sys.path.insert(0, HERE)

import ssengine as E  # noqa: E402
import sscalib  # noqa: E402
import ssreport  # noqa: E402
import ssrun  # noqa: E402
import ssblind  # noqa: E402  (corpus, descriptions, neutral generators, U-tool-blindset)
import ssblind08  # noqa: E402  (longest normalised run for the matched lines, U-tool-blindset)
import recount  # noqa: E402  (independent of the scanner)

KIT = "jubelle-simscan-dryrun"
KIT_VERSION = "2.0"
CAL = os.path.join(ROOT, "tests", "tools", "simscan", "calibration")
REF_SET = os.path.join(ROOT, "reference-set", "REF-002")
REF_ID = "REF-002"
CALIBRATION = "CAL-008"
SPEC = "SPEC-906 v0.10"
DEFAULT_SEED = 1
OPERATOR_SHEET = os.path.join(HERE, "OPERATOR.md")
REVIEWER_SHEET = os.path.join(HERE, "REVIEWER.md")
# Rehearsal plant seed: a seed space of its own, disjoint from space 1 (seeds
# 1 to 8) and space 2 (2026122301 to 2026122316) of the calibration records.
REHEARSAL_PLANT_BASE = 2026123100
SPACE_2_SEEDS = tuple(range(1, 17))
# The rehearsal subject: fresh host files, each holding one planted copy of
# a whole described corpus function or block (types 1, 2 and 3, one split
# across two files), control files with candidates in the calibration
# record, then the R-139 item 2 (a) mixed-in items (2 planted copies, 2
# control files).
SUBJECT_KINDS = ("T1-verbatim", "T1-comments", "T2-rename-consistent", "T2-literals-types", "T3-10", "T3-20",
                 "T3-split-files")
MIXED_KINDS = ("T1-verbatim", "T2-rename-consistent")
SUBJECT_CONTROLS = 3
MIXED_CONTROLS = 2
PLANT_TOKENS = (60, 400)  # a planted function's size in normalised tokens (at least t)
DRAW_ATTEMPTS = 25
CLASSES = ("F0", "F1", "F2", "F3", "unsure")
SEVERITY = {"F0": 0, "F1": 1, "F2": 2, "F3": 3}
GROUNDS = ("independently-written-from-spec", "required-by-spec-or-standard", "registered-dependency",
           "class-too-low", "other-evidence")
# [confirm] SPEC-906-R-140 items 1 and 5: the fixed list of grounds is for a
# dispute raised under item 1 (b) or (c). The record of every other review
# names its referral instead, from this list of the kit (not a ground of
# R-140): an operator's own 'unsure' (a), a consistency discrepancy (d), and
# the automatic reviews (e) to (n).
REFERRALS = {"a": "referral-operator-unsure", "d": "referral-consistency-discrepancy",
             "e": "referral-automatic-type1", "f": "referral-recheck-differs", "g": "referral-automatic-x2-x3",
             "l": "referral-automatic-ordinary-convergence", "m": "referral-automatic-f2-f3-flag",
             "n": "referral-automatic-provisional-calibration", "r142": "referral-recheck-population",
             "r139-2": "referral-operator-f0-f1-after-discrepancy"}
# R-140 item 4: who or what decided the outcome.
DECIDERS = ("agreement", "more-serious-class", "owner", "pending")
FIXTURE = "rehearsal-injected"
CASES = (
    ("01-dispute", "R-140 items 1 to 5", "a dispute and its independent review"),
    ("02-misclassified-mixed-in", "R-139 item 2", "a misclassified mixed-in calibration item"),
    ("03-type1-automatic-review", "R-137 Rules, R-140 item 1 (e)", "a type-1 match of at least t tokens "
                                                                    "proposed F0 or F1"),
    ("04-independent-recheck", "R-142, R-147 item 4", "the blind re-check of F0 decisions (part of the review)"),
    ("05-disputed-exclusion", "R-140 item 1 (c), R-137 CT-3 counting rules", "an exclusion disputed"),
    ("06-citation-absent", "R-140 item 3", "an exclusion citing what the reference set does not hold"),
    ("07-ct3-count-disagreement", "R-140 items 3 and 4, R-138", "a material disagreement over a CT-3 count"),
    ("08-review-140-1g", "R-140 item 1 (g)", "F0 through CT-5 only because X2 or X3 removed the last choice"),
    ("09-unresolved-review", "R-140 item 4", "a review that remains unresolved"),
    ("10-measurements", "R-137 Rules, R-138", "the tooling's span and longest type-1 measurements"),
    ("11-r143-enforcement", "R-143", "a filter entry of t tokens or more is refused"),
    ("12-r146-cycle", "R-146", "review-or-rewrite of every open flag, with deletion and re-scan"),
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


def _read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


# ---------------------------------------------------------------- reference set (R-140 item 3)
def citable_items(ref_dir=REF_SET):
    """The citable items of REF-002 as its INDEX.md lists them ('Citable items
    in REF-002 ...'), e.g. {'E01-D1', 'E03-C1', ...}."""
    text = _read(os.path.join(ref_dir, "INDEX.md"))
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
    kept): the controls' 'Description n' line; and the control sets'
    namespace and macro names replaced by neutral ones (NEUTRAL_NAMES). A
    rehearsal copy; the committed files are unchanged."""
    text = data.decode("utf-8")
    lines = ["" if HEADER_LINE.search(ln) else ln for ln in text.split("\n")]
    text = "\n".join(lines)
    for old, new in NEUTRAL_NAMES:
        text = re.sub(rf"\b{old}\b", new, text)
    return text.encode("utf-8")


# ---------------------------------------------------------------- the smallest enclosing complete unit
_NAMESPACE_OPEN = re.compile(r"^\s*(inline\s+)?namespace\b[^;{]*\{")


def _code_only(line, in_block):
    """The line without comments, string and character literals (for brace
    counting); returns (code, still inside a block comment)."""
    out, i = [], 0
    while i < len(line):
        if in_block:
            j = line.find("*/", i)
            if j < 0:
                return "".join(out), True
            i, in_block = j + 2, False
            continue
        if line.startswith("//", i):
            break
        if line.startswith("/*", i):
            in_block, i = True, i + 2
            continue
        c = line[i]
        if c in "\"'":
            j = i + 1
            while j < len(line) and line[j] != c:
                j += 2 if line[j] == "\\" else 1
            i = j + 1
            continue
        out.append(c)
        i += 1
    return "".join(out), in_block


def _brace_units(lines):
    """Top-level units (first line, last line) found by brace matching, with
    namespace blocks transparent; None when the braces do not balance."""
    stack, units, in_block, opened_at = [], [], False, None
    for n, ln in enumerate(lines, 1):
        code, in_block = _code_only(ln, in_block)
        is_ns = bool(_NAMESPACE_OPEN.match(code))
        for ch in code:
            if ch == "{":
                kind = "ns" if is_ns and not any(k == "fn" for k, _ in stack) else "fn"
                if kind == "fn" and not any(k == "fn" for k, _ in stack):
                    opened_at = n
                stack.append((kind, n))
                is_ns = False
            elif ch == "}":
                if not stack:
                    return None
                kind, _ = stack.pop()
                if kind == "fn" and not any(k == "fn" for k, _ in stack):
                    units.append((opened_at, n))
    if stack:
        return None
    out = []
    for a, b in units:
        # the signature lines back to the previous statement, block or blank line
        while a > 1 and lines[a - 2].strip() and not lines[a - 2].rstrip().endswith((";", "}", "{")) \
                and not lines[a - 2].lstrip().startswith(("#", "//")):
            a -= 1
        out.append((a, b))
    return out


def _layout_unit(lines, first, last):
    """The unit by layout, for a file whose braces do not balance: from the
    last line at or before 'first' that starts a declaration at the file's
    outermost indentation to the first closing brace at that indentation at
    or after 'last'."""
    def ind(ln):
        return len(ln) - len(ln.lstrip())
    code = [ln for ln in lines if ln.strip() and not ln.lstrip().startswith(("//", "#", "/*", "*"))]
    base = min((ind(ln) for ln in code), default=0)
    a = first
    while a > 1:
        ln = lines[a - 1]
        if ln.strip() and ind(ln) == base and not ln.lstrip().startswith(("}", "{", "//", "#", "/*", "*")):
            break
        a -= 1
    b = last
    while b < len(lines):
        ln = lines[b - 1]
        if b >= last and ln.strip().startswith("}") and ind(ln) == base:
            break
        b += 1
    return min(a, first), max(b, last)


def enclosing_unit(text, first, last, lang):
    """Lines (a, b) of the smallest enclosing complete unit holding every
    line of first..last (R-146 item 4, R-88 step 2; R-140 items 2 and 3): for
    C++, the top-level functions or blocks (namespaces transparent) that the
    lines touch, with their signature lines, and any lines between them; by
    layout instead where the file's braces do not balance (a planted
    fragment may cut a function), and in every case widened to cover
    first..last; for Python, the top-level 'def' or 'class' block."""
    lines = text.split("\n")
    if lang == "python":
        a = first
        while a > 1 and not re.match(r"^(def|class|async\s+def)\b", lines[a - 1]):
            a -= 1
        b = last
        while b < len(lines) and (not lines[b].strip() or lines[b].startswith((" ", "\t"))):
            b += 1
        return a, b
    units = _brace_units(lines)
    if units is None:
        return _layout_unit(lines, first, last)
    hit = [u for u in units if u[0] <= last and u[1] >= first]
    if not hit:
        return first, last
    a, b = min([first] + [u[0] for u in hit]), max([last] + [u[1] for u in hit])
    return a, b


# ---------------------------------------------------------------- the rehearsal subject
def _split_at_top_level(lines):
    """A cut index between two top-level declarations of a block, nearest its
    middle, or None."""
    depth, in_block, cuts = 0, False, []
    for i, ln in enumerate(lines):
        code, in_block = _code_only(ln, in_block)
        depth += code.count("{") - code.count("}")
        if depth == 0 and i + 1 < len(lines) and code.strip().endswith(("}", "};")):
            cuts.append(i + 1)
    if not cuts:
        return None
    mid = len(lines) / 2
    return min(cuts, key=lambda c: (abs(c - mid), c))


def _host_text(hw, rng, plant_lines):
    """A fresh host file: invented functions, the planted lines at top level,
    invented functions. Returns (text, first line, last line of the plant)."""
    out = ["", "#include <algorithm>", ""]
    for _ in range(rng.randint(1, 2)):
        out += hw.cpp_function() + [""]
    body = sscalib.dedent(plant_lines)
    while body and not body[0].strip():
        body.pop(0)
    while body and not body[-1].strip():
        body.pop()
    a = len(out) + 1
    out += body
    b = len(out)
    out += [""]
    for _ in range(rng.randint(1, 2)):
        out += hw.cpp_function() + [""]
    return "\n".join(out) + "\n", a, b


def draw_plant(corpus, rng, hw, tf, kind, excluded, used, tag):
    """A planted copy of one whole description block (R-103 transformation
    'kind'), in one fresh host file, or two for 'T3-split-files' (cut between
    two top-level declarations of the block); verified as an L-TOK candidate
    by the scanner. Returns the plant record or None."""
    p = corpus.params
    lo, hi = PLANT_TOKENS
    need = 4 * p.t if kind == "T3-split-files" else lo
    pool = [n for n in sorted(corpus.blocks)
            if need <= corpus.block_tokens(n) <= hi and sstok_lang(corpus.blocks[n][0]) == "cpp"]
    for _ in range(60):
        n = rng.choice(pool)
        rel, a, b = corpus.blocks[n]
        if (rel, a, b) in excluded or (rel, a, b) in used:
            continue
        lines = corpus.text(rel).split("\n")[a - 1:b]
        if kind == "T3-split-files":
            cut = _split_at_top_level(lines)
            if cut is None:
                continue
            halves = [lines[:cut], lines[cut:]]
            if any(len(recount.lex_cpp("\n".join(h))[0]) < 2 * p.t for h in halves):
                continue
        else:
            halves = [tf.apply(kind, "\n".join(lines), rel, "cpp").split("\n")]
        files, pieces = {}, []
        for k, h in enumerate(halves):
            text, fa, fb = _host_text(hw, rng, h)
            path = f"host/{tag}-{k}.cpp"
            files[path] = text.encode("utf-8")
            pieces.append({"path": path, "lines": [fa, fb], "part": k})
        if not ssblind.detect(corpus, files, pieces, "L-TOK"):
            continue
        used.add((rel, a, b))
        return {"id": tag, "kind": kind, "lane": "L-TOK", "source": rel, "source_lines": [a, b], "description": n,
                "size": corpus.block_tokens(n), "files": files, "pieces": pieces}
    return None


def sstok_lang(path):
    return "cpp" if path.endswith((".cpp", ".h", ".hpp", ".cc")) else "other"


def _control_files(record, sets):
    """{path: (data, set key, own description)} of the control files with
    L-TOK candidates in the calibration record (its first seed), as the
    calibration subject names them ('negative/<set>/<file>')."""
    out = {}
    for c in record["control_candidates_by_location"]:
        if c["lane"] != "L-TOK" or 1 not in c["seeds"]:
            continue
        key, rel = c["path"].split("/")[1], c["path"].split("/", 2)[2]
        with open(os.path.join(CAL, sets[key], rel), "rb") as f:
            out[c["path"]] = (f.read(), key, ssblind._control_description(c["path"]))
    return dict(sorted(out.items()))


# ---------------------------------------------------------------- matched lines and the corpus side
def _squash(line):
    return " ".join(line.split())


def matched_corpus_lines(corpus, ours, far_fi, far_text):
    """The corpus lines shown as matched, the same way for every item, never
    empty: lines covered by k-grams shared with our region (L-TOK); failing
    that, lines identical to one of ours after whitespace is collapsed
    (copied comments, strings and line runs); failing that, lines sharing at
    least two identifiers with our region; failing that, the lines of the
    longest run of normalised tokens shared with our region."""
    marked = ssblind.kgram_lines(corpus, ["\n".join(ours)], far_fi)
    if marked:
        return marked
    mine = {_squash(ln) for ln in ours if len(_squash(ln)) > 3}
    marked = {n for n, ln in enumerate(far_text, 1) if _squash(ln) in mine}
    if marked:
        return marked
    words = set(re.findall(r"[A-Za-z_][A-Za-z0-9_]{3,}", "\n".join(ours)))
    marked = {n for n, ln in enumerate(far_text, 1)
              if len(words & set(re.findall(r"[A-Za-z_][A-Za-z0-9_]{3,}", ln))) >= 2}
    if marked:
        return marked
    return set(ssblind08._longest_run_lines(["\n".join(ours)], far_fi.lx.tokens if far_fi.lx else []))


def _main_cluster(marked, gap=6):
    lines = sorted(marked)
    clusters, cur = [], [lines[0]]
    for n in lines[1:]:
        if n - cur[-1] > gap:
            clusters.append(cur)
            cur = [n]
        else:
            cur.append(n)
    clusters.append(cur)
    best = max(clusters, key=lambda c: (len(c), -c[0]))
    return best[0], best[-1]


CORPUS_WINDOW_MAX = 160


def corpus_window(text, marked, lang="cpp"):
    """The corpus side shown: the enclosing function or block of the main
    cluster of matched lines (R-140 item 2: no more foreign code than the
    matched region with its enclosing function or block)."""
    lines = text.split("\n")
    a0, b0 = _main_cluster(marked)
    a, b = enclosing_unit(text, a0, b0, lang)
    if b - a + 1 > CORPUS_WINDOW_MAX:
        a, b = max(1, a0 - 2), min(len(lines), b0 + 2)
    if b - a + 1 > CORPUS_WINDOW_MAX:
        b = a + CORPUS_WINDOW_MAX - 1
    return a, b


def shares_comment_line(ours_text, far_text):
    """Whether a comment line of our region is identical, after whitespace is
    collapsed, to a comment line of the corpus file (a mechanical sign that
    CT-4 (a) may apply; used only to choose fixture items)."""
    def comments(text):
        return {_squash(ln.strip()[2:]) for ln in text.split("\n")
                if ln.strip().startswith("//") and len(_squash(ln.strip()[2:])) > 12}
    return bool(comments(ours_text) & comments(far_text))


# ---------------------------------------------------------------- items
def _lines_of(data, a, b):
    return data.decode("utf-8").split("\n")[a - 1:b]


def _desc_block(corpus, n):
    body, refs = ssblind08._desc_text(corpus, n, None)
    out = ["> " + body, ""]
    for r, text in refs:
        out += [f"Entry {r} (description ID DESC-{r:02d}), referred to above:", "", "> " + text, ""]
    return out


def region_of(c, fi):
    """The tooling's region of a candidate: for a token region the line and
    column of its first and last token, otherwise its lines."""
    toks = fi.lx.tokens if fi.lx is not None else []
    if c.tok_first is not None and toks:
        a, b = toks[c.tok_first], toks[c.tok_last]
        return {"first": [a.line, a.col], "last": [b.line, b.col], "first_token": a.text, "last_token": b.text}
    return {"first": c.first, "last": c.last}


def render_item(corpus, qid, c, rec, subject, info):
    """The review packet of one item (R-140 item 3, at calibration): the
    report fields, the region down to the token, both descriptions with
    their IDs, our side's enclosing function or block with the region
    marked, and each corpus side's enclosing function or block with its
    matched lines marked."""
    t = corpus.params.t
    reg = info["region"]
    text = subject.files[c.path].decode("utf-8")
    lines = text.split("\n")
    if isinstance(reg["first"], list):
        where = (f"line {reg['first'][0]} column {reg['first'][1]} to line {reg['last'][0]} column "
                 f"{reg['last'][1]} (first token `{reg['first_token']}`, last token `{reg['last_token']}`)")
    else:
        where = f"line {reg['first']} to line {reg['last']} (whole lines)"
    out = [f"# Item {qid}", "",
           f"- Lane: {c.lane}",
           f"- Our file and lines: {c.path}, {c.first}-{c.last}",
           f"- Region, our side: {where}",
           f"- Size: {rec['size']} {rec['size_unit']}; similarity {rec['similarity_pct']} %",
           f"- Span, our side (normalised tokens, measured by the tooling): {c.span}",
           f"- Longest type-1 stretch (tokens, measured by the tooling): {c.type1}",
           f"- Type-1 stretch of at least t ({t} tokens): {'yes' if (c.type1 or 0) >= t else 'no'}",
           f"- Our side's description ID: DESC-{info['ours']:02d}; corpus side's description ID: "
           f"DESC-{info['theirs']:02d}", ""]
    out += [f"## Our side's job (DESC-{info['ours']:02d}; the quoted text of CT-5 and the CT-3 counting rules, "
            "ours for CT-5A)", ""] + _desc_block(corpus, info["ours"])
    out += [f"## Corpus side's job (DESC-{info['theirs']:02d}; the corpus side's description for CT-5A)", ""]
    out += _desc_block(corpus, info["theirs"])
    a, b = info["our_unit"]
    partial = info["partial_lines"]
    out += [f"## Our side: the enclosing function or block, lines {a}-{b} (region lines marked *; a line marked ~ "
            "is in the region only from or up to the token named above)", "", "```cpp"]
    for n in range(a, b + 1):
        mark = " ~ " if n in partial else (" * " if c.first <= n <= c.last else "   ")
        out.append(f"{n:4d}{mark}{lines[n - 1].rstrip()}")
    out += ["```", ""]
    sides = info["corpus_sides"]
    for k, side in enumerate(sides, 1):
        ftext = corpus.text(side["path"]).split("\n")
        wa, wb = side["window"]
        marked = set(side["marked"])
        out += [f"## Corpus side {k} of {len(sides)}: the enclosing function or block, lines {wa}-{wb} "
                "(matched lines marked *)", ""]
        outside = sum(1 for m in marked if not wa <= m <= wb)
        if outside:
            out += [f"{outside} further matched line{'s' if outside > 1 else ''} of this corpus file lie outside "
                    "this function or block and are not shown.", ""]
        out += ["```cpp"]
        out += [f"{n:4d}{' * ' if n in marked else '   '}{ftext[n - 1].rstrip()}" for n in range(wa, wb + 1)]
        out += ["```", ""]
    return "\n".join(out)


def item_info(corpus, c, rec, subject, fi, ours_desc):
    """Everything render_item and the key need about a candidate, or None
    when the corpus side's description cannot be found."""
    text = subject.files[c.path].decode("utf-8")
    reg = region_of(c, fi)
    lang = "python" if c.path.endswith(".py") else "cpp"
    unit = enclosing_unit(text, c.first, c.last, lang)
    lines = text.split("\n")
    partial = set()
    if isinstance(reg["first"], list):
        fl, fc = reg["first"]
        if lines[fl - 1][:fc - 1].strip():
            partial.add(fl)
        ll, lc = reg["last"]
        rest = lines[ll - 1][lc - 1 + len(reg["last_token"]):].strip()
        if rest and not rest.startswith("//"):
            partial.add(ll)
    ours = _lines_of(subject.files[c.path], c.first, c.last)
    sides, best = [], (0, None)
    shares = False
    for cf in rec["corpus_files"]:
        rel = cf["path"]
        ftext = corpus.text(rel)
        marked = matched_corpus_lines(corpus, ours, corpus.file_info(rel), ftext.split("\n"))
        window = corpus_window(ftext, marked) if marked else (1, min(40, len(ftext.split("\n"))))
        sides.append({"path": rel, "marked": sorted(marked), "window": list(window)})
        shares = shares or shares_comment_line("\n".join(ours), ftext)
        for n, (r, a, b) in sorted(corpus.blocks.items()):
            if r == rel:
                inside = sum(1 for m in marked if a <= m <= b)
                if inside > best[0]:
                    best = (inside, n)
    if best[1] is None or ours_desc is None:
        return None
    return {"region": reg, "our_unit": list(unit), "partial_lines": sorted(partial), "corpus_sides": sides,
            "ours": ours_desc, "theirs": best[1], "shares_comment_line": shares}


def answers_template(qids):
    return {"package": "rehearsal", "rules": SPEC, "reference_set": REF_ID,
            "how": "one entry per item; leave nothing out; see OPERATOR.md section 3",
            "answers": [{"id": q, "class": None, "decisive_test": None, "unsure_tests": [], "ct3_count": None,
                         "ct3_by_kind": {k: None for k in "abcdefg"}, "exclusions": [],
                         "class_with_all_features": None, "ct5_needs_exclusion": None, "description_id": None, "reason_code": None}
                        for q in qids]}


# ---------------------------------------------------------------- independent measurement check (R-137 Rules)
def lcs_run(a, b):
    """Longest run of consecutive equal items of a and b (kept for the
    tests of T-M01-04r; the check itself uses recount.longest_run)."""
    return recount.longest_run(a, b)


def check_measurements(items, packets, subject, truth_of):
    """For every candidate: the span and the longest type-1 stretch
    recounted by recount.py (its own lexer and longest-run routine, no code
    of the scanner) from our file, the region as the packet states it and
    the matched corpus files; and, for every type-1 plant wholly inside a
    candidate, that the tooling's stretch is at least the plant's own token
    count (counted by recount.py too)."""
    rows = []
    for e in items:
        packet = packets[e["id"]]
        region = recount.region_of_packet(packet)
        text = subject.files[e["path"]].decode("utf-8")
        corpus = [(p, _read(os.path.join(CAL, p))) for p in e["corpus_files"]]
        r = recount.recount(e["path"], text, e["lane"], region, corpus)
        row = {"id": e["id"], "lane": e["lane"], "lines": e["lines"], "region": region,
               "span_tooling": e["span_tokens"], "span_recounted": r["span"],
               "type1_tooling": e["longest_type1_tokens"], "type1_recomputed": r["type1"],
               "agree": e["span_tokens"] == r["span"] and e["longest_type1_tokens"] == r["type1"]}
        plant = truth_of(e)
        if plant and plant["kind"] in sscalib.T1 and len(plant["pieces"]) == 1 and e["lane"] == "L-TOK":
            a, b = plant["pieces"][0]["lines"]
            own = recount.region_tokens(recount.lex(e["path"], text)[0], {"first": a, "last": b})
            inside = e["lines"][0] <= a and b <= e["lines"][1]
            row["type1_plant_tokens"] = len(own)
            row["type1_plant_wholly_inside"] = inside
            if inside:
                row["agree"] = row["agree"] and e["longest_type1_tokens"] >= len(own)
        rows.append(row)
    return {"rule": "R-137 Rules, R-138: the span and the longest type-1 stretch are measured by the tooling; this "
                    "check recounts both with recount.py, which has its own lexer and longest-run routine and "
                    "imports nothing from the scanner, from our file, the region as the packet states it (down "
                    "to the token) and the matched corpus files; for type-1 plants wholly inside a candidate "
                    "the stretch must be at least the plant's tokens",
            "independent_of_the_scanner": True, "candidates": len(rows), "agree": sum(r["agree"] for r in rows),
            "all_agree": all(r["agree"] for r in rows), "rows": rows}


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


# ---------------------------------------------------------------- build
def _subject_of(files):
    snap = hashlib.sha256()
    for p in sorted(files):
        snap.update(p.encode() + b"\0" + hashlib.sha256(files[p]).digest())
    return ssrun.Subject(files, snap.hexdigest())


def draw_subject(corpus, rng, excluded, controls_available):
    """One draw of the rehearsal subject: plants (SUBJECT_KINDS, then
    MIXED_KINDS mixed in) and control files (SUBJECT_CONTROLS, then
    MIXED_CONTROLS mixed in). Returns (plants, hosts, controls, mixed
    controls)."""
    hw = ssblind.NeutralHostWriter(rng)
    tf = ssblind.NeutralTransformer(rng, hw)
    plants, used = [], set()
    for k, kind in enumerate(SUBJECT_KINDS + MIXED_KINDS):
        pl = draw_plant(corpus, rng, hw, tf, kind, excluded, used, f"P{k + 1:02d}")
        if pl is None:
            raise RuntimeError(f"cannot draw a detected plant of {kind}")
        pl["mixed_in"] = k >= len(SUBJECT_KINDS)
        plants.append(pl)
    picked = rng.sample(sorted(controls_available), SUBJECT_CONTROLS + MIXED_CONTROLS)
    return plants, picked[:SUBJECT_CONTROLS], picked[SUBJECT_CONTROLS:]


def build(seed=DEFAULT_SEED):
    """Returns ({package path: text}, {key-dir path: bytes or text}, summary)."""
    params = E.Params()
    corpus = ssblind.Corpus(CAL, params)
    manifest, hasher, commons, ix = corpus.manifest, corpus.hasher, corpus.commons, corpus.ix
    recorded = ix.item_digests()
    rng = random.Random(f"dryrun-{seed}")
    excluded = earlier_l_tok_fragments(manifest, hasher, commons, params)
    with open(os.path.join(CAL, "records", CALIBRATION + ".json"), encoding="utf-8") as f:
        record = json.load(f)
    sets = sscalib.control_sets(CAL, manifest)
    controls_available = _control_files(record, sets)
    pool = os.path.join(CAL, manifest["canary_pool"])
    for attempt in range(1, DRAW_ATTEMPTS + 1):
        plants, ctl, mixed_ctl = draw_subject(corpus, rng, excluded, controls_available)
        built = _scan_draw(corpus, rng, seed, plants, ctl, mixed_ctl, controls_available, pool, recorded, record)
        if built is not None:
            break
    else:
        raise RuntimeError("no draw gave every item both descriptions")
    rr, subject, cands, cand_rec, infos, origin_of, neutral, presented = built
    split, split_parts = sscalib.split_canary(ix, hasher, commons, subject, pool, seed)
    qorder = list(range(len(cands)))
    rng.shuffle(qorder)
    qid_of = {i: f"Q-{n:03d}" for n, i in enumerate(qorder, 1)}
    pkg, key_items, packets = {}, [], {}
    for i, c in enumerate(cands):
        qid = qid_of[i]
        packets[qid] = render_item(corpus, qid, c, cand_rec[i], subject, infos[i])
        pkg[f"operator/items/{qid}.md"] = packets[qid]
        o = origin_of[i]
        key_items.append({"id": qid, "origin": o["origin"], "mixed_in": o["mixed_in"], "lane": c.lane,
                          "path": c.path, "lines": [c.first, c.last], "region": infos[i]["region"],
                          "our_unit": infos[i]["our_unit"], "span_tokens": c.span, "longest_type1_tokens": c.type1,
                          "type1_at_least_t": (c.type1 or 0) >= params.t, "plant": o.get("plant"),
                          "control": o.get("control"), "our_description": infos[i]["ours"],
                          "corpus_description": infos[i]["theirs"],
                          "shares_comment_line": infos[i]["shares_comment_line"],
                          "corpus_files": [cf["path"] for cf in cand_rec[i]["corpus_files"]]})
    key_items.sort(key=lambda e: e["id"])
    plants_in = [{k: v for k, v in pl.items() if k != "files"} for pl in plants]
    for pl in plants_in:
        pl["pieces"] = [dict(p, path=neutral[("plant", pl["id"], p["path"])]) for p in pl["pieces"]]

    def truth_of(e):
        for pl in plants_in:
            for p in pl["pieces"]:
                if p["path"] == e["path"] and e["lines"][0] <= p["lines"][1] and e["lines"][1] >= p["lines"][0]:
                    return pl
        return None

    measurements = check_measurements(key_items, packets, subject, truth_of)
    r143 = check_r143(params, hasher, manifest)
    manifest_sha = hashlib.sha256(json.dumps(manifest, sort_keys=True).encode()).hexdigest()
    rr.calibration = {"version": CALIBRATION, "date": record["date"], "result": "provisional"}
    report = ssreport.build_report(rr, ix, subject, run_id="S-20261230-900", gate="M01", commit="0" * 40,
                                   corpus_version=manifest["corpus_version"], manifest_sha256=manifest_sha)
    report_text = ssreport.dumps(report)
    report_errors = ssreport.validate_text(report_text, subject.line_counts(), manifest["projects"],
                                           expected=ssreport.expected_values(subject, params, manifest_sha,
                                                                             ix.filter_version))
    designated = designate(rng, key_items)
    key = {"kit": KIT, "kit_version": KIT_VERSION, "seed": seed, "plant_seed": REHEARSAL_PLANT_BASE + seed,
           "calibration": CALIBRATION, "rules": SPEC, "reference_set": REF_ID, "draw_attempts": attempt,
           "ledger_ids": ledger_ids(seed),
           "fresh_plants": {"rule": "R-144: no L-TOK fragment of the calibration records' draws (space 1 seeds "
                                    "1 to 8, space 2 seeds 1 to 16) is drawn again",
                            "excluded_fragments": len(excluded),
                            "repeats": sum((pl["source"], pl["source_lines"][0], pl["source_lines"][1]) in excluded
                                           for pl in plants_in),
                            "note": "[confirm] the blind sets' own plants (BS-001 to BS-003) are drawn by the "
                                    "blind-set builder from their sealed seeds and are not excluded here"},
           "presented_under_another_description": presented,
           "subject_files": {neutral[k]: {"from": (k[2] if k[0] == "control" else f"plant {k[1]} part"),
                                          "role": v} for k, v in sorted(_roles(plants, ctl, mixed_ctl).items())},
           "plants": plants_in, "items": key_items, "designated": designated,
           "re_presented_earlier_decisions": {"rule": "R-139 item 2 (b)", "count": 0,
                                              "note": "a first rehearsal has no earlier F0 or F1 decision"}}
    key_text = dumps(key)
    key_sha = sha256_bytes(key_text.encode("utf-8"))
    qids = [e["id"] for e in key_items]
    checks = {"canary": rr.canary, "split_canary": split, "split_canary_parts": split_parts,
              "index_check": rr.index_check, "self_recall": rr.self_recall,
              "run_errors": rr.errors, "report_validation_errors": report_errors,
              "measurements": measurements, "r143": r143}
    pkg["operator/ANSWERS-TEMPLATE.json"] = dumps(answers_template(qids))
    pkg["operator/OPERATOR.md"] = _read(OPERATOR_SHEET)
    pkg["operator/README.md"] = ("# Rehearsal triage queue\n\nClassify every item in `items/` by SPEC-906 "
                                 f"v0.10 R-137 with reference set {REF_ID}, recording the evidence of R-138, and "
                                 "fill `ANSWERS-TEMPLATE.json`. Read `OPERATOR.md` (a copy of "
                                 "tools/simscan-dryrun/OPERATOR.md) sections 1 to 4 first. This is a rehearsal "
                                 f"on invented calibration material. Your ledger ID: {ledger_ids(seed)['operator']}.\n")
    pkg["SEALED.md"] = (f"# Rehearsal key (sealed)\n\n- Kit: {KIT} {KIT_VERSION}, seed {seed}\n"
                        f"- Key SHA-256: `{key_sha}`\n- Items: {len(qids)}\n"
                        "- Commit this file before the operator starts (R-139 item 1); open the key only after "
                        "every item is classified and recorded.\n")
    pkg["checks/automated.json"] = dumps(checks)
    pkg["report/report.json"] = report_text
    pkg["records/BLANK-RECORDS.md"] = blank_records_index()
    keydir = {"key.json": key_text, "candidates.json": dumps(cand_rec)}
    for p, data in subject.files.items():
        keydir[f"subject/{p}"] = data
    summary = {"items": len(qids), "key_sha256": key_sha, "canary": rr.canary, "split_canary": split,
               "measurements_agree": measurements["all_agree"], "r143_enforced": r143["enforced"],
               "report_valid": not report_errors, "run_errors": rr.errors}
    return pkg, keydir, summary


def _roles(plants, ctl, mixed_ctl):
    out = {}
    for pl in plants:
        for p in pl["pieces"]:
            out[("plant", pl["id"], p["path"])] = "mixed-in plant host" if pl["mixed_in"] else "host"
    for p in ctl:
        out[("control", None, p)] = "control"
    for p in mixed_ctl:
        out[("control", None, p)] = "mixed-in control"
    return out


def _scan_draw(corpus, rng, seed, plants, ctl, mixed_ctl, controls_available, pool, recorded, record):
    """Scans one draw; returns None when an item would lack a description."""
    params = corpus.params
    roles = _roles(plants, ctl, mixed_ctl)
    order = sorted(roles, key=lambda k: (k[0], k[1] or "", k[2]))
    rng.shuffle(order)
    neutral = {k: f"src/m{n:02d}.cpp" for n, k in enumerate(order, 1)}
    files = {}
    for k in order:
        if k[0] == "plant":
            pl = next(x for x in plants if x["id"] == k[1])
            files[neutral[k]] = pl["files"][k[2]]
        else:
            files[neutral[k]] = _neutral(controls_available[k[2]][0])
    subject = _subject_of(files)
    # our side's job (R-139 item 1, as BS-002 and BS-003 assign it): a control
    # under the description it was written from; a planted copy under the
    # description of the function it copies, except that the same share of
    # planted copies as of controls whose two descriptions differ is
    # presented under the description of a neighbouring function.
    rr = ssrun.run_scan(corpus.ix, corpus.hasher, corpus.commons, subject, recorded, canary_pool=pool,
                        canary_seed=seed, self_recall_seed=seed, check_calibration=False)
    cands = sorted(rr.candidates, key=lambda c: c.key())
    cand_rec = ssrun.candidates_record(rr, corpus.ix)
    piece_of = {}
    for pl in plants:
        for p in pl["pieces"]:
            piece_of[neutral[("plant", pl["id"], p["path"])]] = (pl, p)
    ctl_of = {neutral[("control", None, p)]: (p, role) for (kind, _, p), role in roles.items() if kind == "control"}
    origin_of, infos, ctl_differ, ctl_total = [], [], 0, 0
    for i, c in enumerate(cands):
        if c.path in piece_of:
            pl, p = piece_of[c.path]
            hit = c.first <= p["lines"][1] and c.last >= p["lines"][0]
            o = ({"origin": "planted-copy", "mixed_in": pl["mixed_in"], "plant": {"id": pl["id"], "kind": pl["kind"],
                                                                                   "size": pl["size"]},
                  "desc": pl["description"]} if hit else {"origin": "host-code", "mixed_in": False, "desc": None})
        elif c.path in ctl_of:
            src, role = ctl_of[c.path]
            o = {"origin": "negative-control", "mixed_in": role == "mixed-in control",
                 "control": controls_available[src][1], "desc": controls_available[src][2]}
        else:
            o = {"origin": "host-code", "mixed_in": False, "desc": None}
        fi = E.FileInfo(c.path, subject.files[c.path], params, corpus.hasher, corpus.commons)
        info = item_info(corpus, c, cand_rec[i], subject, fi, o["desc"])
        if info is None or o["desc"] not in corpus.descriptions or info["theirs"] not in corpus.descriptions:
            return None
        if o["origin"] == "negative-control":
            ctl_total += 1
            ctl_differ += info["ours"] != info["theirs"]
        origin_of.append(o)
        infos.append(info)
    # present the same share of planted copies under a neighbouring description
    plant_ids = sorted({o["plant"]["id"] for o in origin_of if o["origin"] == "planted-copy"})
    k = round(ctl_differ * len(plant_ids) / max(1, ctl_total))
    chosen = set(rng.sample(plant_ids, min(k, len(plant_ids))))
    presented = {}
    for pid in sorted(chosen):
        pl = next(x for x in plants if x["id"] == pid)
        presented[pid] = ssblind08._block_neighbour(corpus, pl["description"], rng)
    for o, info in zip(origin_of, infos):
        if o["origin"] == "planted-copy" and o["plant"]["id"] in presented:
            info["ours"] = presented[o["plant"]["id"]]
    return rr, subject, cands, cand_rec, infos, origin_of, {k: v for k, v in neutral.items()}, \
        {"count": len(chosen), "plants": sorted(chosen)}


def ledger_ids(seed):
    """Rehearsal ledger IDs issued by the kit (P15): the operator, and the
    reviewer, who also re-checks (R-147 item 4: the R-142 re-check is part
    of the review)."""
    tag = hashlib.sha256(f"dryrun-ledger-{seed}".encode()).hexdigest()[:8]
    return {"operator": f"REH-{tag}-OP", "reviewer": f"REH-{tag}-RV",
            "note": "rehearsal ledger IDs issued by the kit; a real gate uses the ENV-V ledger (R-123, R-124)"}


def designate(rng, items):
    """For each case that may need a fixture, the items it may use, in a
    seeded order; 'open' takes the first that fits the answers and is not
    already used by another case's fixture (so that no item carries two
    fixtures and no fixture contradicts another)."""
    def pool(pred):
        out = sorted(e["id"] for e in items if pred(e))
        rng.shuffle(out)
        return out
    real = lambda e: not e["mixed_in"]  # noqa: E731
    tokhash = lambda e: e["lane"] in ("L-TOK", "L-HASH")  # noqa: E731
    return {
        "01-dispute": pool(lambda e: real(e) and e["lane"] == "L-TOK"),
        "02-misclassified-mixed-in": pool(lambda e: e["mixed_in"] and e["origin"] == "planted-copy" and tokhash(e)),
        "03-type1-automatic-review": pool(lambda e: real(e) and e["type1_at_least_t"] and tokhash(e)),
        "05-disputed-exclusion": pool(lambda e: real(e) and e["lane"] == "L-TOK"),
        "06-citation-absent": pool(lambda e: real(e) and e["lane"] == "L-TOK"),
        "07-ct3-count-disagreement": pool(lambda e: real(e) and e["lane"] == "L-TOK"),
        # R-140 item 1 (g) on its own: no type-1 stretch of t (item 1 (e)) and
        # no comment line shared verbatim (a CT-4 (a) sign before CT-5)
        "08-review-140-1g": pool(lambda e: real(e) and tokhash(e) and not e["type1_at_least_t"]
                                 and not e["shares_comment_line"]),
        "09-unresolved-review": pool(lambda e: real(e) and e["lane"] == "L-TOK"),
        "12-r146-cycle": pool(lambda e: real(e) and e["lane"] == "L-TOK"),
    }


# ---------------------------------------------------------------- records
def dispute_record(review_id, qid, triggers, raised_by, ground, ledger):
    """The dispute entry of R-140 item 5 (no free text, no foreign content).
    'ground' is a ground of R-140 item 1 (b) or (c), or a referral code of
    the kit (REFERRALS) for every other trigger."""
    return {"review_id": review_id, "finding": qid, "triggers": triggers, "raised_by": raised_by, "ground": ground,
            "requirement_ids": [], "date_raised": None, "reviewer_ledger_id": ledger["reviewer"],
            "reviewer_blind_class": None, "reviewer_final_class": None, "reviewer_ct3_count": None,
            "reviewer_ct3_by_kind": {k: None for k in "abcdefg"}, "operator_class": None,
            "operator_ledger_id": ledger["operator"], "outcome_class": None, "decider": None,
            "decider_vocabulary": list(DECIDERS), "owner_class": None, "owner_reason_code": None, "date_resolved": None,
            "reviewer_unsure": None, "provisional_alternative_classes": [], "exclusion_changed_eligibility": None,
            "reference_set": REF_ID, "evidence_records": {"operator": "VE log", "reviewer": "VE log"}}


def blank_records_index():
    lines = ["# Blank records of the rehearsal", "",
             "'open' writes `reviews.json` (one review record per item to be reviewed, listing every trigger that "
             "applies to it) and one folder per case, each with CASE.md (what to do) and record.json (the record "
             "to complete). Fields left null are filled by the person or session named in CASE.md. Fixtures are "
             "kept in their own `fixture` fields, labelled `rehearsal-injected`; the real answers stay in their "
             "own fields; a fixture is not a classification and is never cited as a result. 'tally' checks the "
             "completed records and recomputes GATE-STATE.json from the work recorded as done.", "",
             "| Case | Rule | What it rehearses |", "|---|---|---|"]
    lines += [f"| {c} | {r} | {w} |" for c, r, w in CASES]
    lines += ["", "Decider values (R-140 item 4): " + ", ".join(f"`{d}`" for d in DECIDERS) + ".",
              "Grounds (R-140 item 1 (b), (c)): " + ", ".join(f"`{g}`" for g in GROUNDS) + ".",
              "Referral codes of the kit (every other trigger): "
              + ", ".join(f"`{v}`" for _, v in sorted(REFERRALS.items())) + "."]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------- recheck (R-142)
def f0_population(classes, items_by_id):
    """Every L-TOK and L-HASH item classed F0 (mixed-in items included: the
    re-checker cannot tell them apart, R-139 item 2)."""
    return sorted(q for q, c in classes.items()
                  if c == "F0" and items_by_id.get(q, {}).get("lane") in ("L-TOK", "L-HASH"))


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


def _material(n, m):
    """R-140 items 3 and 4 as the case states it: two CT-3 counts differ
    materially when they fall on different sides of a threshold (0 | 1 for
    CT-5, CT-5A and CT-4 (b); 2 | 3 for CT-4 (c))."""
    if n is None or m is None:
        return None
    return (n >= 1) != (m >= 1) or (n >= 3) != (m >= 3)


def _crossing_count(n):
    """A count on the other side of the nearest threshold from n."""
    if n is None:
        return 3
    if n >= 3:
        return 2
    if n >= 1:
        return 3
    return 1


def open_cases(pkg_dir, key_dir, answers, seed=DEFAULT_SEED):
    """Returns ({relative path: text} of reviews.json, every case folder and
    GATE-STATE.json, and the gate state)."""
    key_text = _read(os.path.join(key_dir, "key.json"))
    key = json.loads(key_text)
    sealed = _read(os.path.join(pkg_dir, "SEALED.md"))
    key_ok = f"`{sha256_bytes(key_text.encode('utf-8'))}`" in sealed
    with open(os.path.join(pkg_dir, "checks", "automated.json"), encoding="utf-8") as f:
        checks = json.load(f)
    items = {e["id"]: e for e in key["items"]}
    ans = _answers_by_id(answers)
    citable = citable_items()
    params = E.Params()
    ledger = key["ledger_ids"]
    des = key["designated"]
    out, fixtures, used = {}, [], set()
    operator_class = {q: (ans.get(q) or {}).get("class") for q in items}
    effective = dict(operator_class)  # operator's classes with the fixtures applied
    unclassified = sorted(q for q in items if operator_class[q] not in CLASSES)

    def fixture(case, qid, field, value):
        f = {"case": case, "item": qid, "field": field, "value": value, "label": FIXTURE}
        fixtures.append(f)
        used.add(qid)
        return f

    def first_free(case, pred=lambda q: True):
        for q in des.get(case) or []:
            if q not in used and pred(q):
                return q
        for q in des.get(case) or []:
            if pred(q):
                return q
        return None

    def ans_of(q):
        return ans.get(q) or {}

    # ---- fixtures and natural cases, in an order that keeps them consistent
    case_item, case_fx = {}, {}
    # 01: R-140 item 1 (a) natural; otherwise (b): the owner contests
    natural = sorted(q for q in items if operator_class[q] == "unsure" and not items[q]["mixed_in"])
    if natural:
        case_item["01-dispute"], case_fx["01-dispute"] = natural[0], None
    else:
        q = first_free("01-dispute")
        case_item["01-dispute"] = q
        case_fx["01-dispute"] = fixture("01-dispute", q, "dispute raised",
                                        {"raised_by": "owner", "trigger": "R-140 item 1 (b)", "ground": "other-evidence"})
    # 02: a mixed-in planted copy classed F0 or F1
    mixed = [e for e in key["items"] if e["mixed_in"]]
    wrong = sorted(e["id"] for e in mixed if e["origin"] == "planted-copy" and operator_class[e["id"]] in ("F0", "F1"))
    if wrong:
        case_item["02-misclassified-mixed-in"], case_fx["02-misclassified-mixed-in"] = wrong[0], None
    else:
        q = first_free("02-misclassified-mixed-in")
        case_item["02-misclassified-mixed-in"] = q
        case_fx["02-misclassified-mixed-in"] = fixture("02-misclassified-mixed-in", q, "class", "F0")
        effective[q] = "F0"
    # 03: a type-1 stretch of at least t proposed F0 or F1
    natural = sorted(q for q in items if items[q]["type1_at_least_t"] and effective[q] in ("F0", "F1")
                     and not items[q]["mixed_in"])
    if natural:
        case_item["03-type1-automatic-review"], case_fx["03-type1-automatic-review"] = natural[0], None
    else:
        q = first_free("03-type1-automatic-review")
        case_item["03-type1-automatic-review"] = q
        case_fx["03-type1-automatic-review"] = fixture("03-type1-automatic-review", q, "class", "F0") if q else None
        if q:
            effective[q] = "F0"
    # 08: F0 through CT-5 only because X2 or X3 removed the last choice
    natural = sorted(q for q in items if effective[q] == "F0" and ans_of(q).get("ct5_needs_exclusion") in ("X2", "X3")
                     and items[q]["lane"] in ("L-TOK", "L-HASH") and q not in used)
    g_which = {}
    if natural:
        q = natural[0]
        case_item["08-review-140-1g"], case_fx["08-review-140-1g"] = q, None
        g_which[q] = ans_of(q)["ct5_needs_exclusion"]
    else:
        q = first_free("08-review-140-1g")
        case_item["08-review-140-1g"] = q
        case_fx["08-review-140-1g"] = fixture("08-review-140-1g", q, "answer",
                                              {"class": "F0", "decisive_test": "CT-5", "ct5_needs_exclusion": "X2"})
        effective[q] = "F0"
        g_which[q] = "X2"
    # 05: a disputed exclusion
    with_excl = sorted(q for q in items if ans_of(q).get("exclusions") and not items[q]["mixed_in"])
    with_excl_low = [q for q in with_excl if effective[q] in ("F0", "F1", "F2")]
    if with_excl_low or with_excl:
        q = (with_excl_low or with_excl)[0]
        case_item["05-disputed-exclusion"], case_fx["05-disputed-exclusion"] = q, None
        excl = ans_of(q)["exclusions"][0]
    else:
        q = first_free("05-disputed-exclusion")
        case_item["05-disputed-exclusion"] = q
        excl = {"type": "X2", "citation": "REF-002/E03-D1", "feature": "kind (d) order"}
        case_fx["05-disputed-exclusion"] = fixture("05-disputed-exclusion", q, "exclusion", excl)
    q5 = case_item["05-disputed-exclusion"]
    # the direction of the dispute: a reviewer contends the class is too low
    # because the exclusion should not stand; against an F3 (already the most
    # serious class) only the implementer's ground can be material: the
    # exclusion is proposed as required by the specification or a standard
    top = effective[q5] == "F3"
    excl_dispute = {"raised_by": "implementer" if top else "reviewer",
                    "ground": "required-by-spec-or-standard" if top else "class-too-low",
                    "direction": ("an exclusion proposed against the operator's count" if top
                                  else "the operator's exclusion contested as too wide")}
    # 06: a citation absent from REF-002; the feature is counted
    absent = sorted((q, e) for q in items for e in (ans_of(q).get("exclusions") or [])
                    if e.get("type") in ("X2", "X3") and not citation_supported(e.get("citation"), citable)
                    and not items[q]["mixed_in"])
    if absent:
        q6, excl6 = absent[0]
        case_item["06-citation-absent"], case_fx["06-citation-absent"] = q6, None
        before = ans_of(q6).get("ct3_count")
        after_rule = "recomputed by the reviewer with the feature counted"
    else:
        # an item whose count would cross a threshold when one more feature is counted
        q6 = (first_free("06-citation-absent", lambda q: ans_of(q).get("ct3_count") in (0, 2))
              or first_free("06-citation-absent"))
        excl6 = {"type": "X3", "citation": "a public textbook not held in REF-002",
                 "feature": "kind (d) order of two statements"}
        case_item["06-citation-absent"] = q6
        case_fx["06-citation-absent"] = fixture(
            "06-citation-absent", q6, "exclusion",
            dict(excl6, note="the operator is taken to have excluded this feature, so it is not in the operator's "
                             "count; the rule counts it, adding 1"))
        before = ans_of(q6).get("ct3_count")
        after_rule = "operator count + 1 (the excluded feature counted)"
    # 07: a material CT-3 count disagreement
    q7 = first_free("07-ct3-count-disagreement")
    used.add(q7)
    op7 = ans_of(q7).get("ct3_count")
    # 09: an unresolved review
    q9 = first_free("09-unresolved-review")
    used.add(q9)
    # Use original answers for the comparison, never a fixture replacement.
    import gate_rules
    convergence = set()
    for q in items:
        answer = ans_of(q)
        oc = [entry["type"] for entry in answer.get("exclusions", [])
              if entry.get("type", "").startswith("OC-")]
        reasons = gate_rules.referrals(dict(answer, oc_exclusions=oc), "0.9")
        if "missing" in reasons or (oc and items[q]["type1_at_least_t"]):
            raise ValueError("incomplete or inapplicable ordinary convergence exclusion")
        if "l" in reasons:
            convergence.add(q)
    # 12: the R-146 cycle (open flags of the effective state)
    pending_auto = set(convergence)
    for q in items:
        e = items[q]
        if effective[q] in ("F0", "F1") and e["type1_at_least_t"]:
            pending_auto.add(q)
        if q in g_which:
            pending_auto.add(q)
    flags = sorted(q for q in items if not items[q]["mixed_in"]
                   and (effective[q] in ("F2", "F3", "unsure") or q in pending_auto
                        or (case_fx["01-dispute"] is None and q == case_item["01-dispute"])))
    fx12 = None
    q12 = next((q for q in des.get("12-r146-cycle") or [] if q in flags and q not in used), None) or \
        next((q for q in des.get("12-r146-cycle") or [] if q in flags), None)
    if q12 is None:
        q12 = first_free("12-r146-cycle")
        fx12 = fixture("12-r146-cycle", q12, "class", "F2")
        effective[q12] = "F2"
        flags = sorted(set(flags) | {q12})
    # ---- one review per item, every trigger listed (R-147 item 4: not twice)
    triggers = {}

    def add(q, code, why):
        if q:
            triggers.setdefault(q, []).append({"trigger": code, "why": why})

    for q in items:
        e = items[q]
        c = effective[q]
        if c == "unsure":
            add(q, "R-140 item 1 (a)", "operator answered unsure")
        if c in ("F0", "F1") and e["type1_at_least_t"]:
            add(q, "R-140 item 1 (e)", "type-1 stretch of at least t proposed F0 or F1")
        if q in g_which:
            add(q, "R-140 item 1 (g)", f"F0 through CT-5 only because {g_which[q]} removed the last choice")
        if q in convergence:
            add(q, "R-140 item 1 (l)", "ordinary convergence lowered the class")
        if not e["mixed_in"] and (c in ("F2", "F3") or q in flags):
            add(q, "R-140 item 1 (m)", "open flag (R-146)")
        if not e["mixed_in"]:
            add(q, "R-140 item 1 (n)", "every candidate under a provisional calibration (R-147 item 4)")
    q2 = case_item["02-misclassified-mixed-in"]
    add(q2, "R-140 item 1 (d)", "misclassified mixed-in calibration item (R-139 item 2)")
    f0f1 = sorted(q for q in items if effective[q] in ("F0", "F1"))
    for q in f0f1:
        if q != q2:
            add(q, "R-139 item 2 consequence", "every F0 and F1 of the operator at this gate after a discrepancy")
    pop = f0_population(effective, items)
    sample = recheck_sample(pop, seed, first_gate=True)
    for q in sample:
        add(q, "R-142", "first gate: the whole F0 population (part of the R-147 review)")
    q1 = case_item["01-dispute"]
    if case_fx["01-dispute"]:
        add(q1, "R-140 item 1 (b)", "the owner contests the class (fixture)")
    add(q5, "R-140 item 1 (c)", "an exclusion disputed")
    add(q6, "R-140 item 3", "an exclusion citing what REF-002 does not hold")
    reviews, review_id = [], {}
    for n, q in enumerate(sorted(triggers), 1):
        rid = f"RV-{n:03d}"
        review_id[q] = rid
        codes = [t["trigger"] for t in triggers[q]]
        raised_by, ground = "automatic", None
        if "R-140 item 1 (b)" in codes:
            raised_by, ground = "owner", case_fx["01-dispute"]["value"]["ground"]
        elif "R-140 item 1 (c)" in codes:
            raised_by, ground = excl_dispute["raised_by"], excl_dispute["ground"]
        elif "R-140 item 1 (a)" in codes:
            raised_by, ground = "operator", REFERRALS["a"]
        elif "R-140 item 1 (d)" in codes:
            raised_by, ground = "consistency check", REFERRALS["d"]
        elif "R-140 item 1 (e)" in codes:
            ground = REFERRALS["e"]
        elif "R-140 item 1 (g)" in codes:
            ground = REFERRALS["g"]
        elif "R-140 item 1 (l)" in codes:
            ground = REFERRALS["l"]
        elif "R-140 item 1 (m)" in codes:
            ground = REFERRALS["m"]
        elif "R-142" in codes:
            ground = REFERRALS["r142"]
        elif "R-139 item 2 consequence" in codes:
            ground = REFERRALS["r139-2"]
        else:
            ground = REFERRALS["n"]
        rec = dispute_record(rid, q, triggers[q], raised_by, ground, ledger)
        rec["operator_class"] = operator_class[q]
        if effective[q] != operator_class[q]:
            rec["fixture"] = {"field": "operator_class", "value": effective[q], "label": FIXTURE,
                              "note": "the class the review is run against in the rehearsal; operator_class is "
                                      "the operator's own answer"}
        if q in g_which:
            rec["exclusion_changed_eligibility"] = g_which[q]
        rec["pending_treated_as_f2_until_resolved"] = True
        reviews.append(rec)
    out["reviews.json"] = dumps({"rule": "R-140, R-142, R-146 item 1, R-147 item 4: one review per item, every "
                                         "trigger listed; the R-142 re-check is part of the review, not done twice",
                                 "reviewer_ledger_id": ledger["reviewer"], "reviews": reviews})

    def case(name, md, record):
        out[f"{name}/CASE.md"] = md
        out[f"{name}/record.json"] = dumps(record)

    rv = review_id.get
    # 01
    case("01-dispute", _case_md("01-dispute", q1, case_fx["01-dispute"], [
        "The coordinator passes the templated request (finding ID, ground code, requirement IDs only).",
        f"The review is {rv(q1)} in reviews.json (one review per item): the reviewer meeting R-140 item 2 "
        "receives the review packet (REVIEWER.md section 2), classifies blind and records `reviewer_blind_class`, "
        "then sees the operator's evidence record and records `reviewer_final_class`.",
        "Outcome (R-140 item 4): `tally` fills `outcome_class` and `decider` from the two classes; the owner's "
        "decision, where one is needed, is entered with `owner_reason_code`."]),
        {"rule": "R-140 items 1 to 5", "item": q1, "review": rv(q1), "fixture": case_fx["01-dispute"]})
    # 02
    q2fx = case_fx["02-misclassified-mixed-in"]
    case("02-misclassified-mixed-in", _case_md("02-misclassified-mixed-in", q2, q2fx, [
        "Open only after every item is classified. The mixed-in items are removed from the report and counted "
        "(Appendix B consistency), as the canary is.",
        f"The misclassified item is disputed (R-140 item 1 (d)): review {rv(q2)}.",
        "Every F0 and F1 of the operator at this gate goes to review under R-140; each is listed in "
        "`consequence.items_to_review` with its review ID (one review per item: an item already reviewed for "
        "another trigger is not reviewed again)."]),
        {"rule": "R-139 item 2", "item": q2, "review": rv(q2),
         "mixed_in_items": [{"id": e["id"], "origin": e["origin"], "operator_class": operator_class[e["id"]]}
                            for e in mixed],
         "discrepancies": sorted(set(wrong) | ({q2} if q2fx else set())),
         "controls_classed_f2_f3": sorted(e["id"] for e in mixed if e["origin"] == "negative-control"
                                          and operator_class[e["id"]] in ("F2", "F3")),
         "controls_classed_f2_f3_note": "listed, not scored as discrepancies: see FIXES.md question Q-P6",
         "consequence": {"rule": "every F0 and F1 classification by that operator at that gate goes to review "
                                 "under R-140", "items_to_review": [{"item": x, "review": rv(x)} for x in f0f1]},
         "removed_from_report_and_counted": {"calibration_items": len(mixed)}, "fixture": q2fx})
    # 03
    q3 = case_item["03-type1-automatic-review"]
    case("03-type1-automatic-review", _case_md("03-type1-automatic-review", q3, case_fx["03-type1-automatic-review"], [
        "A type-1 stretch of at least t tokens proposed F0 or F1 goes to independent review automatically; the "
        "candidate stays pending, treated as F2 for gating, until the review is resolved.",
        f"The review is {rv(q3)} in reviews.json."]),
        {"rule": "R-137 Rules, R-140 item 1 (e)", "item": q3, "review": rv(q3),
         "longest_type1_tokens": items[q3]["longest_type1_tokens"] if q3 else None, "t": params.t,
         "pending_treated_as_f2_until_resolved": True, "fixture": case_fx["03-type1-automatic-review"]})
    # 04
    case("04-independent-recheck", _case_md("04-independent-recheck", sample[0] if sample else None, None, [
        "The sample is drawn by seed from the F0 population of the classes in force (the operator's, with the "
        "fixtures of other cases applied); at the first gate it is the whole population.",
        "R-147 item 4: the re-check is part of the review of each sampled item and is not done twice: the "
        "re-checker's blind class is the `reviewer_blind_class` of that item's review in reviews.json.",
        "Where it differs from F0 the item is disputed (R-140 item 1 (f)); `tally` fills each result's "
        "`differs` and `outcome_class` from the review, and `report_counts.f0_recheck_changed`."]),
        {"rule": "R-142, R-147 item 4", "population": pop, "first_gate": True, "sample": sample,
         "sample_rule": "whole population at the first real gate; otherwise 10 %, at least 5, drawn by seed",
         "rechecker_ledger_id": ledger["reviewer"],
         "results": [{"item": x, "review": rv(x), "differs": None, "outcome_class": None} for x in sample],
         "consequence_if_changed": "every F0 and F1 by that operator at that gate goes to review (R-142 item 4)",
         "report_counts": {"f0_population": len(pop), "f0_rechecked": 0, "f0_recheck_changed": None}})
    # 05
    case("05-disputed-exclusion", _case_md("05-disputed-exclusion", q5, case_fx["05-disputed-exclusion"], [
        f"The {excl_dispute['raised_by']} disputes the exclusion with ground `{excl_dispute['ground']}` "
        f"({excl_dispute['direction']}).",
        "The reviewer applies the CT-3 counting rules blind, with REF-002 whole and without the operator's "
        f"selections (R-140 item 3), in review {rv(q5)}, and records whether the exclusion stands within the "
        "item's defining operations (`exclusion_stands`) and the count with and without it."]),
        {"rule": "R-140 item 1 (c), R-137 CT-3 counting rules", "item": q5, "review": rv(q5),
         "exclusion": excl, "exclusion_citable": citation_supported(excl.get("citation"), citable),
         "dispute": excl_dispute, "operator_class": operator_class[q5], "exclusion_stands": None,
         "reviewer_count_with_exclusion": None, "reviewer_count_without_exclusion": None,
         "fixture": case_fx["05-disputed-exclusion"]})
    # 06
    after = (before + 1) if (case_fx["06-citation-absent"] and isinstance(before, int)) else None
    case("06-citation-absent", _case_md("06-citation-absent", q6, case_fx["06-citation-absent"], [
        "Check the citation against REF-002's citable list (INDEX.md). Unsupported: the feature is counted and "
        "the CT-3 count recomputed; the class follows from the tests again (in the review of this item).",
        "`threshold_crossed` says whether the recomputed count falls on the other side of a threshold of the "
        "tests (0 | 1, 2 | 3)."]),
        {"rule": "R-140 item 3: an X2 or X3 exclusion may cite only a citable item of the reference set in force or "
                 "a source admitted under R-76 (b) or (e); otherwise the feature is counted",
         "item": q6, "review": rv(q6), "exclusion": excl6,
         "citation_supported": citation_supported(excl6.get("citation"), citable),
         "consequence": "the feature is counted (reason beyond-cited-presentation or no-cited-convention)",
         "ct3_count_before": before, "ct3_count_after": after, "ct3_count_after_rule": after_rule,
         "threshold_crossed": _material(before, after), "class_after": None,
         "reference_set_request": {"allowed": "a request naming only the algorithm or convention and a public "
                                              "source (R-140 item 3 (a)); never to dismiss this item", "made": None},
         "fixture": case_fx["06-citation-absent"]})
    # 07
    fx7_value = _crossing_count(op7)
    case("07-ct3-count-disagreement", _case_md("07-ct3-count-disagreement", q7, None, [
        f"The reviewer counts blind (R-140 item 3) in review {rv(q7) or '(none yet: add one)'} and records the "
        "count by kind there.",
        "If the reviewer's count is not material against the operator's (`material_rule`), the conductor sets "
        f"`fixture_entered` true: the case then uses `fixture_reviewer_ct3_count` ({fx7_value}, on the other side "
        "of the nearest threshold from the operator's count), never the reviewer's own count, so that the "
        "outcome rule of R-140 item 4 is exercised on a material disagreement. `tally` fills `material`."]),
        {"rule": "R-140 items 3 and 4, R-138", "item": q7, "review": rv(q7), "operator_ct3_count": op7,
         "operator_ct3_by_kind": ans_of(q7).get("ct3_by_kind"), "reviewer_ct3_count": None, "material": None,
         "material_rule": "material when the two counts fall on different sides of a test threshold (0 | 1 for "
                          "CT-5, CT-5A and CT-4 (b); 2 | 3 for CT-4 (c)) or lead to different classes",
         "fixture_entered": False,
         "fixture_reviewer_ct3_count": {"value": fx7_value, "label": FIXTURE,
                                        "material_against_operator": _material(op7, fx7_value)}})
    # 08
    q8 = case_item["08-review-140-1g"]
    also = [t["trigger"] for t in triggers.get(q8, []) if t["trigger"] not in ("R-140 item 1 (g)",)]
    case("08-review-140-1g", _case_md("08-review-140-1g", q8, case_fx["08-review-140-1g"], [
        "F0 through CT-5 only because an X2 or X3 exclusion removed the last countable choice: automatic "
        f"review ({rv(q8)}), whatever the type-1 stretch; the record states which exclusion changed eligibility.",
        "`also_triggers` lists every other trigger of the same item; the item is reviewed once."]),
        {"rule": "R-140 item 1 (g)", "item": q8, "review": rv(q8), "exclusion_changed_eligibility": g_which.get(q8),
         "also_triggers": also, "item_type1_at_least_t": items[q8]["type1_at_least_t"] if q8 else None,
         "pending_treated_as_f2_until_resolved": True, "fixture": case_fx["08-review-140-1g"]})
    # 09
    case("09-unresolved-review", _case_md("09-unresolved-review", q9, None, [
        f"The reviewer's own blind and final classes are recorded in review {rv(q9)} as given; they are never "
        "overwritten.",
        "If the reviewer reaches a definitive class, the conductor sets `fixture_entered` true: the case then "
        "runs on `fixture_unresolved` (the reviewer taken as unsure, with its two provisional alternative "
        "classes), so that the unresolved path is exercised: the item stays pending, treated as F2 for gating; "
        "the gate status is 'matches under review'; the resolution route is recorded."]),
        {"rule": "R-140 item 4", "item": q9, "review": rv(q9),
         "status": "pending, treated as F2 for gating (not probable copying)",
         "resolution": {"route": None, "options": ["further review under R-140", "owner decision under R-86"]},
         "fixture_entered": False,
         "fixture_unresolved": {"reviewer_final_class": "unsure", "provisional_alternative_classes": ["F2", "F3"],
                                "label": FIXTURE}})
    # 10 and 11: automated checks
    case("10-measurements", _case_md("10-measurements", None, None, [
        "Automated: compare the tooling's span and longest type-1 stretch with the independent recount "
        "(recount.py, no code shared with the scanner; record.json). Any disagreement is a tooling defect to "
        "report; it is never corrected by hand."]), checks["measurements"])
    case("11-r143-enforcement", _case_md("11-r143-enforcement", None, None, [
        "Automated: a filter with an R-76 (c) entry of t or more normalised tokens must be refused; one with "
        "entries below t accepted."]), checks["r143"])
    # 12
    cycle = rewrite_cycle(key_dir, key, q12)
    a, b = cycle["deletion"]["unit_lines"]
    p12 = items[q12]["path"]
    covered = sorted(q for q in flags if q != q12 and items[q]["path"] == p12
                     and items[q]["lines"][0] >= a and items[q]["lines"][1] <= b)
    case("12-r146-cycle", _case_md("12-r146-cycle", q12, fx12, [
        "Every open flag (an F2 or F3, or a pending item treated as F2, of the run; mixed-in calibration items "
        "excluded, R-139 item 2) goes to independent review (R-146 item 1): its review ID is listed.",
        "For the item sent straight to rewrite, the kit has deleted the smallest complete unit covering every "
        "flagged line from a copy of the rehearsal subject and re-scanned with all lanes; the re-scan is judged "
        "on the deleted lines (now the placeholder). Flags wholly inside the deleted unit are closed by the same "
        "rewrite (`covered_by_this_rewrite`). In the rehearsal no rewrite is written: `rewrite_session` stays "
        "null, so `tally` counts no flag as rewritten."]),
        {"rule": "R-146", "open_flags": [{"item": x, "review": rv(x),
                                          "route": "rewrite" if x == q12 or x in covered else None}
                                         for x in flags],
         "rewrite_chosen_at_once": {"item": q12, "review": rv(q12),
                                    "chosen_by": "coordinator (R-146 item 2, rehearsal)",
                                    "deletion": cycle["deletion"], "covered_by_this_rewrite": covered,
                                    "rewrite_session": None,
                                    "rewrite_template": "R-92 template; fresh ENV-I session that has never seen "
                                                        "the corpus side, the flagged region or the deleted text",
                                    "untainted_review": None, "rescan": cycle["rescan"]},
         "merge_blocked_while_open": True, "fixture": fx12})
    gate = gate_state(key, operator_class, unclassified, mixed, reviews, out, fixtures, key_ok)
    out["GATE-STATE.json"] = dumps(gate)
    return out, gate


def gate_state(key, operator_class, unclassified, mixed, reviews, records, fixtures, key_ok):
    """The gate state (section 7.3 steps 7 and 8; R-97), counting only work
    recorded as done (P14): reviews with a final class, flags cleared by
    R-146 item 3, flags rewritten with a rewrite session and a clear
    re-scan."""
    def rec(name):
        return json.loads(records[f"{name}/record.json"])
    r12 = rec("12-r146-cycle")
    r04 = rec("04-independent-recheck")
    by_id = {r["review_id"]: r for r in reviews}
    done = [r for r in reviews if r.get("reviewer_final_class")]
    flags = r12["open_flags"]

    def cleared(f):
        r = by_id.get(f["review"]) or {}
        return f.get("route") == "cleared" and r.get("outcome_class") in ("F0", "F1")
    rw = r12["rewrite_chosen_at_once"]
    rewritten_ok = bool(rw.get("rewrite_session")) and rw["rescan"].get("flag_region_clear") and \
        bool(rw["deletion"].get("deletion_commit"))
    n_rewritten = (1 + len(rw.get("covered_by_this_rewrite") or [])) if rewritten_ok else 0
    n_cleared = sum(cleared(f) for f in flags)
    open_reviews = [r["review_id"] for r in reviews if r.get("decider") in (None, "pending")]
    status = ("not run" if unclassified else
              "matches under review" if open_reviews or (len(flags) - n_cleared - n_rewritten) > 0 else "no match")
    return {"rule": "R-97, R-146 item 5, R-147 item 4",
            "status": status,
            "unclassified_items": unclassified,
            "calibration": f"{CALIBRATION} (rehearsal; R-147 item 1 not yet met, so not yet a provisional "
                           "calibration; a real run would be labelled 'provisional calibration: second operator "
                           "outstanding')",
            "blind_set_rules": "the blind set of the calibration in force (BS-003) was classified under SPEC-906 "
                               "v0.9, so OC-2 (iv) is not applied in a run under it (R-137 CT-3 counting rules "
                               "item 10 (i)); the orders it would excuse are counted",
            "reviews": {"listed": len(reviews), "done": len(done), "open": open_reviews},
            "consistency": {"calibration_items": len(mixed),
                            "discrepancies": len(rec("02-misclassified-mixed-in")["discrepancies"]),
                            "f0_population": len(r04["population"]),
                            "f0_rechecked": sum(1 for x in r04["results"]
                                                if (by_id.get(x["review"]) or {}).get("reviewer_blind_class")),
                            "f0_recheck_changed": sum(1 for x in r04["results"] if x.get("differs")),
                            "f2f3_flags": len(flags),
                            "f2f3_reviews": sum(1 for f in flags if (by_id.get(f["review"]) or {}).get(
                                "reviewer_final_class")),
                            "f2f3_cleared": n_cleared, "f2f3_rewritten": n_rewritten},
            "key_hash_matches_sealed": key_ok, "fixtures": fixtures,
            "note": "counters show only work recorded as done; fixtures are rehearsal inputs, never "
                    "classifications; nothing in this rehearsal is a result of a real scan"}


def _case_md(name, qid, fixture, steps):
    rule, what = next((r, w) for c, r, w in CASES if c == name)
    lines = [f"# Case {name}: {what}", "", f"- Rule: {rule}", f"- Item: {qid or 'none (automated check)'}"]
    if fixture:
        lines.append(f"- Fixture ({FIXTURE}): {json.dumps(fixture['value'])} in field '{fixture['field']}'. Not a "
                     "classification; it makes the case occur so its records can be exercised. The real answers "
                     "stay in their own fields.")
    else:
        lines.append("- Arose from the operator's answers (no fixture), or its fixture waits on the reviewer "
                     "(see below)" if qid else "- Automated")
    lines += ["", "## Steps", ""] + [f"{n}. {s}" for n, s in enumerate(steps, 1)]
    lines += ["", "Complete `record.json` (and the review in `reviews.json`). No free text and no corpus content "
              "(R-140 item 5). Then run `dryrun.py tally`.", ""]
    return "\n".join(lines)


# ---------------------------------------------------------------- R-146 item 4 mechanics
def rewrite_cycle(key_dir, key, qid):
    """Deletes the smallest complete unit covering every line of the flagged
    region from a copy of the rehearsal subject, puts a placeholder where the
    fresh session's rewrite would go, and re-scans with all lanes (R-146 item
    4, R-88 steps 2 and 5). The re-scan is judged on the deleted lines (the
    placeholder line). The placeholder holds no code."""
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
    first, last = e["lines"]
    a, b = enclosing_unit(text, first, last, lang)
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
    left = [{"lane": c.lane, "lines": [c.first, c.last]} for c in rr.candidates
            if c.path == e["path"] and c.first <= a and c.last >= a]
    return {"deletion": {"item": qid, "flagged_lines": [first, last], "unit_lines": [a, b],
                         "covers_flagged_lines": a <= first and last <= b, "lines_deleted": b - a + 1,
                         "deletion_commit": None},
            "rescan": {"run": "rehearsal re-scan, all lanes", "canary": rr.canary, "errors": rr.errors,
                       "judged_on": {"path": e["path"], "placeholder_line": a,
                                     "rule": "the deleted lines are now the placeholder line; a candidate there is "
                                             "a candidate on the flagged lines"},
                       "candidates_at_the_placeholder": left, "flag_region_clear": not left,
                       "candidates_in_subject": len(rr.candidates), "run_id": "S-20261230-901 (rehearsal)"}}


# ---------------------------------------------------------------- the reviewer's package (R-140 items 2 and 3)
def review_package(pkg_dir, answers, cases_dir):
    """{relative path: text}: REVIEWER.md, OPERATOR.md, the reference set
    named (REF-002, read in place), and per review: blind/RV-nnn.md (the
    packet: the item as the operator saw it and the dispute's ground or
    referral code, without the operator's class or evidence) and
    after-blind/RV-nnn.json (the operator's evidence record, released only
    after the blind class is recorded)."""
    with open(os.path.join(cases_dir, "reviews.json"), encoding="utf-8") as f:
        reviews = json.load(f)
    ans = _answers_by_id(answers)
    out = {"REVIEWER.md": _read(REVIEWER_SHEET), "OPERATOR.md": _read(OPERATOR_SHEET)}
    for r in reviews["reviews"]:
        item = _read(os.path.join(pkg_dir, "operator", "items", f"{r['finding']}.md"))
        # [confirm] SPEC-906-R-140 item 3: the reviewer sees the ground code of
        # a dispute raised under item 1 (b) or (c), and its raiser's role; for
        # every other review the packet names no trigger, because a referral
        # code (a consistency discrepancy, for example) would tell the
        # reviewer what kind of item it is.
        shown = r["ground"] if r["ground"] in GROUNDS else "none (a referral or automatic review; not shown)"
        role = r["raised_by"] if r["ground"] in GROUNDS else "not shown"
        head = (f"# Review {r['review_id']}\n\n- Ground: `{shown}`\n- Raised by: {role}\n"
                f"- Requirement IDs: {', '.join(r['requirement_ids']) or 'none'}\n- Reference set: {REF_ID} "
                "(whole)\n\n")
        out[f"blind/{r['review_id']}.md"] = head + item
        out[f"after-blind/{r['review_id']}.json"] = dumps({"review_id": r["review_id"], "finding": r["finding"],
                                                           "operator_evidence": ans.get(r["finding"])})
    out["REVIEW-ANSWERS-TEMPLATE.json"] = dumps({
        "reviewer_ledger_id": reviews["reviewer_ledger_id"], "reference_set": REF_ID,
        "reviews": [{"review_id": r["review_id"], "blind": {"class": None, "decisive_test": None, "unsure_tests": [],
                                                            "ct3_count": None,
                                                            "ct3_by_kind": {k: None for k in "abcdefg"},
                                                            "exclusions": [], "reason_code": None},
                     "final_class": None, "changed_tests": [], "provisional_alternative_classes": []}
                    for r in reviews["reviews"]]})
    return out


# ---------------------------------------------------------------- tally (P14, P15)
def outcome(operator_class, reviewer_final, owner_class=None):
    """R-140 item 4: (outcome class, decider)."""
    if owner_class:
        return owner_class, "owner"
    if reviewer_final in (None, "unsure") or operator_class not in SEVERITY:
        return None, "pending"
    if reviewer_final == operator_class:
        return reviewer_final, "agreement"
    return max(operator_class, reviewer_final, key=SEVERITY.get), "more-serious-class"


def tally(cases_dir):
    """Checks the completed records and recomputes GATE-STATE.json from them.
    Returns (gate state, problems)."""
    with open(os.path.join(cases_dir, "reviews.json"), encoding="utf-8") as f:
        rv = json.load(f)
    problems = []
    for r in rv["reviews"]:
        g = r.get("ground")
        if g not in GROUNDS and g not in REFERRALS.values():
            problems.append(f"{r['review_id']}: ground {g!r} is neither a ground of R-140 nor a referral code")
        if not r.get("reviewer_ledger_id"):
            problems.append(f"{r['review_id']}: no reviewer ledger ID")
        if r.get("reviewer_final_class") and not r.get("reviewer_blind_class"):
            problems.append(f"{r['review_id']}: final class recorded without a blind class")
        against = (r.get("fixture") or {}).get("value", r.get("operator_class"))
        if r.get("reviewer_final_class"):
            oc, dec = outcome(against, r["reviewer_final_class"], r.get("owner_class"))
            if r.get("decider") not in (None, dec):
                problems.append(f"{r['review_id']}: decider {r['decider']!r}, R-140 item 4 gives {dec!r}")
            if dec == "owner" and not r.get("owner_reason_code"):
                problems.append(f"{r['review_id']}: owner decision without a reason code")
            r["outcome_class"], r["decider"] = oc, dec
            if dec == "pending" and len(r.get("provisional_alternative_classes") or []) < 2:
                problems.append(f"{r['review_id']}: pending without two provisional alternative classes")
        if r.get("decider") is not None and r["decider"] not in DECIDERS:
            problems.append(f"{r['review_id']}: decider {r['decider']!r} not in {DECIDERS}")
    by_id = {r["review_id"]: r for r in rv["reviews"]}
    records = {}
    for name, _, _ in CASES:
        p = os.path.join(cases_dir, name, "record.json")
        with open(p, encoding="utf-8") as f:
            records[f"{name}/record.json"] = f.read()
    r04 = json.loads(records["04-independent-recheck/record.json"])
    for x in r04["results"]:
        r = by_id.get(x["review"]) or {}
        if r.get("reviewer_blind_class"):
            x["differs"] = r["reviewer_blind_class"] != "F0"
            x["outcome_class"] = r.get("outcome_class")
    r04["report_counts"]["f0_rechecked"] = sum(1 for x in r04["results"] if x["differs"] is not None)
    r04["report_counts"]["f0_recheck_changed"] = sum(1 for x in r04["results"] if x["differs"])
    records["04-independent-recheck/record.json"] = dumps(r04)
    r07 = json.loads(records["07-ct3-count-disagreement/record.json"])
    own = (by_id.get(r07.get("review")) or {}).get("reviewer_ct3_count")
    r07["reviewer_ct3_count"] = own
    used_count = r07["fixture_reviewer_ct3_count"]["value"] if r07.get("fixture_entered") else own
    r07["material"] = _material(r07.get("operator_ct3_count"), used_count)
    records["07-ct3-count-disagreement/record.json"] = dumps(r07)
    with open(os.path.join(cases_dir, "GATE-STATE.json"), encoding="utf-8") as f:
        old = json.load(f)
    key_stub = {}
    mixed = [None] * old["consistency"]["calibration_items"]
    gate = gate_state(key_stub, {}, old["unclassified_items"], mixed, rv["reviews"], records, old["fixtures"],
                      old["key_hash_matches_sealed"])
    gate["problems"] = problems
    files = {"reviews.json": dumps(rv), "GATE-STATE.json": dumps(gate),
             "04-independent-recheck/record.json": records["04-independent-recheck/record.json"],
             "07-ct3-count-disagreement/record.json": records["07-ct3-count-disagreement/record.json"]}
    return gate, problems, files


# ---------------------------------------------------------------- CLI
def _write_tree(base, files):
    # A rehearsal must never become a PV-16 input. Check the complete
    # output set first, including symlinks and relative path components.
    from pathlib import Path
    root = Path(base).resolve()
    for rel in files:
        target = (root / rel).resolve()
        parts = [part.casefold() for part in target.parts]
        if (root not in target.parents or any(x == "provenance" and y == "scan"
                                              for x, y in zip(parts, parts[1:]))):
            raise ValueError("invalid rehearsal destination")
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
    v = sub.add_parser("review")
    v.add_argument("--pkg", required=True)
    v.add_argument("--answers", required=True)
    v.add_argument("--cases", required=True)
    v.add_argument("--out", required=True)
    t = sub.add_parser("tally")
    t.add_argument("--cases", required=True)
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
    if a.cmd == "tally":
        gate, problems, files = tally(a.cases)
        _write_tree(a.cases, files)
        print(json.dumps({"status": gate["status"], "problems": problems}, indent=2))
        return 1 if problems else 0
    with open(a.answers, encoding="utf-8") as f:
        answers = json.load(f)
    if a.cmd == "recheck":
        lanes = {}
        for name in sorted(os.listdir(os.path.join(a.pkg, "operator", "items"))):
            text = _read(os.path.join(a.pkg, "operator", "items", name))
            lanes[name[:-3]] = {"lane": re.search(r"^- Lane: (\S+)", text, re.M).group(1)}
        classes = {x["id"]: x.get("class") for x in answers["answers"]}
        pop = f0_population(classes, lanes)
        sample = recheck_sample(pop, a.seed, first_gate=not a.not_first_gate)
        _write_tree(a.out, {"SAMPLE.json": dumps({
            "rule": "R-142; R-147 item 4: the re-check is part of the review of each sampled item and is not done "
                    "twice (its packet is that review's blind packet)",
            "population": len(pop), "sample": sample, "note": "the sample carries no operator class or evidence"})})
        return 0
    if a.cmd == "review":
        _write_tree(a.out, review_package(a.pkg, answers, a.cases))
        return 0
    out, gate = open_cases(a.pkg, a.key_dir, answers, a.seed)
    _write_tree(a.out, out)
    print(json.dumps({"status": gate["status"], "fixtures": len(gate["fixtures"]),
                      "reviews": gate["reviews"]["listed"]}, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
