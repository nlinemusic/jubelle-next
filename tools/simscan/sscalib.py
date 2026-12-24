"""Calibration of the similarity scanner (SPEC-906 section 5.15, R-102 to
R-110, R-133; targets T-CAL-1 to T-CAL-7, T-CAN, T-IDX, T-VAL).

The calibration corpus is invented: pseudo-foreign code bases, a canary pool,
negative controls and a stand-in registered dependency, with a manifest
(tests/tools/simscan/calibration). This module, seeded, builds a synthetic
"our side" by planting fragments of the pseudo-foreign code into fresh
invented host files with the transformations of R-103, writes the ground
truth, runs the scan and scores it per lane and transformation (R-105).
"""
import datetime
import hashlib
import json
import math
import os
import random

import ssengine as E
import ssreport
import ssrun
import sstok

STAGE = "M01 minimum (SPEC-906-R-133 item 1)"

TARGETS = {
    "T-CAL-1": 99.0,   # type 1 recall, per lane where it applies
    "T-CAL-2": 97.0,   # type 2 recall (L-TOK)
    "T-CAL-3-10": 90.0,
    "T-CAL-3-20": 75.0,
    "T-CAL-4": 99.0,   # comments and strings (L-TXT); data files and line runs (L-HASH)
    "T-CAL-5": 95.0,   # localisation
    "T-CAL-6": 0.5,    # false positives per 1,000 lines, per lane
    "T-CAL-7": 5.0,    # plants below k reported
    "T-VAL": 100.0,
}

T1 = ("T1-verbatim", "T1-layout", "T1-comments")
T2 = ("T2-rename-consistent", "T2-rename-inconsistent", "T2-literals-types")
T3 = ("T3-10", "T3-20", "T3-30")
# Splits (R-103 item 3): two places of one file; two files with verbatim
# (type 1) parts, with consistently renamed (type 2) parts and with parts of
# which 10 % of statements are changed (type 3) (R-145 D3, T-M01-04g).
SPLITS = ("T3-split-file", "T3-split-files", "T3-split-files-renamed", "T3-split-files-edited")
SPLITS_ACROSS = ("T3-split-files", "T3-split-files-renamed", "T3-split-files-edited")
CAN2_KINDS = ("T3-split-files", "T3-split-files-renamed")  # T-CAN-2: type-1 or type-2 parts (R-141)
SIZES_T12 = (12, 30, 50, 70, 120, 250)
SIZES_T3 = (120, 200, 320)
SIZES_SPLIT = (200, 320)
# Plants per transformation, size band and seed. Pooled over the seeds of one
# calibration record (SEEDS) this gives at least 10 per transformation and
# size band (R-145 D3, Q-906-19: pooled over seeds).
PER_SIZE = 3
SEEDS = (1, 2, 3, 4)
MEASURED_ONLY = ("T3-30",)

# R-136 (SPEC-906 0.5): false-alarm ceilings per lane, applied to control (a),
# control (b) and both pooled, each separately. Recorded, never a pass
# condition and never a reason to lower sensitivity (R-135).
FA_CEILING_PER_1000 = {"L-TOK": 5.0, "L-TXT": 0.0, "L-HASH": 0.0, "L-ID": 0.0}
FA_HARD_CAP_FACTOR = 3
FA_RATE_MIN_LINES = 2000
CONTROL_KEYS = (("reimplementations", "a"), ("reimplementations_s3", "a"), ("reimplementations_gpt", "a"),
                ("idioms", "b"))
# T-M01-04m (OD-926): control sets the calibration reads where the manifest
# (a corpus file, not changed) does not list them. reimpl-gpt is CONTROLS-GPT-001,
# written by a fresh session of another model family and kept as received.
CONTROL_SET_DEFAULTS = {"reimplementations_gpt": "negative/reimpl-gpt"}
# The authors of each control set, for the comparison of R-136 item 3 (d)
# (the s2 and s3 sets were written by sessions of the same model family as the
# scanner and the pseudo-foreign code; the gpt set by another family).
CONTROL_SET_AUTHORS = {"reimplementations": "same-model", "reimplementations_s3": "same-model",
                       "reimplementations_gpt": "other-model", "idioms": "same-model"}

# R-144 (T-M01-04m): plant seed spaces. Space 1 is the draw of CAL-001 to
# CAL-005 (the plant seed is the calibration seed). Space 2 is drawn fresh after
# the test-wording revision: plant seed = PLANT_SPACE_2_BASE + calibration seed,
# with every L-TOK fragment of an earlier draw (space 1, seeds 1 to 8) excluded.
PLANT_SPACE_2_BASE = 2026122300
EARLIER_DRAW_SEEDS = tuple(range(1, 9))


def plant_seed(seed, space=1):
    """The seed of the plant draw for a calibration seed in a plant seed space."""
    if space == 1:
        return seed
    if space == 2:
        return PLANT_SPACE_2_BASE + seed
    raise ValueError(f"unknown plant seed space {space}")


def control_sets(cal_dir, manifest):
    """{set key: path} of every negative-control set: those the manifest
    lists, then CONTROL_SET_DEFAULTS whose directory exists."""
    neg = dict(manifest["negative_controls"])
    for key, path in CONTROL_SET_DEFAULTS.items():
        if key not in neg and os.path.isdir(os.path.join(cal_dir, path)):
            neg[key] = path
    return neg

SYLLABLES = ("ka", "lo", "mi", "ren", "tu", "vex", "sor", "pa", "dun", "fel", "gri", "hob", "jas", "ny", "qua", "zet")
TYPE_SWAPS = {"int": "long", "double": "float", "float": "double", "bool": "int", "unsigned": "signed",
              "short": "int", "long": "int", "char": "wchar_t"}


# ---------------------------------------------------------------- invented host code
class HostWriter:
    """Generates fresh invented host code (R-103: plants go into fresh
    invented host files) in C++ or Python, from random statement shapes."""

    def __init__(self, rng):
        self.rng = rng
        self.n = 0

    def name(self, parts=2):
        r = self.rng
        words = ["".join(r.choice(SYLLABLES) for _ in range(r.randint(1, 2))) for _ in range(parts)]
        return words[0] + "".join(w.capitalize() for w in words[1:])

    def cpp_statement(self, vars_, depth):
        r = self.rng
        a, b = r.choice(vars_), r.choice(vars_)
        op = r.choice(["+", "-", "*", "^", "|", "&"])
        shape = r.randrange(9 if depth < 2 else 6)
        if shape == 0:
            return [f"{a} = {b} {op} {r.randint(2, 97)};"]
        if shape == 1:
            return [f"{a} {op}= ({b} >> {r.randint(1, 5)}) + {r.randint(1, 9)};"]
        if shape == 2:
            return [f"long {self.name(1)}{self.n} = {a} % {r.randint(3, 31)} + {b};"]
        if shape == 3:
            return [f"{a} = std::max({a}, {b} - {r.randint(1, 50)});"]
        if shape == 4:
            return [f"{a} = ({a} << {r.randint(1, 3)}) {op} ({b} & {hex(r.randint(16, 255))});"]
        if shape == 5:
            return [f"if (!({a} % {r.randint(2, 9)})) {a} {op}= {r.randint(1, 7)};"]
        if shape == 6:
            body = self.cpp_statement(vars_, depth + 1)
            return [f"if ({a} > {r.randint(10, 999)} && {b} != {r.randint(0, 9)}) {{"] + ["    " + x for x in body] + ["}"]
        if shape == 7:
            i = "i" + str(depth)
            body = self.cpp_statement(vars_ + [i], depth + 1)
            return [f"for (long {i} = {r.randint(0, 3)}; {i} < {a} % {r.randint(5, 40)}; {i} += {r.randint(1, 3)}) {{"] + \
                ["    " + x for x in body] + ["}"]
        body = self.cpp_statement(vars_, depth + 1)
        return [f"while ({a} > {r.randint(100, 9999)}) {{"] + ["    " + x for x in body] + [f"    {a} /= {r.randint(2, 7)};", "}"]

    def cpp_function(self, body_lines=None):
        r = self.rng
        self.n += 1
        fname = f"{self.name()}{self.n}"
        params = [f"{self.name(1)}{k}" for k in range(r.randint(1, 3))]
        out = [f"static long {fname}({', '.join('long ' + p for p in params)})", "{"]
        vars_ = list(params)
        local = f"{self.name(1)}Acc"
        out.append(f"    long {local} = {r.randint(1, 50)};")
        vars_.append(local)
        if body_lines is not None:
            out.extend(body_lines)
        else:
            for _ in range(r.randint(3, 7)):
                out.extend("    " + x for x in self.cpp_statement(vars_, 0))
        out.append(f"    return {local};")
        out.append("}")
        return out

    def py_statement(self, vars_, depth):
        r = self.rng
        a, b = r.choice(vars_), r.choice(vars_)
        shape = r.randrange(7 if depth < 2 else 4)
        if shape == 0:
            return [f"{a} = {b} {r.choice(['+', '-', '*', '//', '%'])} {r.randint(2, 97)}"]
        if shape == 1:
            return [f"{a} = max({a}, {b} - {r.randint(1, 40)})"]
        if shape == 2:
            return [f"{self.name(1)}_{self.n} = [{a} * {r.randint(1, 9)} for _ in range({r.randint(2, 6)})]"]
        if shape == 3:
            return [f"{a} ^= ({b} >> {r.randint(1, 4)}) & {r.randint(3, 250)}"]
        if shape == 4:
            body = self.py_statement(vars_, depth + 1)
            return [f"if {a} > {r.randint(10, 500)} and {b} != {r.randint(0, 9)}:"] + ["    " + x for x in body]
        if shape == 5:
            i = f"k{depth}"
            body = self.py_statement(vars_ + [i], depth + 1)
            return [f"for {i} in range({r.randint(0, 3)}, {a} % {r.randint(5, 30)} + 1):"] + ["    " + x for x in body]
        body = self.py_statement(vars_, depth + 1)
        return [f"while {a} > {r.randint(100, 9999)}:"] + ["    " + x for x in body] + [f"    {a} //= {r.randint(2, 7)}"]

    def py_function(self, body_lines=None):
        r = self.rng
        self.n += 1
        fname = f"{self.name()}_{self.n}".lower()
        params = [f"{self.name(1).lower()}{k}" for k in range(r.randint(1, 3))]
        local = f"{self.name(1).lower()}_acc"
        out = [f"def {fname}({', '.join(params)}):", f"    {local} = {r.randint(1, 50)}"]
        vars_ = params + [local]
        if body_lines is not None:
            out.extend(body_lines)
        else:
            for _ in range(r.randint(3, 6)):
                out.extend("    " + x for x in self.py_statement(vars_, 0))
        out.append(f"    return {local}")
        out.append("")
        return out


# ---------------------------------------------------------------- fragments
class Source:
    """One pseudo-foreign file with its tokens grouped by line."""

    def __init__(self, rel, text, params, hasher, commons):
        self.rel, self.text = rel, text
        self.lang = sstok.language_of(rel)
        self.lines = text.split("\n")
        self.fi = E.FileInfo(rel, text.encode("utf-8"), params, hasher, commons)
        self.lx = self.fi.lx
        self.by_line = {}
        for i, t in enumerate(self.lx.tokens):
            self.by_line.setdefault(t.line, []).append(i)
        self.multi = set(self.lx.opaque)
        for t in self.lx.tokens:
            if "\n" in t.text:
                self.multi.update(range(t.line, t.line + t.text.count("\n") + 1))

    def fragment(self, rng, target, k, max_tries=200):
        """Lines [a, b] whose tokens number at least 'target' (or, for small
        targets, at most target + 3), without multi-line comments or strings
        and without preprocessor lines."""
        code_lines = sorted(ln for ln in self.by_line if ln not in self.multi)
        for _ in range(max_tries):
            a = rng.choice(code_lines)
            count, b = 0, a
            ok = True
            while b <= len(self.lines):
                if b in self.multi or self.lines[b - 1].lstrip().startswith("#") and self.lang == "cpp":
                    ok = False
                    break
                count += len(self.by_line.get(b, ()))
                if count >= target:
                    break
                b += 1
            if not ok or count < target or (target < k and count > target + 3):
                continue
            if self.lines[a - 1].strip() == "" or self.lines[b - 1].strip() == "":
                continue
            return a, b, count
        return None

    def effective_tokens(self, a, b, k):
        """Tokens of lines a..b covered by k-grams inside the fragment that
        pass the commons filter (the fragment's evidence size)."""
        idx = [i for ln in range(a, b + 1) for i in self.by_line.get(ln, ())]
        if not idx:
            return 0
        lo, hi = idx[0], idx[-1] + 1
        covered = set()
        for p in range(lo, hi - k + 1):
            if p < len(self.fi.kg_ok) and self.fi.kg_ok[p]:
                covered.update(range(p, p + k))
        return len(covered)


def dedent(lines):
    ind = min((len(ln) - len(ln.lstrip()) for ln in lines if ln.strip()), default=0)
    return [ln[ind:] for ln in lines]


rewrite_tokens = sstok.rewrite_tokens


def respace_without_comments(text, path):
    """Rebuilds every line from its tokens (comments dropped, single spaces),
    keeping indentation: a layout change plus comment removal (type 1)."""
    lx = sstok.lex(path, text)
    by_line = {}
    for t in lx.tokens:
        by_line.setdefault(t.line, []).append(t.text)
    out = []
    for n, ln in enumerate(text.split("\n"), 1):
        if n in by_line:
            out.append(ln[:len(ln) - len(ln.lstrip())] + " ".join(by_line[n]))
    return "\n".join(out)


class Transformer:
    def __init__(self, rng, hw):
        self.rng, self.hw = rng, hw

    def new_name(self, used):
        while True:
            n = self.hw.name(2) + str(self.rng.randint(1, 99))
            if n not in used and n not in sstok.CPP_KEYWORDS and n not in sstok.PY_KEYWORDS:
                used.add(n)
                return n

    def apply(self, kind, text, path, lang):
        r = self.rng
        comment = "//" if lang == "cpp" else "#"
        if kind == "T1-verbatim":
            return text
        if kind == "T1-layout":
            unit = r.choice(["\t", "  ", "        ", "   "])
            out = []
            for ln in text.split("\n"):
                body = ln.lstrip()
                depth = (len(ln) - len(body)) // 4 if lang == "cpp" else (len(ln) - len(body))
                ind = unit * depth if lang == "cpp" else " " * (depth * 2)
                out.append((ind + body + (" " * r.randint(0, 3))) if body else "")
                if r.random() < 0.2:
                    out.append("")
            return "\n".join(out)
        if kind == "T1-comments":
            lines = respace_without_comments(text, path).split("\n")
            out = []
            for ln in lines:
                if r.random() < 0.25:
                    ind = ln[:len(ln) - len(ln.lstrip())]
                    out.append(f"{ind}{comment} step {self.hw.name(2)} done here")
                out.append(ln)
            return "\n".join(out)
        if kind in ("T2-rename-consistent", "T2-rename-inconsistent"):
            used, mapping = set(), {}

            def fn(t):
                if t.norm != sstok.ID:
                    return None
                if kind == "T2-rename-inconsistent":
                    return ("$" if t.text.startswith("$") else "") + self.new_name(used)
                if t.text not in mapping:
                    mapping[t.text] = ("$" if t.text.startswith("$") else "") + self.new_name(used)
                return mapping[t.text]
            return rewrite_tokens(text, path, fn)
        if kind == "T2-literals-types":
            present = {t.text for t in sstok.lex(path, text).tokens if t.text in TYPE_SWAPS}
            # One built-in type keyword changed throughout the fragment (as a copier
            # would change int to long); [confirm] R-103 does not say how many.
            chosen = set(r.sample(sorted(present), 1)) if present else set()

            def fn(t):
                if t.norm == sstok.NUM:
                    return str(r.randint(2, 4096))
                if t.norm == sstok.STR and "\n" not in t.text:
                    return '"' + self.hw.name(3) + '"'
                if t.norm == sstok.CHR:
                    return "'q'"
                if t.text in chosen:
                    return TYPE_SWAPS[t.text]
                return None
            return rewrite_tokens(text, path, fn)
        if kind.startswith("T3-") and kind[3:].isdigit():
            pct = int(kind[3:]) / 100.0
            lines = text.split("\n")
            stmts = [i for i, ln in enumerate(lines) if E.is_nontrivial_line(ln)]
            n_edit = max(1, round(pct * len(stmts)))
            chosen = sorted(r.sample(stmts, min(n_edit, len(stmts))), reverse=True)
            for i in chosen:
                op = r.choice(("delete", "insert", "swap"))
                ind = lines[i][:len(lines[i]) - len(lines[i].lstrip())]
                if op == "delete":
                    del lines[i]
                elif op == "insert":
                    new = (self.hw.cpp_statement(["x", "y"], 2)[0] if lang == "cpp"
                           else self.hw.py_statement(["x", "y"], 2)[0])
                    lines.insert(i + 1, ind + new)
                else:
                    j = next((s for s in stmts if s > i), None)
                    if j is not None and j < len(lines):
                        lines[i], lines[j] = lines[j], lines[i]
                    else:
                        del lines[i]
            return "\n".join(lines)
        raise ValueError(kind)


# ---------------------------------------------------------------- the synthetic subject
class SubjectBuilder:
    def __init__(self, rng, hw):
        self.rng, self.hw = rng, hw
        self.files = {}
        self.truth = []
        self.host_lines = 0
        self.n_hosts = 0

    def host(self, lang, pieces):
        """Writes a host file holding 'pieces' [(plant record, text lines,
        part index)], each wrapped in its own invented function, separated by
        invented functions. Records each piece's lines in the host."""
        self.n_hosts += 1
        ext = ".cpp" if lang == "cpp" else ".py"
        sub = self.rng.choice(["engine", "model", "layout", "io", "util"])
        path = f"src/{sub}/host_{self.n_hosts:03d}{ext}"
        out = ([f"// Invented host file {self.n_hosts} for the scanner's calibration.", "#include <algorithm>", ""]
               if lang == "cpp" else [f'"""Invented host file {self.n_hosts} for the scanner\'s calibration."""', ""])
        fn = self.hw.cpp_function if lang == "cpp" else self.hw.py_function
        for _ in range(self.rng.randint(1, 2)):
            out += fn() + [""]
        for rec, lines, part in pieces:
            body = ["    " + ln if ln.strip() else "" for ln in dedent(lines)]
            wrapped = fn(body_lines=body)
            first = len(out) + 1 + (3 if lang == "cpp" else 2)
            out += wrapped + [""]
            nonblank = [i for i, ln in enumerate(body) if ln.strip()]
            a = first + nonblank[0]
            b = first + nonblank[-1]
            if "text_lines" in rec:
                b = a + rec["text_lines"] - 1
            rec.setdefault("pieces", []).append({"path": path, "lines": [a, b], "part": part})
            for _ in range(self.rng.randint(1, 2)):
                out += fn() + [""]
        text = "\n".join(out) + "\n"
        self.files[path] = text.encode("utf-8")
        self.host_lines += text.count("\n")
        return path


def _plant_sources(cal_dir, manifest, params, hasher, commons):
    srcs = []
    for item in manifest["items"]:
        base = os.path.join(cal_dir, item["path"])
        vend = [v["path"] for v in item.get("vendored", [])]
        for rel in E.walk_files(base):
            if any(rel == v or rel.startswith(v + "/") for v in vend):
                continue
            if sstok.language_of(rel) not in ("cpp", "python"):
                continue
            with open(os.path.join(base, rel), encoding="utf-8") as f:
                srcs.append(Source(f"{item['path']}/{rel}", f.read(), params, hasher, commons))
    return srcs


def build_subject(cal_dir, manifest, params, hasher, commons, seed, exclude=None):
    """Returns (files {path: bytes}, ground truth list, stats). 'seed' seeds
    the plant draw; 'exclude', a set of (source, first line, last line), lists
    L-TOK fragments that may not be drawn again (R-144). With no exclusion the
    draw is the same as before T-M01-04m."""
    exclude = exclude or set()
    rng = random.Random(seed)
    hw = HostWriter(rng)
    tf = Transformer(rng, hw)
    sb = SubjectBuilder(rng, hw)
    srcs = _plant_sources(cal_dir, manifest, params, hasher, commons)
    cpp_srcs = [s for s in srcs if s.lang == "cpp"]
    pending = {"cpp": [], "python": []}
    pid = 0

    def flush(lang, force=False):
        while len(pending[lang]) >= 3 or (force and pending[lang]):
            group, pending[lang] = pending[lang][:3], pending[lang][3:]
            sb.host(lang, group)

    def new_plant(kind, lane, src, a, b, size, band):
        nonlocal pid
        pid += 1
        rec = {"id": f"P-{pid:04d}", "kind": kind, "lane": lane, "band": str(band), "source": src.rel,
               "source_lines": [a, b], "size": size, "effective": src.effective_tokens(a, b, params.k), "pieces": []}
        sb.truth.append(rec)
        return rec

    # L-TOK plants: types 1, 2 and 3 (R-103 items 1 to 3)
    for kind in T1 + T2 + T3 + SPLITS:
        sizes = SIZES_T12 if kind in T1 + T2 else (SIZES_T3 if kind in T3 else SIZES_SPLIT)
        for size in sizes:
            for _ in range(PER_SIZE):
                pool = srcs if rng.random() < 0.25 else cpp_srcs
                for _try in range(50):
                    src = rng.choice(pool)
                    frag = src.fragment(rng, size, params.k)
                    if frag and (src.rel, frag[0], frag[1]) not in exclude:
                        break
                else:
                    continue
                a, b, n = frag
                rec = new_plant(kind, "L-TOK", src, a, b, n, size)
                text = "\n".join(src.lines[a - 1:b])
                if kind in SPLITS:
                    lines = text.split("\n")
                    cut = len(lines) // 2
                    while cut < len(lines) - 1 and not lines[cut].strip():
                        cut += 1
                    halves = [lines[:cut], lines[cut:]]
                    rec["effective_parts"] = [src.effective_tokens(a, a + cut - 1, params.k),
                                              src.effective_tokens(a + cut, b, params.k)]
                    if kind == "T3-split-files-renamed":
                        # one consistent renaming over the whole fragment, then cut
                        # at the same line (the rewrite keeps every line in place)
                        renamed = tf.apply("T2-rename-consistent", text, src.rel, src.lang).split("\n")
                        halves = [renamed[:cut], renamed[cut:]]
                    elif kind == "T3-split-files-edited":
                        halves = [tf.apply("T3-10", "\n".join(h), src.rel, src.lang).split("\n") for h in halves]
                    # normalised tokens of each part as planted (T-CAN-2 applies to
                    # parts of at least 2t tokens, R-141)
                    rec["part_tokens"] = [len(sstok.lex(src.rel, "\n".join(h)).tokens) for h in halves]
                    if kind == "T3-split-file":
                        sb.host(src.lang, [(rec, halves[0], 0), (rec, halves[1], 1)])
                    else:
                        sb.host(src.lang, [(rec, halves[0], 0)])
                        sb.host(src.lang, [(rec, halves[1], 1)])
                    continue
                new = tf.apply(kind, text, src.rel, src.lang)
                pending[src.lang].append((rec, new.split("\n"), 0))
                flush(src.lang)
    flush("cpp", True)
    flush("python", True)

    # L-TXT plants: comment and string copies (R-103 item 4)
    runs = []
    for s in srcs:
        for run in s.lx.texts:
            runs.append((s, run))
    for words in (5, 8, 12, 20):
        cands = [(s, r) for s, r in runs if len(r) >= words]
        for _ in range(4):
            s, run = rng.choice(cands)
            start = rng.randint(0, len(run) - words)
            chosen = [w for w, _ in run[start:start + words]]
            if words < 8 and len(" ".join(chosen)) >= 50:
                chosen = chosen[:4]
            rec = new_plant("TXT-comment", "L-TXT", s, run[start][1], run[start + words - 1][1], len(chosen), words)
            lang = rng.choice(["cpp", "python"])
            mark = "//" if lang == "cpp" else "#"
            lines, line = [], []
            for w in chosen:
                line.append(w)
                if len(line) >= rng.randint(4, 9):
                    lines.append(f"{mark} " + " ".join(line))
                    line = []
            if line:
                lines.append(f"{mark} " + " ".join(line))
            pending[lang].append((rec, lines + [hw.cpp_statement(["a", "b"], 2)[0] if lang == "cpp"
                                                else hw.py_statement(["a", "b"], 2)[0]], 0))
            rec["text_lines"] = len(lines)
            flush(lang)
    strings = [(s, t) for s in srcs for t in s.lx.tokens if t.norm == sstok.STR and len(t.text.split()) >= 8
               and "\n" not in t.text]
    for _ in range(4):
        s, t = rng.choice(strings)
        rec = new_plant("TXT-string", "L-TXT", s, t.line, t.line, len(t.text.split()), "string")
        if s.lang == "cpp":
            line = f'const char* {hw.name(2)}Text = {t.text};'
        else:
            line = f'{hw.name(2).lower()}_text = {t.text}'
        pending[s.lang].append((rec, [line], 0))
        rec["text_lines"] = 1
        flush(s.lang)
    flush("cpp", True)
    flush("python", True)

    # L-HASH plants: copied data files and line runs (R-103 item 4)
    for item in manifest["items"]:
        base = os.path.join(cal_dir, item["path"])
        for rel in E.walk_files(base):
            if sstok.language_of(rel) in ("json", "xml", "cmake", "shell"):
                with open(os.path.join(base, rel), "rb") as f:
                    data = f.read()
                pid += 1
                variant = rng.choice(["same", "crlf", "trailing"])
                if variant == "crlf":
                    data = data.replace(b"\n", b"\r\n")
                elif variant == "trailing":
                    data = b"\n".join(ln + b"  " if ln else ln for ln in data.split(b"\n"))
                name = rel.rsplit("/", 1)[-1]
                path = f"data/copied_{pid:04d}_{hw.name(1)}{os.path.splitext(name)[1] or '.txt'}"
                if name == "CMakeLists.txt":
                    path = f"cmake/copied_{pid:04d}/CMakeLists.txt"
                sb.files[path] = data
                n = data.count(b"\n")
                sb.truth.append({"id": f"P-{pid:04d}", "kind": "HASH-file", "lane": "L-HASH", "band": "file",
                                 "source": f"{item['path']}/{rel}", "size": n, "effective": n,
                                 "pieces": [{"path": path, "lines": [1, n], "part": 0}]})
    for nlines in (4, 6, 8, 10):
        for _ in range(4):
            for _try in range(200):
                s = rng.choice(cpp_srcs)
                nt = [ln for ln in range(1, len(s.lines) + 1) if E.is_nontrivial_line(s.lines[ln - 1])
                      and ln not in s.multi]
                start = rng.randrange(max(1, len(nt) - nlines))
                seq = nt[start:start + nlines]
                if len(seq) == nlines and seq[-1] - seq[0] < nlines * 2 + 4 and \
                        all(ln not in s.multi for ln in range(seq[0], seq[-1] + 1)):
                    break
            a, b = seq[0], seq[-1]
            rec = new_plant("HASH-lines", "L-HASH", s, a, b, nlines, nlines)
            rec["effective"] = nlines
            pending["cpp"].append((rec, s.lines[a - 1:b], 0))
            flush("cpp")
    flush("cpp", True)

    # L-ID plants: distinctive identifiers without copied code (R-103 item 4)
    for n_ids in (2, 3, 4):
        for _ in range(4):
            for _try in range(100):
                s = rng.choice(cpp_srcs)
                names = sorted({nm for nm, _ in s.lx.idents if E.is_distinctive(nm, params, commons)})
                if len(names) >= n_ids:
                    break
            chosen = rng.sample(names, n_ids)
            rec = new_plant("ID-names", "L-ID", s, 0, 0, n_ids, n_ids)
            rec["effective"] = n_ids
            body = [f"long {nm} = {rng.randint(1, 99)};" for nm in chosen]
            body += [f"{chosen[0]} += {chosen[-1]} * {rng.randint(2, 9)};"]
            sb.host("cpp", [(rec, body, 0)])

    # Negative controls (R-104), the registered dependency (R-104 (c)) and clean hosts.
    # Control (a) is every set of independent re-implementations the manifest
    # lists (reimplementations, reimplementations_s3); control (b) the idiom
    # code. For R-136 each file's non-blank physical lines (Q-906-17) are
    # recorded with the lanes that examine it.
    neg = control_sets(cal_dir, manifest)
    negative_lines = 0
    controls = {}
    for key, control in CONTROL_KEYS:
        if key not in neg:
            continue
        base = os.path.join(cal_dir, neg[key])
        for rel in E.walk_files(base):
            if rel.endswith(".md"):
                continue
            with open(os.path.join(base, rel), "rb") as f:
                data = f.read()
            path = f"negative/{key}/{rel}"
            sb.files[path] = data
            negative_lines += data.count(b"\n")
            if not ssrun.in_scope(path):
                continue  # not part of the scanned subject (R-55)
            fi = E.FileInfo(path, data, params, hasher, commons)
            lanes = ["L-HASH"] + ([] if fi.skip else ["L-TOK", "L-TXT", "L-ID"])
            nonblank = sum(1 for ln in data.decode("utf-8", "replace").splitlines() if ln.strip())
            controls[path] = {"control": control, "set": key, "nonblank_lines": nonblank, "lanes": lanes}
    for c in manifest["commons"]:
        base = os.path.join(cal_dir, c["path"])
        for rel in E.walk_files(base):
            with open(os.path.join(base, rel), "rb") as f:
                sb.files[f"third_party/{rel}"] = f.read()
    for lang in ("cpp", "cpp", "cpp", "python"):
        sb.host(lang, [])
    stats = {"negative_lines": negative_lines, "host_lines": sb.host_lines, "hosts": sb.n_hosts,
             "controls": controls}
    return sb.files, sb.truth, stats


# ---------------------------------------------------------------- scoring (R-105)
def _overlaps(c, piece):
    return c.path == piece["path"] and c.first <= piece["lines"][1] and c.last >= piece["lines"][0]


def _localised(cands, piece):
    a, b = piece["lines"]
    for c in cands:
        overlap = min(b, c.last) - max(a, c.first) + 1
        beyond = max(0, a - c.first) + max(0, c.last - b)
        if overlap >= 0.8 * (b - a + 1) and beyond <= 20:
            return True
    return False


def eligible(rec, params):
    """Whether a plant is at or above its lane's guarantee size (R-105).
    [confirm] C-906-14: for L-TOK candidates the guarantee size is R_min
    (types 1 and 2) and max(2t, R_min) (type 3), counted in tokens that pass
    the commons filter; L-TXT txt_words words; L-HASH hash_lines lines;
    L-ID id_min_shared identifiers."""
    lane, kind = rec["lane"], rec["kind"]
    if lane == "L-TOK":
        if kind in SPLITS:
            return all(e >= max(2 * params.t, params.r_min) for e in rec["effective_parts"])
        need = max(2 * params.t, params.r_min) if kind in T3 else params.r_min
        return rec["effective"] >= need
    if lane == "L-TXT":
        return rec["size"] >= params.txt_words
    if lane == "L-HASH":
        return rec["kind"] == "HASH-file" or rec["size"] >= params.hash_lines
    if lane == "L-ID":
        return rec["size"] >= params.id_min_shared
    return False


def score(rr, truth, files, stats, params):
    by_lane = {}
    for c in rr.candidates:
        by_lane.setdefault(c.lane, []).append(c)
    rows = {}
    bands = {}
    can2 = []
    loc_total = loc_good = 0
    below_k = below_k_reported = 0
    plant_paths = {}
    for rec in truth:
        lane = rec["lane"]
        cands = by_lane.get(lane, [])
        reported_parts = [any(_overlaps(c, p) for c in cands) for p in rec["pieces"]]
        reported = all(reported_parts) if reported_parts else False
        for p in rec["pieces"]:
            plant_paths.setdefault(p["path"], []).append(p["lines"])
        row = rows.setdefault(rec["kind"], {"lane": lane, "plants": 0, "eligible": 0, "detected": 0,
                                            "below_guarantee": 0, "below_reported": 0})
        row["plants"] += 1
        band = bands.setdefault(rec["kind"], {}).setdefault(rec.get("band", "-"),
                                                             {"plants": 0, "eligible": 0, "detected": 0})
        band["plants"] += 1
        if rec["kind"] in CAN2_KINDS and min(rec["part_tokens"]) >= 2 * params.t:
            # T-CAN-2 (R-141): reported at both locations
            can2.append({"plant": rec["id"], "kind": rec["kind"], "band": rec.get("band", "-"),
                         "part_tokens": list(rec["part_tokens"]),
                         "parts_reported": [bool(x) for x in reported_parts], "detected": bool(reported)})
        if lane == "L-TOK" and rec["size"] < params.k:
            below_k += 1
            below_k_reported += bool(any(reported_parts))
        if eligible(rec, params):
            row["eligible"] += 1
            band["eligible"] += 1
            if reported:
                row["detected"] += 1
                band["detected"] += 1
                for p in rec["pieces"]:
                    good = _localised([c for c in cands if _overlaps(c, p)], p)
                    row["localised"] = row.get("localised", 0) + good
                    row["localisation_counted"] = row.get("localisation_counted", 0) + 1
                    # [confirm] T-CAL-5: plants of the 30 % type-3 change, whose
                    # recall is "measured and reported only" (T-CAL-3), are
                    # reported per transformation but not counted here.
                    if rec["kind"] not in MEASURED_ONLY:
                        loc_total += 1
                        loc_good += good
        else:
            row["below_guarantee"] += 1
            row["below_reported"] += bool(any(reported_parts))
    for row in rows.values():
        row["recall_pct"] = round(100.0 * row["detected"] / row["eligible"], 2) if row["eligible"] else None
    neg_fp = {lane: 0 for lane in E.LANES}
    host_fp = {lane: 0 for lane in E.LANES}
    for c in rr.candidates:
        if c.path.startswith("negative/"):
            neg_fp[c.lane] += 1
        elif c.path.startswith("src/"):
            spans = plant_paths.get(c.path, [])
            if not any(c.first <= b and c.last >= a for a, b in spans):
                host_fp[c.lane] += 1
    vendored = sum(1 for c in rr.candidates if c.path.startswith("third_party/"))
    neg_lines = max(stats["negative_lines"], 1)
    host_lines = max(stats["host_lines"], 1)
    result = {
        "per_transformation": dict(sorted(rows.items())),
        "localisation_pct": round(100.0 * loc_good / loc_total, 2) if loc_total else None,
        "localisation_counted": loc_total,
        "below_k": {"plants": below_k, "reported": below_k_reported,
                    "pct": round(100.0 * below_k_reported / below_k, 2) if below_k else 0.0},
        "false_positives_negative_controls": {lane: {"candidates": n, "per_1000_lines": round(1000.0 * n / neg_lines, 3)}
                                              for lane, n in neg_fp.items()},
        "false_positives_host_code": {lane: {"candidates": n, "per_1000_lines": round(1000.0 * n / host_lines, 3)}
                                      for lane, n in host_fp.items()},
        "registered_dependency_candidates": vendored,
        "canary": rr.canary,
        "index_check": rr.index_check,
        "self_recall": dict(rr.self_recall),
        "negative_lines": stats["negative_lines"],
        "host_lines": stats["host_lines"],
        "per_band": {k: dict(sorted(v.items(), key=lambda kv: _band_key(kv[0]))) for k, v in sorted(bands.items())},
        "split_files_t_can_2": can2,
        "false_alarms": false_alarms(rr.candidates, stats.get("controls", {}), params.t),
    }
    return result


def _band_key(band):
    return (0, int(band), "") if band.isdigit() else (1, 0, band)


def _ceil_count(per_1000, lines):
    """A per-1,000-lines value applied as a count, rounded up (R-136 item 2)."""
    return int(math.ceil(per_1000 * lines / 1000.0 - 1e-9))


def poisson_upper_95(n):
    """One-sided 95 % upper confidence bound of a Poisson mean for an observed
    count n (the default rule of Q-906-16, R-136 item 2): the mean m with
    P(X <= n | m) = 0.05, found by bisection."""
    def cdf(m):
        term = total = math.exp(-m)
        for i in range(1, n + 1):
            term *= m / i
            total += term
        return total
    lo, hi = 0.0, 10.0 + 10.0 * n
    for _ in range(200):
        mid = (lo + hi) / 2
        if cdf(mid) > 0.05:
            lo = mid
        else:
            hi = mid
    return (lo + hi) / 2


def false_alarms(candidates, controls, t=40):
    """R-105 (1), R-136 items 1 and 2, R-110 (SPEC-906 0.5): per lane, the raw
    count of candidates formed in negative controls (a) and (b) before any
    triage, the non-blank lines of those controls the lane examined
    (Q-906-17) and the rate per 1,000 lines, for (a), (b) and pooled, each
    against the ceiling and hard cap in force. Candidates are listed by ID
    and location only; classifying them is the operator's (R-137, R-139)."""
    listed = []
    for n, c in enumerate(sorted((c for c in candidates if c.path in controls), key=lambda c: c.key()), 1):
        listed.append({"id": f"NC-{n:03d}", "lane": c.lane, "control": controls[c.path]["control"],
                       "set": controls[c.path]["set"], "path": c.path, "lines": [c.first, c.last],
                       # R-137 Rules, R-138: measured on our side by the tooling
                       "span_tokens": c.span, "longest_type1_tokens": c.type1,
                       "type1_at_least_t": c.type1 is not None and c.type1 >= t})
    lanes = {}
    sets = sorted({v["set"] for v in controls.values()})
    for lane in E.LANES:
        ceiling = FA_CEILING_PER_1000[lane]
        out = {}
        for group in ("a", "b", "pooled") + tuple(f"set:{k}" for k in sets):
            def member(v):
                if group.startswith("set:"):
                    return v["set"] == group[4:]
                return group == "pooled" or v["control"] == group
            files = [p for p, v in controls.items() if lane in v["lanes"] and member(v)]
            lines = sum(controls[p]["nonblank_lines"] for p in files)
            count = sum(1 for c in listed if c["lane"] == lane and member(c))
            g = {"candidates": count, "files": len(files), "lines": lines,
                 "per_1000_lines": round(1000.0 * count / lines, 3) if lines else None,
                 "ceiling_per_1000": ceiling}
            if ceiling == 0.0:
                g["applied_as"] = "any non-zero count"
                g["exceeded"] = count > 0
                g["hard_cap_reached"] = count > 0  # every exceedance counts as the hard cap (R-136 item 2)
            elif lines < FA_RATE_MIN_LINES:
                g["applied_as"] = "count (fewer than 2,000 lines)"
                g["ceiling_count"] = _ceil_count(ceiling, lines)
                g["hard_cap_count"] = _ceil_count(FA_HARD_CAP_FACTOR * ceiling, lines)
                g["exceeded"] = count > g["ceiling_count"]
                g["hard_cap_reached"] = count >= g["hard_cap_count"] and count > 0
            else:
                g["applied_as"] = "rate"
                g["hard_cap_per_1000"] = FA_HARD_CAP_FACTOR * ceiling
                g["exceeded"] = 1000.0 * count / lines > ceiling
                g["hard_cap_reached"] = 1000.0 * count / lines >= FA_HARD_CAP_FACTOR * ceiling
            if group.startswith("set:"):
                # T-M01-04m: each control set separately; R-136 applies its
                # ceilings to (a), (b) and pooled, so a set's figures are informational
                g["ceiling_applies"] = False
                g["authors"] = CONTROL_SET_AUTHORS.get(group[4:], "unknown")
                out.setdefault("sets", {})[group[4:]] = g
            else:
                out[group] = g
        if lane == "L-TOK":
            a_lines = out["a"]["lines"]
            out["ceiling_status"] = ("provisional (R-136 item 2: set from one unverified measurement)"
                                     if a_lines < FA_RATE_MIN_LINES else
                                     "provisional; this calibration has at least 2,000 lines of control (a), so the "
                                     "value expires: a re-derived value is proposed below and the owner records the "
                                     "ceiling before any MILESTONE or RELEASE gate relies on this calibration")
            if a_lines >= FA_RATE_MIN_LINES:
                ucb = 1000.0 * poisson_upper_95(out["a"]["candidates"]) / a_lines
                out["proposed_ceiling_per_1000"] = {
                    "rule": "Q-906-16 default: one-sided 95 % upper confidence bound of the (a) rate, Poisson",
                    "value": round(ucb, 3),
                    "note": "a proposal for the owner's decision; it must not exceed 5.0 unless the owner records a "
                            "reason that does not cite false-alarm workload (R-136 item 2)"}
        lanes[lane] = out
    exceeded = any(lanes[l][g]["exceeded"] for l in E.LANES for g in ("a", "b", "pooled"))
    capped = any(lanes[l][g]["hard_cap_reached"] for l in E.LANES for g in ("a", "b", "pooled"))
    return {"lines_definition": "non-blank physical lines of the control files the lane examined (Q-906-17)",
            "sets_note": "per_lane.<lane>.sets gives each control set separately (T-M01-04m); the ceilings of "
                         "R-136 apply to (a), (b) and pooled only, so 'exceeded' of a set is informational",
            "per_lane": lanes, "ceiling_exceeded": exceeded, "hard_cap_reached": capped,
            "investigation": "required (R-136 item 3)" if exceeded else "not required",
            "candidates": listed,
            "classification": "pending: every candidate is classified blind by the operator (R-137, R-139 item 1); "
                              "not done by the calibration tooling"}


def check_targets(sc):
    fails = []
    rows = sc["per_transformation"]

    def need(kinds, target, label):
        for k in kinds:
            r = rows.get(k)
            if not r or r["eligible"] == 0:
                fails.append(f"{label}: no eligible plants for {k}")
            elif r["recall_pct"] < target:
                fails.append(f"{label}: {k} recall {r['recall_pct']} % < {target} %")
    need(T1, TARGETS["T-CAL-1"], "T-CAL-1")
    need(T2, TARGETS["T-CAL-2"], "T-CAL-2")
    need(("T3-10",) + SPLITS, TARGETS["T-CAL-3-10"], "T-CAL-3")
    need(("T3-20",), TARGETS["T-CAL-3-20"], "T-CAL-3")
    need(("TXT-comment", "TXT-string", "HASH-file", "HASH-lines"), TARGETS["T-CAL-4"], "T-CAL-4")
    need(("ID-names",), TARGETS["T-CAL-1"], "L-ID recall")
    if sc["localisation_pct"] is None or sc["localisation_pct"] < TARGETS["T-CAL-5"]:
        fails.append(f"T-CAL-5: localisation {sc['localisation_pct']} % < {TARGETS['T-CAL-5']} %")
    for key in ("false_positives_negative_controls", "false_positives_host_code"):
        for lane, v in sc[key].items():
            if v["per_1000_lines"] > TARGETS["T-CAL-6"]:
                fails.append(f"T-CAL-6: {key} {lane} {v['per_1000_lines']} per 1,000 lines")
    if sc["below_k"]["pct"] > TARGETS["T-CAL-7"]:
        fails.append(f"T-CAL-7: {sc['below_k']['pct']} % of plants below k reported")
    if sc["registered_dependency_candidates"]:
        fails.append("R-104 (c): the registered dependency produced candidates after the commons filter")
    if sc["canary"] != "detected":
        fails.append("T-CAN: canary missed")
    # T-CAN-2 (R-141): the split canary and every split-across-files plant with
    # type-1 or type-2 parts of at least 2t tokens, at both locations.
    if sc.get("split_canary") != "detected":
        fails.append("T-CAN-2: split canary missed")
    for p in sc.get("split_files_t_can_2", []):
        if not p["detected"]:
            fails.append(f"T-CAN-2: split-across-files plant {p['plant']} ({p['kind']}) not reported at both locations")
    if sc["index_check"] != "pass" or sc["self_recall"]["found"] != sc["self_recall"]["sampled"]:
        fails.append("T-IDX: index integrity or self-recall failed")
    val = sc.get("validator", {})
    if not val.get("valid_report_accepted", False):
        fails.append("T-VAL: the valid report or a valid one-finding copy of it was rejected")
    elif val.get("rejected_pct", 0) < TARGETS["T-VAL"]:
        fails.append("T-VAL: a synthetic leaking report was accepted")
    return fails


# ---------------------------------------------------------------- validator self-test (R-107 (a))
LEAK_PAYLOADS = (
    "int remaining(int pos, int len) { return len - pos; }",
    "foreign/alpha/src/meter_grid.cpp",
    "computeTupletSpanOffsets",
    "This region looks like the other program's beam code",
    "pseudo-alpha/src/beam_planner.cpp:120",
    "0f" * 32 + " foreign",
    "../../outside/path.cpp",
    "G1 matched TupletSpan::slotOffsets",
)


def _paths(obj, prefix=()):
    if isinstance(obj, dict):
        for k, v in obj.items():
            yield from _paths(v, prefix + (k,))
        yield prefix, obj
    elif isinstance(obj, list):
        for i, v in enumerate(obj):
            yield from _paths(v, prefix + (i,))
        yield prefix, obj
    else:
        yield prefix, obj


def _set(obj, path, value):
    for p in path[:-1]:
        obj = obj[p]
    obj[path[-1]] = value


def one_finding_copy(report, i):
    """A copy of the report whose findings list holds finding i alone,
    numbered 001, with the counts made to agree with it (the validator checks
    that counts and findings agree, T-M01-04k): a valid report whenever the
    report is valid."""
    r = json.loads(json.dumps(report))
    f = r["findings"][i]
    f["id"] = f"F-{r['run_id']}-001"
    r["findings"] = [f]
    for lane, c in r["counts"].items():
        for k in ("pending", "F2", "F3"):
            c[k] = int(f["lane"] == lane and f["state"] == k)
        c["candidates"] = c["F0"] + c["F1"] + c["F2"] + c["F3"] + c["pending"]
    return r


# Leak shapes the self-test plants (R-107 (a)); 'text' to 'extra-finding' are
# those of T-M01-04c; the others were added in T-M01-04k, each for a way a
# well-formed value could still carry foreign content out of the VE.
LEAK_SHAPES = ("text", "extra-property", "extra-finding", "lookalike-digit", "integer-payload",
               "unverified-hash", "order", "count", "unit", "duplicate", "calendar")
_LOOKALIKE = (0xFF10, 0x0660, 0x06F0, 0x0966)  # fullwidth, Arabic-Indic, extended Arabic-Indic, Devanagari


def iter_labelled_leaks(report, minimum=200, expected=None):
    """Yields (shape, report) pairs: reports with pseudo-foreign text, paths,
    identifiers or free text planted in every field (R-107 (a)), extra
    properties at every level, and the T-M01-04k shapes of LEAK_SHAPES; at
    least 'minimum' of them, each a fresh copy made one at a time.
    [confirm] R-107 (a): a leak planted in a field of finding i is yielded in
    a copy of the report whose findings list holds that finding alone
    (one_finding_copy, valid on its own), so that every field of every
    finding is tested at a cost linear, not quadratic, in the number of
    findings. 'unverified-hash' is planted only in fields listed in
    'expected' (ssreport.expected_values): the subject commit and the previous
    report's hash cannot be checked inside the VE."""
    full_text = json.dumps(report)
    findings = report.get("findings", [])
    one_text = [json.dumps(one_finding_copy(report, i)) for i in range(len(findings))]

    def located(path):
        if len(path) >= 2 and path[0] == "findings" and isinstance(path[1], int):
            return json.loads(one_text[path[1]]), ("findings", 0) + tuple(path[2:])
        return json.loads(full_text), tuple(path)

    def payload(i):
        return LEAK_PAYLOADS[i % len(LEAK_PAYLOADS)]

    leaves = [(p, v) for p, v in _paths(report) if p and not isinstance(v, (dict, list))]
    objects = [p for p, v in _paths(report) if isinstance(v, dict)]
    n = 0
    first = True
    while n < minimum or first:
        for i, (path, _) in enumerate(leaves):
            bad, at = located(path)
            _set(bad, at, payload(i + n))
            n += 1
            yield "text", bad
        for i, path in enumerate(objects):
            bad, at = located(path)
            target = bad
            for p in at:
                target = target[p]
            target["note"] = payload(i + n)
            n += 1
            yield "extra-property", bad
        bad = json.loads(full_text)
        bad.setdefault("findings", []).append({"id": f"F-{report['run_id']}-999", "path": LEAK_PAYLOADS[1],
                                               "lines": [1, 2], "lane": "L-TOK", "size": 80, "size_unit": "tokens",
                                               "similarity_pct": 90, "group": ["G1"], "state": "pending",
                                               "proposed_class": "none", "reason": "under-review"})
        n += 1
        yield "extra-finding", bad
        if not first:
            continue
        first = False
        # lookalike-digit: a non-ASCII digit in any string holding a digit
        for i, (path, v) in enumerate(leaves):
            if isinstance(v, str) and any(ch in "0123456789" for ch in v):
                bad, at = located(path)
                k = next(j for j, ch in enumerate(v) if ch in "0123456789")
                _set(bad, at, v[:k] + chr(_LOOKALIKE[i % len(_LOOKALIKE)] + int(v[k])) + v[k + 1:])
                n += 1
                yield "lookalike-digit", bad
        # integer-payload: text written as a number in any integer field
        for i, (path, v) in enumerate(leaves):
            if type(v) is int:
                bad, at = located(path)
                _set(bad, at, int.from_bytes(payload(i).encode(), "big"))
                n += 1
                yield "integer-payload", bad
        # unverified-hash: a well-formed value other than the known one
        for key in sorted(expected or {}):
            fake = hashlib.sha256(payload(len(key)).encode()).hexdigest()
            bad = json.loads(full_text)
            if key == "snapshot_sha256":
                bad["subject"]["snapshot_sha256"] = fake
            elif key == "manifest_sha256":
                bad["corpus"]["manifest_sha256"] = fake
            elif key == "tools":
                bad["tools"][0]["sha256"] = fake
            elif key == "parameters":
                bad["parameters"]["hash_seed"] = int(fake[:16], 16)
            elif key == "filter_version":
                bad["filter_version"] = "CF-" + str((int(bad["filter_version"][3:]) + 1) % 1000).zfill(3)
            else:
                continue
            n += 1
            yield "unverified-hash", bad
        # order: two findings swapped (numbers kept, then numbers swapped too)
        if len(findings) >= 2:
            for swap_ids in (False, True):
                bad = json.loads(full_text)
                fs = bad["findings"]
                fs[0], fs[1] = fs[1], fs[0]
                if not swap_ids:
                    fs[0]["id"], fs[1]["id"] = fs[1]["id"], fs[0]["id"]
                n += 1
                yield "order", bad
        # count: any count changed by one
        for lane in sorted(report.get("counts", {})):
            for k in ssreport.COUNT_KEYS:
                bad = json.loads(full_text)
                bad["counts"][lane][k] += 1
                n += 1
                yield "count", bad
        # unit: the other size unit in each finding
        for i in range(len(findings)):
            bad = json.loads(one_text[i])
            f = bad["findings"][0]
            f["size_unit"] = "lines" if f["size_unit"] == "tokens" else "tokens"
            n += 1
            yield "unit", bad
        # duplicate: a repeated entry in a list, or requirement IDs out of order
        bad = json.loads(full_text)
        g = sorted(bad["corpus"]["groups"])
        if g:
            bad["corpus"]["groups"][g[0]].append(dict(bad["corpus"]["groups"][g[0]][0]))
            n += 1
            yield "duplicate", bad
        for i in range(len(findings)):
            for reqs in (["SPEC-906-R-80", "SPEC-906-R-80"], ["SPEC-906-R-80", "SPEC-906-R-107"]):
                bad = json.loads(one_text[i])
                bad["findings"][0]["tests"]["requirements"] = reqs
                n += 1
                yield "duplicate", bad
        # calendar: a run ID (and its finding IDs) with a date that does not exist
        bad = json.loads(full_text)
        rid = bad["run_id"]
        fake = "S-" + rid[2:6] + "1399" + rid[10:]
        bad["run_id"] = fake
        for f in bad["findings"]:
            f["id"] = f["id"].replace(rid, fake, 1)
        n += 1
        yield "calendar", bad


def iter_synthetic_leaks(report, minimum=200, expected=None):
    for _, bad in iter_labelled_leaks(report, minimum, expected):
        yield bad


def synthetic_leaks(report, minimum=200, expected=None):
    return list(iter_synthetic_leaks(report, minimum, expected))


def validator_selftest(report, subject_lines, projects, minimum=200, expected=None):
    """R-107 (a), T-VAL: the valid report, and each one-finding copy of it
    the self-test plants into, must pass; every planted leak must be
    rejected. Counts per leak shape (LEAK_SHAPES)."""
    valid_errors = ssreport.validate(report, subject_lines, projects, expected)
    copies_rejected = sum(bool(ssreport.validate(one_finding_copy(report, i), subject_lines, projects, expected))
                          for i in range(len(report.get("findings", []))))
    total = rejected = 0
    shapes = {}
    for shape, b in iter_labelled_leaks(report, minimum, expected):
        total += 1
        bad = bool(ssreport.validate(b, subject_lines, projects, expected))
        rejected += bad
        row = shapes.setdefault(shape, {"synthetic": 0, "rejected": 0})
        row["synthetic"] += 1
        row["rejected"] += bad
    ok = valid_errors == [] and copies_rejected == 0
    return {"valid_report_accepted": ok, "valid_report_errors": valid_errors[:5],
            "valid_copies_rejected": copies_rejected,
            "synthetic": total, "rejected": rejected,
            "rejected_pct": round(100.0 * rejected / total, 2) if ok else 0.0,
            "shapes": {k: shapes[k] for k in LEAK_SHAPES if k in shapes}}


# ---------------------------------------------------------------- split canary (R-141)
def _safe_lines(text, path):
    """Line numbers before which a fragment can be inserted without landing
    inside a multi-line comment or string or after a line continuation."""
    lx = sstok.lex(path, text)
    lines = text.split("\n")
    if text.endswith("\n"):
        lines = lines[:-1]
    return lines, [ln for ln in range(1, len(lines) + 2)
                   if ln not in lx.opaque and not (ln >= 2 and lines[ln - 2].rstrip().endswith("\\"))]


def split_canary_fragment(pool_dir, rng, params):
    """An invented fragment from the C++ files of the canary pool, of at least
    4t normalised tokens and 12 non-trivial lines, and a cut into two parts of
    at least 2t tokens and 6 non-trivial lines each (R-141). Returns
    (fragment lines, cut) or None."""
    names = sorted(rel for rel in E.walk_files(pool_dir) if sstok.language_of(rel) == "cpp")
    rng.shuffle(names)
    lines = []
    for rel in names:
        with open(os.path.join(pool_dir, rel), encoding="utf-8") as f:
            lines += [ln for ln in f.read().split("\n") if ln.strip()]
        tokens = len(sstok.lex("split.cpp", "\n".join(lines)).tokens)
        nontrivial = sum(1 for ln in lines if E.is_nontrivial_line(ln))
        if tokens >= 4 * params.t and nontrivial >= 12:
            break
    else:
        return None
    cuts = []
    for cut in range(1, len(lines)):
        parts = (lines[:cut], lines[cut:])
        if all(len(sstok.lex("split.cpp", "\n".join(p)).tokens) >= 2 * params.t
               and sum(1 for ln in p if E.is_nontrivial_line(ln)) >= 6 for p in parts):
            cuts.append(cut)
    if not cuts:
        return None
    return lines, rng.choice(cuts)


def _boundary_distinct(lines, at, part, twin_kgrams, path, hasher, k):
    """True when no k-gram of normalised tokens that holds both a token of
    the inserted part and a token of the host occurs in the twin: the part's
    first and last lines are then its true boundaries in normalised form
    too, so an L-TOK region of the twin can end there (R-141 with R-106).
    T-M01-04h root cause: the twin is the whole fragment, so when the host's
    tokens next to a part equal, after normalisation (R-70), the twin's
    tokens next to the cut (for example a closing brace before the second
    part where the first part also ends with one), the match genuinely
    continues into the host and the part has no exact location in
    normalised form. Such insertion points are skipped, as the ones inside
    comments are; no parameter, normalisation or criterion changes."""
    text = "\n".join(lines[:at - 1] + part + lines[at - 1:]) + "\n"
    toks = sstok.lex(path, text).tokens
    inside = [at <= t.line < at + len(part) for t in toks]
    for i, h in enumerate(hasher.kgrams([t.norm for t in toks], k)):
        span = inside[i:i + k]
        if any(span) and not all(span) and h in twin_kgrams:
            return False
    return True


# R-141 with R-106 (T-M01-04n): how far the scanner joins matched runs with
# one corpus file on our side, per L-TOK rule: runs closer than g tokens merge
# (R-72 item 1, both rules); R-72 regions then grow over runs within
# REGION_EXTEND_FACTOR * g tokens (4g since T-M01-04k) and split-rule parts
# within EXTEND_FACTOR * g (3g). Read from the engine, never copied, so the
# canary's insertion check follows the growth the scanner actually applies.
def canary_growth_reach(params):
    """{L-TOK rule: tokens over which a region of ours grows} (T-M01-04n)."""
    return {"region": E.REGION_EXTEND_FACTOR * params.g, "split": E.EXTEND_FACTOR * params.g}


def _growth_contained(lines, at, part, path, twin_ok, hasher, commons, params):
    """True when, for every L-TOK rule, the regions of matched k-grams of the
    host-with-part against the twin that hold a token of the part, merged
    (gaps of at most g) and grown as the scanner grows them
    (canary_growth_reach), stay within the part's tokens. The k-grams are
    those the scanner matches: the filter-passing k-grams of our file
    (FileInfo.kg_ok) that are filter-passing k-grams of the twin ('twin_ok').
    T-M01-04n root cause: _boundary_distinct (T-M01-04h) looked only at
    k-grams holding both part and host tokens. A k-gram wholly in the host
    can also match the twin (the normalised host repeats a stretch of the
    twin, for example 'TYPE ID , TYPE ID ) { TYPE ID = NUM ; for ( ...');
    when it lies within g of the part the scanner merges it into the part's
    region (CAL-006 new draw, seed 6: 4 tokens after the part), and within
    4g it grows the region over it (seed 7: 39 tokens, beyond the 3g that
    T-M01-04h's placements were made under and within the 4g of T-M01-04k).
    The match then genuinely runs on into the host and the part has no exact
    location in normalised form; such points are skipped like the others.
    No parameter, normalisation, growth or criterion changes."""
    text = "\n".join(lines[:at - 1] + part + lines[at - 1:]) + "\n"
    fi = E.FileInfo(path, text.encode("utf-8"), params, hasher, commons)
    if fi.lx is None:
        return False
    inside = [i for i, t in enumerate(fi.lx.tokens) if at <= t.line < at + len(part)]
    if not inside:
        return False
    lo, hi = inside[0], inside[-1] + 1
    pos = [i for i, (h, ok) in enumerate(zip(fi.kg, fi.kg_ok)) if ok and h in twin_ok]
    regions = E.merge_intervals([(i, i + params.k) for i in pos], params.g)
    seeds = [n for n, (s, e, _) in enumerate(regions) if s < hi and e > lo]
    for reach in canary_growth_reach(params).values():
        for s, e, _ in E.extend_regions_from(regions, seeds, reach):
            if s < lo or e > hi:
                return False
    return True


def split_canary(ix, hasher, commons, subject, pool_dir, seed, insert_twin=True):
    """R-141 at calibration: the two parts of a split canary go into two
    different files of a copy of the subject, the whole twin into a copy of
    the index, and both parts must be reported at their exact locations by
    L-TOK and by L-HASH, with the criterion of the canary of R-106
    (ssrun.canary_detected: at least 80 % of the part's lines and no line
    outside them). Returns ('detected' or 'missed', per-part detail).
    The twin is the whole fragment; each part is inserted only where its
    boundaries are distinct from the twin in normalised form
    (_boundary_distinct, T-M01-04h) and the scanner's region growth from
    the part stays within the part (_growth_contained, T-M01-04n), drawing
    again from the remaining safe lines otherwise. The detail records the lines of each part and of every
    candidate that matches the twin."""
    rng = random.Random(seed)
    got = split_canary_fragment(pool_dir, rng, ix.params)
    targets = []
    for path in sorted(subject.files):
        if sstok.language_of(path) == "cpp":
            text, _ = E.decode_text(subject.files[path])
            if text is not None and len(subject.files[path]) <= E.MAX_TEXT_BYTES:
                targets.append((path, text))
    if not got or len(targets) < 2:
        return "missed", []
    frag, cut = got
    parts = (frag[:cut], frag[cut:])
    twin = ("\n".join(frag) + "\n").encode("utf-8")
    twin_kgrams = set(hasher.kgrams([t.norm for t in sstok.lex("split_canary.cpp", twin.decode("utf-8")).tokens],
                                    ix.params.k))
    tfi = E.FileInfo("canary/split_canary.cpp", twin, ix.params, hasher, commons)
    twin_ok = frozenset(h for h, ok in zip(tfi.kg, tfi.kg_ok) if ok)
    placed = []
    for (path, text), part in zip(rng.sample(targets, 2), parts):
        lines, safe = _safe_lines(text, path)
        at = None
        while safe:
            at = rng.choice(safe)
            if (_boundary_distinct(lines, at, part, twin_kgrams, path, hasher, ix.params.k)
                    and _growth_contained(lines, at, part, path, twin_ok, hasher, commons, ix.params)):
                break
            safe.remove(at)
            at = None
        if at is None:  # no insertion point with distinct boundaries: never a pass
            return "missed", []
        new_text = "\n".join(lines[:at - 1] + part + lines[at - 1:]) + "\n"
        placed.append((path, new_text.encode("utf-8"), at, len(part)))
    if insert_twin:
        cix, twin_fid = ssrun.index_copy_with_twin(ix, "canary/split_canary.cpp", twin, hasher, commons)
    else:  # T-906-10 (d): with the twin withheld the split canary must be missed
        cix, twin_fid = ix, -1
    scanner = E.Scanner(cix, hasher, commons)
    detail = []
    for part, (path, data, at, count) in enumerate(placed):
        found, _, _ = scanner.scan_file(path, data)
        hit = ssrun.canary_detected(found, path, at, count, twin_fid)
        detail.append({"part": part, "path": path, "lines": [at, at + count - 1], "exact": hit,
                       "candidates": {lane: [[c.first, c.last] for c in found if c.lane == lane and twin_fid in c.fids]
                                      for lane in ("L-TOK", "L-HASH")}})
    return ("detected" if all(d["exact"] for d in detail) else "missed"), detail


# ---------------------------------------------------------------- the calibration run
def corpus_stats(cal_dir):
    """Size of the calibration corpus (R-102, R-133). The calibration records
    under records/ are results, not corpus, and are not counted (T-M01-04h:
    counting CAL-001 inflated the corpus of the next record). The public-standard
    sources under standards/ are filter material (R-76 (b)), not corpus."""
    lines = cpp = files = 0
    for rel in E.walk_files(cal_dir):
        if rel.startswith("records/") or rel.startswith(STANDARDS_DIR + "/"):
            continue
        with open(os.path.join(cal_dir, rel), "rb") as f:
            n = f.read().count(b"\n")
        files += 1
        lines += n
        if sstok.language_of(rel) == "cpp":
            cpp += n
    return {"files": files, "lines": lines, "cpp_lines": cpp, "cpp_pct": round(100.0 * cpp / max(lines, 1), 1)}


STANDARDS_DIR = "standards"


def setup(cal_dir, params, spec_vocab_dir=None, use_commons=True):
    with open(os.path.join(cal_dir, "manifest.json"), encoding="utf-8") as f:
        manifest = json.load(f)
    hasher = E.Hasher(params.hash_seed)
    commons = E.builtin_commons(params, hasher)
    if use_commons:
        for c in manifest["commons"]:
            commons.add_tree(os.path.join(cal_dir, c["path"]), c["category"], params, hasher, f"{c['path']}/")
        std = os.path.join(cal_dir, STANDARDS_DIR)
        if os.path.isfile(os.path.join(std, "SOURCES.json")):  # R-76 (b), T-M01-04i
            commons.add_standards(std, params, hasher, f"{STANDARDS_DIR}/")
    if spec_vocab_dir:
        commons.add_vocabulary_from_text(spec_vocab_dir, "d")
    ix = E.build_index(manifest, cal_dir, params, hasher, commons)
    return manifest, hasher, commons, ix


def earlier_fragments(cal_dir, manifest, params, hasher, commons, seeds=EARLIER_DRAW_SEEDS):
    """(source, first line, last line) of every L-TOK fragment drawn in plant
    seed space 1 on the given seeds (the plants of CAL-001 to CAL-005), and
    the (kind, source, lines) of every other plant of those draws (R-144)."""
    frags, others = set(), set()
    for s in seeds:
        _, truth, _ = build_subject(cal_dir, manifest, params, hasher, commons, plant_seed(s, 1))
        for r in truth:
            if r["lane"] == "L-TOK":
                frags.add((r["source"], r["source_lines"][0], r["source_lines"][1]))
            else:
                others.add((r["kind"], r["source"], tuple(r.get("source_lines", ()))))
    return frags, others


def calibrate(cal_dir, seed=1, params=None, version="CAL-001", date=None, spec_vocab_dir=None, keep=None,
              plant_space=1, exclude=None):
    """Runs the full calibration and returns the calibration record (numbers
    only, no corpus text, R-110). 'keep', if a dict, receives the run
    objects for tests. 'plant_space' selects the plant seed space (R-144,
    plant_seed); 'exclude' lists L-TOK fragments not to draw again. The
    canary, split canary and self-recall keep the calibration seed."""
    params = params or E.Params()
    manifest, hasher, commons, ix = setup(cal_dir, params, spec_vocab_dir)
    recorded = ix.item_digests()
    files, truth, stats = build_subject(cal_dir, manifest, params, hasher, commons, plant_seed(seed, plant_space),
                                        exclude=exclude)
    snap = hashlib.sha256()
    for p in sorted(files):
        snap.update(p.encode() + b"\0" + hashlib.sha256(files[p]).digest())
    subject = ssrun.Subject(files, snap.hexdigest())
    rr = ssrun.run_scan(ix, hasher, commons, subject, recorded, canary_pool=os.path.join(cal_dir, manifest["canary_pool"]),
                        canary_seed=seed, self_recall_seed=seed, check_calibration=False)
    sc = score(rr, truth, files, stats, params)
    sc["split_canary"], sc["split_canary_parts"] = split_canary(ix, hasher, commons, subject,
                                                                os.path.join(cal_dir, manifest["canary_pool"]), seed)
    date = date or datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    rr.calibration = {"version": version, "date": date, "result": "pass"}
    manifest_sha = hashlib.sha256(json.dumps(manifest, sort_keys=True).encode()).hexdigest()
    report = ssreport.build_report(rr, ix, subject, run_id="S-" + date.replace("-", "") + "-000", gate="INTERIM",
                                   commit="0" * 40, corpus_version=manifest["corpus_version"],
                                   manifest_sha256=manifest_sha)
    sc["validator"] = validator_selftest(report, subject.line_counts(), manifest["projects"],
                                         expected=ssreport.expected_values(subject, params, manifest_sha,
                                                                           ix.filter_version))
    fails = check_targets(sc)
    # R-143: a calibration using a filter with an R-76 (c) entry of t or more
    # tokens ends 'error', whatever its other results.
    r143 = commons.r143_problems(params.t)
    record = {
        "schema": "1.0",
        "version": version,
        "date": date,
        "stage": STAGE,
        "result": "error" if r143 else ("pass" if not fails else "fail"),
        "failures": r143 + fails,
        "tool": {"name": E.TOOL_NAME, "version": E.TOOL_VERSION},
        "tool_sha256": E.tool_sha256(),
        "parameters": params.as_dict(),
        "filter_version": commons.version,
        "filter_digest": commons.digest(),
        "filter_min_distinct": commons.min_distinct,
        "filter": commons.filter_record(),
        "seed": seed,
        "plant_space": plant_space,
        "plant_seed": plant_seed(seed, plant_space),
        "corpus": corpus_stats(cal_dir),
        "plants": len(truth),
        "subject_files": len(files),
        "scores": sc,
        "targets": TARGETS,
    }
    if isinstance(keep, dict):
        keep.update(manifest=manifest, hasher=hasher, commons=commons, ix=ix, recorded=recorded, files=files,
                    truth=truth, subject=subject, rr=rr, report=report, stats=stats)
    return record


# ---------------------------------------------------------------- the R-110 record (several seeds)
LEGACY_FP_PREFIX = "T-CAL-6: "


def _pooled_rows(per_seed):
    out = {}
    for sc in per_seed:
        for kind, r in sc["per_transformation"].items():
            o = out.setdefault(kind, {"lane": r["lane"], "plants": 0, "eligible": 0, "detected": 0,
                                      "below_guarantee": 0, "below_reported": 0, "localised": 0,
                                      "localisation_counted": 0})
            for key in ("plants", "eligible", "detected", "below_guarantee", "below_reported", "localised",
                        "localisation_counted"):
                o[key] += r.get(key, 0)
    for o in out.values():
        o["recall_pct"] = round(100.0 * o["detected"] / o["eligible"], 2) if o["eligible"] else None
        o["localisation_pct"] = (round(100.0 * o["localised"] / o["localisation_counted"], 2)
                                 if o["localisation_counted"] else None)
    return dict(sorted(out.items()))


def earlier_summary(rec):
    """What R-110 lists of an earlier calibration beside a new one: its raw
    false-alarm counts, lines and rates per lane for (a), (b) and pooled, and
    its canary and split-canary results per seed."""
    return {
        "version": rec["version"],
        "date": rec["date"],
        "tool_sha256": rec["tool_sha256"],
        "false_alarms": {lane: {g: {k: v[g][k] for k in ("candidates", "lines", "per_1000_lines")}
                                for g in ("a", "b", "pooled")}
                         for lane, v in sorted(rec["false_alarms"]["per_lane"].items())},
        "canary": rec["summary"]["canary"],
        "split_canary": rec["summary"]["split_canary"],
    }


def r135_comparison(per_seed, in_force):
    """R-135, R-136 item 3: every recall, localisation, canary, split-canary
    (with T-CAN-2) and self-recall figure of this calibration beside the one
    of the calibration in force, seed by seed; 'lower' lists every figure
    that is lower. Computed, never a reason to change anything."""
    old_seeds = in_force["per_seed"]
    rows, lower = [], []

    def add(seed, figure, old, new, worse):
        rows.append({"seed": seed, "figure": figure, "in_force": old, "this": new})
        if worse:
            lower.append(f"seed {seed}: {figure} {old} -> {new}")
    rank = {"detected": 1, "missed": 0}
    for seed, n in sorted(per_seed.items()):
        o = old_seeds.get(seed)
        if o is None:
            continue
        for kind, orow in sorted(o["per_transformation"].items()):
            nrow = n["per_transformation"].get(kind, {})
            orc, nrc = orow.get("recall_pct"), nrow.get("recall_pct")
            add(seed, f"recall {kind}", orc, nrc, orc is not None and (nrc is None or nrc < orc))
            if orow.get("localisation_counted"):
                ol = round(100.0 * orow.get("localised", 0) / orow["localisation_counted"], 2)
                nl = (round(100.0 * nrow.get("localised", 0) / nrow["localisation_counted"], 2)
                      if nrow.get("localisation_counted") else None)
                add(seed, f"localisation {kind}", ol, nl, nl is None or nl < ol)
        add(seed, "localisation (T-CAL-5)", o["localisation_pct"], n["localisation_pct"],
            n["localisation_pct"] is None or n["localisation_pct"] < o["localisation_pct"])
        for key in ("canary", "split_canary"):
            add(seed, key, o[key], n[key], rank.get(n[key], 0) < rank.get(o[key], 0))
        oc = sum(p["detected"] for p in o["split_files_t_can_2"])
        nc = sum(p["detected"] for p in n["split_files_t_can_2"])
        add(seed, "T-CAN-2 plants detected at both locations", f"{oc}/{len(o['split_files_t_can_2'])}",
            f"{nc}/{len(n['split_files_t_can_2'])}", nc < oc or nc < len(n["split_files_t_can_2"]))
        osr, nsr = o["self_recall"], n["self_recall"]
        add(seed, "self-recall", f"{osr['found']}/{osr['sampled']}", f"{nsr['found']}/{nsr['sampled']}",
            nsr["found"] < osr["found"] or nsr["found"] < nsr["sampled"])
    return {"in_force": in_force["version"], "figures": rows, "lower": lower, "none_lower": not lower}


def _fa_rows(fa):
    """R-136 item 1 figures per lane for (a), (b), pooled and each control set."""
    keys = ("candidates", "lines", "per_1000_lines", "exceeded", "hard_cap_reached")
    out = {}
    for lane, v in sorted(fa["per_lane"].items()):
        row = {g: {k: v[g][k] for k in keys} for g in ("a", "b", "pooled")}
        row["sets"] = {name: {k: g[k] for k in ("candidates", "lines", "per_1000_lines", "authors")}
                       for name, g in sorted(v.get("sets", {}).items())}
        out[lane] = row
    return out


def _seed_entry(rec):
    sc = rec["scores"]
    return {
        "result": rec["result"],
        "failures": rec["failures"],
        "detection_failures": [x for x in rec["failures"] if not x.startswith(LEGACY_FP_PREFIX)],
        "plant_seed": rec["plant_seed"],
        "plants": rec["plants"],
        "subject_files": rec["subject_files"],
        "per_transformation": sc["per_transformation"],
        "per_band": sc["per_band"],
        "localisation_pct": sc["localisation_pct"],
        "localisation_counted": sc["localisation_counted"],
        "below_k": sc["below_k"],
        "canary": sc["canary"],
        "split_canary": sc["split_canary"],
        "split_canary_parts": sc["split_canary_parts"],
        "split_files_t_can_2": sc["split_files_t_can_2"],
        "index_check": sc["index_check"],
        "self_recall": sc["self_recall"],
        "validator": {k: sc["validator"][k] for k in ("valid_report_accepted", "valid_copies_rejected",
                                                       "synthetic", "rejected", "rejected_pct", "shapes")},
        "registered_dependency_candidates": sc["registered_dependency_candidates"],
        "false_positives_host_code": sc["false_positives_host_code"],
        "false_alarm_candidates": len(sc["false_alarms"]["candidates"]),
        # R-136 item 1 per seed: since T-M01-04j a split-rule candidate in a
        # control can depend on the plants of the seed
        "false_alarms_per_lane": _fa_rows(sc["false_alarms"]),
    }


def _band_totals(runs):
    bands = {}
    for rec in runs:
        for kind, bs in rec["scores"]["per_band"].items():
            for band, v in bs.items():
                o = bands.setdefault(kind, {}).setdefault(band, {"plants": 0, "eligible": 0, "detected": 0})
                for key in o:
                    o[key] += v[key]
    return bands


def _control_candidates_by_location(per_run):
    """Every negative-control candidate of every seed, by location, with the
    seeds on which it was formed (unclassified)."""
    where = {}
    for s, rec in per_run:
        for c in rec["scores"]["false_alarms"]["candidates"]:
            key = (c["set"], c["path"], c["lines"][0], c["lines"][1], c["lane"])
            e = where.setdefault(key, {"set": c["set"], "control": c["control"], "lane": c["lane"], "path": c["path"],
                                       "lines": list(c["lines"]), "span_tokens": c["span_tokens"],
                                       "longest_type1_tokens": c["longest_type1_tokens"],
                                       "type1_at_least_t": c["type1_at_least_t"], "seeds": []})
            e["seeds"].append(s)
    return [where[k] for k in sorted(where)]


def _comparison(per_seed, lane="L-TOK"):
    """T-M01-04m: the lane's raw control counts and rates per seed for each
    control set, the same-model sets of control (a) together, the other-model
    set(s), (a), (b) and pooled (numbers only; never a reason to change
    anything, R-135)."""
    of_a = {k for k, c in CONTROL_KEYS if c == "a"}
    rows = {}
    for s, v in sorted(per_seed.items(), key=lambda kv: int(kv[0])):
        fa = v["false_alarms_per_lane"][lane]
        row = {name: {k: g[k] for k in ("candidates", "lines", "per_1000_lines")} for name, g in fa["sets"].items()}
        for label, who in (("a_same_model", "same-model"), ("a_other_model", "other-model")):
            names = sorted(n for n, g in fa["sets"].items() if n in of_a and g["authors"] == who)
            n = sum(fa["sets"][x]["candidates"] for x in names)
            lines = sum(fa["sets"][x]["lines"] for x in names)
            row[label] = {"sets": names, "candidates": n, "lines": lines,
                          "per_1000_lines": round(1000.0 * n / lines, 3) if lines else None}
        for g in ("a", "b", "pooled"):
            row[g] = {k: fa[g][k] for k in ("candidates", "lines", "per_1000_lines")}
        rows[s] = row
    totals = {}
    for label in next(iter(rows.values())):
        n = sum(r[label]["candidates"] for r in rows.values())
        lines = sum(r[label]["lines"] for r in rows.values())
        totals[label] = {"candidates_summed_over_seeds": n, "lines_summed_over_seeds": lines,
                         "per_1000_lines_over_seeds": round(1000.0 * n / lines, 3) if lines else None,
                         "candidates_min": min(r[label]["candidates"] for r in rows.values()),
                         "candidates_max": max(r[label]["candidates"] for r in rows.values())}
    return {"lane": lane, "per_seed": rows, "over_seeds": totals}


def _new_draws(cal_dir, manifest, seeds, params, version, date, space):
    """R-144 (T-M01-04m): the seeds run again on plants drawn in seed space
    'space', with every L-TOK fragment of the earlier draw (space 1, seeds
    EARLIER_DRAW_SEEDS) excluded; reported separately from the earlier draw."""
    _, hasher, commons, _ = setup(cal_dir, params)
    old_frags, old_others = earlier_fragments(cal_dir, manifest, params, hasher, commons)
    old_by_src = {}
    for src, a, b in old_frags:
        old_by_src.setdefault(src, []).append((a, b))
    runs = []
    same_frag = overlap_frag = 0
    other_repeats = {}
    for s in seeds:
        keep = {}
        runs.append(calibrate(cal_dir, seed=s, params=params, version=version, date=date, keep=keep,
                              plant_space=space, exclude=old_frags))
        for r in keep["truth"]:
            if r["lane"] == "L-TOK":
                a, b = r["source_lines"]
                same_frag += (r["source"], a, b) in old_frags
                overlap_frag += any(a <= y and b >= x for x, y in old_by_src.get(r["source"], []))
            elif (r["kind"], r["source"], tuple(r.get("source_lines", ()))) in old_others:
                other_repeats[r["kind"]] = other_repeats.get(r["kind"], 0) + 1
    per_seed = {str(s): _seed_entry(rec) for s, rec in zip(seeds, runs)}
    bands = _band_totals(runs)
    min_plants = min(v["plants"] for bs in bands.values() for v in bs.values())
    can2 = [p for v in per_seed.values() for p in v["split_files_t_can_2"]]
    detection_failures = {s: v["detection_failures"] for s, v in per_seed.items() if v["detection_failures"]}
    return {
        "rule": "R-144: newly drawn planted copies after a revision of the classification-test wording; reported "
                "separately from the earlier draw (T-M01-04m)",
        "plants_are_new": True,
        "plant_seed_space": space,
        "plant_seed_rule": (f"plant seed = {PLANT_SPACE_2_BASE} + calibration seed" if space == 2
                            else f"space {space}"),
        "plant_seeds": {str(s): plant_seed(s, space) for s in seeds},
        "earlier_draw_excluded": {"plant_seed_space": 1, "seeds": list(EARLIER_DRAW_SEEDS),
                                  "l_tok_fragments_excluded": len(old_frags),
                                  "note": "every L-TOK fragment (source file and lines) drawn in space 1 on these "
                                          "seeds, the plants of CAL-001 to CAL-005, is not drawn again"},
        "repeats": {"l_tok_fragments_identical_to_an_earlier_draw": same_frag,
                    "l_tok_fragments_overlapping_lines_of_an_earlier_draw": overlap_frag,
                    "other_plants_identical_to_an_earlier_draw": dict(sorted(other_repeats.items())),
                    "note": "overlapping lines are counted, not excluded. HASH-file plants are the corpus's data "
                            "files, so every draw plants the same files; L-TXT, HASH-lines and ID-names plants are "
                            "counted here when identical to an earlier draw (not excluded: the blind set of R-139 "
                            "item 1 draws L-TOK plants of types 1 to 3)"},
        "seeds": list(seeds),
        "canary_split_canary_self_recall_seed": "the calibration seed, as in the earlier draw",
        "summary": {
            "detection_targets_met_on_every_seed": not detection_failures,
            "detection_failures": detection_failures,
            "canary": {s: v["canary"] for s, v in per_seed.items()},
            "split_canary": {s: v["split_canary"] for s, v in per_seed.items()},
            "split_files_t_can_2": {"plants": len(can2),
                                    "detected_at_both_locations": sum(p["detected"] for p in can2)},
            "localisation_pct": {s: v["localisation_pct"] for s, v in per_seed.items()},
        },
        "plants": {"per_seed_per_band": PER_SIZE, "minimum_per_transformation_and_band": min_plants,
                   "met": min_plants >= 10, "per_transformation_and_band": dict(sorted(bands.items()))},
        "pooled": {"per_transformation": _pooled_rows([r["scores"] for r in runs])},
        "per_seed": per_seed,
        "false_alarm_comparison": _comparison(per_seed),
        "control_candidates_by_location": _control_candidates_by_location(zip(seeds, runs)),
    }


def calibration_record(cal_dir, seeds=SEEDS, version="CAL-001", date=None, params=None, earlier=None,
                       new_plant_space=None, new_plant_seeds=None):
    """The R-110 calibration record over several seeds (R-145 D1 and D3,
    SPEC-906 0.5): per seed and pooled, recall and localisation per lane and
    transformation with plant counts per size band; the canary, the split
    canary and T-CAN-2; the raw false-alarm counts, lines and rates per lane
    for controls (a), (b), pooled and each control set against the ceilings
    of R-136. With 'new_plant_space' (R-144, T-M01-04m), the same seeds are
    run again on newly drawn plants of that seed space, excluding every L-TOK
    fragment of the earlier draw, and reported separately; 'new_plant_seeds'
    (T-M01-04n) runs the new draw on other seeds than the earlier draw (by
    default the same), and when the calibration in force has a new draw, its
    figures are compared seed by seed (new_plants.r135_comparison). Numbers and our own
    locations only. Candidates are not classified here (R-137, R-139)."""
    params = params or E.Params()
    date = date or datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    runs = [calibrate(cal_dir, seed=s, params=params, version=version, date=date) for s in seeds]
    with open(os.path.join(cal_dir, "manifest.json"), encoding="utf-8") as f:
        manifest = json.load(f)
    neg = control_sets(cal_dir, manifest)
    per_seed = {str(s): _seed_entry(rec) for s, rec in zip(seeds, runs)}
    bands = _band_totals(runs)
    min_plants = min(v["plants"] for bs in bands.values() for v in bs.values())
    fa = runs[0]["scores"]["false_alarms"]
    same = all(r["scores"]["false_alarms"]["candidates"] == fa["candidates"] for r in runs)
    controls = {}
    for g in ("a", "b"):
        sets = [k for k, c in CONTROL_KEYS if c == g and k in neg]
        controls[g] = {"sets": {k: neg[k] for k in sets},
                       "lines_examined_by_l_tok": fa["per_lane"]["L-TOK"][g]["lines"],
                       "files_examined_by_l_tok": fa["per_lane"]["L-TOK"][g]["files"]}
    controls["per_set"] = {k: {"path": neg[k], "control": c, "authors": CONTROL_SET_AUTHORS.get(k, "unknown"),
                               "listed_in_manifest": k in manifest["negative_controls"],
                               "lines_examined_by_l_tok": fa["per_lane"]["L-TOK"]["sets"][k]["lines"],
                               "files_examined_by_l_tok": fa["per_lane"]["L-TOK"]["sets"][k]["files"]}
                           for k, c in CONTROL_KEYS if k in neg}
    new_plants = None
    if new_plant_space is not None:
        new_plants = _new_draws(cal_dir, manifest, list(new_plant_seeds or seeds), params, version, date,
                                new_plant_space)
        prior = earlier[-1].get("new_plants") if earlier else None
        new_plants["r135_comparison"] = (
            r135_comparison(new_plants["per_seed"], {"version": earlier[-1]["version"], "per_seed": prior["per_seed"]})
            if isinstance(prior, dict) else "no new draw in the calibration in force to compare with")
    can2 = [p for s in per_seed.values() for p in s["split_files_t_can_2"]]
    detection_failures = {s: v["detection_failures"] for s, v in per_seed.items() if v["detection_failures"]}
    first = runs[0]
    return {
        "schema": "1.0",
        "record": "SPEC-906-R-110 calibration record",
        "version": version,
        "date": date,
        "specification": "SPEC-906@0.5",
        "stage": STAGE,
        "seeds": list(seeds),
        "tool": first["tool"],
        "tool_sha256": first["tool_sha256"],
        "parameters": first["parameters"],
        "filter_version": first["filter_version"],
        "filter_digest": first["filter_digest"],
        "filter": first["filter"],
        "corpus": first["corpus"],
        "corpus_version": manifest["corpus_version"],
        "projects": manifest["projects"],
        "manifest_sha256": hashlib.sha256(json.dumps(manifest, sort_keys=True).encode()).hexdigest(),
        "targets": TARGETS,
        "plant_draw": {"plant_seed_space": 1, "plant_seeds": {s: v["plant_seed"] for s, v in per_seed.items()},
                       "note": "the earlier draw (CAL-001 to CAL-005), kept for the R-135 comparison"
                               + ("; the newly drawn plants of R-144 are reported in new_plants" if new_plants
                                  else "")},
        "summary": {
            "detection_targets_met_on_every_seed": not detection_failures,
            "detection_failures": detection_failures,
            "canary": {s: v["canary"] for s, v in per_seed.items()},
            "split_canary": {s: v["split_canary"] for s, v in per_seed.items()},
            "split_files_t_can_2": {"plants": len(can2), "detected_at_both_locations": sum(p["detected"] for p in can2)},
            "false_alarm_ceiling_exceeded": fa["ceiling_exceeded"],
            "false_alarm_hard_cap_reached": fa["hard_cap_reached"],
            "new_plants_detection_targets_met_on_every_seed": (new_plants["summary"]["detection_targets_met_on_every_seed"]
                                                               if new_plants else None),
            "new_plants_detection_failures": new_plants["summary"]["detection_failures"] if new_plants else None,
            "status": "incomplete: the classification of every negative-control candidate, the blind set and T-CLS "
                      "(R-137 to R-139) are the operator's and are not part of this record yet; no gate may rely on "
                      "this calibration until they, any R-136 investigation and the owner's decisions are recorded",
        },
        "plants": {
            "rule": "R-145 D3, Q-906-19: at least 10 planted copies per transformation and size band, pooled over "
                    "the seeds; size band = fragment size in tokens (L-TOK), words (TXT-comment), lines "
                    "(HASH-lines), identifiers (ID-names); one band for TXT-string and HASH-file",
            "per_seed_per_band": PER_SIZE,
            "minimum_per_transformation_and_band": min_plants,
            "met": min_plants >= 10,
            "per_transformation_and_band": dict(sorted(bands.items())),
        },
        "pooled": {"per_transformation": _pooled_rows([r["scores"] for r in runs])},
        "per_seed": per_seed,
        "controls": controls,
        "false_alarms": dict(fa, identical_on_every_seed=same),
        "false_alarm_comparison": _comparison(per_seed),
        "control_candidates_by_location": _control_candidates_by_location(zip(seeds, runs)),
        "new_plants": new_plants if new_plants is not None else "not drawn in this record",
        "classification": "pending (operator, R-137 to R-139); nothing in this record classifies a candidate",
        "blind_set": "not built in this record (R-139 item 1: the operator's seeded tool; key hash committed before "
                     "classification)",
        "earlier_calibrations": ([earlier_summary(e) for e in earlier] if earlier else
                                 "none committed before this record (R-110; SPEC-906 section 5.20 background)"),
        "r135_comparison": (r135_comparison(per_seed, earlier[-1]) if earlier else
                            "no calibration in force to compare with"),
        "notes": [
            "detection_failures are every failure of check_targets except its 'T-CAL-6:' entries, which compare the "
            "raw control rate with the 0.5 per 1,000 of SPEC-906 0.3 (with physical lines including blank lines); "
            "under 0.5 the raw counts are reported, not a pass condition, and T-CAL-6 passes only when no control "
            "candidate is classed F2 or F3 (R-105, R-136)",
            "[confirm] R-141: split canary parts are checked with the canary criterion of R-106 (at least 80 % of "
            "the part's lines and no line outside them); split_canary_parts gives every matching candidate's lines",
            "R-141 (T-M01-04h): each split-canary part is inserted only where no k-gram of normalised tokens "
            "holding both part and host tokens occurs in the whole-fragment twin, so the part's lines are its "
            "exact location in normalised form as well; the criterion, the twin and every parameter are unchanged",
            "R-141 (T-M01-04n): a split-canary part is also inserted only where the scanner's L-TOK regions holding "
            "a token of the part, merged over gaps of at most g and grown as each rule grows them (R-72 regions "
            "4g since T-M01-04k, split parts 3g; canary_growth_reach reads both from the engine), stay within the "
            "part's tokens: a host k-gram wholly outside the part that matches the twin within that reach makes "
            "the match run on into the host, so the part's location is not exact in normalised form. Detection, "
            "growth, the criterion of R-106, the twin and every parameter are unchanged",
            "[confirm] T-CAL-3: T3-split-files-renamed and T3-split-files-edited are held to the 10 % type-3 "
            "target (90 %) like T3-split-file and T3-split-files; T-CAN-2 applies to T3-split-files and "
            "T3-split-files-renamed plants whose two parts each have at least 2t normalised tokens as planted",
            "R-76 (b) (T-M01-04i): the public-standard sources under standards/ (listed in its SOURCES.json, each "
            "with its standard and section) are part of the filter, category b; filter.standards_b lists them",
            "R-143 (T-M01-04i): every R-76 (c) entry (a block of lines between blank lines of a boilerplate file) "
            "is added on its own (no k-gram, comment run or line run crosses entries; no whole-file hash) and its "
            "length in normalised tokens is recorded in filter.boilerplate_c; a calibration using a filter with "
            "an entry of t or more tokens ends 'error'",
            "[confirm] R-143: the low-complexity rule of the filter (k-grams with fewer than filter_min_distinct "
            "distinct tokens) is a rule, not an entry, and has no length bound; it is unchanged",
            "R-137 Rules, R-138 (T-M01-04i): span_tokens and longest_type1_tokens of every listed candidate are "
            "measured by the tooling on our side (Scanner.measure); type1_at_least_t compares the latter with t",
            "R-103 item 3, R-141 (T-M01-04j): L-TOK also forms 'split' candidates (Scanner.lane_tok_split): matched "
            "k-grams of two or more of our files that join on the corpus side (gaps of at most g) into a stretch "
            "of at least R_min tokens of one corpus file, each part covering at least t tokens and at least t "
            "tokens of that stretch that the other part does not; k, t, w, R_min and g are unchanged and no "
            "existing candidate changes. A split candidate in a control can join with a plant of the seed, so "
            "false_alarms lists seed 1 and per_seed.false_alarms_per_lane gives every seed's counts",
            "R-80, R-107 (a) (T-M01-04k): the validator is stricter (ASCII-only patterns, bounded integers, a "
            "calendar date in the run ID, findings numbered in order, counts that agree with each other and with "
            "the findings, the size unit of the lane, sorted and distinct lists, and snapshot, tool, parameter, "
            "manifest and filter values equal to those known in the VE); the self-test plants every shape of "
            "LEAK_SHAPES into valid one-finding copies and per_seed.validator.shapes gives its counts per shape",
            "T-CAL-5 (T-M01-04k): R-72 regions grow over matched runs with the same corpus file within 4g tokens "
            "(was 3g; the split rule keeps 3g). No candidate is created by growth and every line reported at 3g is "
            "still reported; regions that now join form one candidate, so candidate counts, those of the controls "
            "included, can be lower while the lines reported are the same or more",
            "R-104 (a), R-136 item 1 (T-M01-04m): control (a) also holds the set reimplementations_gpt "
            "(negative/reimpl-gpt, CONTROLS-GPT-001, written by a fresh session of another model family and kept "
            "as received). The manifest, a corpus file, is unchanged, so manifest_sha256 is that of CAL-005; the "
            "tool adds the set (CONTROL_SET_DEFAULTS, controls.per_set.*.listed_in_manifest). false_alarms.per_lane."
            "<lane>.sets and false_alarm_comparison give every set separately, the same-model sets of (a) together "
            "and the other-model set; the ceilings of R-136 apply to (a), (b) and pooled only",
            "R-136 item 1 (T-M01-04m): the control files are part of the scanned subject, so a split-rule candidate "
            "can join parts in two control sets, and the split canary can be placed in a control file; adding a "
            "set can therefore change the counts of the other sets and the split canary's placement",
            "R-144 (T-M01-04m): new_plants runs the seeds new_plants.seeds on plants drawn in seed space 2 (plant "
            f"seed = {PLANT_SPACE_2_BASE} + seed), excluding every L-TOK fragment of the earlier draw (space 1, seeds "
            "1 to 8); its figures are reported separately. r135_comparison covers the earlier draw; "
            "new_plants.r135_comparison (T-M01-04n) compares the new draw with the new draw of the calibration in "
            "force on the seeds both ran. The canary, split canary and self-recall keep the calibration seed",
            "control_candidates_by_location lists every control candidate of every seed by set, path, lines and "
            "lane with the seeds on which it was formed; unclassified",
        ],
    }
