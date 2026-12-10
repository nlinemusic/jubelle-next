"""Repository model for the provenance checker (SPEC-906 sections 5.1 to 5.5).

Loads tracked files, unit records, specification pins, the session ledger and
the other repository-level provenance files, and answers the questions the
checks ask (which unit owns a file, what a commit changed, ...).
Python standard library only.
"""
import hashlib
import json
import os
import re
import subprocess

SCHEMA_DIR = "provenance/schema"
SPECS_JSON = "provenance/specs.json"
SESSIONS_JSON = "provenance/sessions.json"
LICENCES_JSON = "provenance/licences.json"
TAINT_JSON = "provenance/taint.json"
CORRECTIONS_JSON = "provenance/corrections.json"
DENY_LIST_JSON = "provenance/deny-list.json"
PROMPTS_DIR = "provenance/prompts"
HANDBACKS_DIR = "provenance/handbacks"
SCAN_DIR = "provenance/scan"
REPORT_MD = "provenance/REPORT.md"
PROVENANCE_MD = "PROVENANCE.md"
NOTICES_MD = "THIRD_PARTY_NOTICES.md"
APPROVED_DIR = "specs/approved"
# [confirm] SPEC-906-R-35 / C-906-03: the lock is the CMake file of T-M01-00
# until the lock format is decided.
LOCK_FILE = "cmake/JubelleDependencies.cmake"
# [confirm] SPEC-901-R-13: the test register's file name is not fixed by the
# approved specifications.
TEST_REGISTER = "tests/register.json"
RECORD_NAME = "PROVENANCE.json"

OUR_LICENCE = "LicenseRef-JubelleNext-Proprietary"
KNOWN_SCHEMA_MAJOR = 1
ALLOWED_PIN_STATUS = ("Reviewed (agent)", "Approved (owner)")
SPEC_KINDS = ("module", "test", "tool", "data", "generated")
REQ_ID_RE = re.compile(
    r"(?:SPEC-\d{3}-(?:R|INV|RINV|T|P)-[A-Za-z0-9]+|ARCH-R-\d+|BT-R-\d+|(?:NOT|FIL|BUG|COM)-[A-Za-z0-9-]+)"
)


class InputMissing(Exception):
    """A file a check needs does not exist (SPEC-906-R-49)."""


class GitError(Exception):
    pass


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def version_key(v):
    try:
        return tuple(int(x) for x in v.split("."))
    except ValueError:
        return (0,)


def glob_to_regex(pattern):
    out = []
    i = 0
    while i < len(pattern):
        c = pattern[i]
        if pattern.startswith("**/", i):
            out.append("(?:.*/)?")
            i += 3
            continue
        if pattern.startswith("**", i):
            out.append(".*")
            i += 2
            continue
        if c == "*":
            out.append("[^/]*")
        elif c == "?":
            out.append("[^/]")
        else:
            out.append(re.escape(c))
        i += 1
    return re.compile("^" + "".join(out) + "$")


class Record:
    """One unit record (SPEC-906 Appendix A.1)."""

    def __init__(self, data, path, index):
        self.data = data
        self.path = path  # the PROVENANCE.json file holding it
        self.index = index  # position in a list file, or None
        self.unit = data.get("unit", f"<no unit id in {path}>")
        self.kind = data.get("kind", "")
        scope = data.get("scope") or {}
        self.dir = (scope.get("dir") or "").strip("/")
        self.include = [glob_to_regex(p) for p in scope.get("include", [])]
        self.exclude = [glob_to_regex(p) for p in scope.get("exclude", [])]
        self.files = [f.strip("/") for f in data.get("files", [])]

    def dir_claims(self, path):
        if self.dir in ("", "."):
            rel = path
        elif path.startswith(self.dir + "/"):
            rel = path[len(self.dir) + 1:]
        else:
            return False
        if not any(r.match(rel) for r in self.include):
            return False
        return not any(r.match(rel) for r in self.exclude)

    def dir_depth(self):
        return 0 if self.dir in ("", ".") else self.dir.count("/") + 1

    def history(self):
        return [h for h in self.data.get("history", []) if isinstance(h, dict)]


class Repo:
    def __init__(self, root):
        self.root = os.path.abspath(root)
        self._git_ok = None
        self._commit_cache = {}
        self.tracked = self._tracked_files()
        self.tracked_set = set(self.tracked)
        self.records, self.record_errors = self._load_records()
        self.units = {}
        for r in self.records:
            self.units.setdefault(r.unit, []).append(r)
        self.schemas = {}

    # ------------------------------------------------------------------ git
    def git(self, *args, binary=False, check=True):
        try:
            p = subprocess.run(["git", "-C", self.root] + list(args), capture_output=True, check=False)
        except OSError as e:
            raise GitError(f"git could not be run: {e}")
        if check and p.returncode != 0:
            raise GitError(f"git {' '.join(args)}: {p.stderr.decode('utf-8', 'replace').strip()}")
        return p.stdout if binary else p.stdout.decode("utf-8", "replace")

    def has_git(self):
        if self._git_ok is None:
            try:
                self.git("rev-parse", "--git-dir")
                self._git_ok = True
            except GitError:
                self._git_ok = False
        return self._git_ok

    def head(self):
        return self.git("rev-parse", "HEAD").strip()

    def is_shallow(self):
        return self.git("rev-parse", "--is-shallow-repository").strip() == "true"

    def commit_exists(self, commit):
        return subprocess.run(["git", "-C", self.root, "cat-file", "-e", commit + "^{commit}"],
                              capture_output=True).returncode == 0

    def file_at(self, commit, path):
        p = subprocess.run(["git", "-C", self.root, "show", f"{commit}:{path}"], capture_output=True)
        return p.stdout if p.returncode == 0 else None

    def rev_list(self, rng):
        out = self.git("rev-list", "--reverse", rng)
        return [c for c in out.split() if c]

    def commit_info(self, commit):
        """Trailers, message and changed files of one commit."""
        if commit in self._commit_cache:
            return self._commit_cache[commit]
        msg = self.git("log", "-1", "--format=%B", commit)
        trailers = self.git("log", "-1", "--format=%(trailers:only,unfold)", commit)
        sessions, committed_by = [], []
        for line in trailers.splitlines():
            m = re.match(r"^Jubelle-Session:\s*(.+?)\s*$", line)
            if m:
                sessions += [s.strip() for s in m.group(1).split(",") if s.strip()]
            m = re.match(r"^Jubelle-Committed-By:\s*(.+?)\s*$", line)
            if m:
                committed_by.append(m.group(1).strip())
        parents = self.git("log", "-1", "--format=%P", commit).split()
        if parents:
            raw = self.git("diff-tree", "-r", "--no-commit-id", "--name-status", "--no-renames", "-z",
                           parents[0], commit)
        else:
            raw = self.git("diff-tree", "-r", "--no-commit-id", "--name-status", "--no-renames", "-z",
                           "--root", commit)
        parts = [p for p in raw.split("\0") if p != ""]
        changed = {}
        for i in range(0, len(parts) - 1, 2):
            changed[parts[i + 1]] = parts[i]
        date = self.git("log", "-1", "--format=%cs", commit).strip()
        info = {"commit": commit, "message": msg, "sessions": sessions, "committed_by": committed_by,
                "changed": changed, "date": date}
        self._commit_cache[commit] = info
        return info

    def file_session_marks(self):
        """For each tracked file: True when some commit that touched it carries
        a Jubelle-Session line (an attributed authoring session), else False.
        Lenient on trailer layout: used only for the pre-baseline state."""
        out = self.git("log", "--format=%x01%H%x02%B%x03", "--name-only", "--no-renames")
        marks = {}
        for chunk in out.split("\x01")[1:]:
            head, _, rest = chunk.partition("\x02")
            body, _, names = rest.partition("\x03")
            attributed = re.search(r"(?m)^Jubelle-Session:\s*\S+", body) is not None
            for name in names.split("\n"):
                name = name.strip()
                if name:
                    marks[name] = marks.get(name, False) or attributed
        return marks

    # ---------------------------------------------------------------- files
    def _tracked_files(self):
        try:
            out = self.git("ls-files", "-z")
            return sorted(p for p in out.split("\0") if p)
        except GitError:
            files = []
            for dirpath, dirnames, filenames in os.walk(self.root):
                dirnames[:] = [d for d in dirnames if d != ".git"]
                for n in filenames:
                    files.append(os.path.relpath(os.path.join(dirpath, n), self.root).replace(os.sep, "/"))
            return sorted(files)

    def exists(self, path):
        return os.path.isfile(os.path.join(self.root, path))

    def read_bytes(self, path):
        with open(os.path.join(self.root, path), "rb") as f:
            return f.read()

    def read_text(self, path):
        return self.read_bytes(path).decode("utf-8")

    def sha256(self, path):
        return sha256_bytes(self.read_bytes(path))

    def load_json(self, path, required=True):
        if not self.exists(path):
            if required:
                raise InputMissing(path)
            return None
        return json.loads(self.read_text(path))

    def schema(self, name):
        if name not in self.schemas:
            path = f"{SCHEMA_DIR}/{name}.schema.json"
            if not self.exists(path):
                raise InputMissing(path)
            self.schemas[name] = json.loads(self.read_text(path))
        return self.schemas[name]

    def list_dir_files(self, prefix):
        prefix = prefix.rstrip("/") + "/"
        return [p for p in self.tracked if p.startswith(prefix)]

    # -------------------------------------------------------------- records
    def _load_records(self):
        records, errors = [], []
        for path in self.tracked:
            if os.path.basename(path) != RECORD_NAME or not self.exists(path):
                continue
            try:
                data = json.loads(self.read_bytes(path).decode("utf-8"))
            except (UnicodeDecodeError, ValueError) as e:
                errors.append((path, str(e)))
                continue
            items = data if isinstance(data, list) else [data]
            for i, item in enumerate(items):
                if isinstance(item, dict):
                    records.append(Record(item, path, i if isinstance(data, list) else None))
                else:
                    errors.append((path, "a record must be a JSON object"))
        return records, errors

    def owners(self, path):
        """All claims on 'path' as (specificity, record). Explicit 'files'
        entries outrank directory claims; deeper directories outrank
        shallower ones (SPEC-906-R-02)."""
        claims = []
        for r in self.records:
            if path in r.files:
                claims.append(((1, 10 ** 6), r))
            elif r.dir_claims(path):
                claims.append(((0, r.dir_depth()), r))
        return claims

    def owner(self, path):
        claims = self.owners(path)
        if not claims:
            return None
        best = max(c[0] for c in claims)
        top = [r for s, r in claims if s == best]
        return top[0] if len(top) == 1 else None

    # ----------------------------------------------------------------- pins
    def baseline(self):
        specs = self.load_json(SPECS_JSON, required=False)
        if isinstance(specs, dict):
            return specs.get("baseline_commit")
        return None

    def pins(self):
        """(source, pins). Pins come from provenance/specs.json; until that
        file exists they are read from the PROVENANCE.md table, which records
        ID, version, status and SHA-256 of every copy (C-906-05)."""
        specs = self.load_json(SPECS_JSON, required=False)
        if specs is not None:
            return SPECS_JSON, [p for p in specs.get("pins", []) if isinstance(p, dict)]
        if not self.exists(PROVENANCE_MD):
            raise InputMissing(f"{SPECS_JSON} (or {PROVENANCE_MD})")
        return PROVENANCE_MD, parse_provenance_md(self.read_text(PROVENANCE_MD))

    def pinned_text(self, pin):
        """The bytes of a pinned copy: from the working tree when the hash
        matches, else from git history at its copied_in commit (R-31)."""
        path = pin.get("file")
        if path and self.exists(path) and self.sha256(path) == pin.get("sha256"):
            return self.read_bytes(path)
        commit = pin.get("copied_in")
        if commit and path and self.has_git():
            data = self.file_at(commit, path)
            if data is not None and sha256_bytes(data) == pin.get("sha256"):
                return data
        return None

    # -------------------------------------------------------------- ledger
    def ledger(self):
        data = self.load_json(SESSIONS_JSON)
        return {s.get("id"): s for s in data.get("sessions", []) if isinstance(s, dict)}

    # ---------------------------------------------------------------- lock
    def lock(self):
        """Lock entries parsed from the CMake lock file: set(JUBELLE_DEP_<KEY>_<FIELD> "value")."""
        if not self.exists(LOCK_FILE):
            raise InputMissing(LOCK_FILE)
        entries = {}
        for m in re.finditer(r'set\(\s*JUBELLE_DEP_([A-Z0-9]+)_([A-Z0-9_]+)\s+"([^"]*)"\s*\)',
                             self.read_text(LOCK_FILE)):
            key, field, value = m.group(1).lower(), m.group(2).lower(), m.group(3)
            entries.setdefault(key, {"name": key})[field] = value
        return entries


def parse_provenance_md(text):
    """Pins from the PROVENANCE.md table rows for files in specs/approved/."""
    pins = []
    for line in text.splitlines():
        if not line.startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 2:
            continue
        m = re.search(r"`(specs/approved/[^`]+)`", cells[0])
        if not m:
            continue
        desc = cells[1]
        idm = re.search(r"\b(SPEC-\d{3}) v(\d+\.\d+)", desc)
        shm = re.search(r"SHA-256\s+([0-9a-f]{64})", desc)
        statuses = [(desc.find(s), s) for s in ALLOWED_PIN_STATUS if s in desc]
        pins.append({
            "id": idm.group(1) if idm else None,
            "version": idm.group(2) if idm else None,
            "file": m.group(1),
            "sha256": shm.group(1) if shm else None,
            "status": min(statuses)[1] if statuses else None,
        })
    return pins
