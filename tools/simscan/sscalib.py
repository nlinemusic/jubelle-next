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
SPLITS = ("T3-split-file", "T3-split-files")
SIZES_T12 = (12, 30, 50, 70, 120, 250)
SIZES_T3 = (120, 200, 320)
SIZES_SPLIT = (200, 320)
PER_SIZE = 3
MEASURED_ONLY = ("T3-30",)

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


def build_subject(cal_dir, manifest, params, hasher, commons, seed):
    """Returns (files {path: bytes}, ground truth list, stats)."""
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

    def new_plant(kind, lane, src, a, b, size):
        nonlocal pid
        pid += 1
        rec = {"id": f"P-{pid:04d}", "kind": kind, "lane": lane, "source": src.rel, "source_lines": [a, b],
               "size": size, "effective": src.effective_tokens(a, b, params.k), "pieces": []}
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
                    if frag:
                        break
                else:
                    continue
                a, b, n = frag
                rec = new_plant(kind, "L-TOK", src, a, b, n)
                text = "\n".join(src.lines[a - 1:b])
                if kind in SPLITS:
                    lines = text.split("\n")
                    cut = len(lines) // 2
                    while cut < len(lines) - 1 and not lines[cut].strip():
                        cut += 1
                    halves = [lines[:cut], lines[cut:]]
                    rec["effective_parts"] = [src.effective_tokens(a, a + cut - 1, params.k),
                                              src.effective_tokens(a + cut, b, params.k)]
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
            rec = new_plant("TXT-comment", "L-TXT", s, run[start][1], run[start + words - 1][1], len(chosen))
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
        rec = new_plant("TXT-string", "L-TXT", s, t.line, t.line, len(t.text.split()))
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
                sb.truth.append({"id": f"P-{pid:04d}", "kind": "HASH-file", "lane": "L-HASH",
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
            rec = new_plant("HASH-lines", "L-HASH", s, a, b, nlines)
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
            rec = new_plant("ID-names", "L-ID", s, 0, 0, n_ids)
            rec["effective"] = n_ids
            body = [f"long {nm} = {rng.randint(1, 99)};" for nm in chosen]
            body += [f"{chosen[0]} += {chosen[-1]} * {rng.randint(2, 9)};"]
            sb.host("cpp", [(rec, body, 0)])

    # Negative controls (R-104), the registered dependency (R-104 (c)) and clean hosts.
    neg = manifest["negative_controls"]
    negative_lines = 0
    for key in ("reimplementations", "idioms"):
        base = os.path.join(cal_dir, neg[key])
        for rel in E.walk_files(base):
            if rel.endswith(".md"):
                continue
            with open(os.path.join(base, rel), "rb") as f:
                data = f.read()
            path = f"negative/{key}/{rel}"
            sb.files[path] = data
            negative_lines += data.count(b"\n")
    for c in manifest["commons"]:
        base = os.path.join(cal_dir, c["path"])
        for rel in E.walk_files(base):
            with open(os.path.join(base, rel), "rb") as f:
                sb.files[f"third_party/{rel}"] = f.read()
    for lang in ("cpp", "cpp", "cpp", "python"):
        sb.host(lang, [])
    stats = {"negative_lines": negative_lines, "host_lines": sb.host_lines, "hosts": sb.n_hosts}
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
        if lane == "L-TOK" and rec["size"] < params.k:
            below_k += 1
            below_k_reported += bool(any(reported_parts))
        if eligible(rec, params):
            row["eligible"] += 1
            if reported:
                row["detected"] += 1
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
    }
    return result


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
    need(("T3-10", "T3-split-file", "T3-split-files"), TARGETS["T-CAL-3-10"], "T-CAL-3")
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
    if sc["index_check"] != "pass" or sc["self_recall"]["found"] != sc["self_recall"]["sampled"]:
        fails.append("T-IDX: index integrity or self-recall failed")
    if sc.get("validator", {}).get("rejected_pct", 0) < TARGETS["T-VAL"]:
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


def synthetic_leaks(report, minimum=200):
    """Reports with pseudo-foreign text, paths, identifiers or free text
    planted in every field (R-107 (a)), plus extra properties at every
    level; at least 'minimum' of them."""
    out = []
    leaves = [(p, v) for p, v in _paths(report) if p and not isinstance(v, (dict, list))]
    objects = [p for p, v in _paths(report) if isinstance(v, dict)]
    while len(out) < minimum:
        for i, (path, _) in enumerate(leaves):
            bad = json.loads(json.dumps(report))
            _set(bad, path, LEAK_PAYLOADS[(i + len(out)) % len(LEAK_PAYLOADS)])
            out.append(bad)
        for i, path in enumerate(objects):
            bad = json.loads(json.dumps(report))
            target = bad
            for p in path:
                target = target[p]
            target["note"] = LEAK_PAYLOADS[(i + len(out)) % len(LEAK_PAYLOADS)]
            out.append(bad)
        bad = json.loads(json.dumps(report))
        bad.setdefault("findings", []).append({"id": f"F-{report['run_id']}-999", "path": LEAK_PAYLOADS[1],
                                               "lines": [1, 2], "lane": "L-TOK", "size": 80, "size_unit": "tokens",
                                               "similarity_pct": 90, "group": ["G1"], "state": "pending",
                                               "proposed_class": "none", "reason": "under-review"})
        out.append(bad)
    return out


def validator_selftest(report, subject_lines, projects, minimum=200):
    valid_errors = ssreport.validate(report, subject_lines, projects)
    bad = synthetic_leaks(report, minimum)
    rejected = sum(1 for b in bad if ssreport.validate(b, subject_lines, projects))
    return {"valid_report_accepted": not valid_errors, "valid_report_errors": valid_errors[:5],
            "synthetic": len(bad), "rejected": rejected,
            "rejected_pct": round(100.0 * rejected / len(bad), 2) if valid_errors == [] else 0.0}


# ---------------------------------------------------------------- the calibration run
def corpus_stats(cal_dir):
    lines = cpp = files = 0
    for rel in E.walk_files(cal_dir):
        with open(os.path.join(cal_dir, rel), "rb") as f:
            n = f.read().count(b"\n")
        files += 1
        lines += n
        if sstok.language_of(rel) == "cpp":
            cpp += n
    return {"files": files, "lines": lines, "cpp_lines": cpp, "cpp_pct": round(100.0 * cpp / max(lines, 1), 1)}


def setup(cal_dir, params, spec_vocab_dir=None, use_commons=True):
    with open(os.path.join(cal_dir, "manifest.json"), encoding="utf-8") as f:
        manifest = json.load(f)
    hasher = E.Hasher(params.hash_seed)
    commons = E.builtin_commons(params, hasher)
    if use_commons:
        for c in manifest["commons"]:
            commons.add_tree(os.path.join(cal_dir, c["path"]), c["category"], params, hasher, f"{c['path']}/")
    if spec_vocab_dir:
        commons.add_vocabulary_from_text(spec_vocab_dir, "d")
    ix = E.build_index(manifest, cal_dir, params, hasher, commons)
    return manifest, hasher, commons, ix


def calibrate(cal_dir, seed=1, params=None, version="CAL-001", date=None, spec_vocab_dir=None, keep=None):
    """Runs the full calibration and returns the calibration record (numbers
    only, no corpus text, R-110). 'keep', if a dict, receives the run
    objects for tests."""
    params = params or E.Params()
    manifest, hasher, commons, ix = setup(cal_dir, params, spec_vocab_dir)
    recorded = ix.item_digests()
    files, truth, stats = build_subject(cal_dir, manifest, params, hasher, commons, seed)
    snap = hashlib.sha256()
    for p in sorted(files):
        snap.update(p.encode() + b"\0" + hashlib.sha256(files[p]).digest())
    subject = ssrun.Subject(files, snap.hexdigest())
    rr = ssrun.run_scan(ix, hasher, commons, subject, recorded, canary_pool=os.path.join(cal_dir, manifest["canary_pool"]),
                        canary_seed=seed, self_recall_seed=seed, check_calibration=False)
    sc = score(rr, truth, files, stats, params)
    date = date or datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    rr.calibration = {"version": version, "date": date, "result": "pass"}
    report = ssreport.build_report(rr, ix, subject, run_id="S-" + date.replace("-", "") + "-000", gate="INTERIM",
                                   commit="0" * 40, corpus_version=manifest["corpus_version"],
                                   manifest_sha256=hashlib.sha256(json.dumps(manifest, sort_keys=True).encode()).hexdigest())
    sc["validator"] = validator_selftest(report, subject.line_counts(), manifest["projects"])
    fails = check_targets(sc)
    record = {
        "schema": "1.0",
        "version": version,
        "date": date,
        "stage": STAGE,
        "result": "pass" if not fails else "fail",
        "failures": fails,
        "tool": {"name": E.TOOL_NAME, "version": E.TOOL_VERSION},
        "tool_sha256": E.tool_sha256(),
        "parameters": params.as_dict(),
        "filter_version": commons.version,
        "filter_digest": commons.digest(),
        "filter_min_distinct": commons.min_distinct,
        "seed": seed,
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
