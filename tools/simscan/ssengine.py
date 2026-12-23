"""Fingerprinting, the commons filter, the corpus index and the four lanes of
the similarity scanner (SPEC-906 sections 5.11 and 5.16).

  L-TOK  normalised tokens, k-gram hashes selected by winnowing (Schleimer,
         Wilkerson and Aiken 2003; R-71), candidates by region size or
         containment (R-72);
  L-TXT  comments and strings, shared runs of 8 words or 50 characters (R-73);
  L-HASH whole-file SHA-256 and runs of 6 non-trivial lines (R-74);
  L-ID   distinctive identifiers shared with one corpus file (R-75).

Everything here runs offline and is deterministic for the same inputs,
parameters and seed (R-111 items 1 and 5). Python 3 standard library only.
"""
import collections
import functools
import gzip
import hashlib
import json
import os
import pickle
import re

import sstok

MASK64 = (1 << 64) - 1
KR_BASE = 0x100000001B3  # odd multiplier of the Karp-Rabin rolling hash

LANES = ("L-TOK", "L-TXT", "L-HASH", "L-ID")
REQUIRED_LANES = ("L-TOK", "L-TXT", "L-HASH")
MAX_TEXT_BYTES = 4 * 1024 * 1024  # [confirm] C-906-14: larger text files are skipped as too-large


class Params:
    """Lane parameters (R-71 to R-75, R-77). Defaults are the proposals of
    SPEC-906; every value is recorded in each run and each calibration."""
    FIELDS = ("k", "t", "w", "r_min", "g", "containment_pct", "txt_words", "txt_chars",
              "hash_lines", "id_subwords", "id_chars", "id_max_files", "id_min_shared", "hash_seed")

    def __init__(self, k=20, t=40, r_min=60, g=12, containment_pct=30, txt_words=8, txt_chars=50,
                 hash_lines=6, id_subwords=3, id_chars=16, id_max_files=5, id_min_shared=3,
                 hash_seed=0x4A4E53494D534331):
        if t < k:
            raise ValueError("t must be at least k")
        self.k, self.t, self.r_min, self.g = k, t, r_min, g
        self.w = t - k + 1  # R-71: window w = t - k + 1
        self.containment_pct = containment_pct
        self.txt_words, self.txt_chars = txt_words, txt_chars
        self.hash_lines = hash_lines
        self.id_subwords, self.id_chars = id_subwords, id_chars
        self.id_max_files, self.id_min_shared = id_max_files, id_min_shared
        self.hash_seed = hash_seed
        # R-72 item 2: containment applies to files of at least 200 tokens.
        self.containment_min_tokens = 200

    def as_dict(self):
        return {f: getattr(self, f) for f in self.FIELDS}

    @classmethod
    def from_dict(cls, d):
        d = dict(d)
        d.pop("w", None)
        return cls(**d)

    def __eq__(self, other):
        return isinstance(other, Params) and self.as_dict() == other.as_dict()


class Hasher:
    """Keyed 64-bit hashes with a fixed, recorded seed (R-71)."""

    def __init__(self, seed):
        self.key = (seed & MASK64).to_bytes(8, "little")
        self._tok = {}

    def h64(self, data):
        return int.from_bytes(hashlib.blake2b(data, digest_size=8, key=self.key).digest(), "little")

    def token(self, norm):
        v = self._tok.get(norm)
        if v is None:
            v = self._tok[norm] = self.h64(norm.encode("utf-8"))
        return v

    def kgrams(self, norms, k):
        """Karp-Rabin rolling hashes of every k-gram of 'norms'."""
        n = len(norms)
        if n < k:
            return []
        th = [self.token(x) for x in norms]
        top = pow(KR_BASE, k - 1, 1 << 64)
        h = 0
        for i in range(k):
            h = (h * KR_BASE + th[i]) & MASK64
        out = [h]
        for p in range(1, n - k + 1):
            h = ((h - th[p - 1] * top) * KR_BASE + th[p + k - 1]) & MASK64
            out.append(h)
        return out

    def text(self, s):
        return self.h64(s.encode("utf-8"))


def winnow(hashes, w, excluded=None):
    """Robust winnowing (Schleimer, Wilkerson and Aiken 2003): in every window
    of w consecutive hashes keep the minimum, the rightmost on a tie, and
    record each kept position once. Excluded positions (commons filter) are
    never selected. Returns [(hash, position)] in position order."""
    out = []
    dq = collections.deque()
    last = -1
    n = len(hashes)
    for i in range(n):
        if not (excluded and excluded[i]):
            while dq and hashes[dq[-1]] >= hashes[i]:
                dq.pop()
            dq.append(i)
        while dq and dq[0] <= i - w:
            dq.popleft()
        if i >= w - 1 and dq:
            j = dq[0]
            if j != last:
                out.append((hashes[j], j))
                last = j
    if n < w and dq:  # a sequence shorter than one window still yields its minimum
        j = dq[0]
        out.append((hashes[j], j))
    return out


def low_complexity_mask(norms, k, min_distinct):
    """True for k-grams with fewer than 'min_distinct' distinct normalised
    tokens (tables of numbers, lists of names, prose): boilerplate under
    R-76 (c). [confirm] C-906-14: min_distinct is a filter setting."""
    n = len(norms)
    if n < k:
        return []
    cnt = collections.Counter(norms[:k])
    out = [len(cnt) < min_distinct]
    for p in range(1, n - k + 1):
        old = norms[p - 1]
        cnt[old] -= 1
        if not cnt[old]:
            del cnt[old]
        cnt[norms[p + k - 1]] += 1
        out.append(len(cnt) < min_distinct)
    return out


# ---------------------------------------------------------------- text helpers
def norm_text_words(words):
    return [w.lower() for w, _ in words]


RE_LINE_TOKENS = re.compile(r"\w+|[^\w\s]")
RE_GUARD = re.compile(r"^\s*#\s*(ifndef|define|endif|pragma\s+once)\b")
RE_ONLY_BRACKETS = re.compile(r"^[\s{}()\[\];,]*$")


def normalise_line(line):
    return " ".join(line.split())


def is_nontrivial_line(line):
    """R-74 (b): at least 3 tokens, not only braces or brackets, not a
    preprocessor guard."""
    if RE_ONLY_BRACKETS.match(line) or RE_GUARD.match(line):
        return False
    return len(RE_LINE_TOKENS.findall(line)) >= 3


def normalised_file_bytes(data, is_text):
    """R-74 (a): line endings and trailing whitespace normalised for text."""
    if not is_text:
        return data
    text = data.decode("utf-8")
    lines = [ln.rstrip() for ln in text.replace("\r\n", "\n").replace("\r", "\n").split("\n")]
    while lines and not lines[-1]:
        lines.pop()
    return ("\n".join(lines) + "\n").encode("utf-8")


RE_SUBWORD = re.compile(r"[A-Z]+(?=[A-Z][a-z])|[A-Z]?[a-z]+|[A-Z]+|\d+")


def subwords(name):
    return RE_SUBWORD.findall(name)


def decode_text(data):
    """Returns (text or None, reason) for a file's bytes."""
    if b"\x00" in data[:8192]:
        return None, "binary"
    try:
        return data.decode("utf-8"), None
    except UnicodeDecodeError:
        return None, "encoding"


# ---------------------------------------------------------------- commons filter
class Commons:
    """The commons filter (R-76): fingerprints, comment runs, lines, files and
    identifiers that are not evidence of copying. Sources carry their category
    (a) to (e); the digest binds the exact content (R-109)."""

    CATEGORIES = ("a", "b", "c", "d", "e")

    def __init__(self, version="CF-001", min_distinct=5):
        self.version = version
        self.min_distinct = min_distinct
        self.tok, self.txt, self.txt_whole, self.lines, self.files = set(), set(), set(), set(), set()
        self.vocab = set()
        self.sources = []  # (category, label, sha256)
        # R-76 (b) entries with their standard and section; R-143: every
        # R-76 (c) entry with its lines and its length in normalised tokens.
        self.standards = []
        self.boilerplate = []
        self.t = None  # the t that the (c) entries were checked against (R-143)

    def add_tree(self, root, category, params, hasher, label=None):
        if category not in self.CATEGORIES:
            raise ValueError(f"commons category must be one of a-e, not {category!r}")
        if category == "b" and os.path.isfile(os.path.join(root, "SOURCES.json")):
            return self.add_standards(root, params, hasher, label)
        for rel in sorted(walk_files(root)):
            with open(os.path.join(root, rel), "rb") as f:
                data = f.read()
            self.add_file(rel, data, category, params, hasher, label)

    def add_file(self, rel, data, category, params, hasher, label=None):
        """Adds one source file. Category (c) files (the boilerplate list) are
        added entry by entry (boilerplate_entries): k-grams, comment runs and
        line runs never cross an entry, no whole-file hash is added, and each
        entry's length in normalised tokens is recorded (R-143)."""
        self.sources.append((category, f"{label or ''}{rel}", hashlib.sha256(data).hexdigest()))
        text, _ = decode_text(data)
        if category != "c":
            self.files.add(hashlib.sha256(normalised_file_bytes(data, text is not None)).hexdigest())
        if text is None:
            return
        lx = sstok.lex(rel, text)
        if category == "c":
            self.t = params.t
            src_lines = text.replace("\r\n", "\n").split("\n")
            for a, b in boilerplate_entries(text):
                norms = [t.norm for t in lx.tokens if a <= t.line <= b]
                self.tok.update(hasher.kgrams(norms, params.k))
                self._add_texts([r for r in lx.texts if a <= r[0][1] <= b], params, hasher)
                self._add_lines(src_lines[a - 1:b], params, hasher)
                self.boilerplate.append({"source": f"{label or ''}{rel}", "lines": [a, b], "max_tokens": len(norms)})
        else:
            self.tok.update(hasher.kgrams([t.norm for t in lx.tokens], params.k))
            self._add_texts(lx.texts, params, hasher)
            self._add_lines(text.split("\n"), params, hasher)
        for name, _ in lx.idents:
            self.vocab.add(name.lower())

    def _add_texts(self, runs, params, hasher):
        for run in runs:
            ws = norm_text_words(run)
            for i in range(len(ws) - params.txt_words + 1):
                self.txt.add(hasher.text(" ".join(ws[i:i + params.txt_words])))
            self.txt_whole.add(hasher.text(" ".join(ws)))

    def _add_lines(self, lines, params, hasher):
        nl = [normalise_line(ln) for ln in lines if is_nontrivial_line(ln)]
        for i in range(len(nl) - params.hash_lines + 1):
            self.lines.add(hasher.text("\n".join(nl[i:i + params.hash_lines])))

    def add_standards(self, root, params, hasher, label=None):
        """Loads the public-standard sources of R-76 (b) listed in
        root/SOURCES.json, each recorded with its standard and section."""
        with open(os.path.join(root, "SOURCES.json"), encoding="utf-8") as f:
            index = json.load(f)
        for e in index["entries"]:
            with open(os.path.join(root, e["file"]), "rb") as f:
                data = f.read()
            self.add_file(e["file"], data, "b", params, hasher, label)
            self.standards.append({"file": f"{label or ''}{e['file']}", "standard": e["standard"],
                                   "section": e["section"], "item": e["item"], "url": e["url"],
                                   "sha256": hashlib.sha256(data).hexdigest()})

    def r143_problems(self, t=None):
        """R-143: every R-76 (c) entry must be shorter than t normalised
        tokens. Returns the entries at or above t (empty when none is)."""
        t = self.t if t is None else t
        if t is None:
            return []
        return [f"R-143: commons (c) entry {e['source']} lines {e['lines'][0]}-{e['lines'][1]} has "
                f"{e['max_tokens']} normalised tokens, not below t = {t}"
                for e in self.boilerplate if e["max_tokens"] >= t]

    def filter_record(self):
        """What a calibration record lists of the filter: the (b) entries
        with their sources and sections, the (c) entries with their lengths
        (R-143), and the other sources by category."""
        return {"version": self.version, "digest": self.digest(), "min_distinct": self.min_distinct,
                "r143_t": self.t, "r143_problems": self.r143_problems(),
                "r143_longest_entry_tokens": max((e["max_tokens"] for e in self.boilerplate), default=0),
                "standards_b": list(self.standards), "boilerplate_c": list(self.boilerplate),
                "sources": [{"category": c, "label": lbl, "sha256": h} for c, lbl, h in self.sources]}

    def add_vocabulary(self, words, category="d", label="vocabulary"):
        words = sorted({w.strip().lower() for w in words if w.strip()})
        self.vocab.update(words)
        self.sources.append((category, label, hashlib.sha256("\n".join(words).encode()).hexdigest()))

    def add_vocabulary_from_text(self, root, category):
        """Identifier-shaped words of text files (the approved specifications,
        R-75 and R-76 (d) and (e))."""
        words = []
        for rel in sorted(walk_files(root)):
            with open(os.path.join(root, rel), "rb") as f:
                text, _ = decode_text(f.read())
            if text:
                words.extend(re.findall(r"[A-Za-z_][A-Za-z0-9_]{2,}", text))
        self.add_vocabulary(words, category, f"text-vocabulary:{os.path.basename(root.rstrip('/'))}")

    def digest(self):
        h = hashlib.sha256()
        h.update(f"{self.version}|{self.min_distinct}\n".encode())
        for name in ("tok", "txt", "txt_whole", "lines"):
            h.update(name.encode())
            for v in sorted(getattr(self, name)):
                h.update(v.to_bytes(8, "little"))
        for name in ("files", "vocab"):
            h.update(name.encode())
            for v in sorted(getattr(self, name)):
                h.update(v.encode() + b"\n")
        return h.hexdigest()


def boilerplate_entries(text):
    """The entries of an R-76 (c) boilerplate file: [(first line, last
    line)] of every block of non-blank lines between blank lines (R-143)."""
    out, start = [], None
    lines = text.replace("\r\n", "\n").split("\n")
    for n, ln in enumerate(lines, 1):
        if ln.strip():
            if start is None:
                start = n
        elif start is not None:
            out.append((start, n - 1))
            start = None
    if start is not None:
        out.append((start, len(lines)))
    return out


FILTER_VERSION = "CF-002"  # T-M01-04i: (c) entries split and bounded (R-143); (b) sources loadable


def builtin_commons(params, hasher, version=FILTER_VERSION):
    """The built-in part of the filter: the boilerplate list (R-76 (c)) and the
    commons vocabulary (R-75, R-76 (d)), both kept in tools/simscan/commons."""
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "commons")
    cf = Commons(version)
    for rel in sorted(walk_files(here)):
        path = os.path.join(here, rel)
        if rel.endswith("vocabulary.txt"):
            with open(path, encoding="utf-8") as f:
                words = []
                for ln in f.read().split("\n"):
                    words.extend(ln.split("#", 1)[0].split())
                cf.add_vocabulary(words, "d", "builtin-vocabulary")
        else:
            with open(path, "rb") as f:
                cf.add_file(rel, f.read(), "c", params, hasher, "builtin:")
    return cf


def walk_files(root):
    out = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(d for d in dirnames if d != ".git")
        for name in sorted(filenames):
            out.append(os.path.relpath(os.path.join(dirpath, name), root).replace(os.sep, "/"))
    return out


# ---------------------------------------------------------------- file analysis
class FileInfo:
    """Everything the lanes need from one file, computed once."""

    def __init__(self, path, data, params, hasher, commons):
        self.path = path
        self.data = data
        self.text, self.skip = decode_text(data)
        if self.text is not None and len(data) > MAX_TEXT_BYTES:
            self.text, self.skip = None, "too-large"
        self.is_text = self.text is not None
        self.file_hash = hashlib.sha256(normalised_file_bytes(data, self.is_text)).hexdigest()
        self.lx = None
        self.norms, self.kg, self.kg_ok = [], [], []
        self.nontrivial = []  # (line number, normalised line)
        self.line_count = 0
        if self.text is None:
            return
        try:
            self.lx = sstok.lex(path, self.text)
        except Exception:  # noqa: BLE001 - any tokenizer fault is a recorded skip, never a silent pass
            self.lx, self.skip = None, "parser-failure"
            return
        self.line_count = self.lx.line_count
        self.norms = [t.norm for t in self.lx.tokens]
        self.kg = hasher.kgrams(self.norms, params.k)
        low = low_complexity_mask(self.norms, params.k, commons.min_distinct)
        self.kg_ok = [not low[p] and self.kg[p] not in commons.tok for p in range(len(self.kg))]
        for n, ln in enumerate(self.text.replace("\r\n", "\n").split("\n"), 1):
            if is_nontrivial_line(ln):
                self.nontrivial.append((n, normalise_line(ln)))

    def winnowed(self, w):
        return winnow(self.kg, w, [not ok for ok in self.kg_ok])

    def line_shingles(self, hasher, size, commons):
        """[(hash, index into self.nontrivial, first line, last line)] for every
        run of 'size' non-trivial lines that the commons filter keeps."""
        out = []
        nl = self.nontrivial
        for i in range(len(nl) - size + 1):
            h = hasher.text("\n".join(x[1] for x in nl[i:i + size]))
            if h not in commons.lines:
                out.append((h, i, nl[i][0], nl[i + size - 1][0]))
        return out

    def text_shingles(self, hasher, params, commons):
        """[(hash, first line, last line, words covered)] per comment or string
        run: every run of txt_words words, plus whole runs of at least
        txt_chars characters with fewer words."""
        out = []
        for run in self.lx.texts:
            ws = norm_text_words(run)
            n = params.txt_words
            if len(ws) >= n:
                for i in range(len(ws) - n + 1):
                    h = hasher.text(" ".join(ws[i:i + n]))
                    if h not in commons.txt:
                        out.append(("s", h, run[i][1], run[i + n - 1][1], i, run))
            elif len(" ".join(ws)) >= params.txt_chars:
                h = hasher.text(" ".join(ws))
                if h not in commons.txt_whole:
                    out.append(("w", h, run[0][1], run[-1][1], 0, run))
        return out


def is_distinctive(name, params, commons):
    if name.lower() in commons.vocab:
        return False
    return len(subwords(name)) >= params.id_subwords or len(name) >= params.id_chars


# ---------------------------------------------------------------- the index
class Index:
    """The corpus index (built inside the VE only, R-59). Holds, per corpus
    file, its item, group and vendored label, and per lane the hashes that
    point to files. Corpus text is read again from 'root' (or from
    'overrides') only to refine a candidate pair inside the VE."""

    def __init__(self, params, commons_digest, filter_version):
        self.params = params
        self.commons_digest = commons_digest
        self.filter_version = filter_version
        self.items = {}       # item id -> {group, project, version}
        self.files = []       # [{item, group, path, vendored}]
        self.tok = {}         # winnowed L-TOK fingerprint -> [fid]
        self.txt = {}         # 8-word shingle -> [fid]
        self.txt_whole = {}   # whole short run -> [fid]
        self.hfile = {}       # normalised file SHA-256 -> [fid]
        self.hline = {}       # line-run hash -> [fid]
        self.ids = {}         # distinctive identifier -> [fid]
        self.root = None
        self.overrides = {}   # fid -> bytes (canary twin)

    # -- building
    def add_file(self, item, rel, data, params, hasher, commons, vendored=None):
        fid = len(self.files)
        it = self.items[item]
        self.files.append({"item": item, "group": it["group"], "path": rel, "vendored": vendored})
        fi = FileInfo(rel, data, params, hasher, commons)
        if fi.file_hash not in commons.files and (not fi.is_text or fi.nontrivial):
            self.hfile.setdefault(fi.file_hash, []).append(fid)
        if fi.lx is None:
            return fid
        for h, _ in fi.winnowed(params.w):
            lst = self.tok.setdefault(h, [])
            if not lst or lst[-1] != fid:
                lst.append(fid)
        for kind, h, *_ in fi.text_shingles(hasher, params, commons):
            d = self.txt if kind == "s" else self.txt_whole
            lst = d.setdefault(h, [])
            if not lst or lst[-1] != fid:
                lst.append(fid)
        for h, _, _, _ in fi.line_shingles(hasher, params.hash_lines, commons):
            lst = self.hline.setdefault(h, [])
            if not lst or lst[-1] != fid:
                lst.append(fid)
        for name in sorted({n for n, _ in fi.lx.idents}):
            if is_distinctive(name, params, commons):
                self.ids.setdefault(name, []).append(fid)
        return fid

    # -- integrity (R-127 item 1)
    def item_digests(self):
        """{item: {fingerprints, digest}} recomputed from what the index holds."""
        per = {it: [] for it in self.items}
        for h, fids in self.tok.items():
            for fid in fids:
                f = self.files[fid]
                per[f["item"]].append(f"{f['path']}|{h:016x}")
        out = {}
        for it, entries in per.items():
            entries.sort()
            out[it] = {"fingerprints": len(entries),
                       "digest": hashlib.sha256("\n".join(entries).encode()).hexdigest()}
        return out

    def remove_item_fingerprints(self, item):
        """Test hook (T-906-10 (b)): drops one item's L-TOK fingerprints."""
        for h in list(self.tok):
            keep = [fid for fid in self.tok[h] if self.files[fid]["item"] != item]
            if keep:
                self.tok[h] = keep
            else:
                del self.tok[h]

    # -- corpus side of a pair
    def read(self, fid):
        if fid in self.overrides:
            return self.overrides[fid]
        with open(os.path.join(self.root, self.files[fid]["path"]), "rb") as f:
            return f.read()

    # -- persistence (inside the VE)
    def save(self, path):
        with gzip.open(path, "wb") as f:
            pickle.dump(self.__dict__ | {"params": self.params.as_dict()}, f, protocol=4)

    @classmethod
    def load(cls, path):
        """Loads an index written by save(). The file is produced by this tool
        inside the VE and is trusted as such."""
        with gzip.open(path, "rb") as f:
            d = pickle.load(f)  # noqa: S301 - our own index file, never an outside input
        ix = cls(Params.from_dict(d.pop("params")), d["commons_digest"], d["filter_version"])
        ix.__dict__.update(d)
        ix.params = Params.from_dict(ix.params) if isinstance(ix.params, dict) else ix.params
        return ix


def build_index(manifest, root, params, hasher, commons):
    """manifest: {"items": [{"id", "group", "project", "version", "path",
    "vendored": [{"path", "licence_family"}]}]} (R-58, R-57)."""
    ix = Index(params, commons.digest(), commons.version)
    ix.root = os.path.abspath(root)
    for item in manifest["items"]:
        ix.items[item["id"]] = {"group": item["group"], "project": item["project"],
                                "version": item["version"]}
        base = os.path.join(root, item["path"])
        vend = sorted(item.get("vendored", []), key=lambda v: -len(v["path"]))
        for rel in walk_files(base):
            full_rel = f"{item['path'].rstrip('/')}/{rel}"
            label = next((v["licence_family"] for v in vend
                          if rel == v["path"] or rel.startswith(v["path"].rstrip("/") + "/")), None)
            with open(os.path.join(base, rel), "rb") as f:
                ix.add_file(item["id"], full_rel, f.read(), params, hasher, commons, label)
    return ix


# ---------------------------------------------------------------- candidates
class Candidate:
    """One candidate region of our file. tok_first and tok_last are the
    positions of its first and last matched normalised tokens (L-TOK; None
    for the other lanes); span and type1 are set by Scanner.measure (R-137
    Rules, R-138)."""
    __slots__ = ("lane", "path", "first", "last", "size", "unit", "similarity", "fids", "rule",
                 "tok_first", "tok_last", "span", "type1")

    def __init__(self, lane, path, first, last, size, unit, similarity, fids, rule, tok_first=None, tok_last=None):
        self.lane, self.path, self.first, self.last = lane, path, first, last
        self.size, self.unit, self.similarity = size, unit, similarity
        self.fids, self.rule = set(fids), rule
        self.tok_first, self.tok_last = tok_first, tok_last
        self.span = self.type1 = None

    def key(self):
        return (self.path, self.first, self.last, self.lane)


def merge_intervals(intervals, gap):
    """Merges [start, end) intervals whose gap is at most 'gap'; returns
    [(start, end, covered)] where covered counts positions in the union."""
    out = []
    for s, e in sorted(intervals):
        if out and s - out[-1][1] <= gap:
            ps, pe, cov = out[-1]
            if e > pe:
                cov += e - max(s, pe)
                pe = e
            out[-1] = (ps, pe, cov)
        else:
            out.append((s, e, e - s))
    return out


# [confirm] C-906-14: a candidate region (R-72 item 1) absorbs neighbouring
# matched runs with the same corpus file within EXTEND_FACTOR * g tokens, even
# runs shorter than R_min, so that a type-3 copy is reported as one region
# (T-CAL-5 localisation). This never creates a candidate by itself.
EXTEND_FACTOR = 3
# [confirm] C-906-14, T-CAL-5 (T-M01-04k): R-72 regions (rule 'region') grow
# over neighbouring matched runs within REGION_EXTEND_FACTOR * g tokens (was
# EXTEND_FACTOR = 3). Cause found on seed 7 (CAL-004, 94.48 %): 20 % type-3
# copies whose matched runs with the corpus file are 39 to 44 tokens apart
# were reported as two or three candidates, none covering 80 % of the planted
# lines. Growth only: no candidate is created, and every line reported at 3 g
# is still reported (checked on seeds 1 to 8); regions that now join become
# one candidate, so candidate counts can fall while reported lines only grow. k, t, w, R_min, g, the
# containment rule and the split rule (which keeps EXTEND_FACTOR) are unchanged.
REGION_EXTEND_FACTOR = 4


def extend_regions(regions, r_min, gap):
    """Regions of at least r_min covered tokens, each grown over adjacent
    smaller regions no more than 'gap' tokens away."""
    return extend_regions_from(regions, [k for k, r in enumerate(regions) if r[2] >= r_min], gap)


def extend_regions_from(regions, seeds, gap):
    """The regions at the indices 'seeds', each grown over adjacent regions
    no more than 'gap' tokens away; [(start, end, covered)]."""
    out = []
    n = len(regions)
    used = set()
    for k in seeds:
        if k in used:
            continue
        lo = hi = k
        while lo > 0 and regions[lo][0] - regions[lo - 1][1] <= gap:
            lo -= 1
        while hi + 1 < n and regions[hi + 1][0] - regions[hi][1] <= gap:
            hi += 1
        used.update(range(lo, hi + 1))
        cov = sum(r[2] for r in regions[lo:hi + 1])
        out.append((regions[lo][0], regions[hi][1], cov))
    return out


class Scanner:
    def __init__(self, index, hasher, commons):
        if commons.digest() != index.commons_digest:
            raise ValueError("the commons filter differs from the one the index was built with")
        self.ix = index
        self.p = index.params
        self.hasher = hasher
        self.commons = commons
        self._full = functools.lru_cache(maxsize=512)(self._full_kgrams)

    def _full_kgrams(self, fid):
        fi = FileInfo(self.ix.files[fid]["path"], self.ix.read(fid), self.p, self.hasher, self.commons)
        return frozenset(h for h, ok in zip(fi.kg, fi.kg_ok) if ok)

    # -- L-TOK (R-70 to R-72)
    def lane_tok(self, fi):
        p = self.p
        toks = fi.lx.tokens
        hits = set()
        for h, ok in zip(fi.kg, fi.kg_ok):
            if ok:
                hits.update(self.ix.tok.get(h, ()))
        out = []
        win = None
        for fid in sorted(hits):
            full = self._full(fid)
            pos = [i for i, (h, ok) in enumerate(zip(fi.kg, fi.kg_ok)) if ok and h in full]
            if not pos:
                continue
            found = False
            regions = merge_intervals([(i, i + p.k) for i in pos], p.g)
            for s, e, cov in extend_regions(regions, p.r_min, REGION_EXTEND_FACTOR * p.g):
                out.append(Candidate("L-TOK", fi.path, toks[s].line, toks[e - 1].line, cov, "tokens",
                                     round(100 * cov / (e - s)), [fid], "region", s, e - 1))
                found = True
            if not found and len(fi.norms) >= p.containment_min_tokens:
                if win is None:
                    win = fi.winnowed(p.w)
                if win:
                    shared = [(h, i) for h, i in win if h in full]
                    pct = 100 * len(shared) / len(win)
                    if pct >= p.containment_pct:
                        first, last = shared[0][1], shared[-1][1]
                        out.append(Candidate("L-TOK", fi.path, toks[first].line, toks[last + p.k - 1].line,
                                             len(shared), "tokens", int(pct), [fid], "containment",
                                             first, last + p.k - 1))
        return out

    # -- L-TOK split structure (R-103 item 3, R-141; T-M01-04j)
    def _corpus_positions(self, fid):
        """{k-gram hash: [positions]} of the k-grams of corpus file 'fid'
        that pass the commons filter."""
        cache = self.__dict__.setdefault("_cpos", {})
        if fid not in cache:
            fi = FileInfo(self.ix.files[fid]["path"], self.ix.read(fid), self.p, self.hasher, self.commons)
            pos = {}
            for j, (h, ok) in enumerate(zip(fi.kg, fi.kg_ok)):
                if ok:
                    pos.setdefault(h, []).append(j)
            cache[fid] = pos
            if len(cache) > 512:
                cache.pop(next(iter(cache)))
        return cache[fid]

    def lane_tok_split(self, infos, existing=()):
        """Split structure: copied code cut into parts placed in two or more
        of our files (R-103 item 3, R-141). R-72 item 1 is applied on the
        corpus side across our files: the matched k-grams that our files share
        with one corpus file are placed at their positions in that corpus
        file; where k-grams from at least two of our files join there, with
        gaps of at most g tokens, into a stretch covering at least R_min
        tokens of the corpus file, each of our files' part of that stretch is
        a candidate (rule 'split'). On our side a part is its matched region
        (gaps of at most g) grown over neighbouring matched regions with the
        same corpus file within EXTEND_FACTOR * g tokens, as extend_regions
        grows R-72 regions, so that an edited part is reported as a whole.
        k, t, w, R_min and g are unchanged; this only adds candidates: a part
        that overlaps an L-TOK candidate already formed in its file is
        already reported and is not added again (so no existing candidate
        changes). 'infos' is {path: FileInfo} of our scanned files.
        [confirm] R-72, R-141: a third L-TOK candidate rule beside region
        size and containment, added under OD-926 to raise sensitivity to
        split-across-files copies (T-CAL-3, T3-split-files-edited)."""
        p = self.p
        taken = {}
        for c in existing:
            if c.lane == "L-TOK":
                taken.setdefault(c.path, []).append((c.first, c.last))
        # matched positions per corpus file and our file
        per_fid = {}
        for path in sorted(infos):
            fi = infos[path]
            if fi.lx is None:
                continue
            hits = set()
            for h, ok in zip(fi.kg, fi.kg_ok):
                if ok:
                    hits.update(self.ix.tok.get(h, ()))
            for fid in hits:
                per_fid.setdefault(fid, []).append(path)
        out = []
        for fid in sorted(per_fid):
            paths = per_fid[fid]
            if len(paths) < 2:
                continue
            full = self._full(fid)
            cpos = self._corpus_positions(fid)
            ours = {}     # path -> matched positions of ours
            entries = []  # (corpus position, path, our position)
            for path in paths:
                fi = infos[path]
                pos = [i for i, (h, ok) in enumerate(zip(fi.kg, fi.kg_ok)) if ok and h in full]
                if not pos:
                    continue
                ours[path] = pos
                for i in pos:
                    for j in cpos.get(fi.kg[i], ()):
                        entries.append((j, path, i))
            if len(ours) < 2:
                continue
            entries.sort()
            groups, cur, end = [], [], None
            for j, path, i in entries:
                if cur and j - end > p.g:
                    groups.append(cur)
                    cur = []
                end = max(end, j + p.k) if cur else j + p.k
                cur.append((j, path, i))
            if cur:
                groups.append(cur)
            for grp in groups:
                if len({path for _, path, _ in grp}) < 2:
                    continue
                cov = sum(c for _, _, c in merge_intervals([(j, j + p.k) for j, _, _ in grp], p.g))
                if cov < p.r_min:
                    continue
                parts = []
                for path in sorted({path for _, path, _ in grp}):
                    mine = {i for _, pth, i in grp if pth == path}
                    regions = merge_intervals([(i, i + p.k) for i in ours[path]], p.g)
                    seeds = [n for n, (s, e, _) in enumerate(regions) if any(s <= i < e for i in mine)]
                    fi = infos[path]
                    for s, e, rcov in extend_regions_from(regions, seeds, EXTEND_FACTOR * p.g):
                        if rcov < p.t:
                            continue
                        foot = {x for i in ours[path] if s <= i < e for j in cpos.get(fi.kg[i], ())
                                for x in range(j, j + p.k)}
                        parts.append((path, s, e, rcov, foot))
                # A split puts different stretches of the corpus file in
                # different files of ours: a part is kept when a part in
                # another of our files joins it in this stretch and each of
                # the two covers at least t tokens of the corpus file that the
                # other does not (two files matching the same stretch are not
                # a split).
                kept = [(path, s, e, rcov) for path, s, e, rcov, foot in parts
                        if any(pth != path and len(foot - f) >= p.t and len(f - foot) >= p.t
                               for pth, _, _, _, f in parts)]
                for path, s, e, rcov in kept:
                    toks = infos[path].lx.tokens
                    first, last = toks[s].line, toks[e - 1].line
                    if any(first <= b and last >= a for a, b in taken.get(path, ())):
                        continue
                    out.append(Candidate("L-TOK", path, first, last, rcov, "tokens",
                                         round(100 * rcov / (e - s)), [fid], "split", s, e - 1))
        return out

    # -- L-TXT (R-73)
    def lane_txt(self, fi):
        p = self.p
        per_fid = {}
        for kind, h, l0, l1, i, run in fi.text_shingles(self.hasher, p, self.commons):
            d = self.ix.txt if kind == "s" else self.ix.txt_whole
            for fid in d.get(h, ()):
                span = (i, i + (p.txt_words if kind == "s" else len(run)))
                per_fid.setdefault((fid, id(run)), (run, []))[1].append(span)
        out = []
        for (fid, _), (run, spans) in sorted(per_fid.items(), key=lambda x: (x[0][0], x[1][0][0][1])):
            for s, e, cov in merge_intervals(spans, 0):
                out.append(Candidate("L-TXT", fi.path, run[s][1], run[e - 1][1], cov, "tokens", 100, [fid], "text"))
        return out

    # -- L-HASH (R-74)
    def lane_hash(self, fi):
        p = self.p
        out = []
        if fi.file_hash not in self.commons.files and (not fi.is_text or fi.nontrivial):
            fids = self.ix.hfile.get(fi.file_hash, ())
            if fids:
                n = max(fi.line_count, 1)
                out.append(Candidate("L-HASH", fi.path, 1, n, n, "lines", 100, fids, "file"))
        if fi.is_text and fi.lx is not None:
            per_fid = {}
            nl = fi.nontrivial
            # idx is the run's position in fi.nontrivial; runs removed by the
            # commons filter leave gaps, so a list position must not be used.
            for h, idx, _, _ in fi.line_shingles(self.hasher, p.hash_lines, self.commons):
                for fid in self.ix.hline.get(h, ()):
                    per_fid.setdefault(fid, []).append(idx)
            for fid, starts in sorted(per_fid.items()):
                for s, e, cov in merge_intervals([(i, i + p.hash_lines) for i in starts], 0):
                    out.append(Candidate("L-HASH", fi.path, nl[s][0], nl[e - 1][0], cov, "lines", 100, [fid],
                                         "lines"))
        return out

    # -- L-ID (R-75)
    def lane_id(self, fi):
        p = self.p
        lines_of = {}
        for name, line in fi.lx.idents:
            lines_of.setdefault(name, []).append(line)
        per_fid = {}
        for name in sorted(lines_of):
            fids = self.ix.ids.get(name)
            if not fids or len(fids) > p.id_max_files or not is_distinctive(name, p, self.commons):
                continue
            for fid in fids:
                per_fid.setdefault(fid, []).append(name)
        out = []
        for fid, names in sorted(per_fid.items()):
            if len(names) < p.id_min_shared:
                continue
            # Locate at the lines of the shared identifiers: clusters of lines
            # no more than 20 apart that hold enough distinct shared names.
            occ = sorted((ln, nm) for nm in names for ln in lines_of[nm])
            clusters, cur = [], [occ[0]]
            for o in occ[1:]:
                if o[0] - cur[-1][0] <= 20:
                    cur.append(o)
                else:
                    clusters.append(cur)
                    cur = [o]
            clusters.append(cur)
            good = [c for c in clusters if len({nm for _, nm in c}) >= p.id_min_shared]
            if not good:  # [confirm] R-75: shared names spread out; locate at their first lines
                firsts = sorted(min(lines_of[nm]) for nm in names)
                good = [[(firsts[0], None), (firsts[-1], None)]]
            for c in good:
                n_names = len({nm for _, nm in c if nm}) or len(names)
                out.append(Candidate("L-ID", fi.path, c[0][0], c[-1][0], n_names, "tokens",
                                     round(100 * n_names / max(len(lines_of), 1)), [fid], "identifiers"))
        return out

    # -- span and type-1 measurement (R-137 Rules, R-138)
    def _corpus_texts(self, fid):
        """Raw token texts of a corpus file (before R-70 normalisation)."""
        cache = self.__dict__.setdefault("_texts", {})
        if fid not in cache:
            text, _ = decode_text(self.ix.read(fid))
            cache[fid] = [] if text is None else [t.text for t in sstok.lex(self.ix.files[fid]["path"], text).tokens]
            if len(cache) > 512:
                cache.pop(next(iter(cache)))
        return cache[fid]

    def measure(self, c, fi):
        """Sets c.span and c.type1. The span is the number of normalised
        tokens (R-70) of our file from the first to the last matched token of
        the region, gaps included; for a comment, string or line-run
        candidate, the number of normalised tokens of the matched text. The
        longest type-1 stretch is the longest run of consecutive tokens of
        that region identical, token for token, to consecutive tokens of a
        matched corpus file before identifiers and literals are replaced by
        class tokens (whitespace, layout and comments ignored).
        [confirm] R-137: an L-TXT candidate's matched text is its words, read
        as code by the generic tokenizer for the span; an L-ID candidate's
        region is the tokens of its located lines; for L-TXT, L-HASH and L-ID
        the type-1 stretch is measured over our code tokens on the
        candidate's lines (comments have none)."""
        toks = fi.lx.tokens if fi.lx is not None else []
        if c.tok_first is not None:
            ours = toks[c.tok_first:c.tok_last + 1]
        else:
            ours = [t for t in toks if c.first <= t.line <= c.last]
        if c.lane == "L-TXT" and fi.lx is not None:
            words = [w for run in fi.lx.texts for w, ln in run if c.first <= ln <= c.last]
            c.span = len(sstok.lex_generic(" ".join(words), line_comments=(), block=None, quotes=()).tokens)
        else:
            c.span = len(ours)
        mine = [t.text for t in ours]
        c.type1 = max((longest_common_run(mine, self._corpus_texts(fid)) for fid in c.fids), default=0)
        return c

    def scan_file(self, path, data):
        """Returns (candidates, {lane: skip reason or None})."""
        fi = FileInfo(path, data, self.p, self.hasher, self.commons)
        cands = self.lane_hash(fi)
        skips = {"L-HASH": None}
        if fi.lx is None:
            for lane in ("L-TOK", "L-TXT", "L-ID"):
                skips[lane] = fi.skip
            return cands, skips, fi
        cands += self.lane_tok(fi) + self.lane_txt(fi) + self.lane_id(fi)
        skips.update({"L-TOK": None, "L-TXT": None, "L-ID": None})
        return cands, skips, fi


def longest_common_run(a, b):
    """Length of the longest run of consecutive equal items shared by the
    sequences a and b (longest common substring, by dynamic programming over
    the positions where items are equal)."""
    pos = {}
    for j, x in enumerate(b):
        pos.setdefault(x, []).append(j)
    best, prev = 0, {}
    for x in a:
        cur = {}
        for j in pos.get(x, ()):
            v = prev.get(j - 1, 0) + 1
            cur[j] = v
            if v > best:
                best = v
        prev = cur
    return best


def merge_candidates(cands):
    """Merges overlapping candidates of one file and lane (one region of ours
    matching several corpus files becomes one candidate listing them all)."""
    by = {}
    for c in cands:
        by.setdefault((c.path, c.lane), []).append(c)
    out = []
    for (path, lane), lst in sorted(by.items()):
        lst.sort(key=lambda c: (c.first, c.last))
        cur = None
        for c in lst:
            if cur and c.first <= cur.last:
                cur.last = max(cur.last, c.last)
                cur.size = max(cur.size, c.size)
                cur.similarity = max(cur.similarity, c.similarity)
                cur.fids |= c.fids
                if cur.tok_first is not None and c.tok_first is not None:
                    cur.tok_first = min(cur.tok_first, c.tok_first)
                    cur.tok_last = max(cur.tok_last, c.tok_last)
            else:
                if cur:
                    out.append(cur)
                cur = Candidate(c.lane, c.path, c.first, c.last, c.size, c.unit, c.similarity, c.fids, c.rule,
                                c.tok_first, c.tok_last)
        out.append(cur)
    return out


def tool_sha256():
    """SHA-256 of the scanner itself: its Python sources and commons files."""
    here = os.path.dirname(os.path.abspath(__file__))
    h = hashlib.sha256()
    for rel in sorted(walk_files(here)):
        if rel.endswith(".py") or rel.startswith("commons/"):
            if "__pycache__" in rel:
                continue
            with open(os.path.join(here, rel), "rb") as f:
                h.update(rel.encode() + b"\0" + hashlib.sha256(f.read()).digest())
    return h.hexdigest()


TOOL_NAME = "jubelle-simscan"
TOOL_VERSION = "1.0"


def dumps(obj):
    return json.dumps(obj, indent=2, sort_keys=True, ensure_ascii=False) + "\n"
