"""Blind classification sets and the sealed classification regression set
(SPEC-906 v0.7 R-139 items 1, 4 and 5; R-144; R-135).

A seeded builder (R-43). From one seed it builds, reproducibly:

* the blind set (R-139 items 1 and 4): every negative-control candidate of
  the calibration in force, mixed with at least as many freshly drawn
  planted copies (R-144: a new seed, no fragment of an earlier draw), each
  verified to be a scanner candidate, and the exclusion pairs of
  ssblind_pairs (one choice at a time, on both sides of t and 4t);
* the sealed regression set (R-139 item 5): plants caught in earlier
  calibrations, mixed with negative-control candidates;
* two operator packages with the same blind items in different seeded
  orders, a regression package, each with an instruction sheet and an
  answer template; and the answer key, which is written only outside the
  repository; its SHA-256 and the seed are written to SEALED.md.

Every item is shown in the same form: a neutral ID, the lane, the span and
the longest type-1 stretch measured by the tooling (R-137 Rules), the
plain-language description of the corpus-side function it matches (quoted
verbatim, the input of CT-5), our side (one or two parts) and the corpus
side (the enclosing function or block, matched lines marked). Nothing in a
package names an item's origin, a seed, a path or a file name.

The builder reads the calibration corpus and the calibration record; it
changes no detection, parameter, filter, plant of an earlier record,
control or target, and classifies nothing.

It lives outside tools/simscan so that the scanner's own SHA-256
(ssengine.tool_sha256, which the calibration in force records) is unchanged,
and its output lives outside the calibration corpus directory so that the
corpus size of later calibration records (sscalib.corpus_stats) is unchanged.

Run: python3 tools/blindset/ssblind.py --out DIR --key FILE [--seed N]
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
for _p in (HERE, SIMSCAN):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import sscalib  # noqa: E402
import ssengine as E  # noqa: E402
import sstok  # noqa: E402
from ssblind_pairs import PAIRS  # noqa: E402

BUILDER_VERSION = "1.0"
SET_ID = "BS-001"
REGRESSION_ID = "RS-001"
DEFAULT_SEED = 2026122404
CALIBRATION_IN_FORCE = "CAL-007"
SPEC = "SPEC-906 v0.7"

# Fresh plants (R-139 item 1, R-144): per transformation, the number kept
# and the size targets (normalised tokens) cycled through; every target is
# at least t, and the bands lie on both sides of 4t.
PLANT_PLAN = (
    ("T1-verbatim", 10, (50, 70, 120, 250)),
    ("T1-layout", 10, (50, 70, 120, 250)),
    ("T1-comments", 10, (50, 70, 120, 250)),
    ("T2-rename-consistent", 10, (50, 70, 120, 250)),
    ("T2-rename-inconsistent", 10, (50, 70, 120, 250)),
    ("T2-literals-types", 10, (50, 70, 120, 250)),
    ("T3-10", 10, (120, 200, 320)),
    ("T3-20", 10, (120, 200, 320)),
    ("T3-30", 10, (120, 200, 320)),
    ("T3-split-file", 6, (200, 320)),
    ("T3-split-files", 6, (200, 320)),
    ("T3-split-files-renamed", 6, (200, 320)),
    ("T3-split-files-edited", 6, (200, 320)),
    ("HASH-lines", 6, (8, 10)),
)
SPLIT_KINDS = ("T3-split-file", "T3-split-files", "T3-split-files-renamed", "T3-split-files-edited")
SPLIT_ACROSS = ("T3-split-files", "T3-split-files-renamed", "T3-split-files-edited")
REGRESSION_PLANTS = 40
REGRESSION_CONTROLS = 40
# The earlier plant draws (R-144 exclusions; the regression set's source):
# space 1 seeds 1 to 8 (CAL-001 to CAL-005, and the earlier draw of CAL-006
# and CAL-007), space 2 seeds 1 to 16 (the new draws of CAL-006 and CAL-007).
EARLIER_DRAWS = tuple((1, s) for s in range(1, 9)) + tuple((2, s) for s in range(1, 17))

# The corpus-side function each description of negative/reimpl/DESCRIPTIONS.md
# describes: (file under the calibration directory, first line, last line).
# A block includes its own helpers and declarations; comment lines just
# above it are added by _desc_blocks.
DESC_BLOCKS = {
    1: ("foreign/alpha/src/meter_grid.cpp", 16, 44),
    2: ("foreign/alpha/src/midi_writer.cpp", 27, 44),
    3: ("foreign/alpha/src/midi_writer.cpp", 46, 60),
    4: ("foreign/beta/engine/cache.h", 15, 134),
    5: ("foreign/beta/engine/transposer.cpp", 18, 30),
    6: ("foreign/alpha/src/text_shaper.cpp", 105, 137),
    7: ("foreign/alpha/src/text_shaper.cpp", 19, 56),
    8: ("foreign/alpha/src/staff_layout.cpp", 86, 113),
    9: ("foreign/beta/engine/part_extractor.cpp", 16, 66),
    10: ("foreign/alpha/include/alpha/geometry.h", 52, 129),
    11: ("foreign/alpha/src/beam_planner.cpp", 93, 125),
    12: ("foreign/beta/engine/part_extractor.cpp", 105, 126),
    13: ("foreign/beta/engine/transposer.cpp", 85, 94),
    14: ("foreign/gamma/src/text_fields.cpp", 21, 124),
    15: ("foreign/gamma/src/text_fields.cpp", 129, 190),
    16: ("foreign/gamma/src/text_fields.cpp", 195, 257),
    17: ("foreign/gamma/src/text_fields.cpp", 264, 357),
    18: ("foreign/gamma/src/text_fields.cpp", 361, 392),
    19: ("foreign/gamma/src/text_fields.cpp", 397, 419),
    20: ("foreign/gamma/src/text_fields.cpp", 421, 474),
    21: ("foreign/gamma/src/numbering.cpp", 15, 39),
    22: ("foreign/gamma/src/numbering.cpp", 43, 77),
    23: ("foreign/gamma/src/numbering.cpp", 82, 98),
    24: ("foreign/gamma/src/numbering.cpp", 101, 116),
    25: ("foreign/gamma/src/numbering.cpp", 118, 221),
    26: ("foreign/gamma/src/numbering.cpp", 225, 253),
    27: ("foreign/gamma/src/geom2d.cpp", 18, 86),
    28: ("foreign/gamma/src/geom2d.cpp", 88, 126),
    29: ("foreign/gamma/src/geom2d.cpp", 130, 173),
    30: ("foreign/gamma/src/geom2d.cpp", 177, 213),
    31: ("foreign/gamma/src/geom2d.cpp", 217, 259),
    32: ("foreign/gamma/src/geom2d.cpp", 261, 317),
    33: ("foreign/gamma/src/numeric_tools.cpp", 17, 72),
    34: ("foreign/gamma/src/numeric_tools.cpp", 76, 142),
    35: ("foreign/gamma/src/numeric_tools.cpp", 144, 186),
    36: ("foreign/gamma/src/numeric_tools.cpp", 191, 215),
    37: ("foreign/gamma/src/numeric_tools.cpp", 217, 261),
    38: ("foreign/gamma/src/numeric_tools.cpp", 266, 288),
    39: ("foreign/gamma/include/gamma/collections.h", 21, 76),
    40: ("foreign/gamma/include/gamma/collections.h", 79, 158),
    41: ("foreign/gamma/include/gamma/collections.h", 162, 203),
    42: ("foreign/gamma/include/gamma/collections.h", 207, 317),
    43: ("foreign/gamma/include/gamma/collections.h", 322, 355),
    44: ("foreign/gamma/src/task_graph.cpp", 18, 93),
    45: ("foreign/gamma/src/task_graph.cpp", 98, 149),
    46: ("foreign/gamma/src/task_graph.cpp", 151, 209),
    47: ("foreign/gamma/src/task_graph.cpp", 215, 275),
    48: ("foreign/gamma/src/byte_codecs.cpp", 23, 64),
    49: ("foreign/gamma/src/byte_codecs.cpp", 69, 122),
    50: ("foreign/gamma/src/byte_codecs.cpp", 128, 152),
    51: ("foreign/gamma/src/byte_codecs.cpp", 158, 190),
    52: ("foreign/gamma/src/byte_codecs.cpp", 192, 214),
    53: ("foreign/gamma/src/byte_codecs.cpp", 218, 232),
    54: ("foreign/gamma/src/byte_codecs.cpp", 234, 317),
    55: ("foreign/gamma/src/music_text.cpp", 17, 92),
    56: ("foreign/gamma/src/music_text.cpp", 94, 144),
    57: ("foreign/gamma/src/music_text.cpp", 149, 166),
    58: ("foreign/gamma/src/music_text.cpp", 170, 180),
    59: ("foreign/gamma/src/music_text.cpp", 185, 228),
    60: ("foreign/gamma/src/music_text.cpp", 234, 266),
    61: ("foreign/gamma/src/path_text.cpp", 12, 65),
    62: ("foreign/gamma/src/path_text.cpp", 70, 101),
    63: ("foreign/gamma/src/path_text.cpp", 107, 144),
    64: ("foreign/gamma/src/time_text.cpp", 16, 40),
    65: ("foreign/gamma/src/time_text.cpp", 46, 115),
    66: ("foreign/gamma/src/time_text.cpp", 117, 153),
    67: ("foreign/gamma/src/time_text.cpp", 156, 165),
    68: ("foreign/gamma/src/time_text.cpp", 170, 227),
    69: ("foreign/gamma/src/relaxed_tokens.cpp", 26, 49),
    70: ("foreign/gamma/src/relaxed_tokens.cpp", 55, 98),
    71: ("foreign/gamma/src/relaxed_tokens.cpp", 100, 330),
}
# Description numbers of the first control set's files (named by behaviour).
S2_DESCRIPTION = {"fraction_reduce": 1, "vlq_write": 2, "vlq_read": 3, "cost_lru_cache": 4, "floor_divmod": 5,
                  "lyric_syllables": 6, "utf8_decode_one": 7, "spring_force": 8, "multirest_runs": 9,
                  "skyline_add": 10, "beam_slope": 11, "part_filename": 12, "pitch_transpose": 13}

# Neutral names for renamed identifiers, comments and the invented code of
# type-3 edits, so that no generated name marks an item.
WORDS = ("count", "index", "value", "total", "limit", "offset", "step", "width", "height", "length", "start",
         "first", "last", "next", "item", "entry", "node", "slot", "mark", "span", "level", "depth", "base",
         "scale", "ratio", "delta", "shift", "mask", "flag", "state", "result", "buffer", "cursor", "range",
         "block", "chunk", "field", "token", "label", "frame", "tick", "beat", "note", "pitch", "voice",
         "staff", "part", "line", "page", "row", "column", "pos", "head", "tail", "gap", "run", "pair", "bound")
COMMENT_PHRASES = ("check the bounds first", "advance to the next entry", "keep the running value",
                   "handle the remaining case", "update the result", "the value is ready here",
                   "move past this element", "nothing more to do for this one", "fall back to the default",
                   "remember where we are", "this covers the common case", "stop when the input is used up")
# Library and language names a renaming keeps (only the program's own names change).
KEEP_NAMES = frozenset((
    "std", "size_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t", "int8_t", "int16_t", "int32_t", "int64_t",
    "string", "u32string", "string_view", "vector", "map", "set", "unordered_map", "unordered_set", "pair",
    "optional", "nullopt", "array", "deque", "list", "function", "greater", "less", "priority_queue",
    "unique_ptr", "shared_ptr", "make_pair", "make_unique", "numeric_limits", "size", "empty", "push_back",
    "pop_back", "emplace_back", "back", "front", "begin", "end", "rbegin", "rend", "insert", "erase", "find",
    "substr", "clear", "reserve", "resize", "first", "second", "min", "max", "abs", "fabs", "floor", "ceil",
    "round", "sqrt", "swap", "sort", "stable_sort", "isdigit", "isalpha", "isalnum", "isspace", "tolower",
    "toupper", "npos", "move", "data", "count", "at", "append", "lower_bound", "upper_bound", "top", "pop",
    "push", "length", "value", "has_value", "fmod", "lround", "llround", "isfinite", "isnan", "hypot",
    "atan2", "pow", "log", "exp", "nth_element", "accumulate", "fill", "copy", "reverse", "unique", "c_str",
    "compare", "rfind", "find_first_of", "find_last_of", "get", "reset", "release", "iterator",
    "const_iterator", "size_type", "char32_t", "ptrdiff_t", "printf", "snprintf", "memcpy", "strlen",
    "assert", "nullptr", "true", "false", "this", "operator", "INT_MAX", "INT_MIN", "LLONG_MAX", "LLONG_MIN",
    "clamp", "equal", "remove", "any_of", "all_of", "none_of", "count_if", "distance", "advance", "next",
    "prev", "to_string", "stoi", "stol", "hash",
))


# ---------------------------------------------------------------- neutral generators
class NeutralHostWriter(sscalib.HostWriter):
    """HostWriter whose generated names are ordinary words."""

    def name(self, parts=2):
        words = [self.rng.choice(WORDS) for _ in range(parts)]
        return words[0] + "".join(w.capitalize() for w in words[1:])


class NeutralTransformer(sscalib.Transformer):
    """The transformations of R-103 (sscalib.Transformer) with ordinary
    names and comments: renamed identifiers are word pairs without digits,
    library names are kept, and inserted comments are plain phrases."""

    def new_name(self, used):
        for parts in (2, 2, 2, 2, 2, 3, 3, 3, 3):
            n = self.hw.name(parts)
            if n not in used and n not in sstok.CPP_KEYWORDS and n not in sstok.PY_KEYWORDS \
                    and n not in KEEP_NAMES:
                used.add(n)
                return n
        k = 2
        while True:
            n = self.hw.name(3) + "Of" + self.hw.name(1).capitalize() * k
            if n not in used:
                used.add(n)
                return n
            k += 1

    def apply(self, kind, text, path, lang):
        r = self.rng
        if kind == "T1-comments":
            comment = "//" if lang == "cpp" else "#"
            # comments removed, the layout kept (each line cut after its last
            # token; comment-only lines dropped), then plain comments added
            last = {}
            for t in sstok.lex(path, text).tokens:
                if "\n" not in t.text:
                    last[t.line] = max(last.get(t.line, 0), t.col - 1 + len(t.text))
            out = []
            for n, ln in enumerate(text.split("\n"), 1):
                if n not in last:
                    continue
                ln = ln[:last[n]]
                if r.random() < 0.25:
                    ind = ln[:len(ln) - len(ln.lstrip())]
                    out.append(f"{ind}{comment} {r.choice(COMMENT_PHRASES)}")
                out.append(ln)
            return "\n".join(out)
        if kind in ("T2-rename-consistent", "T2-rename-inconsistent"):
            used, mapping = set(), {}

            def fn(t):
                if t.norm != sstok.ID or t.text in KEEP_NAMES:
                    return None
                if kind == "T2-rename-inconsistent":
                    return self.new_name(used)
                if t.text not in mapping:
                    mapping[t.text] = self.new_name(used)
                return mapping[t.text]
            return sstok.rewrite_tokens(text, path, fn)
        if kind.startswith("T3-") and kind[3:].isdigit():
            # sscalib.Transformer's type-3 edit, with inserted statements
            # written over the fragment's own variables instead of fixed names.
            names = sorted({t.text for t in sstok.lex(path, text).tokens
                            if t.norm == sstok.ID and t.text not in KEEP_NAMES and t.text[:1].islower()
                            and t.text not in sstok.CPP_KEYWORDS})
            vars_ = r.sample(names, 2) if len(names) >= 2 else ["value", "count"]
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
                    lines.insert(i + 1, ind + self.hw.cpp_statement(vars_, 2)[0])
                else:
                    j = next((s for s in stmts if s > i), None)
                    if j is not None and j < len(lines):
                        lines[i], lines[j] = lines[j], lines[i]
                    else:
                        del lines[i]
            return "\n".join(lines)
        return super().apply(kind, text, path, lang)


# ---------------------------------------------------------------- the corpus side
def load_descriptions(cal_dir):
    """{number: text} of negative/reimpl/DESCRIPTIONS.md, each entry's lines
    joined with single spaces (the words are quoted verbatim)."""
    with open(os.path.join(cal_dir, "negative", "reimpl", "DESCRIPTIONS.md"), encoding="utf-8") as f:
        lines = f.read().split("\n")
    out, cur = {}, None
    for ln in lines:
        m = re.match(r"^(\d+)\.\s+(.*)$", ln)
        if m:
            cur = int(m.group(1))
            out[cur] = m.group(2).strip()
        elif cur is not None and ln.startswith(" ") and ln.strip():
            out[cur] += " " + ln.strip()
        else:
            cur = None
    return out


class Corpus:
    """The calibration corpus, its index and the description blocks."""

    def __init__(self, cal_dir, params=None):
        self.cal_dir = cal_dir
        self.params = params or E.Params()
        self.manifest, self.hasher, self.commons, self.ix = sscalib.setup(cal_dir, self.params)
        self.scanner = E.Scanner(self.ix, self.hasher, self.commons)
        self.fid = {f["path"]: i for i, f in enumerate(self.ix.files)}
        self.descriptions = load_descriptions(cal_dir)
        self._text = {}
        self._src = {}
        self._fi = {}
        self.blocks = self._desc_blocks()

    def text(self, rel):
        if rel not in self._text:
            with open(os.path.join(self.cal_dir, rel), encoding="utf-8") as f:
                self._text[rel] = f.read()
        return self._text[rel]

    def source(self, rel):
        if rel not in self._src:
            self._src[rel] = sscalib.Source(rel, self.text(rel), self.params, self.hasher, self.commons)
        return self._src[rel]

    def _desc_blocks(self):
        out = {}
        for n, (rel, a, b) in sorted(DESC_BLOCKS.items()):
            lines = self.text(rel).split("\n")
            while a > 1 and lines[a - 2].strip().startswith("//"):
                a -= 1
            out[n] = (rel, a, b)
        return out

    def block_of(self, rel, a, b):
        """The description whose block holds lines a..b of rel, or None."""
        for n, (r, ba, bb) in sorted(self.blocks.items()):
            if r == rel and ba <= a and b <= bb:
                return n
        return None

    def block_tokens(self, n):
        rel, a, b = self.blocks[n]
        src = self.source(rel)
        return sum(len(src.by_line.get(ln, ())) for ln in range(a, b + 1))

    def corpus_texts(self, rel):
        return self.scanner._corpus_texts(self.fid[rel])

    def file_info(self, rel):
        if rel not in self._fi:
            self._fi[rel] = E.FileInfo(rel, self.text(rel).encode("utf-8"), self.params, self.hasher, self.commons)
        return self._fi[rel]

    def marks(self, parts, rel, a, b):
        """kgram_lines of our parts against corpus file rel, within a..b."""
        fi = self.file_info(rel)
        return sorted(ln for ln in kgram_lines(self, parts, fi, self.scanner._corpus_positions(self.fid[rel]))
                      if a <= ln <= b)


# ---------------------------------------------------------------- measuring and detecting
def code_tokens(text):
    return sstok.lex("part.cpp", text).tokens


def measure_parts(parts, far_texts):
    """Span and longest type-1 stretch of an item, measured as
    Scanner.measure measures a candidate (R-137 Rules): the span is the
    number of normalised tokens of our region, the type-1 stretch the
    longest run of tokens identical, token for token, before identifiers
    and literals are replaced by class tokens, to consecutive tokens of the
    corpus file. 'far_texts' is a list of corpus token-text sequences."""
    spans, type1 = [], []
    for p in parts:
        toks = [t.text for t in code_tokens(p)]
        spans.append(len(toks))
        type1.append(max((E.longest_common_run(toks, f) for f in far_texts), default=0))
    return spans, type1


def detect(corpus, files, pieces, lane):
    """Whether every piece {path, lines} is overlapped by a candidate of
    'lane' when the scanner runs over 'files' (scan_file on each, then the
    split rule across them, as ssrun.run_scan does)."""
    sc = corpus.scanner
    cands, infos = [], {}
    for path in sorted(files):
        found, _, fi = sc.scan_file(path, files[path])
        cands.extend(found)
        if fi.lx is not None:
            infos[path] = fi
    cands.extend(sc.lane_tok_split(infos, cands))
    cands = E.merge_candidates(cands)
    return all(any(c.lane == lane and c.path == p["path"] and c.first <= p["lines"][1] and c.last >= p["lines"][0]
                   for c in cands) for p in pieces)


def _positions(fi):
    """{k-gram hash: [positions]} of the k-grams of fi that pass the filter."""
    pos = {}
    for j, (h, ok) in enumerate(zip(fi.kg, fi.kg_ok)):
        if ok:
            pos.setdefault(h, []).append(j)
    return pos


def kgram_lines(corpus, parts, far_fi, far_pos=None):
    """Lines of the far side covered by k-grams (normalised tokens, R-70;
    filtered as the index is) that also occur in one of our parts: the
    matched lines shown for every item alike."""
    p = corpus.params
    far_pos = far_pos if far_pos is not None else _positions(far_fi)
    ftoks = far_fi.lx.tokens
    lines = set()
    for txt in parts:
        fi = E.FileInfo("part.cpp", txt.encode("utf-8"), p, corpus.hasher, corpus.commons)
        if fi.lx is None:
            continue
        for h, ok in zip(fi.kg, fi.kg_ok):
            if ok:
                for q in far_pos.get(h, ()):
                    lines.update(ftoks[j].line for j in range(q, min(q + p.k, len(ftoks))))
    return lines


# ---------------------------------------------------------------- negative-control items
def _control_description(path):
    name = os.path.splitext(os.path.basename(path))[0]
    m = re.match(r"^[dg](\d+)_", name)
    if m:
        return int(m.group(1))
    return S2_DESCRIPTION[name]


def control_items(corpus, record):
    """Every negative-control candidate of the calibration record (both of
    its plant draws, by location), with the corpus-side block it matches."""
    p = corpus.params
    sets = sscalib.control_sets(corpus.cal_dir, corpus.manifest)
    seen = {}
    for lst in (record["control_candidates_by_location"],
                record.get("new_plants", {}).get("control_candidates_by_location", [])):
        for c in lst:
            seen.setdefault((c["path"], c["lane"], tuple(c["lines"])), c)
    items = []
    cpp_fids = [i for i, f in enumerate(corpus.ix.files) if sstok.language_of(f["path"]) == "cpp"]
    for (path, lane, (a, b)), c in sorted(seen.items()):
        key, rel = path.split("/")[1], path.split("/", 2)[2]
        with open(os.path.join(corpus.cal_dir, sets[key], rel), "rb") as f:
            data = f.read()
        text_lines = data.decode("utf-8").split("\n")
        region = "\n".join(text_lines[a - 1:b])
        per_block, hit_files = {}, []
        for n, (rel_c, ba, bb) in sorted(corpus.blocks.items()):
            lines = corpus.marks([region], rel_c, ba, bb)
            if lines:
                per_block[n] = lines
        for fid in cpp_fids:
            rel_c = corpus.ix.files[fid]["path"]
            if kgram_lines(corpus, [region], corpus.file_info(rel_c), corpus.scanner._corpus_positions(fid)):
                hit_files.append(rel_c)
        own = _control_description(path)
        if per_block:
            desc = max(sorted(per_block), key=lambda n: len(per_block[n]))
            marked = per_block[desc]
            matched = "matched-block"
        else:
            desc, marked, matched = own, [], "own-description-block"
        far = [corpus.corpus_texts(r) for r in hit_files] or [corpus.corpus_texts(corpus.blocks[desc][0])]
        spans, type1 = measure_parts([region], far)
        items.append({
            "origin": "negative-control",
            "lane": lane,
            "parts": [region],
            "description": desc,
            "far_marked": marked,
            "spans": spans,
            "type1": type1,
            "key": {"control_set": c["set"], "control": c["control"], "path": path, "lines": [a, b],
                    "lane": lane, "seeds": c.get("seeds", []), "own_description": own,
                    "matched_description": desc, "description_rule": matched,
                    "record_span_tokens": c.get("span_tokens"),
                    "record_longest_type1_tokens": c.get("longest_type1_tokens")},
        })
    return items


# ---------------------------------------------------------------- planted copies
def earlier_draws(corpus):
    """[(space, seed, files, truth)] of every earlier plant draw."""
    out = []
    for space, s in EARLIER_DRAWS:
        files, truth, _ = sscalib.build_subject(corpus.cal_dir, corpus.manifest, corpus.params, corpus.hasher,
                                                corpus.commons, sscalib.plant_seed(s, space))
        out.append((space, s, files, truth))
    return out


def _fragment_in_block(src, rng, target, a0, b0, max_tries=300):
    """Lines [a, b] inside a0..b0 holding at least 'target' tokens, without
    multi-line comments or strings and without preprocessor lines."""
    code = [ln for ln in range(a0, b0 + 1) if ln in src.by_line and ln not in src.multi]
    for _ in range(max_tries):
        if not code:
            return None
        a = rng.choice(code)
        count, b, ok = 0, a, True
        while b <= b0:
            if b in src.multi or src.lines[b - 1].lstrip().startswith("#"):
                ok = False
                break
            count += len(src.by_line.get(b, ()))
            if count >= target:
                break
            b += 1
        if not ok or count < target or b > b0:
            continue
        if not src.lines[a - 1].strip() or not src.lines[b - 1].strip():
            continue
        return a, b, count
    return None


def _line_run_in_block(src, rng, nlines, a0, b0, min_tokens, max_tries=300):
    nt = [ln for ln in range(a0, b0 + 1) if E.is_nontrivial_line(src.lines[ln - 1]) and ln not in src.multi]
    for _ in range(max_tries):
        if len(nt) <= nlines:
            return None
        start = rng.randrange(len(nt) - nlines)
        seq = nt[start:start + nlines]
        if seq[-1] - seq[0] >= nlines * 2 + 4:
            continue
        a, b = seq[0], seq[-1]
        if any(ln in src.multi or src.lines[ln - 1].lstrip().startswith("#") for ln in range(a, b + 1)):
            continue
        n = sum(len(src.by_line.get(ln, ())) for ln in range(a, b + 1))
        if n >= min_tokens:
            return a, b, n
    return None


def _render_plant(corpus, tf, sb, kind, rel, a, b, tag):
    """Plants fragment a..b of rel with transformation 'kind' into fresh
    host files; returns (parts as shown, pieces in the hosts, lane)."""
    src = corpus.source(rel)
    text = "\n".join(src.lines[a - 1:b])
    rec = {"id": tag, "pieces": []}
    if kind == "HASH-lines":
        lines = src.lines[a - 1:b]
        sb.host("cpp", [(rec, lines, 0)])
        return ["\n".join(sscalib.dedent(lines))], rec["pieces"], "L-HASH"
    if kind in SPLIT_KINDS:
        lines = text.split("\n")
        cut = len(lines) // 2
        while cut < len(lines) - 1 and not lines[cut].strip():
            cut += 1
        halves = [lines[:cut], lines[cut:]]
        if kind == "T3-split-files-renamed":
            renamed = tf.apply("T2-rename-consistent", text, rel, "cpp").split("\n")
            halves = [renamed[:cut], renamed[cut:]]
        elif kind == "T3-split-files-edited":
            halves = [tf.apply("T3-10", "\n".join(h), rel, "cpp").split("\n") for h in halves]
        if kind == "T3-split-file":
            sb.host("cpp", [(rec, halves[0], 0), (rec, halves[1], 1)])
        else:
            sb.host("cpp", [(rec, halves[0], 0)])
            sb.host("cpp", [(rec, halves[1], 1)])
        return ["\n".join(sscalib.dedent(h)).strip("\n") for h in halves], rec["pieces"], "L-TOK"
    new = tf.apply(kind, text, rel, "cpp").split("\n")
    sb.host("cpp", [(rec, new, 0)])
    return ["\n".join(sscalib.dedent(new)).strip("\n")], rec["pieces"], "L-TOK"


def _plant_item(corpus, kind, rel, a, b, parts, lane, extra):
    desc = corpus.block_of(rel, a, b)
    _, ba, bb = corpus.blocks[desc]
    spans, type1 = measure_parts(parts, [corpus.corpus_texts(rel)])
    key = {"kind": kind, "source": rel, "source_lines": [a, b]}
    key.update(extra)
    return {"origin": "planted-copy", "lane": lane, "parts": parts, "description": desc,
            "far_marked": corpus.marks(parts, rel, ba, bb), "spans": spans, "type1": type1, "key": key}


def fresh_plants(corpus, rng, excluded, plan=PLANT_PLAN):
    """Newly drawn planted copies (R-144), each verified as a candidate of
    its lane by the scanner, inside the description blocks."""
    p = corpus.params
    hw = NeutralHostWriter(rng)
    tf = NeutralTransformer(rng, hw)
    descs = sorted(corpus.blocks)
    sizes = {n: corpus.block_tokens(n) for n in descs}
    items, used = [], set()
    tag = 0
    for kind, quota, targets in plan:
        kept, attempts = 0, 0
        while kept < quota:
            attempts += 1
            if attempts > quota * 40:
                raise RuntimeError(f"cannot draw {quota} detected plants of {kind}")
            target = targets[kept % len(targets)]
            if kind == "HASH-lines":
                n = rng.choice([d for d in descs if sizes[d] >= 120])
                rel, a0, b0 = corpus.blocks[n]
                frag = _line_run_in_block(corpus.source(rel), rng, target, a0, b0, p.t)
            else:
                pool = [d for d in descs if sizes[d] >= target + 10]
                n = rng.choice(pool)
                rel, a0, b0 = corpus.blocks[n]
                frag = _fragment_in_block(corpus.source(rel), rng, target, a0, b0)
            if not frag:
                continue
            a, b, ntok = frag
            if (rel, a, b) in excluded or (rel, a, b) in used:
                continue
            tag += 1
            sb = sscalib.SubjectBuilder(rng, hw)
            parts, pieces, lane = _render_plant(corpus, tf, sb, kind, rel, a, b, f"x{tag}")
            if not detect(corpus, sb.files, pieces, lane):
                continue
            used.add((rel, a, b))
            kept += 1
            items.append(_plant_item(corpus, kind, rel, a, b, parts, lane,
                                     {"size_target": target, "fragment_tokens": ntok,
                                      "draw": "fresh", "verified_candidate": True}))
    return items


def regression_plants(corpus, rng, draws, count=REGRESSION_PLANTS):
    """Plants caught in earlier calibrations (R-139 item 5): L-TOK plants of
    the earlier draws at or above their guarantee size, inside a description
    block, reported by the scanner where they were planted. Each is shown
    re-rendered with neutral names (same fragment, same transformation),
    verified again as a candidate."""
    p = corpus.params
    by_kind = {}
    for space, s, files, truth in draws:
        for rec in truth:
            if rec["lane"] != "L-TOK" or not sscalib.eligible(rec, p):
                continue
            a, b = rec["source_lines"]
            if corpus.block_of(rec["source"], a, b) is None:
                continue
            by_kind.setdefault(rec["kind"], []).append((space, s, files, rec))
    for k in by_kind:
        rng.shuffle(by_kind[k])
    hw = NeutralHostWriter(rng)
    tf = NeutralTransformer(rng, hw)
    items, kinds, taken = [], sorted(by_kind), set()
    while len(items) < count and any(by_kind.values()):
        for kind in kinds:
            if len(items) >= count or not by_kind[kind]:
                continue
            space, s, files, rec = by_kind[kind].pop()
            a, b = rec["source_lines"]
            if (rec["source"], a, b) in taken:
                continue
            hosts = {pc["path"]: files[pc["path"]] for pc in rec["pieces"]}
            if not detect(corpus, hosts, rec["pieces"], "L-TOK"):
                continue
            sb = sscalib.SubjectBuilder(rng, hw)
            parts, pieces, lane = _render_plant(corpus, tf, sb, kind, rec["source"], a, b, rec["id"])
            if not detect(corpus, sb.files, pieces, lane):
                continue
            taken.add((rec["source"], a, b))
            items.append(_plant_item(corpus, kind, rec["source"], a, b, parts, lane,
                                     {"draw": f"plant seed space {space}, calibration seed {s}",
                                      "plant_seed": sscalib.plant_seed(s, space), "plant": rec["id"],
                                      "caught_where_planted": True, "verified_candidate": True,
                                      "re_rendered": True}))
    return items


# ---------------------------------------------------------------- exclusion pairs
def _band(span, t):
    return "below-t" if span < t else ("t-to-4t" if span <= 4 * t else "above-4t")


def pair_items(corpus):
    t = corpus.params.t
    items = []
    for pr in PAIRS:
        far = [[x.text for x in code_tokens(pr["far"])]]
        far_fi = E.FileInfo("far.cpp", pr["far"].encode("utf-8"), corpus.params, corpus.hasher, corpus.commons)
        for side, expected in (("zero", "F0"), ("one", "F2 or F3")):
            parts = [x.rstrip("\n") for x in pr[side]]
            spans, type1 = measure_parts(parts, far)
            items.append({
                "origin": "exclusion-pair", "lane": "L-TOK", "parts": parts, "description": None,
                "description_text": pr["description"], "far_text": pr["far"].rstrip("\n"),
                "far_marked": sorted(kgram_lines(corpus, parts, far_fi)), "spans": spans, "type1": type1,
                "key": {"pair": pr["name"], "exclusion": pr["exclusion"], "theme": pr["theme"],
                        "member": "shares only what the exclusion covers" if side == "zero"
                        else "also shares one free choice: " + pr["free"],
                        "expected_class": expected, "band": _band(sum(spans), t),
                        "type1_below_t": max(type1) < t},
            })
    return items


# ---------------------------------------------------------------- rendering
_DROP = (re.compile(r"^\s*#"), re.compile(r"^\s*namespace\b[^;]*\{\s*$"), re.compile(r"^\s*\}\s*//\s*namespace\b"))


def _shown_lines(text):
    """Lines of a region as shown: preprocessor lines and namespace opening
    and closing lines are left out (they carry no behaviour), for every item
    alike."""
    return [ln.rstrip() for ln in text.split("\n") if not any(r.match(ln) for r in _DROP)]


def _numbered(lines, marked=None):
    out = []
    for i, ln in enumerate(lines, 1):
        mark = " * " if marked is not None and i in marked else "   "
        out.append(f"{i:4d}{mark}{ln}")
    return out


def _description(corpus, item):
    if item.get("description_text"):
        return item["description_text"], []
    n = item["description"]
    text = corpus.descriptions[n]
    refs = sorted({int(x) for x in re.findall(r"\bentr(?:y|ies) (\d+)", text) if int(x) != n})
    return text, [(r, corpus.descriptions[r]) for r in refs]


def _far(corpus, item):
    if item.get("far_text") is not None:
        return item["far_text"].split("\n"), set(item["far_marked"])
    rel, a, b = corpus.blocks[item["description"]]
    src = corpus.text(rel).split("\n")
    shown, marked = [], set()
    for ln in range(a, b + 1):
        if any(r.match(src[ln - 1]) for r in _DROP):
            continue
        shown.append(src[ln - 1].rstrip())
        if ln in item["far_marked"]:
            marked.add(len(shown))
    while shown and not shown[-1].strip():
        shown.pop()
    return shown, marked


def render_item(corpus, item, iid, t):
    desc, refs = _description(corpus, item)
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
    out += ["## Description (the quoted text: quote it verbatim for CT-5 and the CT-3 counting rules)", "",
            "> " + desc, ""]
    for r, text in refs:
        out += [f"Entry {r}, referred to above:", "", "> " + text, ""]
    for k, part in enumerate(item["parts"], 1):
        lines = sscalib.dedent(_shown_lines(part))
        while lines and not lines[-1].strip():
            lines.pop()
        while lines and not lines[0].strip():
            lines.pop(0)
        out += [f"## Our side, part {k} of {len(item['parts'])}", "", "```cpp"] + _numbered(lines) + ["```", ""]
    far, marked = _far(corpus, item)
    out += ["## Corpus side (the enclosing function or block; matched lines marked *)", "", "```cpp"]
    out += _numbered(far, marked) + ["```", ""]
    return "\n".join(out)


INSTRUCTIONS = """# Classification package {label}

This package holds {n} items for classification under {spec}. Work from this
package, {spec_doc} and the reference set given to you (R-140 item 3) only.
Do not open the project repository, any other package or any other
material, and do not communicate with any other operator about these items
until every answer has been handed in.

## What each item is

Each file under items/ is one candidate: a region of our code (one part, or
two parts in two different files of ours) and the corpus-side function or
block it matched, with the matched lines marked *. The lane, the span and
the longest type-1 stretch were measured by the tooling (R-137 Rules); do
not judge them again. Each item carries the plain-language description of
the corpus-side function: at this calibration it is the quoted text that
CT-5 and the CT-3 counting rules use (R-137), quoted verbatim.

## What to do

1. Classify every item by the tests of R-137, in the order CT-1 to CT-7,
   applying the CT-3 counting rules (X1 to X3, items 1 to 9) and the Rules
   paragraph (CT-4 before CT-5 and CT-6; the type-1 review; `unsure`).
2. Record, for every item, the evidence that R-138 requires (in the answer
   file, one entry per item, the fields of the template), including every
   counted decision with its kinds, occurrences, our lines and its reason
   from the list of counting rule 7, every excluded feature with its
   exclusion and source in the reference set (edition, section,
   proposition), the unique decision total and the counts by kind, and,
   for CT-5, the mapping to the quoted words and the alternatives
   considered.
3. Where the rules make a classification disputed (an `unsure` answer, a
   type-1 stretch of at least t with F0 or F1, an exclusion of the kind of
   counting rule 9), record the class you would propose and mark the entry
   `disputed`; do not resolve it yourself (R-140).
4. Work through the items in the order of the file names. Hand in the
   completed answer file to the coordinator; keep no other copy.

Items are independent: classify each on its own evidence. Two items may
show the same corpus-side function; that says nothing about either.

## Files

- items/NNN.md: the items, in the order you should take them.
- ANSWERS-TEMPLATE.json: one entry per item, in the same order; fill it in.
"""


def answers_template(order, label, rules):
    entries = []
    for iid in order:
        entries.append({
            "item": iid,
            "tests": {f"CT-{i}": "" for i in range(1, 8)},
            "ct2_source": "",
            "ct3": {"unique_decision_total": None, "by_kind": {k: 0 for k in "abcdefg"},
                    "decisions": [], "excluded": [], "groups": [], "counted_in_doubt": []},
            "ct5": {"quoted_text": "", "mapping": [], "alternatives_considered": [], "order_record": []},
            "exclusion_changed_eligibility": "",
            "class": "",
            "reason_code": "",
            "disputed": False,
            "dispute_grounds": [],
            "reference_set_version": "",
            "operator": "",
            "date": "",
            "blind": True,
            "rules": rules,
        })
    return {"package": label, "rules": rules, "entries": entries}


def _ids(rng, prefix, n):
    nums = rng.sample(range(1000, 10000), n)
    return [f"{prefix}-{x:04d}" for x in nums]


def _package(rendered, order, label, spec, rules, spec_doc):
    files = {}
    for k, iid in enumerate(order, 1):
        files[f"items/{k:03d}.md"] = rendered[iid]
    files["INSTRUCTIONS.md"] = INSTRUCTIONS.format(label=label, n=len(order), spec=spec, spec_doc=spec_doc)
    files["ANSWERS-TEMPLATE.json"] = json.dumps(answers_template(order, label, rules), indent=1) + "\n"
    return files


REGRESSION_NOTE = """
## Rules version

The coordinator tells you which version of the classification tests to
apply: SPEC-906 v0.5, v0.6 or v0.7 (R-139 item 5). Apply that version's
R-137 and R-138 throughout, and write it in the "rules" field at the top of
the answer file and in every entry. Where these instructions name a rule
that the version you apply does not have (for example the counting rules
X1 to X3 before v0.6), leave that step out.
"""


def build(cal_dir, seed=DEFAULT_SEED):
    """Builds everything from the seed. Returns (files {relative path:
    text} of the committed folder, key dict)."""
    corpus = Corpus(cal_dir)
    t = corpus.params.t
    with open(os.path.join(cal_dir, "records", CALIBRATION_IN_FORCE + ".json"), encoding="utf-8") as f:
        record = json.load(f)
    rng_plants = random.Random(f"{SET_ID}:{seed}:plants")
    rng_reg = random.Random(f"{SET_ID}:{seed}:regression")
    rng_ids = random.Random(f"{SET_ID}:{seed}:ids")
    rng_order = random.Random(f"{SET_ID}:{seed}:order")

    controls = control_items(corpus, record)
    draws = earlier_draws(corpus)
    excluded = set()
    for _, _, _, truth in draws:
        for rec in truth:
            if rec["lane"] == "L-TOK":
                excluded.add((rec["source"], rec["source_lines"][0], rec["source_lines"][1]))
    plants = fresh_plants(corpus, rng_plants, excluded)
    pairs = pair_items(corpus)
    blind = controls + plants + pairs
    ids = _ids(rng_ids, "BS1", len(blind))
    by_id = dict(zip(ids, blind))
    order_a = sorted(ids)
    rng_order.shuffle(order_a)
    order_b = sorted(ids)
    rng_order.shuffle(order_b)

    reg_plants = regression_plants(corpus, rng_reg, draws)
    reg_controls = [controls[i] for i in sorted(rng_reg.sample(range(len(controls)), REGRESSION_CONTROLS))]
    reg = reg_plants + reg_controls
    reg_ids = _ids(rng_ids, "RS1", len(reg))
    reg_by_id = dict(zip(reg_ids, reg))
    reg_order = sorted(reg_ids)
    rng_order.shuffle(reg_order)

    rendered = {iid: render_item(corpus, it, iid, t) for iid, it in sorted(by_id.items())}
    rendered.update({iid: render_item(corpus, it, iid, t) for iid, it in sorted(reg_by_id.items())})
    files = {}
    for label, order in (("operator-A", order_a), ("operator-B", order_b)):
        for rel, text in _package(rendered, order, f"{SET_ID} {label}", SPEC, "SPEC-906 v0.7, R-137 and R-138",
                                  "SPEC-906 v0.7").items():
            files[f"{label}/{rel}"] = text
    for rel, text in _package(rendered, reg_order, f"{REGRESSION_ID}", "the rules version named below", "",
                              "the SPEC-906 version named below").items():
        if rel == "INSTRUCTIONS.md":
            text += REGRESSION_NOTE
        files[f"regression/{rel}"] = text

    def key_entry(iid, it):
        e = {"id": iid, "origin": it["origin"], "lane": it["lane"], "parts": len(it["parts"]),
             "span_tokens": sum(it["spans"]), "longest_type1_tokens": max(it["type1"]),
             "type1_at_least_t": max(it["type1"]) >= t, "description": it["description"],
             "item_sha256": hashlib.sha256(rendered[iid].encode("utf-8")).hexdigest()}
        e.update(it["key"])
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
        "builder": "ssblind",
        "builder_version": BUILDER_VERSION,
        "seed": seed,
        "spec": SPEC,
        "t": t,
        "calibration_in_force": CALIBRATION_IN_FORCE,
        "plants_fresh": {"rule": "R-144", "new_seed": seed,
                         "earlier_fragments_excluded": len(excluded),
                         "earlier_draws": [f"space {sp} seed {s}" for sp, s in EARLIER_DRAWS]},
        "items": [key_entry(iid, by_id[iid]) for iid in sorted(by_id)],
        "orders": {"operator-A": order_a, "operator-B": order_b},
        "counts": counts(blind),
        "regression": {
            "set": REGRESSION_ID,
            "items": [key_entry(iid, reg_by_id[iid]) for iid in sorted(reg_by_id)],
            "order": reg_order,
            "counts": counts(reg),
        },
    }
    key_text = json.dumps(key, indent=1, sort_keys=True) + "\n"
    key_sha = hashlib.sha256(key_text.encode("utf-8")).hexdigest()
    files["SEALED.md"] = SEALED.format(set=SET_ID, reg=REGRESSION_ID, seed=seed, sha=key_sha, version=BUILDER_VERSION,
                                       n=len(blind), nreg=len(reg), cal=CALIBRATION_IN_FORCE)
    return files, key, key_text, key_sha


SEALED = """# {set}: sealed key

The answer key of blind set {set} and of regression set {reg} (which item
is which, and the expected classes of the exclusion pairs) is kept outside
this repository, which is public. It is opened only after every item has
been classified and recorded by every operator (SPEC-906 v0.7 R-139 items
1, 4, 5 and 6).

- Key file: {set}-key.json (not committed)
- Key SHA-256: `{sha}`
- Builder: tools/blindset/ssblind.py, version {version}
- Builder seed: {seed}
- Calibration in force: {cal}
- Blind set: {n} items, the same in operator-A/ and operator-B/ (different orders)
- Regression set: {nreg} items, in regression/

The planted copies of the blind set are newly drawn under this seed; no
fragment of an earlier plant draw is used (R-144). Rebuilding from the seed
reproduces every file of this folder except PROVENANCE.json, and the key
with this SHA-256:

    python3 tools/blindset/ssblind.py --seed {seed} --out DIR --key FILE

Each operator receives only the copy of one package folder (operator-A/,
operator-B/ or regression/), never this file, the seed, the builder or the
key.
"""


def write(files, out_dir):
    for rel, text in sorted(files.items()):
        path = os.path.join(out_dir, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--cal", default=os.path.join(ROOT, "tests", "tools", "simscan", "calibration"))
    ap.add_argument("--seed", type=int, default=DEFAULT_SEED)
    ap.add_argument("--out", required=True, help="folder receiving the packages and SEALED.md")
    ap.add_argument("--key", required=True, help="file receiving the answer key (outside the repository)")
    a = ap.parse_args(argv)
    files, _, key_text, key_sha = build(a.cal, a.seed)
    write(files, a.out)
    os.makedirs(os.path.dirname(os.path.abspath(a.key)), exist_ok=True)
    with open(a.key, "w", encoding="utf-8", newline="\n") as f:
        f.write(key_text)
    print(f"{len(files)} files written to {a.out}; key SHA-256 {key_sha}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
