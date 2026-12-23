"""A scan run (SPEC-906 sections 5.9 to 5.15, procedure 7.3): the subject
snapshot, the calibration in force, index integrity and corpus self-recall
(R-127), the canary (R-106), the lanes, coverage and the run status (R-97).

The result is a VE-internal candidates record: it names corpus files and so
never leaves the VE (R-79, R-80); the report is built from it by ssreport.
"""
import copy
import datetime
import hashlib
import io
import os
import random
import tarfile
import zipfile

import ssengine as E
import sstok

CANARY_ITEM = "canary"


# ---------------------------------------------------------------- subject (R-55)
def in_scope(rel):
    """R-55: every tracked file except the copies in specs/approved/ and the
    provenance files other than the stored prompts."""
    if rel.startswith(".git/") or "/.git/" in rel:
        return False
    if rel.startswith("specs/approved/"):
        return False
    if rel.startswith("provenance/") and not rel.startswith("provenance/prompts/"):
        return False
    if rel.rsplit("/", 1)[-1] == "PROVENANCE.json":
        return False
    return True


class Subject:
    """The subject snapshot: {relative path: bytes} and its SHA-256."""

    def __init__(self, files, snapshot_sha256):
        self.files = {p: d for p, d in files.items() if in_scope(p)}
        self.snapshot_sha256 = snapshot_sha256

    @classmethod
    def from_path(cls, path):
        if os.path.isdir(path):
            files = {}
            for rel in E.walk_files(path):
                with open(os.path.join(path, rel), "rb") as f:
                    files[rel] = f.read()
            h = hashlib.sha256()
            for rel in sorted(files):
                h.update(rel.encode() + b"\0" + hashlib.sha256(files[rel]).digest())
            # [confirm] R-61 item 3: a directory stands in for the archive; its
            # digest is over the sorted (path, file SHA-256) list.
            return cls(files, h.hexdigest())
        with open(path, "rb") as f:
            raw = f.read()
        files = {}
        if zipfile.is_zipfile(path):
            with zipfile.ZipFile(io.BytesIO(raw)) as z:
                for info in z.infolist():
                    if not info.is_dir():
                        files[_strip_prefix(info.filename)] = z.read(info)
        else:
            with tarfile.open(fileobj=io.BytesIO(raw)) as t:
                for m in t.getmembers():
                    if m.isfile():
                        files[_strip_prefix(m.name)] = t.extractfile(m).read()
        return cls(files, hashlib.sha256(raw).hexdigest())

    def line_counts(self):
        out = {}
        for p, d in self.files.items():
            text, _ = E.decode_text(d)
            out[p] = (text.count("\n") + (0 if text.endswith("\n") or not text else 1)) if text is not None else 0
        return out


def _strip_prefix(name):
    name = name.lstrip("./")
    return name


# ---------------------------------------------------------------- calibration in force (R-109)
def calibration_problems(cal, params, filter_digest, run_date):
    """Returns the reasons why the calibration record 'cal' does not cover a
    run with these settings (empty when it does)."""
    if not cal:
        return ["no calibration record"]
    out = []
    if cal.get("result") != "pass":
        out.append("calibration did not pass")
    if cal.get("tool_sha256") != E.tool_sha256():
        out.append("scanner version differs from the calibrated one")
    if cal.get("parameters") != params.as_dict():
        out.append("parameters differ from the calibrated ones")
    if cal.get("filter_digest") != filter_digest:
        out.append("commons filter differs from the calibrated one")
    try:
        d = datetime.date.fromisoformat(cal.get("date", ""))
        if (run_date - d).days > 365:
            out.append("calibration older than 12 months")
    except ValueError:
        out.append("calibration date unreadable")
    return out


# ---------------------------------------------------------------- index integrity and self-recall (R-127)
def index_check(ix, recorded):
    """R-127 item 1: per-item fingerprint counts and digests equal those
    recorded when the corpus version was indexed; every group non-empty."""
    now = ix.item_digests()
    if set(now) != set(recorded):
        return False
    for it, rec in recorded.items():
        if now[it] != rec:
            return False
    groups = {}
    for it, info in ix.items.items():
        groups[info["group"]] = groups.get(info["group"], 0) + now[it]["fingerprints"]
    return bool(groups) and all(v > 0 for v in groups.values())


def transformed_fragment(text, path, rng, kind):
    """A type-1 (layout: indentation and trailing spaces changed) or type-2
    (identifiers renamed consistently, numbers changed) version of 'text'
    (R-103 items 1 and 2), made in place so the language is unaffected."""
    if kind == "type-1":
        unit = rng.choice(["\t", "  ", "   ", "      "])
        out = []
        for ln in text.split("\n"):
            body = ln.lstrip()
            depth = (len(ln) - len(body) + 3) // 4
            out.append(unit * depth + body + " " * rng.randint(0, 2) if body else "")
        return "\n".join(out)
    names = {}

    def fn(t):
        if t.norm == sstok.ID:
            if t.text not in names:
                names[t.text] = "zq" + "".join(rng.choice("bcdfghjklmnprstvwz") + rng.choice("aeiou")
                                               for _ in range(3)) + str(len(names))
                if t.text.startswith("$"):  # keep "$" so the new name cannot fuse with its neighbour
                    names[t.text] = "$" + names[t.text]
            return names[t.text]
        if t.norm == sstok.NUM:
            return str(rng.randint(2, 999))
        return None
    return sstok.rewrite_tokens(text, path, fn)


def self_recall(scanner, seed, sample=20):
    """R-127 item 2: fragments of at least 2t tokens from corpus files chosen
    at random, each transformed by a type-1 or type-2 change, must all be
    found in the right corpus item. Returns (found, sampled)."""
    ix, p = scanner.ix, scanner.p
    rng = random.Random(seed)
    # R-127 asks for fragments of at least 2t tokens; they must also reach
    # R_min, or a correct index could not report them as a region (R-72).
    frag_len = max(2 * p.t, p.r_min)
    fids = [i for i, f in enumerate(ix.files) if f["item"] != CANARY_ITEM]
    rng.shuffle(fids)
    eligible = []
    for fid in fids:
        fi = E.FileInfo(ix.files[fid]["path"], ix.read(fid), p, scanner.hasher, scanner.commons)
        if fi.lx is None or fi.lx.lang in ("text", "markdown"):
            continue
        starts = _clean_starts(fi, frag_len)
        if starts:
            eligible.append((fid, fi, starts))
        if len(eligible) >= sample:
            break
    if not eligible:
        return 0, 0
    found = 0
    # [confirm] R-127: with fewer than 'sample' eligible files, fragments are
    # drawn from the eligible files in turn until 'sample' fragments are tested.
    for n in range(sample):
        fid, fi, starts = eligible[n % len(eligible)]
        s = rng.choice(starts)
        toks = fi.lx.tokens
        first, last = toks[s].line, toks[s + frag_len - 1].line
        lines = fi.text.split("\n")[first - 1:last]
        kind = "type-1" if n % 2 == 0 else "type-2"
        name = "self-recall/" + fi.path.rsplit("/", 1)[-1]
        text = transformed_fragment("\n".join(lines), name, rng, kind)
        probe = E.FileInfo(name, text.encode("utf-8"), p, scanner.hasher, scanner.commons)
        if probe.lx is None:
            continue
        item = ix.files[fid]["item"]
        if any(ix.files[f]["item"] == item for c in scanner.lane_tok(probe) for f in c.fids):
            found += 1
    return found, sample


def _clean_starts(fi, length):
    """Token positions where a window of 'length' tokens holds no
    preprocessor token and every k-gram passes the commons filter."""
    toks = fi.lx.tokens
    n = len(toks)
    if n < length:
        return []
    multi = set(fi.lx.opaque)
    bad = [t.line in multi or "\n" in t.text for t in toks]
    okk = fi.kg_ok
    k = len(toks) - len(okk) + 1
    out = []
    for s in range(0, n - length + 1, max(1, length // 4)):
        if any(bad[s:s + length]):
            continue
        if all(okk[s:s + length - k + 1]):
            out.append(s)
    return out


# ---------------------------------------------------------------- canary (R-106)
class _Overlay:
    """A copy-on-write view of one index table: the canary's twin is added
    to the copy, never to the index itself."""

    def __init__(self, base):
        self.base, self.extra = base, {}

    def get(self, key, default=()):
        a, b = self.base.get(key), self.extra.get(key)
        if a is None and b is None:
            return default
        return list(a or ()) + list(b or ())

    def setdefault(self, key, value):
        return self.extra.setdefault(key, value)


def index_copy_with_twin(ix, twin_path, twin_data, hasher, commons):
    cix = copy.copy(ix)
    cix.files = list(ix.files)
    cix.items = dict(ix.items)
    cix.items[CANARY_ITEM] = {"group": "canary", "project": "canary", "version": "0"}
    for name in ("tok", "txt", "txt_whole", "hfile", "hline", "ids"):
        setattr(cix, name, _Overlay(getattr(ix, name)))
    cix.overrides = dict(ix.overrides)
    fid = cix.add_file(CANARY_ITEM, twin_path, twin_data, ix.params, hasher, commons)
    cix.overrides[fid] = twin_data
    return cix, fid


def insert_canary(subject, pool_dir, seed):
    """Chooses a canary fragment and a path and line of the subject, and
    returns (files copy, target path, first line, line count, twin path,
    fragment bytes), or None if nothing can be inserted."""
    rng = random.Random(seed)
    pool = {}
    for rel in E.walk_files(pool_dir):
        lang = sstok.language_of(rel)
        with open(os.path.join(pool_dir, rel), "rb") as f:
            pool.setdefault(lang, []).append((rel, f.read()))
    targets = []
    for path in sorted(subject.files):
        lang = sstok.language_of(path)
        if lang in pool:
            text, _ = E.decode_text(subject.files[path])
            if text is not None and len(subject.files[path]) <= E.MAX_TEXT_BYTES:
                targets.append((path, lang, text))
    if not targets:
        return None
    path, lang, text = rng.choice(targets)
    rel, frag = rng.choice(pool[lang])
    lx = sstok.lex(path, text)
    lines = text.split("\n")
    trailing = text.endswith("\n")
    if trailing:
        lines = lines[:-1]
    safe = [ln for ln in range(1, len(lines) + 2)
            if ln not in lx.opaque and not (ln >= 2 and lines[ln - 2].rstrip().endswith("\\"))]
    at = rng.choice(safe)
    frag_text = frag.decode("utf-8")
    frag_lines = frag_text.rstrip("\n").split("\n")
    new_lines = lines[:at - 1] + frag_lines + lines[at - 1:]
    new_text = "\n".join(new_lines) + ("\n" if trailing or at > len(lines) else "")
    files = dict(subject.files)
    files[path] = new_text.encode("utf-8")
    twin_path = f"canary/{rel}"
    return files, path, at, len(frag_lines), twin_path, frag_text.encode("utf-8")


def canary_detected(cands, path, at, count, twin_fid):
    """True when L-TOK and L-HASH each report the canary at its exact
    location: at least 80 % of its lines, nothing outside them."""
    last = at + count - 1
    need = {"L-TOK", "L-HASH"}
    for c in cands:
        if c.path != path or twin_fid not in c.fids or c.lane not in need:
            continue
        overlap = min(c.last, last) - max(c.first, at) + 1
        if c.first >= at and c.last <= last and overlap >= 0.8 * count:
            need.discard(c.lane)
    return not need


# ---------------------------------------------------------------- the run
class RunResult:
    def __init__(self):
        self.candidates = []
        self.coverage = {lane: {"files_examined": 0, "files_skipped": []} for lane in E.LANES}
        self.canary = "missed"
        self.index_check = "fail"
        self.self_recall = {"found": 0, "sampled": 0}
        self.errors = []
        self.calibration = None


def run_scan(ix, hasher, commons, subject, recorded_digests, canary_pool=None, canary_seed=0,
             self_recall_seed=0, calibration=None, run_date=None, accepted_skips=(), check_calibration=True,
             insert_twin=True):
    """Runs every lane over the subject (procedure 7.3 steps 2 to 4)."""
    rr = RunResult()
    run_date = run_date or datetime.datetime.now(datetime.timezone.utc).date()
    if check_calibration:
        problems = calibration_problems(calibration, ix.params, commons.digest(), run_date)
        rr.errors.extend(f"calibration: {p}" for p in problems)
    rr.calibration = calibration
    # R-143: a filter version with an R-76 (c) entry of t or more tokens is not used.
    rr.errors.extend(f"commons filter: {p}" for p in commons.r143_problems(ix.params.t))
    # R-127: index integrity and self-recall on the real index, before candidates.
    rr.index_check = "pass" if index_check(ix, recorded_digests) else "fail"
    if rr.index_check == "fail":
        rr.errors.append("index integrity check failed")
    real = E.Scanner(ix, hasher, commons)
    found, sampled = self_recall(real, self_recall_seed)
    rr.self_recall = {"found": found, "sampled": sampled}
    if sampled < 1 or found != sampled:
        rr.errors.append("corpus self-recall failed")
    # R-106: the canary, in copies of the subject file and of the index. The
    # copy of the target file is scanned against the copy of the index only
    # to check the canary; findings come from the unmodified subject, so the
    # canary can neither hide nor shift a real finding.
    if canary_pool:
        ins = insert_canary(subject, canary_pool, canary_seed)
        if ins:
            files, tpath, at, count, twin_path, twin = ins
            if insert_twin:
                cix, twin_fid = index_copy_with_twin(ix, twin_path, twin, hasher, commons)
                found_c, _, _ = E.Scanner(cix, hasher, commons).scan_file(tpath, files[tpath])
                if canary_detected(found_c, tpath, at, count, twin_fid):
                    rr.canary = "detected"
    cands = []
    scanned = {}
    for path in sorted(subject.files):
        found_c, skips, fi = real.scan_file(path, subject.files[path])
        cands.extend(found_c)
        if fi.lx is not None:
            scanned[path] = fi
        for lane, reason in skips.items():
            if reason is None:
                rr.coverage[lane]["files_examined"] += 1
            else:
                rr.coverage[lane]["files_skipped"].append({"path": path, "reason": reason})
    # R-103 item 3, R-141 (T-M01-04j): copied code split across our files,
    # joined on the corpus side; adds candidates only.
    cands.extend(real.lane_tok_split(scanned, cands))
    cands = E.merge_candidates(cands)
    # R-137 Rules, R-138: span and longest type-1 stretch of every candidate.
    infos = {}
    for c in cands:
        if c.path not in infos:
            infos[c.path] = E.FileInfo(c.path, subject.files[c.path], real.p, hasher, commons)
        real.measure(c, infos[c.path])
    if rr.canary == "missed":
        rr.errors.append("canary missed")
    # R-69: a required lane skipped for an in-scope file (other than a binary
    # file, which by R-55 goes to L-HASH only) makes the run 'not run' unless
    # the owner accepted that skip for this gate.
    accepted = {(a["path"], a["reason"]) for a in accepted_skips}
    for lane in E.REQUIRED_LANES:
        for s in rr.coverage[lane]["files_skipped"]:
            if s["reason"] != "binary" and (s["path"], s["reason"]) not in accepted:
                rr.errors.append(f"{lane} skipped a file ({s['reason']})")
    rr.candidates = cands
    return rr


def candidates_record(rr, ix):
    """The VE-internal candidates record (stays in the VE, R-79): corpus
    paths are listed for the operator's triage only."""
    out = []
    for n, c in enumerate(sorted(rr.candidates, key=lambda c: c.key()), 1):
        files = [ix.files[f] for f in sorted(c.fids)]
        vendored = all(f["vendored"] for f in files)
        out.append({
            "id": f"C-{n:04d}", "lane": c.lane, "path": c.path, "lines": [c.first, c.last],
            "size": c.size, "size_unit": c.unit, "similarity_pct": max(0, min(100, int(c.similarity))),
            "rule": c.rule, "groups": sorted({f["group"] for f in files}),
            # R-137 Rules, R-138: measured by the tooling, never judged by the operator
            "span_tokens": c.span, "longest_type1_tokens": c.type1,
            "type1_at_least_t": c.type1 is not None and c.type1 >= ix.params.t,
            "corpus_files": [{"item": f["item"], "path": f["path"], "vendored": f["vendored"]} for f in files],
            # R-57, R-84: a match only inside labelled vendored sub-trees is proposed F1.
            "proposed_class": "F1" if vendored else "none",
            "proposed_reason": "registered-dependency" if vendored else "under-review",
        })
    return out
