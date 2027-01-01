"""The CI provenance checks PV-01 to PV-18 (SPEC-906 section 5.8, Table 3).

Each check fills a Result; the runner turns missing inputs and unexpected
failures into 'error' (fail closed, SPEC-906-R-49). There is no switch that
disables a check (R-51).

Pre-baseline state: until provenance/specs.json records a baseline_commit
(SPEC-906-R-24), a check whose coordinator-written input (R-17) does not
exist yet is reported 'skipped' with the missing file named; every check
whose inputs exist runs in full. After the baseline a missing input is
'error'. [confirm] SPEC-906-R-24/R-49: this reading of "the first commit at
which PV-01 to PV-18 are enforced".
"""
import json
import os
import platform
import re
import shutil
import socket
import subprocess
import tempfile
import time

import pv_repo as R
from pv_repo import InputMissing, GitError
import pv_schema

TIERS = ("pr", "nightly", "milestone", "release")

# Table 3: ID -> (title, requirement IDs, tiers at which it runs)
CHECKS = {
    "PV-01": ("Coverage", ["SPEC-906-R-01", "SPEC-906-R-02", "SPEC-906-R-04"], TIERS),
    "PV-02": ("Well-formed", ["SPEC-906-R-05", "SPEC-906-R-15", "SPEC-906-R-18"], TIERS),
    "PV-03": ("Approved copies", ["SPEC-906-R-17", "SPEC-906-R-28", "SPEC-906-R-29", "SPEC-906-R-30",
                                  "SPEC-906-R-31", "SPEC-906-R-134"], TIERS),
    "PV-04": ("Spec citations", ["SPEC-906-R-06", "SPEC-906-R-07", "SPEC-906-R-32", "SPEC-906-R-33"], TIERS),
    "PV-05": ("Sessions and classes", ["SPEC-906-R-08", "SPEC-906-R-14", "SPEC-906-R-20", "SPEC-906-R-21",
                                       "SPEC-906-R-22", "SPEC-906-R-23", "SPEC-906-R-26", "SPEC-906-R-27",
                                       "SPEC-906-R-89", "SPEC-906-R-126", "SPEC-906-R-131"], TIERS),
    "PV-06": ("Commit attribution", ["SPEC-906-R-24", "SPEC-906-R-25", "SPEC-906-R-130"], TIERS),
    "PV-07": ("Dependencies", ["SPEC-906-R-09", "SPEC-906-R-35", "SPEC-906-R-36", "SPEC-906-R-37",
                               "SPEC-906-R-38"], TIERS),
    "PV-08": ("Generated assets", ["SPEC-906-R-42", "SPEC-906-R-43", "SPEC-906-R-44"], TIERS),
    "PV-09": ("Corpus and goldens", ["SPEC-906-R-45", "SPEC-906-R-46"], TIERS),
    "PV-10": ("Tests", ["SPEC-906-R-11"], TIERS),
    "PV-11": ("Foreign licence and copyright text; deny-listed URLs", ["SPEC-906-R-12", "SPEC-906-R-41",
                                                                     "SPEC-906-R-60"], TIERS),
    "PV-12": ("Notices", ["SPEC-906-R-39"], ("release",)),
    "PV-13": ("No claims", ["SPEC-906-R-13"], TIERS),
    "PV-14": ("Report current", ["SPEC-906-R-19"], TIERS),
    "PV-15": ("Bill of materials", ["SPEC-906-R-40"], ("release",)),
    "PV-16": ("Scan status", ["SPEC-906-R-97"], ("milestone", "release")),
    "PV-17": ("Prompt content", ["SPEC-906-R-125"], TIERS),
    "PV-18": ("Hand-backs", ["SPEC-906-R-128", "SPEC-906-R-129"], TIERS),
}

AUTHOR_ROLES = ("author", "reviser", "rewriter")
CODE_KINDS = ("module", "test", "tool", "data", "generated")


class Finding:
    def __init__(self, check, severity, path, unit, rule, message, fix=""):
        self.check, self.severity, self.path, self.unit = check, severity, path, unit
        self.rule, self.message, self.fix = rule, message, fix

    def text(self):
        where = self.path or "(repository)"
        if self.unit:
            where += f" (unit {self.unit})"
        s = f"{self.check} {self.rule}: {where}: {self.message}"
        if self.fix:
            s += f" Fix: {self.fix}"
        return s

    def as_dict(self):
        return {"severity": self.severity, "path": self.path, "unit": self.unit, "rule": self.rule,
                "message": self.message, "fix": self.fix}


class Result:
    def __init__(self, check):
        self.check = check
        self.status = None
        self.reason = ""
        self.findings = []
        self.not_run_parts = []
        self.cases = 0
        self.duration = 0.0

    def _add(self, severity, path, unit, rule, message, fix):
        self.findings.append(Finding(self.check, severity, path, unit, rule, message, fix))

    def fail(self, path, unit, rule, message, fix=""):
        self._add("fail", path, unit, rule, message, fix)

    def warn(self, path, unit, rule, message, fix=""):
        self._add("warning", path, unit, rule, message, fix)

    def pending(self, path, unit, rule, message, fix=""):
        self._add("pending", path, unit, rule, message, fix)

    def part_not_run(self, text):
        self.not_run_parts.append(text)

    def failures(self):
        return [f for f in self.findings if f.severity == "fail"]


class Context:
    def __init__(self, root, tier="pr", sbom=None, shipped_dir=None):
        if tier not in TIERS:
            raise ValueError(f"unknown tier {tier}")
        self.repo = R.Repo(root)
        self.tier = tier
        self.sbom = sbom
        self.shipped_dir = shipped_dir
        self.pre_baseline = self.baseline() is None
        self._ledger = None
        self._tree_copy = None

    def baseline(self):
        try:
            return self.repo.baseline()
        except ValueError:
            return None

    def need_history(self):
        if not self.repo.has_git():
            raise GitError("git history is unavailable (not a git checkout)")
        if self.repo.is_shallow():
            raise GitError("git history is incomplete (shallow clone); check out with full history")

    def ledger(self):
        if self._ledger is None:
            self._ledger = self.repo.ledger()
        return self._ledger

    def json_list(self, path, key, required=True):
        data = self.repo.load_json(path, required=required)
        if data is None:
            return None
        return [e for e in data.get(key, []) if isinstance(e, dict)]

    def tree_copy(self):
        """A temporary copy of the tracked files (working-tree contents)."""
        if self._tree_copy is None:
            tmp = tempfile.mkdtemp(prefix="jn-prov-")
            for path in self.repo.tracked:
                src = os.path.join(self.repo.root, path)
                if not os.path.isfile(src):
                    continue
                dst = os.path.join(tmp, path)
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copy2(src, dst)
            self._tree_copy = tmp
        return self._tree_copy

    def cleanup(self):
        if self._tree_copy:
            shutil.rmtree(self._tree_copy, ignore_errors=True)
            self._tree_copy = None


def _read(path):
    with open(path, "rb") as f:
        return f.read()


def unit_kind_of(ctx, path):
    rec = ctx.repo.owner(path)
    if rec is not None:
        return rec.kind, rec
    # Pre-baseline files outside every unit were written by the coordinator,
    # which writes process files only (CLEANROOM.md section 3).
    return "process", None


def expand_commits(repo, entries):
    out = set()
    for c in entries:
        m = re.match(r"^([0-9a-f]{40})\.\.([0-9a-f]{40}) \((\d+)\)$", c)
        if m:
            out.add(m.group(1))
            out.update(repo.rev_list(f"{m.group(1)}..{m.group(2)}"))
        else:
            out.add(c)
    return out


def deny_prefixes(ctx, res, required_after_baseline=True):
    data = ctx.repo.load_json(R.DENY_LIST_JSON, required=False)
    if data is None:
        if ctx.pre_baseline or not required_after_baseline:
            res.part_not_run(f"deny-listed URLs: {R.DENY_LIST_JSON} is not present yet (coordinator, R-60)")
            return None
        raise InputMissing(R.DENY_LIST_JSON)
    return [p.lower().rstrip("/") for p in data.get("prefixes", [])]


URL_RE = re.compile(r"https?://([^\s\"'<>)\]`]+)", re.I)


def denied_url(url_body, prefixes):
    u = url_body.lower()
    if u.startswith("www."):
        u = u[4:]
    for p in prefixes:
        q = p[4:] if p.startswith("www.") else p
        if u == q or u.startswith(q + "/") or u.startswith(q + "?") or u.startswith(q + "#") \
                or (q.endswith("/") and u.startswith(q)):
            return p
    return None


# ---------------------------------------------------------------- PV-01
def pv01(ctx, res):
    repo = ctx.repo
    marks = None
    if ctx.pre_baseline and repo.has_git():
        ctx.need_history()
        marks = repo.file_session_marks()
    for path in repo.tracked:
        res.cases += 1
        claims = repo.owners(path)
        if not claims:
            if marks is not None and not marks.get(path, False):
                res.pending(path, "", "SPEC-906-R-01",
                            "are in no unit; they were committed before the baseline by commits without a "
                            "Jubelle-Session trailer (coordinator), so the coordinator's baseline entry or a "
                            "process record covers them (R-24, C-906-08).",
                            "the coordinator adds records of kind process for them before the baseline.")
            else:
                res.fail(path, "", "SPEC-906-R-01", "is not covered by any PROVENANCE.json.",
                         "add it to the scope or 'files' of the unit it belongs to, or create a unit.")
            continue
        best = max(s for s, _ in claims)
        top = [r for s, r in claims if s == best]
        if len(top) > 1:
            res.fail(path, ", ".join(r.unit for r in top), "SPEC-906-R-02",
                     f"is claimed by {len(top)} units of equal specificity ("
                     + ", ".join(f"{r.unit} in {r.path}" for r in top) + ").",
                     "list it explicitly in exactly one record's 'files', or narrow a scope.")
    for rec in repo.records:
        for f in rec.files:
            if f not in repo.tracked_set:
                res.fail(rec.path, rec.unit, "SPEC-906-R-02",
                         f"'files' lists {f}, which is not a tracked file.",
                         "remove the entry or add the file.")


# ---------------------------------------------------------------- PV-02
def provenance_json_files(repo):
    out = []
    for path in repo.tracked:
        base = os.path.basename(path)
        if base == R.RECORD_NAME:
            out.append((path, "unit-record"))
    fixed = {R.SPECS_JSON: "specs", R.SESSIONS_JSON: "sessions", R.LICENCES_JSON: "licences",
             R.TAINT_JSON: "taint", R.CORRECTIONS_JSON: "corrections", R.DENY_LIST_JSON: "deny-list"}
    for path, name in fixed.items():
        if path in repo.tracked_set:
            out.append((path, name))
    for path in repo.list_dir_files(R.HANDBACKS_DIR):
        if path.endswith(".json"):
            out.append((path, "handback"))
    for path in repo.list_dir_files(R.SCAN_DIR):
        if path.endswith(".json"):
            out.append((path, "scan-findings" if path == R.SCAN_DIR + "/findings.json" else "scan-record"))
    return out


def pv02(ctx, res):
    repo = ctx.repo
    for path, schema_name in provenance_json_files(repo):
        res.cases += 1
        schema = repo.schema(schema_name)
        raw = repo.read_bytes(path)
        if raw.startswith(b"\xef\xbb\xbf"):
            res.fail(path, "", "SPEC-906-R-15", "starts with a byte-order mark.", "save as UTF-8 without BOM.")
            continue
        if b"\r" in raw:
            res.fail(path, "", "SPEC-906-R-15", "has CR characters (line endings must be LF).",
                     "convert line endings to LF.")
            continue
        try:
            data = json.loads(raw.decode("utf-8"))
        except UnicodeDecodeError:
            res.fail(path, "", "SPEC-906-R-15", "is not valid UTF-8.", "re-encode the file as UTF-8.")
            continue
        except ValueError as e:
            res.fail(path, "", "SPEC-906-R-15", f"is not valid JSON ({e}).", "fix the JSON syntax.")
            continue
        items = data if isinstance(data, list) else [data]
        bad_major = False
        for item in items:
            ver = item.get("schema") if isinstance(item, dict) else None
            if isinstance(ver, str) and re.match(r"^\d+\.\d+$", ver) and int(ver.split(".")[0]) != R.KNOWN_SCHEMA_MAJOR:
                res.fail(path, item.get("unit", ""), "SPEC-906-R-18",
                         f"has schema version {ver}; this checker knows major version {R.KNOWN_SCHEMA_MAJOR} only.",
                         "update the checker (with a migration) before using a new major version.")
                bad_major = True
        if bad_major:
            continue
        errors = pv_schema.validate(data, schema)
        for e in errors:
            res.fail(path, "", "SPEC-906-R-05" if schema_name == "unit-record" else "SPEC-906-R-18",
                     f"does not validate against {schema_name}.schema.json: {e}.",
                     "correct the field as the schema requires.")
        if errors:
            continue
        if pv_schema.canonical_text(data, schema).encode("utf-8") != raw:
            res.fail(path, "", "SPEC-906-R-15", "is not in canonical layout.",
                     f"run: python3 tools/provenance/provenance.py format --write {path}")
    seen = {}
    for rec in repo.records:
        if rec.unit in seen:
            res.fail(rec.path, rec.unit, "SPEC-906-R-03",
                     f"unit ID {rec.unit} is also used by {seen[rec.unit]}.", "give each unit its own stable ID.")
        else:
            seen[rec.unit] = rec.path
    for path, err in repo.record_errors:
        if not any(f.path == path for f in res.findings):
            res.fail(path, "", "SPEC-906-R-15", f"cannot be read as a record: {err}.", "fix the JSON.")


# ---------------------------------------------------------------- PV-03
def pv03(ctx, res):
    repo = ctx.repo
    source, pins = repo.pins()
    from_specs = source == R.SPECS_JSON
    allowed = R.ALLOWED_PIN_STATUS + (("Superseded",) if from_specs else ())
    marks = None
    for path in repo.tracked:
        if not path.startswith(R.APPROVED_DIR + "/") or not repo.exists(path):
            continue
        res.cases += 1
        h = repo.sha256(path)
        mine = [p for p in pins if p.get("file") == path]
        if not mine:
            if ctx.pre_baseline and repo.has_git() and not re.search(r"SPEC-\d{3}", os.path.basename(path)):
                if marks is None:
                    ctx.need_history()
                    marks = repo.file_session_marks()
                if not marks.get(path, False):
                    res.pending(path, "", "SPEC-906-R-30",
                                "are not specification copies and have no pin; they were committed before the "
                                "baseline by the coordinator.", "the coordinator removes or records them before the baseline.")
                    continue
            res.fail(path, "", "SPEC-906-R-30", f"has no pin in {source}.",
                     "the coordinator records its pin (ID, version, SHA-256, status).")
        elif not any(p.get("sha256") == h for p in mine):
            res.fail(path, "", "SPEC-906-R-30",
                     f"bytes differ from the pin: file SHA-256 {h}, pinned "
                     + ", ".join(str(p.get("sha256")) for p in mine) + ".",
                     "the coordinator re-copies the file from its recorded source (never edits the pin to match).")
    by_key = {}
    for p in pins:
        label = f"{p.get('id')} {p.get('version')}"
        if not p.get("id") or not p.get("version") or not p.get("sha256"):
            res.fail(source, "", "SPEC-906-R-28", f"pin for {p.get('file')} lacks its ID, version or SHA-256.",
                     "complete the pin.")
            continue
        by_key.setdefault((p["id"], p["version"]), set()).add(p["sha256"])
        if p.get("status") not in allowed:
            res.fail(source, "", "SPEC-906-R-30", f"pin {label} has status {p.get('status')!r}; allowed: "
                     + ", ".join(allowed) + ".", "pin only Reviewed (agent) or Approved (owner) copies.")
        if from_specs:
            commit = p.get("copied_in")
            if repo.has_git():
                ctx.need_history()
                data = repo.file_at(commit, p.get("file", "")) if commit and repo.commit_exists(commit) else None
                if data is None:
                    res.fail(source, "", "SPEC-906-R-31",
                             f"pin {label}: {p.get('file')} is missing at its copied_in commit {commit}.",
                             "correct copied_in to the commit that added this copy.")
                elif R.sha256_bytes(data) != p["sha256"]:
                    res.fail(source, "", "SPEC-906-R-31",
                             f"pin {label}: {p.get('file')} at {commit} has SHA-256 {R.sha256_bytes(data)}, "
                             f"pinned {p['sha256']}.", "correct the pin's copied_in or sha256 by a correction entry.")
            else:
                raise GitError("pins cannot be verified from history without git")
            rv = p.get("reviewed_version") or {}
            rver = rv.get("version") if isinstance(rv, dict) else None
            if rver and R.version_key(p["version"]) > R.version_key(rver):
                msg = (f"pin {label} is later than its last reviewed version {rver} (revisions since: "
                       f"{len(rv.get('revisions_since', []))}).")
                if ctx.tier in ("milestone", "release"):
                    # [confirm] SPEC-906-R-134 / Q-906-14: the owner's decision that
                    # consistency revisions keep the status is not yet recorded anywhere.
                    res.fail(source, "", "SPEC-906-R-134", msg, "have a review cover the pinned version.")
                else:
                    res.warn(source, "", "SPEC-906-R-134", msg, "have a review cover the pinned version.")
        elif not repo.exists(p.get("file", "")):
            res.fail(source, "", "SPEC-906-R-30", f"pin {label}: {p.get('file')} does not exist.",
                     "restore the copy or remove the row.")
    for (sid, ver), hashes in sorted(by_key.items()):
        if len(hashes) > 1:
            res.fail(source, "", "SPEC-906-R-30", f"two pins claim {sid} {ver} with different SHA-256 values.",
                     "keep one pin per ID and version.")
    if from_specs:
        if repo.exists(R.PROVENANCE_MD):
            have = {(p["id"], p["version"], p["sha256"]) for p in pins if p.get("id")}
            for md in R.parse_provenance_md(repo.read_text(R.PROVENANCE_MD)):
                if (md["id"], md["version"], md["sha256"]) not in have:
                    res.fail(R.PROVENANCE_MD, "", "SPEC-906-R-17",
                             f"lists {md['file']} as {md['id']} {md['version']} SHA-256 {md['sha256']}, "
                             f"which is not a pin in {R.SPECS_JSON}.", "make PROVENANCE.md and specs.json agree.")
    else:
        res.part_not_run(f"R-31 verification from history and R-134 reviewed versions: pins are read from "
                         f"{R.PROVENANCE_MD} until {R.SPECS_JSON} exists (C-906-05)")


# ---------------------------------------------------------------- PV-04
REQ_START = re.compile(r"^\s*(?:[-*]\s+)?\*\*((?:SPEC-\d{3})-(?:R|INV|RINV)-[A-Za-z0-9]+)\b")


def requirement_blocks(text):
    blocks, cur, buf = {}, None, []
    for line in text.splitlines():
        m = REQ_START.match(line)
        if m or line.startswith("#"):
            if cur:
                blocks[cur] = "\n".join(buf).strip()
            cur, buf = (m.group(1), [line]) if m else (None, [])
        elif cur:
            buf.append(line)
    if cur:
        blocks[cur] = "\n".join(buf).strip()
    return blocks


def requirement_diff(old_text, new_text):
    a, b = requirement_blocks(old_text), requirement_blocks(new_text)
    added = sorted(set(b) - set(a))
    removed = sorted(set(a) - set(b))
    changed = sorted(k for k in set(a) & set(b) if a[k] != b[k])
    return added, removed, changed


def pv04(ctx, res):
    repo = ctx.repo
    source, pins = repo.pins()
    newest = {}
    for p in pins:
        if p.get("id") and p.get("version"):
            if p["id"] not in newest or R.version_key(p["version"]) > R.version_key(newest[p["id"]]["version"]):
                newest[p["id"]] = p
    text_cache = {}
    for rec in repo.records:
        cites = rec.data.get("implements") or []
        if rec.kind in R.SPEC_KINDS and not cites:
            res.fail(rec.path, rec.unit, "SPEC-906-R-06", f"a record of kind {rec.kind} has no spec pin.",
                     "add 'implements' with the pins and requirement IDs the unit implements.")
        for cite in cites:
            if not isinstance(cite, dict):
                continue
            res.cases += 1
            label = f"{cite.get('spec')} {cite.get('version')}"
            match = [p for p in pins if p.get("id") == cite.get("spec") and p.get("version") == cite.get("version")
                     and p.get("sha256") == cite.get("sha256")]
            if not match:
                res.fail(rec.path, rec.unit, "SPEC-906-R-32",
                         f"cites {label} with SHA-256 {cite.get('sha256')}, which is not pinned in {source}.",
                         "cite a pinned version with its exact SHA-256.")
                continue
            pin = match[0]
            if cite.get("status_at_implementation") not in R.ALLOWED_PIN_STATUS or \
                    pin.get("status") not in R.ALLOWED_PIN_STATUS + ("Superseded",):
                res.fail(rec.path, rec.unit, "SPEC-906-R-32",
                         f"cites {label} whose status ({cite.get('status_at_implementation')} at implementation, "
                         f"{pin.get('status')} pinned) is not Reviewed (agent) or Approved (owner).",
                         "implement only against Reviewed (agent) or Approved (owner) specifications.")
            key = (pin["id"], pin["version"])
            if key not in text_cache:
                data = repo.pinned_text(pin)
                text_cache[key] = data.decode("utf-8", "replace") if data is not None else None
            text = text_cache[key]
            reqs = cite.get("requirements")
            if text is None:
                res.fail(rec.path, rec.unit, "SPEC-906-R-31",
                         f"the pinned text of {label} cannot be retrieved, so its requirement IDs cannot be checked.",
                         "restore the pinned copy or its copied_in commit.")
            elif isinstance(reqs, list):
                for req in reqs:
                    if not re.search(r"(?<![A-Za-z0-9-])" + re.escape(req) + r"(?![A-Za-z0-9])", text):
                        res.fail(rec.path, rec.unit, "SPEC-906-R-32",
                                 f"cites requirement {req}, which does not occur in the pinned text of {label}.",
                                 "cite only requirement IDs of the pinned version.")
            top = newest.get(pin["id"])
            if top and R.version_key(top["version"]) > R.version_key(pin["version"]):
                diff = ""
                new_data = repo.pinned_text(top)
                if text is not None and new_data is not None:
                    added, removed, changed = requirement_diff(text, new_data.decode("utf-8", "replace"))
                    diff = (f" Requirements added: {', '.join(added) or 'none'}; removed: "
                            f"{', '.join(removed) or 'none'}; changed: {', '.join(changed) or 'none'}.")
                msg = f"stale pin: cites {label}; {pin['id']} {top['version']} is pinned.{diff}"
                checked = any(h.get("role") == "reviewer" and f"{pin['id']}@{top['version']}" in
                              (h.get("spec_pins_used") or []) for h in rec.history())
                if ctx.tier in ("milestone", "release") and not checked:
                    res.fail(rec.path, rec.unit, "SPEC-906-R-33", msg,
                             "re-pin the unit, or record a reviewer history entry against the newer pin.")
                elif not checked:
                    res.warn(rec.path, rec.unit, "SPEC-906-R-33", msg,
                             "re-pin the unit, or record a reviewer history entry against the newer pin.")


# ---------------------------------------------------------------- PV-05
def role_allowed(kind, role, env):
    """Table 2 of SPEC-906 (ENV-A authorship of code is not allowed: C-906-07)."""
    if role == "owner-decision":
        return env == "ENV-O"
    if role == "generator-run":
        return env in ("ENV-C", "ENV-C2", "ENV-A", "ENV-I", "ENV-O")
    if kind in CODE_KINDS:
        if role in AUTHOR_ROLES:
            return env in ("ENV-I", "ENV-O")
        return env in ("ENV-A", "ENV-I", "ENV-O")
    if kind in ("corpus", "golden"):
        return env in ("ENV-A", "ENV-I", "ENV-O")
    if kind in ("build", "ci", "third-party-pin"):
        if role in AUTHOR_ROLES:
            return env in ("ENV-I", "ENV-O")
        return env in ("ENV-A", "ENV-I", "ENV-O")
    if kind in ("process", "provenance"):
        if role in AUTHOR_ROLES:
            return env in ("ENV-C", "ENV-C2", "ENV-O") or (kind == "provenance" and env == "ENV-V")
        return env in ("ENV-C", "ENV-C2", "ENV-A", "ENV-I", "ENV-O")
    if kind == "doc":
        return env in ("ENV-C", "ENV-C2", "ENV-A", "ENV-I", "ENV-O")
    return False


def corrections_for(corrections, field, **target):
    out = []
    for c in corrections or []:
        t = c.get("target") or {}
        if c.get("field") == field and all(t.get(k) == v for k, v in target.items()):
            out.append(c)
    return out


def pv05(ctx, res):
    repo = ctx.repo
    ledger = ctx.ledger()
    taint = ctx.json_list(R.TAINT_JSON, "entries")
    corrections = ctx.json_list(R.CORRECTIONS_JSON, "corrections")
    for rec in repo.records:
        hist = rec.history()
        for h in hist:
            res.cases += 1
            sid = h.get("session")
            s = ledger.get(sid)
            if s is None:
                res.fail(rec.path, rec.unit, "SPEC-906-R-20", f"history names session {sid}, which is not in the ledger.",
                         "the coordinator adds the ledger entry with its stored prompt, or the history is corrected.")
                continue
            if h.get("env") != s.get("env"):
                res.fail(rec.path, rec.unit, "SPEC-906-R-08",
                         f"history gives session {sid} class {h.get('env')}; the ledger says {s.get('env')}.",
                         "copy the class from the ledger.")
            env = s.get("env")
            if not role_allowed(rec.kind, h.get("role"), env):
                res.fail(rec.path, rec.unit, "SPEC-906-R-22",
                         f"session {sid} ({env}) has role {h.get('role')} on a unit of kind {rec.kind}, "
                         "which Table 2 forbids.", "the content is re-authored by a permitted class (R-130).")
            for d in s.get("deviations") or []:
                if not d.get("outcome") or not d.get("reviewed_by"):
                    res.fail(rec.path, rec.unit, "SPEC-906-R-131",
                             f"session {sid} has an input deviation ({d.get('date')}) not yet reviewed.",
                             "record the reviewer and the outcome (no-effect or remediate).")
                elif d.get("outcome") == "remediate" and not d.get("closed"):
                    res.fail(rec.path, rec.unit, "SPEC-906-R-131",
                             f"session {sid} has a deviation with outcome remediate that is not closed.",
                             "complete the remediation (R-88 items 2 to 5) and mark it closed.")
            last = (h.get("dates") or {}).get("last", "")
            first = (h.get("dates") or {}).get("first", "")
            for t in taint:
                if t.get("who") == sid and rec.unit in (t.get("units") or []):
                    if h.get("role") in AUTHOR_ROLES + ("reviewer",) and last > t.get("date", "9999"):
                        res.fail(rec.path, rec.unit, "SPEC-906-R-89",
                                 f"session {sid} is tainted for {rec.unit} ({t.get('how')}, {t.get('date')}) "
                                 f"and has a later {h.get('role')} entry.", "a fresh untainted session takes over.")
            fresh_needed = h.get("role") == "rewriter" or (h.get("role") == "reviewer" and h.get("finding"))
            if fresh_needed:
                earlier = [o for o in hist if o is not h and o.get("session") == sid
                           and (o.get("dates") or {}).get("first", "") < first]
                tainted = [t for t in taint if t.get("who") == sid and rec.unit in (t.get("units") or [])]
                started = (s.get("dates") or {}).get("start", "")
                if earlier or tainted or (started and started > first):
                    res.fail(rec.path, rec.unit, "SPEC-906-R-126",
                             f"{h.get('role')} {sid} is not fresh for {rec.unit} (earlier history or a taint entry).",
                             "use a new session with no history on the unit.")
    for sid, s in ledger.items():
        prompt = s.get("prompt") or {}
        files = [prompt] + list(prompt.get("notes") or [])
        for p in files:
            path = p.get("path", "")
            if not path:
                continue
            stored = path.startswith(R.PROMPTS_DIR + "/")
            if s.get("env") == "ENV-I" and not stored:
                res.fail(R.SESSIONS_JSON, "", "SPEC-906-R-23",
                         f"session {sid} (ENV-I) has its prompt outside {R.PROMPTS_DIR}/ ({path}).",
                         "store the full prompt in provenance/prompts/.")
                continue
            if not stored:
                continue
            if not repo.exists(path):
                res.fail(R.SESSIONS_JSON, "", "SPEC-906-R-23", f"session {sid}: stored prompt {path} is missing.",
                         "store the prompt exactly as given.")
            elif repo.sha256(path) != p.get("sha256"):
                res.fail(path, "", "SPEC-906-R-23",
                         f"session {sid}: prompt SHA-256 {repo.sha256(path)} differs from the ledger's {p.get('sha256')}.",
                         "never edit a used prompt; add a note file instead.")
    if repo.has_git() and R.SESSIONS_JSON in repo.tracked_set:
        ctx.need_history()
        first_seen = {}
        commits = repo.git("log", "--reverse", "--format=%H", "--", R.SESSIONS_JSON).split()
        for c in commits:
            data = repo.file_at(c, R.SESSIONS_JSON)
            try:
                entries = json.loads(data.decode("utf-8")).get("sessions", []) if data else []
            except ValueError:
                continue
            for e in entries:
                if isinstance(e, dict) and e.get("id") not in first_seen:
                    first_seen[e.get("id")] = (c, e)
        for sid, s in ledger.items():
            if sid not in first_seen:
                continue
            c, old = first_seen[sid]
            for field, get in (("env", lambda e: e.get("env")), ("role", lambda e: e.get("role")),
                               ("prompt.sha256", lambda e: (e.get("prompt") or {}).get("sha256"))):
                if get(old) != get(s):
                    ok = [x for x in corrections_for(corrections, field, session=sid)
                          if x.get("wrong") == get(old) and x.get("corrected") == get(s)]
                    if field == "env" or not ok:
                        res.fail(R.SESSIONS_JSON, "", "SPEC-906-R-27",
                                 f"session {sid}: fixed field {field} changed from {get(old)!r} (commit {c[:12]}) "
                                 f"to {get(s)!r}.", "restore the field; correct a mistake only by a correction entry "
                                 "(an environment class is never changed, R-130).")


# ---------------------------------------------------------------- PV-06
def changed_units(repo, info):
    """Units with a changed file other than their own record file."""
    units = {}
    for path in info["changed"]:
        rec = repo.owner(path)
        if rec is None or path == rec.path:
            continue
        units.setdefault(rec.unit, rec)
    return units


def commits_since_baseline(ctx, res):
    base = ctx.baseline()
    if base is None:
        res.part_not_run(f"commit checks: no baseline_commit in {R.SPECS_JSON} yet (R-24)")
        return None
    ctx.need_history()
    if not ctx.repo.commit_exists(base):
        raise GitError(f"baseline commit {base} is not in the repository history")
    return ctx.repo.rev_list(f"{base}..HEAD")


def pv06(ctx, res):
    repo = ctx.repo
    ledger = ctx.ledger()
    corrections = ctx.json_list(R.CORRECTIONS_JSON, "corrections")
    commits = commits_since_baseline(ctx, res)
    if commits is None:
        return
    expanded = {}
    for c in commits:
        res.cases += 1
        info = repo.commit_info(c)
        sessions = info["sessions"]
        fixes = corrections_for(corrections, "Jubelle-Session", commit=c)
        if fixes:
            corrected = fixes[-1].get("corrected")
            sessions = corrected if isinstance(corrected, list) else [corrected]
        if not sessions:
            res.fail(c, "", "SPEC-906-R-24", f"commit {c[:12]} has no Jubelle-Session trailer.",
                     "add a correction entry (R-130) naming its session, with evidence and a reviewer.")
            continue
        for sid in sessions:
            if sid not in ledger:
                res.fail(c, "", "SPEC-906-R-24", f"commit {c[:12]} names session {sid}, which is not in the ledger.",
                         "the coordinator adds the session to the ledger, or a correction entry fixes the trailer.")
        for unit, rec in sorted(changed_units(repo, info).items()):
            for sid in sessions:
                env = (ledger.get(sid) or {}).get("env")
                if env in ("ENV-C", "ENV-C2", "ENV-V") and rec.kind in CODE_KINDS + ("build", "ci", "corpus", "golden"):
                    res.fail(c, unit, "SPEC-906-R-24",
                             f"commit {c[:12]} attributed to {sid} ({env}) changes a unit of kind {rec.kind}.",
                             "the content is re-authored by a permitted class (R-130).")
                key = (unit, sid)
                if key not in expanded:
                    hs = [h for r in repo.units.get(unit, []) for h in r.history() if h.get("session") == sid]
                    expanded[key] = set()
                    for h in hs:
                        expanded[key] |= expand_commits(repo, h.get("commits") or [])
                if c not in expanded[key]:
                    res.fail(rec.path, unit, "SPEC-906-R-25",
                             f"commit {c[:12]} by session {sid} changes this unit, but its history has no entry "
                             "for that session listing the commit.",
                             f"run: python3 tools/provenance/provenance.py record-commit {c}")


# ---------------------------------------------------------------- PV-07
def build_files_of(repo, rec):
    out = []
    for path in repo.tracked:
        if (path.endswith("CMakeLists.txt") or path.endswith(".cmake")) and repo.owner(path) is rec:
            out.append(path)
    return out


def pv07(ctx, res):
    repo = ctx.repo
    lock = repo.lock()
    for name, e in sorted(lock.items()):
        res.cases += 1
        if not re.match(r"^D-\d+$", e.get("register_id", "")):
            res.fail(R.LOCK_FILE, "", "SPEC-906-R-35", f"lock entry {name} names no register ID (D-nn).",
                     "add the DEPENDENCIES.md register ID to the lock entry.")
        if not re.match(r"^[0-9a-f]{64}$", e.get("sha256", "")) or not e.get("version") or not e.get("url"):
            res.fail(R.LOCK_FILE, "", "SPEC-906-R-35", f"lock entry {name} lacks its version, URL or SHA-256.",
                     "pin the archive by URL and SHA-256.")
    for rec in repo.records:
        deps = rec.data.get("dependencies") or []
        for d in deps:
            e = lock.get(d.get("lock_entry", ""))
            if e is None:
                res.fail(rec.path, rec.unit, "SPEC-906-R-35",
                         f"lists dependency {d.get('register_id')} with lock entry {d.get('lock_entry')!r}, "
                         "which is not in the lock.", "add the lock entry or correct the record.")
            elif e.get("register_id") != d.get("register_id"):
                res.fail(rec.path, rec.unit, "SPEC-906-R-35",
                         f"lists lock entry {d.get('lock_entry')} as {d.get('register_id')}; the lock says "
                         f"{e.get('register_id')}.", "make the record and the lock agree.")
        for u in rec.data.get("uses_units") or []:
            if u not in repo.units:
                res.fail(rec.path, rec.unit, "SPEC-906-R-09", f"uses_units names {u}, which has no record.",
                         "name an existing unit ID.")
        if rec.kind not in ("module", "tool", "test"):
            continue
        used = set()
        for path in build_files_of(repo, rec):
            text = repo.read_text(path)
            for name in lock:
                if re.search(r"jubelle_fetch_dependency\(\s*" + re.escape(name) + r"\b", text, re.I) or \
                        re.search(r"(?<![A-Za-z0-9_])" + re.escape(name) + r"::", text, re.I):
                    used.add(name)
        declared = {d.get("lock_entry") for d in deps}
        for name in sorted(used - declared):
            res.fail(rec.path, rec.unit, "SPEC-906-R-37",
                     f"the unit's build files use {lock[name].get('register_id')} ({name}), which the record does "
                     "not list.", "add it to 'dependencies'.")
        for name in sorted(n for n in declared - used if n in lock):
            res.fail(rec.path, rec.unit, "SPEC-906-R-37",
                     f"lists {name}, which the unit's build files do not use.", "remove it from 'dependencies'.")
    res.part_not_run("register status (Adopted, approvals, licence class; R-35, R-36) and transitive lists "
                     "(R-38): the register DEPENDENCIES.md is not in this repository [confirm]")
    res.part_not_run("uses_units against the build graph (R-37): only the existence of the named units is checked "
                     "[confirm]")


# ---------------------------------------------------------------- PV-08
GEN_FIELDS = ("path", "generator", "generator_version", "generator_commit", "inputs", "parameters", "seed",
              "command", "committed")


def pv08(ctx, res):
    repo = ctx.repo
    timeout = 60 if ctx.tier == "pr" else 6 * 3600
    for rec in repo.records:
        gens = rec.data.get("generated") or []
        if rec.kind == "generated" and not gens:
            res.fail(rec.path, rec.unit, "SPEC-906-R-43", "a record of kind generated has no 'generated' entry.",
                     "describe the asset's generator, inputs, seed and command.")
        for g in gens:
            res.cases += 1
            path = g.get("path", "")
            missing = [f for f in GEN_FIELDS if f not in g]
            if not g.get("inputs"):
                missing.append("inputs (non-empty)")
            if "output_sha256" not in g and not ("determinism" in g and "comparison_rule" in g):
                missing.append("output_sha256 or determinism")
            if missing:
                res.fail(path or rec.path, rec.unit, "SPEC-906-R-43",
                         "generated-asset entry lacks: " + ", ".join(missing) + ".", "complete the entry.")
                continue
            gen = repo.units.get(g["generator"])
            if not gen or gen[0].kind != "tool":
                res.fail(path, rec.unit, "SPEC-906-R-42", f"generator {g['generator']} is not a unit of kind tool.",
                         "make the generator a tool unit with a record.")
            if not g["committed"]:
                res.part_not_run(f"{path}: not committed; regenerated on demand at NIGHTLY")
                continue
            if path not in repo.tracked_set:
                res.fail(path, rec.unit, "SPEC-906-R-43", "is recorded as committed but is not tracked.",
                         "commit the generated file or set committed to false.")
                continue
            actual = repo.sha256(path)
            if "output_sha256" in g and actual != g["output_sha256"]:
                res.fail(path, rec.unit, "SPEC-906-R-44",
                         f"SHA-256 {actual} differs from the recorded output_sha256 {g['output_sha256']} "
                         "(edited by hand, or regenerated without updating the record).",
                         f"regenerate with: {g['command']}; then record the new output_sha256.")
            if "output_sha256" not in g:
                res.part_not_run(f"{path}: {g.get('determinism')} comparison rules are not implemented [confirm]")
                continue
            tmp = ctx.tree_copy()
            out_path = os.path.join(tmp, path)
            try:
                p = subprocess.run(g["command"], shell=True, cwd=tmp, capture_output=True, timeout=timeout)
            except subprocess.TimeoutExpired:
                if ctx.tier == "pr":
                    res.part_not_run(f"{path}: regeneration takes over 60 s; runs at NIGHTLY")
                    continue
                res.fail(path, rec.unit, "SPEC-906-R-44", "regeneration timed out.", "")
                continue
            if p.returncode != 0:
                res.fail(path, rec.unit, "SPEC-906-R-44",
                         f"regeneration command failed ({p.returncode}): "
                         f"{p.stderr.decode('utf-8', 'replace').strip()[:300]}", "fix the generator or its inputs.")
                continue
            regen = R.sha256_bytes(_read(out_path)) if os.path.isfile(out_path) else None
            if regen != actual:
                res.fail(path, rec.unit, "SPEC-906-R-44",
                         f"regeneration gives SHA-256 {regen}, the committed file has {actual}.",
                         f"regenerate with: {g['command']} (never edit a generated file by hand).")
            # restore the copy for the next entry
            shutil.copy2(os.path.join(repo.root, path), out_path)


# ---------------------------------------------------------------- PV-09
# [confirm] SPEC-901-R-117 / INV-03: the corpus manifest and golden metadata
# file names are not fixed by the approved specifications.
CORPUS_MANIFEST = "manifest.json"
GOLDEN_METADATA = "goldens.json"
GOLDEN_FIELDS = ("path", "kind", "format_version", "corpus_item_version", "blessing_commit", "change_note")


def pv09(ctx, res):
    repo = ctx.repo
    units = [r for r in repo.records if r.kind in ("corpus", "golden")]
    if not units:
        res.part_not_run("no corpus or golden units in the repository yet")
        return
    ledger = ctx.ledger()
    for rec in units:
        meta_name = CORPUS_MANIFEST if rec.kind == "corpus" else GOLDEN_METADATA
        meta_path = f"{rec.dir}/{meta_name}" if rec.dir else meta_name
        items = repo.load_json(meta_path, required=False)
        if items is None:
            res.fail(meta_path, rec.unit, "SPEC-906-R-45" if rec.kind == "corpus" else "SPEC-906-R-46",
                     f"the {rec.kind} unit has no {meta_name}.", "add the SPEC-901 metadata.")
            continue
        entries = {e.get("path"): e for e in items.get("items", []) if isinstance(e, dict)}
        for path in repo.tracked:
            if repo.owner(path) is not rec or path in (rec.path, meta_path):
                continue
            res.cases += 1
            e = entries.get(path)
            if e is None:
                res.fail(path, rec.unit, "SPEC-906-R-45" if rec.kind == "corpus" else "SPEC-906-R-46",
                         f"has no entry in {meta_path}.", "add its SPEC-901 metadata entry.")
                continue
            if rec.kind == "corpus":
                s = ledger.get(e.get("session"))
                if s is None:
                    res.fail(path, rec.unit, "SPEC-906-R-45",
                             f"names authoring session {e.get('session')!r}, which is not in the ledger.",
                             "name the ledger session that authored it.")
                elif s.get("env") not in ("ENV-A", "ENV-I", "ENV-O"):
                    res.fail(path, rec.unit, "SPEC-906-R-45",
                             f"was authored by {e.get('session')} ({s.get('env')}), a class Table 2 forbids.",
                             "re-author it in a permitted class.")
            else:
                missing = [f for f in GOLDEN_FIELDS if not e.get(f)]
                if missing:
                    res.fail(path, rec.unit, "SPEC-906-R-46", "golden metadata lacks: " + ", ".join(missing) + ".",
                             "complete the metadata (SPEC-901-INV-03).")
                    continue
                ctx.need_history()
                c = e["blessing_commit"]
                info = repo.commit_info(c) if repo.commit_exists(c) else None
                if info is None or not any(sid in ledger for sid in info["sessions"]):
                    res.fail(path, rec.unit, "SPEC-906-R-46",
                             f"blessing commit {c[:12]} carries no Jubelle-Session trailer naming a ledger session.",
                             "bless the golden in a commit with a Jubelle-Session trailer.")


# ---------------------------------------------------------------- PV-10
def pv10(ctx, res):
    repo = ctx.repo
    reg = repo.load_json(R.TEST_REGISTER)
    entries = [e for e in (reg.get("tests", []) if isinstance(reg, dict) else []) if isinstance(e, dict)]
    by_unit = {}
    for e in entries:
        res.cases += 1
        mod = e.get("module")
        by_unit.setdefault(mod, set()).add(e.get("id"))
        if mod not in repo.units:
            res.fail(R.TEST_REGISTER, "", "SPEC-906-R-11",
                     f"test {e.get('id')} names owning module {mod!r}, which has no record.",
                     "name an existing unit or add its record.")
    for rec in repo.records:
        if "tests" in rec.data:
            listed = set(rec.data["tests"])
            reg_ids = by_unit.get(rec.unit, set())
            if listed != reg_ids:
                res.fail(rec.path, rec.unit, "SPEC-906-R-11",
                         "the record's test list differs from the register: only in the record: "
                         f"{sorted(listed - reg_ids)}; only in the register: {sorted(reg_ids - listed)}.",
                         "make the record list the register's test IDs, or drop the optional list.")


# ---------------------------------------------------------------- PV-11
COPYLEFT_RE = [
    re.compile(r"GNU\s+(?:Affero\s+|Lesser\s+|Library\s+)?General\s+Public\s+Licen[cs]e", re.I),
    re.compile(r"under\s+the\s+terms\s+of\s+the\s+GNU\b", re.I),
    re.compile(r"either\s+version\s+[23](?:\.\d)?\s+of\s+the\s+Licen[cs]e,?\s+or", re.I),
    re.compile(r"Mozilla\s+Public\s+Licen[cs]e", re.I),
]
SPDX_RE = re.compile(r"SPDX-License-Identifier:[ \t]*([A-Za-z(][A-Za-z0-9.+\-() ]*)")
COPYRIGHT_RE = re.compile(r"(?i)\bcopyright\b\s*(?:\(c\)|©)?\s*(\d{4}(?:\s*[-,]\s*\d{4})*)\s+(.+)")


def spdx_ids(expr):
    return [t for t in re.split(r"[\s()]+", expr) if t and t not in ("AND", "OR", "WITH")]


def holder_of(notice):
    m = COPYRIGHT_RE.search(notice)
    return m.group(2).strip().rstrip(".").split(". ")[0] if m else None


def pv11(ctx, res):
    repo = ctx.repo
    ours = {R.OUR_LICENCE}
    holders = []
    lic = repo.load_json(R.LICENCES_JSON, required=False)
    if lic is not None:
        for e in lic.get("licences", []):
            ours.add(e.get("id"))
            h = holder_of(e.get("copyright_notice", ""))
            if h:
                holders.append(h)
    elif not ctx.pre_baseline:
        raise InputMissing(R.LICENCES_JSON)
    elif repo.exists("LICENSE"):
        # [confirm] SPEC-906-R-10 / Q-906-08: until licences.json holds the
        # owner's notice, the notice in our own LICENSE file is used.
        h = holder_of(repo.read_text("LICENSE"))
        if h:
            holders.append(h)
    prefixes = deny_prefixes(ctx, res)
    skipped_binary = 0
    for path in repo.tracked:
        if path.startswith(R.APPROVED_DIR + "/") or path == R.NOTICES_MD:
            continue
        try:
            text = repo.read_bytes(path).decode("utf-8")
        except (UnicodeDecodeError, OSError):
            skipped_binary += 1
            continue
        res.cases += 1
        kind, rec = unit_kind_of(ctx, path)
        unit = rec.unit if rec else ""
        allowed_ids = set(ours) | (set(spdx_ids(rec.data.get("licence", ""))) if rec else set())
        policy = kind in ("process", "provenance")
        for n, line in enumerate(text.splitlines(), 1):
            m = SPDX_RE.search(line)
            if m:
                bad = [t for t in spdx_ids(m.group(1).strip()) if t not in allowed_ids]
                if bad:
                    res.fail(f"{path}:{n}", unit, "SPEC-906-R-41",
                             f"SPDX identifier {', '.join(bad)} is neither ours nor the unit's recorded licence.",
                             "remove the foreign text; if third-party material was copied, report it (R-83).")
            if not policy:
                for rx in COPYLEFT_RE:
                    if rx.search(line):
                        res.fail(f"{path}:{n}", unit, "SPEC-906-R-41",
                                 "contains copyleft licence-grant text.",
                                 "remove it; if third-party material was copied, report it (R-83).")
                        break
            m = COPYRIGHT_RE.search(line)
            if m and not any(h in line for h in holders):
                data_ok = kind == "data" and rec is not None and rec.data.get("licence") != R.OUR_LICENCE
                if not data_ok:
                    res.fail(f"{path}:{n}", unit, "SPEC-906-R-41",
                             f"copyright line names a holder other than the owner's notice: {line.strip()[:100]}",
                             "remove it; only a data unit with that holder's recorded licence may carry it.")
            if prefixes and not policy:
                for um in URL_RE.finditer(line):
                    hit = denied_url(um.group(1), prefixes)
                    if hit:
                        res.fail(f"{path}:{n}", unit, "SPEC-906-R-41",
                                 f"URL on the deny-list ({hit}).", "remove the reference; never open it.")
    if skipped_binary:
        res.part_not_run(f"{skipped_binary} file(s) that are not UTF-8 text")


# ---------------------------------------------------------------- PV-12
def shipped_dependencies(repo):
    """Components linked into shipped binaries: those listed by records of
    kind module. [confirm] SPEC-906-R-39: test and tool dependencies are
    build-time only and never shipped."""
    out = {}
    for rec in repo.records:
        if rec.kind == "module":
            for d in rec.data.get("dependencies") or []:
                out.setdefault(d.get("register_id"), set()).add(rec.unit)
    return out


def notices_entries(text):
    ids, section = set(), False
    for line in text.splitlines():
        if line.startswith("## "):
            section = line.startswith("## Components shipped")
        m = re.match(r"^### (D-\d+)\b", line)
        if section and m:
            ids.add(m.group(1))
    return ids


def pv12(ctx, res):
    repo = ctx.repo
    if not repo.exists(R.NOTICES_MD):
        res.fail(R.NOTICES_MD, "", "SPEC-906-R-39", "is missing.",
                 "run: python3 tools/provenance/provenance.py notices --write")
        return
    have = notices_entries(repo.read_text(R.NOTICES_MD))
    shipped = shipped_dependencies(repo)
    res.cases = len(shipped) + len(have)
    for rid in sorted(set(shipped) - have):
        res.fail(R.NOTICES_MD, "", "SPEC-906-R-39", f"shipped component {rid} has no notice entry.",
                 "regenerate the notices.")
    for rid in sorted(have - set(shipped)):
        res.fail(R.NOTICES_MD, "", "SPEC-906-R-39", f"has a notice for {rid}, which is not shipped.",
                 "regenerate the notices.")


# ---------------------------------------------------------------- PV-13
CLAIM_RE = [re.compile(p, re.I) for p in (
    r"\blegally\s+(?:safe|clean|cleared|sound)\b",
    r"\bnon-?infringing\b",
    r"\bdoes\s+not\s+infringe\b",
    r"\bfree\s+(?:of|from)\s+infringement\b",
    r"\binfringement-free\b",
    r"\b(?:is|are)\s+(?:100\s*%\s+|entirely\s+|wholly\s+|fully\s+)?original\b",
    r"\boriginal\s+work\b",
    r"\bowned\s+by\s+(?:us|the\s+owner)\b",
    r"\b(?:we|the\s+owner)\s+owns?\s+(?:the|this|all|it)\b",
    r"\b(?:code|it|unit|file|module)\s+(?:is|are)\s+clean\b",
    r"\bcleared\s+(?:for|by)\b",
    r"\b(?:legal\s+)?clearance\b",
    r"\bguaranteed\b",
)]
REPORT_STATEMENT = ("This report records facts about how each part was made. It is not a legal opinion and "
                    "does not claim ownership or freedom from infringement.")


def walk_strings(value, path="$"):
    if isinstance(value, str):
        yield path, value
    elif isinstance(value, dict):
        for k, v in value.items():
            yield from walk_strings(v, f"{path}.{k}")
    elif isinstance(value, list):
        for i, v in enumerate(value):
            yield from walk_strings(v, f"{path}[{i}]")


def pv13(ctx, res):
    repo = ctx.repo
    sources = []
    for path, _ in provenance_json_files(repo):
        try:
            sources.append((path, json.loads(repo.read_text(path))))
        except (ValueError, UnicodeDecodeError):
            continue  # PV-02 reports it
    for path, data in sources:
        for where, s in walk_strings(data):
            res.cases += 1
            for rx in CLAIM_RE:
                m = rx.search(s)
                if m:
                    res.fail(path, "", "SPEC-906-R-13", f"{where} contains the claim wording {m.group(0)!r}.",
                             "state facts only (who made it, how, from what).")
                    break
    if repo.exists(R.REPORT_MD):
        text = repo.read_text(R.REPORT_MD).replace(REPORT_STATEMENT, "")
        for n, line in enumerate(text.splitlines(), 1):
            for rx in CLAIM_RE:
                m = rx.search(line)
                if m:
                    res.fail(f"{R.REPORT_MD}:{n}", "", "SPEC-906-R-13", f"contains the claim wording {m.group(0)!r}.",
                             "remove the wording from the source record and regenerate.")
                    break


# ---------------------------------------------------------------- PV-14
def pv14(ctx, res):
    import pv_generate
    repo = ctx.repo
    if not repo.exists(R.REPORT_MD):
        raise InputMissing(R.REPORT_MD)
    res.cases = 1
    fresh = pv_generate.report_text(repo).encode("utf-8")
    if fresh != repo.read_bytes(R.REPORT_MD):
        res.fail(R.REPORT_MD, "", "SPEC-906-R-19", "differs from a fresh generation from this commit.",
                 "run: python3 tools/provenance/provenance.py report --write (never edit it by hand).")


# ---------------------------------------------------------------- PV-15
def pv15(ctx, res):
    repo = ctx.repo
    if not ctx.sbom or not os.path.isfile(ctx.sbom):
        res.fail(ctx.sbom or "(no --sbom given)", "", "SPEC-906-R-40", "the release build has no SBOM.",
                 "produce the SPDX bill of materials and pass it with --sbom.")
        return
    try:
        sbom = json.loads(_read(ctx.sbom).decode("utf-8"))
    except (ValueError, UnicodeDecodeError) as e:
        res.fail(ctx.sbom, "", "SPEC-906-R-40", f"is not valid SPDX JSON ({e}).", "regenerate it.")
        return
    lock = repo.lock()
    by_id = {e.get("register_id"): e for e in lock.values()}
    shipped = shipped_dependencies(repo)
    seen = set()
    for pkg in sbom.get("packages", []):
        res.cases += 1
        refs = [r.get("referenceLocator") for r in pkg.get("externalRefs", []) if isinstance(r, dict)]
        rid = next((r for r in refs if r in by_id), None)
        if rid is None:
            res.fail(ctx.sbom, "", "SPEC-906-R-40", f"package {pkg.get('name')!r} names no register ID in the lock.",
                     "list every third-party component with its register ID.")
            continue
        seen.add(rid)
        e = by_id[rid]
        sha = next((c.get("checksumValue") for c in pkg.get("checksums", []) if c.get("algorithm") == "SHA256"), None)
        if pkg.get("versionInfo") != e.get("version") or sha != e.get("sha256"):
            res.fail(ctx.sbom, "", "SPEC-906-R-40", f"package {rid}: version or SHA-256 disagrees with the lock.",
                     "regenerate the SBOM from the lock.")
        if rid not in shipped:
            res.fail(ctx.sbom, "", "SPEC-906-R-40", f"lists {rid}, which no shipped unit uses.", "regenerate it.")
    for rid in sorted(set(shipped) - seen):
        res.fail(ctx.sbom, "", "SPEC-906-R-40", f"shipped component {rid} is not in the SBOM.", "regenerate it.")
    files = sbom.get("files", [])
    if files and not ctx.shipped_dir:
        res.part_not_run("shipped-file hashes: no --shipped-dir given")
    for f in files if ctx.shipped_dir else []:
        res.cases += 1
        name = f.get("fileName", "").lstrip("./")
        sha = next((c.get("checksumValue") for c in f.get("checksums", []) if c.get("algorithm") == "SHA256"), None)
        full = os.path.join(ctx.shipped_dir, name)
        actual = R.sha256_bytes(_read(full)) if os.path.isfile(full) else None
        if actual != sha:
            res.fail(ctx.sbom, "", "SPEC-906-R-40", f"file {name}: SBOM SHA-256 {sha}, shipped file {actual}.",
                     "regenerate the SBOM from the shipped files.")


# ---------------------------------------------------------------- PV-16
def scan_problems(data):
    """PV-16 consumes the redacted report with coordinator-added findings summary."""
    problems = []
    if data.get("status") != "no match" or data.get("findings") != [] or data.get("gate") == "INTERIM":
        problems.append("status or findings unresolved")
    if data.get("canary") != "detected" or data.get("split_canary") != "detected":
        problems.append("canary incomplete")
    sr = data.get("self_recall", {})
    if data.get("index_check") != "pass" or not sr.get("sampled") or sr.get("found") != sr.get("sampled"):
        problems.append("index or self-recall incomplete")
    evidence = data.get("gate_evidence", {})
    result = data.get("calibration", {}).get("result")
    if (result not in ("pass", "provisional") or evidence.get("result") != result
            or not all(evidence.get(k) is True for k in ("D1", "D2", "D3", "D4", "investigations",
                                                         "validated", "reviews_complete", "owner_batch"))
            or evidence.get("open_flags") != [] or evidence.get("reclassify") != []):
        problems.append("calibration or gate obligations incomplete")
    counts = data.get("counts", {})
    total = 0
    if not {"L-TOK", "L-HASH", "L-TXT"} <= set(counts):
        problems.append("required lane missing")
    for row in counts.values():
        if (any(type(row.get(k)) != int or row[k] < 0 for k in ("candidates", "F0", "F1"))
                or row["F0"] + row["F1"] != row["candidates"]
                or any(row.get(k) != 0 for k in ("pending", "F2", "F3"))):
            problems.append("unresolved candidates")
        else:
            total += row["candidates"]
    c = data.get("consistency", {})
    pop = c.get("f0_population", -1)
    sample = pop if evidence.get("kind") == "first" else min(pop, max(5, (pop+9)//10))
    if (pop < 0 or c.get("f0_rechecked", -1) < sample or c.get("calibration_items", 0) < 4
            or c.get("f2f3_cleared", 0) > c.get("f2f3_reviews", 0)):
        problems.append("consistency work incomplete")
    if result == "provisional":
        if (evidence.get("kind") not in ("first", "remediation")
                or evidence.get("kind") == "remediation" and not evidence.get("first_finding")
                or evidence.get("merge_decision") != "OD-940"
                or evidence.get("label") != "provisional calibration: second operator outstanding"
                or c.get("provisional_reviews") != total):
            problems.append("provisional review, scope, label or owner decision missing")
    return problems


def findings_problems(rows, reports):
    """A rewritten flag closes against a different, successful all-lane run."""
    errors = []
    seen = set()
    for row in rows:
        fid, run = row["id"], row["run_id"]
        if (fid in seen or not fid.startswith("F-" + run + "-") or run not in reports
                or row["commit"] != reports[run]["subject"]["commit"]):
            errors.append("duplicate or unbound finding")
            continue
        seen.add(fid)
        route = row.get("route")
        dispute = row.get("dispute") or {}
        if (not row.get("tests") or not row.get("reason") or not row.get("decider")
                or not row.get("operator") or not row.get("date")
                or any(row["tests"].get(k) not in ("yes", "no", "unsure", "not-applied")
                       for k in ("CT1", "CT2", "CT3", "CT4", "CT5", "CT5A", "CT6", "CT7"))):
            errors.append("missing classification evidence")
        if route == "rewritten":
            scan = reports.get(row.get("rescan"))
            if (not scan or scan["subject"]["commit"] == row["commit"] or scan_problems(scan)
                    or not re.fullmatch("[0-9a-f]{40}", row.get("deletion", ""))
                    or not row.get("rewrite_session") or not row.get("rewrite_reviewer")
                    or row["rewrite_session"] == row["rewrite_reviewer"] or not row.get("closure_date")):
                errors.append("rewrite without completed re-scan")
        elif row["class"] not in ("F0", "F1"):
            errors.append("open finding")
        elif route == "cleared" or reports[run]["calibration"]["result"] == "provisional":
            if (not dispute.get("reviewer") or dispute["reviewer"] == row["operator"]
                    or dispute.get("reviewer_final_class") not in ("F0", "F1")
                    or not dispute.get("reviewer_blind_class") or not dispute.get("resolved_on")
                    or dispute.get("outcome_class") != row["class"]
                    or route == "cleared" and dispute.get("decider") != "owner"):
                errors.append("missing independent clearance")
    return errors


def pv16(ctx, res):
    repo = ctx.repo
    ctx.need_history()
    head = repo.head()
    # [confirm] SPEC-906-R-97: the record for the scanned commit is itself
    # committed later, so commits after the scanned one may only add or change
    # files under provenance/scan/.
    allowed = {head}
    for c in reversed(repo.rev_list("HEAD")):
        changed = repo.commit_info(c)["changed"]
        if not changed or not all(p.startswith(R.SCAN_DIR + "/") for p in changed):
            allowed.add(c)
            break
    records = []
    problems = []
    reports, rows = {}, []
    for path in repo.list_dir_files(R.SCAN_DIR):
        if not path.endswith(".json"):
            continue
        try:
            data = json.loads(repo.read_text(path))
        except ValueError:
            problems.append(f"unreadable record {path}")
            continue
        if not isinstance(data, dict):
            problems.append(f"invalid record {path}")
            continue
        if ("rehearsal" in data or data.get("kind") == "rehearsal"
                or data.get("package") == "rehearsal"
                or data.get("gate_evidence", {}).get("kind") == "rehearsal"):
            problems.append("rehearsal cannot satisfy a real gate")
            continue
        if path == R.SCAN_DIR + "/findings.json":
            rows = data["findings"]
            continue
        if not data.get("subject"):
            if data.get("open_flags") or data.get("status") == "matches under review":
                problems.append(f"open flags in {path}")
            continue
        # Inspect earlier runs too. A second clean report must not mask an
        # outstanding finding, even for an entirely different commit.
        if data["run_id"] in reports:
            problems.append("duplicate run ID")
        reports[data["run_id"]] = data
        evidence = data.get("gate_evidence", {})
        if (evidence.get("open_flags") != [] or evidence.get("reclassify") != []
                or data.get("status") == "matches under review" and not evidence.get("closed_by")):
            problems.append(f"unresolved flags or reclassification in {path}")
        if data["subject"].get("commit") in allowed:
            records.append((path, data))
    res.cases = len(records)
    if not records:
        res.fail(R.SCAN_DIR, "", "SPEC-906-R-97", f"no similarity-scan record for commit {head} (or the commit it adds scan records to): "
                 "status not run.",
                 "run the gate scan on this exact commit.")
        return
    path = records[-1][0]
    problems.extend(findings_problems(rows, reports))
    for record in reports.values():
        closed_by = record.get("gate_evidence", {}).get("closed_by")
        if closed_by:
            flags = record.get("findings", [])
            resolved = [r for r in rows if r["run_id"] == record["run_id"]
                        and r.get("route") == "rewritten" and r.get("rescan") == closed_by]
            def location(row):
                return row["path"], tuple(row["lines"]), row["lane"]
            if (not flags or closed_by not in reports or scan_problems(reports[closed_by])
                    or sorted(map(location, resolved)) != sorted(map(location, flags))):
                problems.append("unverified historical closure")
    for _, data in records:
        total = sum(v["candidates"] for v in data.get("counts", {}).values())
        own = [r for r in rows if r["run_id"] == data["run_id"]]
        # Ordinary dismissals are counted in the VE. A cleared flag still
        # needs its individual finding and owner decision under R-146.
        private = data.get("gate_evidence", {}).get("private_counts", {})
        if (not isinstance(private, dict) or set(private) - set(data["counts"])
                or any(not isinstance(pair, dict) or set(pair) != {"F0", "F1"}
                       or any(type(n) is not int or n < 0 for n in pair.values())
                       for pair in private.values())):
            problems.append("invalid private decision counts")
            continue
        if any(r.get("route") != "cleared" for r in own):
            problems.append("unexpected individual dismissal")
        if len(own) != data["consistency"].get("f2f3_cleared", 0):
            problems.append("cleared flag missing from ledger")
        if len(own) + sum(sum(pair.values()) for pair in private.values()) != total:
            problems.append("decision ledger does not cover the population")
        for lane, counts in data.get("counts", {}).items():
            for decision in ("F0", "F1"):
                cleared = sum(r["lane"] == lane and r["class"] == decision for r in own)
                if cleared + private.get(lane, {}).get(decision, 0) != counts[decision]:
                    problems.append("decision ledger disagrees with lane counts")
        problems.extend(scan_problems(data))
    if problems:
        res.fail(path, "", "SPEC-906-R-97", "scan record does not allow the gate: " + "; ".join(problems) + ".",
                 "complete triage and remediation, then re-scan this commit.")


# ---------------------------------------------------------------- PV-17
# [confirm] SPEC-906-R-125 / C-906-20: the code-likeness heuristic and its
# thresholds, set by this checker's tests on invented prompts.
CODE_PUNCT = set("{}();=<>[]&!")
CODE_KEYWORD_RE = re.compile(r"\b(?:if|for|while|return|class|struct|def|template|namespace|switch|void|int|"
                             r"auto|const|static|public|private|include)\b")
PUNCT_THRESHOLD = 0.12


def code_like_lines(text):
    """Line numbers of fenced code blocks and code-like lines."""
    flagged = []
    fence = None
    for n, line in enumerate(text.splitlines(), 1):
        s = line.strip()
        if s.startswith("```") or s.startswith("~~~"):
            flagged.append(n)
            fence = None if fence else s[:3]
            continue
        if fence:
            flagged.append(n)
            continue
        if len(s) < 8:
            continue
        punct = sum(1 for c in s if c in CODE_PUNCT) / len(s)
        if (s.endswith((";", "{", "}")) and "(" in s) or punct >= PUNCT_THRESHOLD or \
                (CODE_KEYWORD_RE.search(s) and re.search(r"[;{}]", s) and punct >= 0.04):
            flagged.append(n)
    return flagged


def pv17(ctx, res):
    repo = ctx.repo
    ledger = ctx.ledger()
    taint = ctx.json_list(R.TAINT_JSON, "entries")
    users = {}
    for sid, s in ledger.items():
        prompt = s.get("prompt") or {}
        for p in [prompt] + list(prompt.get("notes") or []):
            users.setdefault(p.get("path"), []).append((sid, prompt.get("review")))
    for path in repo.list_dir_files(R.PROMPTS_DIR):
        res.cases += 1
        try:
            text = repo.read_text(path)
        except UnicodeDecodeError:
            res.fail(path, "", "SPEC-906-R-125", "is not UTF-8 text.", "store prompts as UTF-8 text.")
            continue
        lines = code_like_lines(text)
        if not lines:
            continue
        reviews = [rv for _, rv in users.get(path, []) if rv]
        ok = False
        for rv in reviews:
            reviewer = ledger.get(rv.get("reviewer"))
            tainted = any(t.get("who") == rv.get("reviewer") for t in taint)
            if reviewer and reviewer.get("env") in ("ENV-I", "ENV-A") and not tainted and \
                    rv.get("outcome") == "not-design-content":
                ok = True
        if not ok:
            shown = ", ".join(str(n) for n in lines[:10]) + (" ..." if len(lines) > 10 else "")
            res.fail(path, "", "SPEC-906-R-125",
                     f"has code-like content (lines {shown}) without a recorded non-design review.",
                     "an untainted ENV-I or ENV-A reviewer records in the ledger that it is not design content, "
                     "or the prompt is rewritten.")


# ---------------------------------------------------------------- PV-18
AUTHORING_ROLES = ("implementer", "rewriter", "spec-author")


def pv18(ctx, res):
    repo = ctx.repo
    ledger = ctx.ledger()
    prefixes = deny_prefixes(ctx, res)
    manifests = {}
    for path in repo.list_dir_files(R.HANDBACKS_DIR):
        if not path.endswith(".json"):
            continue
        res.cases += 1
        try:
            hb = json.loads(repo.read_text(path))
        except ValueError:
            continue  # PV-02 reports it
        manifests[path] = hb
        wa = hb.get("web_access")
        if wa is None:
            res.fail(path, "", "SPEC-906-R-129", "lacks its list of fetched URLs and searches (or 'no web access').",
                     "add web_access as the session reported it.")
        elif isinstance(wa, dict) and prefixes:
            for url in wa.get("urls", []):
                m = URL_RE.search(url)
                hit = denied_url(m.group(1) if m else url, prefixes)
                if hit:
                    res.fail(path, "", "SPEC-906-R-129",
                             f"lists a deny-listed URL ({hit}); this is an input deviation (R-14).",
                             "record the deviation in the ledger and review it under R-131.")
    commits = commits_since_baseline(ctx, res)
    for c in commits or []:
        res.cases += 1
        info = repo.commit_info(c)
        for sid in info["sessions"]:
            s = ledger.get(sid)
            if s is None or s.get("role") not in AUTHORING_ROLES:
                continue
            hb = s.get("hand_back") or {}
            p = hb.get("path")
            if not p or not repo.exists(p):
                res.fail(c, "", "SPEC-906-R-128", f"commit {c[:12]} by authoring session {sid} has no stored hand-back.",
                         "store the session's hand-back in provenance/handbacks/ and reference it in the ledger.")
            elif repo.sha256(p) != hb.get("sha256"):
                res.fail(p, "", "SPEC-906-R-128", f"hand-back of {sid} differs from the SHA-256 in the ledger.",
                         "store the hand-back verbatim.")
        if not info["committed_by"]:
            continue
        expected = {}
        for sid in info["sessions"]:
            p = ((ledger.get(sid) or {}).get("hand_back") or {}).get("path")
            for f in (manifests.get(p) or {}).get("files", []):
                expected[f.get("path")] = f.get("sha256")
        changed = info["changed"]
        for path in sorted(set(changed) | set(expected)):
            if path not in expected:
                res.fail(c, "", "SPEC-906-R-128",
                         f"commit {c[:12]} (committed by {', '.join(info['committed_by'])}) changes {path}, "
                         "which no hand-back lists.", "commit exactly the hand-back's files.")
                continue
            if path not in changed:
                res.fail(c, "", "SPEC-906-R-128", f"commit {c[:12]} does not change {path}, which the hand-back lists.",
                         "commit exactly the hand-back's files.")
                continue
            if expected[path] == "deleted":
                if changed[path] != "D":
                    res.fail(c, "", "SPEC-906-R-128", f"commit {c[:12]}: {path} should be deleted.", "")
                continue
            data = repo.file_at(c, path)
            actual = R.sha256_bytes(data) if data is not None else "deleted"
            if actual != expected[path]:
                res.fail(c, "", "SPEC-906-R-128",
                         f"commit {c[:12]}: {path} has SHA-256 {actual}; the hand-back says {expected[path]}.",
                         "commit the agent's bytes unchanged (changes go through an ENV-I session).")


FUNCS = {"PV-01": pv01, "PV-02": pv02, "PV-03": pv03, "PV-04": pv04, "PV-05": pv05, "PV-06": pv06,
         "PV-07": pv07, "PV-08": pv08, "PV-09": pv09, "PV-10": pv10, "PV-11": pv11, "PV-12": pv12,
         "PV-13": pv13, "PV-14": pv14, "PV-15": pv15, "PV-16": pv16, "PV-17": pv17, "PV-18": pv18}


def run_checks(root, tier="pr", only=None, sbom=None, shipped_dir=None):
    ctx = Context(root, tier, sbom=sbom, shipped_dir=shipped_dir)
    results = []
    try:
        for cid, (title, reqs, tiers) in CHECKS.items():
            if only and cid not in only:
                continue
            res = Result(cid)
            start = time.monotonic()
            if tier not in tiers:
                res.status = "skipped"
                res.reason = f"runs at the {' and '.join(t.upper() for t in tiers)} tier"
                results.append(res)
                continue
            try:
                FUNCS[cid](ctx, res)
                res.status = "failed" if res.failures() else "passed"
            except InputMissing as e:
                missing = str(e)
                res.findings = []
                if ctx.pre_baseline and not missing.startswith(R.SCHEMA_DIR):
                    res.status = "skipped"
                    res.reason = (f"pre-baseline (no baseline_commit in {R.SPECS_JSON}, SPEC-906-R-24): "
                                  f"{missing} is not present yet")
                else:
                    res.status = "error"
                    res.reason = f"required file missing: {missing} (SPEC-906-R-49)"
            except GitError as e:
                res.status = "error"
                res.reason = f"{e} (SPEC-906-R-49)"
            except Exception as e:  # fail closed on anything unexpected
                res.status = "error"
                res.reason = f"the check could not complete: {type(e).__name__}: {e} (SPEC-906-R-49)"
            res.duration = time.monotonic() - start
            results.append(res)
    finally:
        ctx.cleanup()
    return ctx, results


def result_records(ctx, results):
    """SPEC-901-R-03 result records, one per check (SPEC-906-R-48)."""
    repo = ctx.repo
    try:
        commit = repo.head()
        clean = repo.git("status", "--porcelain").strip() == ""
    except GitError:
        commit, clean = None, None
    runner = os.environ.get("GITHUB_RUN_ID")
    runner = f"GitHub Actions run {runner} job {os.environ.get('GITHUB_JOB', '')}" if runner else \
        f"LOCAL {socket.gethostname()}"
    out = []
    for r in results:
        title, reqs, _ = CHECKS[r.check]
        out.append({
            "test_id": f"T-906-{r.check}",
            "title": title,
            "requirements": reqs,
            "commit": commit,
            "tree_clean": clean,
            "flavour": "not applicable (repository check)",
            "platform": {"os": platform.platform(), "arch": platform.machine()},
            "toolchain": {"python": platform.python_version()},
            "tier": ctx.tier.upper(),
            "pre_baseline": ctx.pre_baseline,
            "status": r.status,
            "reason": r.reason,
            "cases": r.cases,
            "duration_s": round(r.duration, 3),
            "runner": runner,
            "findings": [f.as_dict() for f in r.findings],
            "not_run_parts": r.not_run_parts,
        })
    return out
