"""The scan report (SPEC-906 section 5.12, Appendix B) and its validator
(R-80).

The report holds no free text: every string is a pattern or an enumeration
value, every path exists in the subject snapshot and every line range lies
within its file. build_report() reduces a run to the report; validate()
checks a report text and returns the list of problems (empty when valid).
A report with any problem must not leave the VE.
"""
import datetime
import json
import re

import ssengine as E

SCHEMA = "1.0"
LIMITS = ("The similarity scan looks for copied code text. It cannot detect copied ideas or code "
          "from outside its comparison collection, and it is not a legal clearance.")
GROUPS = ("G1", "G2", "G3", "G4")
LANES_ALL = ("L-TOK", "L-TXT", "L-HASH", "L-ID", "L-AST")
SKIP_REASONS = ("binary", "encoding", "parser-failure", "too-large")
CLASSES = ("F0", "F1", "F2", "F3")
STATES = ("pending", "F2", "F3")
PROPOSED = ("F0", "F1", "F2", "F3", "none")
REASONS = ("idiom", "public-standard-derived", "registered-dependency", "coincidental-short",
           "structure-and-names-match", "long-verbatim", "comment-verbatim", "data-file-identical",
           "distinctive-identifiers", "owner-specified-text", "under-review")
STATUSES = ("no match", "matches under review", "not run")
TOOL_NAMES = (E.TOOL_NAME,)
COUNT_KEYS = ("candidates", "F0", "F1", "F2", "F3", "pending", "remembered_dismissals")
TEST_IDS = ("CT1", "CT2", "CT3", "CT4", "CT5", "CT6", "CT7")
TEST_ANSWERS = ("yes", "no", "unsure", "not-applied")
CHOICE_KINDS = ("a", "b", "c", "d", "e", "f", "g")
# Fixed list of standards a finding may name (R-138 outward part): the
# public-standard sources loaded under R-76 (b).
STANDARDS = ("RFC 4648",)
RE_REQ = re.compile(r"(SPEC|ARCH|BR)-\d{3}-R-\d{2,3}|ARCH-R-\d{2,3}")

RE_RUN = re.compile(r"S-\d{8}-\d{3}")
RE_GATE = re.compile(r"M(0[1-9]|1\d|2[0-3])|REL-\d+\.\d+\.\d+(-(alpha|beta|rc)\d*)?|INTERIM")
RE_HEX40 = re.compile(r"[0-9a-f]{40}")
RE_HEX64 = re.compile(r"[0-9a-f]{64}")
RE_CV = re.compile(r"CV-\d{3}")
RE_CF = re.compile(r"CF-\d{3}")
RE_CAL = re.compile(r"CAL-\d{3}")
RE_DATE = re.compile(r"\d{4}-\d{2}-\d{2}")
RE_VERSION = re.compile(r"\d+(\.\d+){0,3}(-?(alpha|beta|rc)\d*)?|[0-9a-f]{40}")
RE_TOOL_VERSION = re.compile(r"\d+\.\d+(\.\d+)?")
PARAM_KEYS = E.Params.FIELDS


class ReportError(ValueError):
    pass


# ---------------------------------------------------------------- building (R-79)
def build_report(rr, ix, subject, *, run_id, gate, commit, corpus_version, manifest_sha256, triage=None,
                 previous_report_sha256=None, filter_version=None):
    """Reduces a run (ssrun.RunResult) to the report of Appendix B. 'triage'
    maps candidate IDs of the VE-internal record to {"proposed_class",
    "reason", "decided_class"} (R-85, R-86)."""
    import ssrun
    triage = triage or {}
    cands = ssrun.candidates_record(rr, ix)
    counts = {lane: dict.fromkeys(COUNT_KEYS, 0) for lane in E.LANES}
    findings = []
    for c in cands:
        t = triage.get(c["id"], {})
        decided = t.get("decided_class")
        cnt = counts[c["lane"]]
        cnt["candidates"] += 1
        if decided in CLASSES:
            cnt[decided] += 1
        else:
            cnt["pending"] += 1
        if decided in ("F0", "F1"):
            continue  # R-79: F0 and F1 leave only as counts
        findings.append({
            "lane": c["lane"], "path": c["path"], "lines": list(c["lines"]), "size": c["size"],
            "size_unit": c["size_unit"], "similarity_pct": c["similarity_pct"],
            "group": [g for g in c["groups"] if g in GROUPS],
            "state": decided if decided in ("F2", "F3") else "pending",
            "proposed_class": t.get("proposed_class", c["proposed_class"]),
            "reason": t.get("reason", c["proposed_reason"]),
            "tests": finding_tests(c, t.get("tests")),
        })
    findings.sort(key=lambda f: (f["path"], f["lines"], f["lane"]))
    for n, f in enumerate(findings, 1):
        f["id"] = f"F-{run_id}-{n:03d}"
    groups = {}
    for info in ix.items.values():
        if info["group"] in GROUPS:
            groups.setdefault(info["group"], []).append({"project": info["project"], "version": info["version"]})
    for g in groups:
        groups[g].sort(key=lambda x: (x["project"], x["version"]))
    cal = rr.calibration or {}
    report = {
        "schema": SCHEMA,
        "run_id": run_id,
        "gate": gate,
        "subject": {"commit": commit, "snapshot_sha256": subject.snapshot_sha256, "spec_snapshot_commit": None},
        "corpus": {"version": corpus_version, "manifest_sha256": manifest_sha256, "groups": groups},
        "tools": [{"name": E.TOOL_NAME, "version": E.TOOL_VERSION, "sha256": E.tool_sha256()}],
        "parameters": ix.params.as_dict(),
        "filter_version": filter_version or ix.filter_version,
        "calibration": {"version": cal.get("version", "CAL-000"), "date": cal.get("date", "1970-01-01"),
                        "result": "pass" if cal.get("result") == "pass" else "fail"},
        "canary": rr.canary,
        "index_check": rr.index_check,
        "self_recall": dict(rr.self_recall),
        "coverage": {lane: {"files_examined": v["files_examined"],
                            "files_skipped": sorted(v["files_skipped"], key=lambda s: (s["path"], s["reason"]))}
                     for lane, v in rr.coverage.items()},
        "counts": counts,
        "findings": findings,
        "status": status_of(rr, findings),
        "previous_report_sha256": previous_report_sha256,
        "limits": LIMITS,
    }
    return report


def finding_tests(c, given=None):
    """Appendix B 'tests' (R-138 outward part). The tooling fills only what
    it measures, on our side: type1_t (a type-1 stretch of at least t tokens)
    and span (R-137 Rules). The test answers, the CT-3 counts, the
    requirement IDs and the standard are the operator's (R-137, R-85): until
    the triage supplies them every test is 'not-applied', the counts are 0
    and the lists are empty."""
    given = given or {}
    out = {k: given.get(k, "not-applied") for k in TEST_IDS}
    out["arbitrary_choices"] = {k: int((given.get("arbitrary_choices") or {}).get(k, 0)) for k in CHOICE_KINDS}
    out["requirements"] = list(given.get("requirements", []))
    out["standard"] = given.get("standard")
    out["type1_t"] = bool(c["type1_at_least_t"])
    out["span"] = int(c["span_tokens"] or 0)
    return out


def status_of(rr, findings):
    """R-97: 'not run' for any run error; 'matches under review' while a
    candidate is pending or an F2 or F3 finding is open; else 'no match'."""
    if rr.errors:
        return "not run"
    if findings:
        return "matches under review"
    return "no match"


def dumps(report):
    return json.dumps(report, indent=2, sort_keys=True, ensure_ascii=True) + "\n"


# ---------------------------------------------------------------- validation (R-80)
def _no_dupes(pairs):
    keys = [k for k, _ in pairs]
    if len(keys) != len(set(keys)):
        raise ReportError("duplicate key in an object")
    return dict(pairs)


def _reject_constant(name):
    raise ReportError(f"non-finite number {name}")


def validate_text(text, subject_lines, projects):
    """Validates a report given as JSON text. 'subject_lines' maps every path
    of the subject snapshot to its line count; 'projects' is the fixed list of
    corpus project names kept with the deny-list."""
    try:
        report = json.loads(text, object_pairs_hook=_no_dupes, parse_constant=_reject_constant)
    except (ValueError, ReportError) as e:
        return [f"not valid JSON: {type(e).__name__}"]
    return validate(report, subject_lines, projects)


def validate(report, subject_lines, projects):
    errs = []
    v = _V(errs, subject_lines, set(projects))
    v.obj(report, "$", {
        "schema": lambda x, p: v.const(x, p, SCHEMA),
        "run_id": lambda x, p: v.pat(x, p, RE_RUN),
        "gate": lambda x, p: v.pat(x, p, RE_GATE),
        "subject": lambda x, p: v.obj(x, p, {
            "commit": lambda y, q: v.pat(y, q, RE_HEX40),
            "snapshot_sha256": lambda y, q: v.pat(y, q, RE_HEX64),
            "spec_snapshot_commit": lambda y, q: y is None or v.pat(y, q, RE_HEX40)}),
        "corpus": lambda x, p: v.obj(x, p, {
            "version": lambda y, q: v.pat(y, q, RE_CV),
            "manifest_sha256": lambda y, q: v.pat(y, q, RE_HEX64),
            "groups": v.groups}),
        "tools": lambda x, p: v.arr(x, p, lambda y, q: v.obj(y, q, {
            "name": lambda z, r: v.enum(z, r, TOOL_NAMES),
            "version": lambda z, r: v.pat(z, r, RE_TOOL_VERSION),
            "sha256": lambda z, r: v.pat(z, r, RE_HEX64)}), min_items=1),
        "parameters": lambda x, p: v.obj(x, p, {k: v.nonneg for k in PARAM_KEYS}),
        "filter_version": lambda x, p: v.pat(x, p, RE_CF),
        "calibration": lambda x, p: v.obj(x, p, {
            "version": lambda y, q: v.pat(y, q, RE_CAL),
            "date": v.date,
            "result": lambda y, q: v.enum(y, q, ("pass", "fail"))}),
        "canary": lambda x, p: v.enum(x, p, ("detected", "missed")),
        "index_check": lambda x, p: v.enum(x, p, ("pass", "fail")),
        "self_recall": lambda x, p: v.obj(x, p, {"found": v.nonneg, "sampled": v.nonneg}),
        "coverage": lambda x, p: v.lane_map(x, p, lambda y, q: v.obj(y, q, {
            "files_examined": v.nonneg,
            "files_skipped": lambda z, r: v.arr(z, r, lambda s, t: v.obj(s, t, {
                "path": v.path, "reason": lambda u, w: v.enum(u, w, SKIP_REASONS)}))})),
        "counts": lambda x, p: v.lane_map(x, p, lambda y, q: v.obj(y, q, {k: v.nonneg for k in COUNT_KEYS})),
        "findings": lambda x, p: v.arr(x, p, v.finding),
        "status": lambda x, p: v.enum(x, p, STATUSES),
        "previous_report_sha256": lambda x, p: x is None or v.pat(x, p, RE_HEX64),
        "limits": lambda x, p: v.const(x, p, LIMITS),
    })
    if not errs:
        _consistency(report, errs)
    return errs


def _consistency(r, errs):
    run = r["run_id"]
    for i, f in enumerate(r["findings"]):
        if not f["id"].startswith(f"F-{run}-"):
            errs.append(f"$.findings[{i}].id: does not belong to run {run}")
        if f["state"] == "pending" and f["reason"] not in REASONS:
            errs.append(f"$.findings[{i}].reason: unknown")
    sr = r["self_recall"]
    if sr["found"] > sr["sampled"]:
        errs.append("$.self_recall: found exceeds sampled")
    if r["status"] == "no match":
        if r["findings"] or r["canary"] != "detected" or r["index_check"] != "pass" \
                or sr["found"] != sr["sampled"] or r["calibration"]["result"] != "pass":
            errs.append("$.status: 'no match' contradicts the run's other fields")
    ids = [f["id"] for f in r["findings"]]
    if len(ids) != len(set(ids)):
        errs.append("$.findings: duplicate finding ID")


class _V:
    def __init__(self, errs, lines, projects):
        self.errs, self.lines, self.projects = errs, lines, projects

    def err(self, p, msg):
        self.errs.append(f"{p}: {msg}")
        return False

    def obj(self, x, p, spec):
        if not isinstance(x, dict):
            return self.err(p, "must be an object")
        extra = set(x) - set(spec)
        missing = set(spec) - set(x)
        for k in sorted(extra):
            self.err(f"{p}.<extra>", "additional property not allowed")
        for k in sorted(missing):
            self.err(f"{p}.{k}", "missing")
        for k, f in spec.items():
            if k in x:
                f(x[k], f"{p}.{k}")
        return True

    def arr(self, x, p, item, min_items=0):
        if not isinstance(x, list):
            return self.err(p, "must be an array")
        if len(x) < min_items:
            self.err(p, "too few items")
        for i, y in enumerate(x):
            item(y, f"{p}[{i}]")
        return True

    def pat(self, x, p, rx):
        if not isinstance(x, str) or not rx.fullmatch(x):
            return self.err(p, "does not match its pattern")
        return True

    def enum(self, x, p, values):
        if not isinstance(x, str) or x not in values:
            return self.err(p, "not in its enumeration")
        return True

    def const(self, x, p, value):
        if x != value:
            return self.err(p, "must be the fixed value")
        return True

    def nonneg(self, x, p):
        if type(x) is not int or x < 0:
            return self.err(p, "must be a non-negative integer")
        return True

    def date(self, x, p):
        if not self.pat(x, p, RE_DATE):
            return False
        try:
            datetime.date.fromisoformat(x)
        except ValueError:
            return self.err(p, "not a calendar date")
        return True

    def path(self, x, p):
        if not isinstance(x, str) or x not in self.lines:
            return self.err(p, "path not in the subject snapshot")
        return True

    def lane_map(self, x, p, item):
        if not isinstance(x, dict):
            return self.err(p, "must be an object")
        for k in x:
            if k not in LANES_ALL:
                self.err(f"{p}.<key>", "lane not in its enumeration")
        for k in E.REQUIRED_LANES:
            if k not in x:
                self.err(f"{p}.{k}", "missing")
        for k in sorted(x):
            if k in LANES_ALL:
                item(x[k], f"{p}.{k}")
        return True

    def groups(self, x, p):
        if not isinstance(x, dict):
            return self.err(p, "must be an object")
        for k in x:
            if k not in GROUPS:
                self.err(f"{p}.<key>", "group not in its enumeration")
        for k in sorted(x):
            if k in GROUPS:
                self.arr(x[k], f"{p}.{k}", lambda y, q: self.obj(y, q, {
                    "project": lambda z, r: self.enum(z, r, tuple(self.projects)),
                    "version": lambda z, r: self.pat(z, r, RE_VERSION)}), min_items=1)
        return True

    def finding(self, x, p):
        ok = self.obj(x, p, {
            "id": lambda y, q: self.pat(y, q, re.compile(r"F-S-\d{8}-\d{3}-\d{3}")),
            "path": self.path,
            "lines": self.line_pair,
            "lane": lambda y, q: self.enum(y, q, LANES_ALL),
            "size": self.nonneg,
            "size_unit": lambda y, q: self.enum(y, q, ("tokens", "lines")),
            "similarity_pct": self.pct,
            "group": self.group_list,
            "state": lambda y, q: self.enum(y, q, STATES),
            "proposed_class": lambda y, q: self.enum(y, q, PROPOSED),
            "reason": lambda y, q: self.enum(y, q, REASONS),
            "tests": self.tests,
        })
        if ok and isinstance(x.get("path"), str) and x["path"] in self.lines and isinstance(x.get("lines"), list) \
                and len(x["lines"]) == 2 and all(type(n) is int for n in x["lines"]):
            a, b = x["lines"]
            if b > max(self.lines[x["path"]], 1):
                self.err(f"{p}.lines", "beyond the end of the file")
        return ok

    def tests(self, x, p):
        spec = {k: (lambda y, q: self.enum(y, q, TEST_ANSWERS)) for k in TEST_IDS}
        spec.update({
            "arbitrary_choices": lambda y, q: self.obj(y, q, {k: self.nonneg for k in CHOICE_KINDS}),
            "requirements": lambda y, q: self.arr(y, q, lambda z, r: self.pat(z, r, RE_REQ)),
            "standard": lambda y, q: y is None or self.enum(y, q, STANDARDS),
            "type1_t": lambda y, q: type(y) is bool or self.err(q, "must be a boolean"),
            "span": self.nonneg,
        })
        return self.obj(x, p, spec)

    def line_pair(self, x, p):
        if not (isinstance(x, list) and len(x) == 2 and all(type(n) is int for n in x)):
            return self.err(p, "must be [first, last]")
        if not 1 <= x[0] <= x[1]:
            return self.err(p, "not a valid line range")
        return True

    def pct(self, x, p):
        if type(x) is not int or not 0 <= x <= 100:
            return self.err(p, "must be an integer from 0 to 100")
        return True

    def group_list(self, x, p):
        if not isinstance(x, list) or not x or len(set(map(str, x))) != len(x):
            return self.err(p, "must be a non-empty list of distinct groups")
        for i, g in enumerate(x):
            self.enum(g, f"{p}[{i}]", GROUPS)
        return True
