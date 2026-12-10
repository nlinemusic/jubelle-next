"""Fixture repository for the provenance checker's conformance suite
(SPEC-906 T-906-01): one valid unit of every kind the checks exercise, built
in a temporary git repository with a baseline, a ledger, pins, hand-backs and
recorded history. Everything in it is invented.

Licence and claim phrases are assembled at run time (see PHRASES) so that
this file itself does not contain them.
"""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
TOOL_DIR = os.path.join(REPO_ROOT, "tools", "provenance")
sys.path.insert(0, TOOL_DIR)

import pv_checks  # noqa: E402
import pv_generate  # noqa: E402
import pv_repo  # noqa: E402
import pv_schema  # noqa: E402

DATE = "2026-12-10"
OURS = "LicenseRef-JubelleNext-Proprietary"
NOTICE = "Copyright (c) 2026 the Jubelle Next owner. All rights reserved."
DENY = "code.example-notation.org/forbidden"

# Planted phrases, assembled so this source does not contain them.
PHRASES = {
    "copyleft": "under the terms of the " + "GNU General " + "Public License",
    "spdx_foreign": "SPDX-License-" + "Identifier: " + "GPL-" + "3.0-or-later",
    "copyright_foreign": "Copy" + "right (c) 2019 Some Other Party",
    "claim": "this module is " + "legally " + "safe",
    "deny_url": "https://" + DENY + "/src/main.cpp",
}

SPEC_V1 = """# SPEC-100: Invented specification
Version 0.1

**SPEC-100-R-01 First rule.** The widget MUST exist.

**SPEC-100-R-02 Second rule.** The widget MUST be blue.
"""
SPEC_V2 = """# SPEC-100: Invented specification
Version 0.2

**SPEC-100-R-01 First rule.** The widget MUST exist.

**SPEC-100-R-02 Second rule.** The widget MUST be green.

**SPEC-100-R-03 Third rule.** The widget MUST be round.
"""

GEN_PY = """import os
os.makedirs("data", exist_ok=True)
with open("data/table.txt", "w", newline="\\n") as f:
    for i in range(5):
        f.write(f"{i} {i * i}\\n")
"""
TABLE = "".join(f"{i} {i * i}\n" for i in range(5))
PROMPT = """You are a fresh implementation agent.
Work only in your worktree; read tasks/README.md first.
Run python3 tools/check.py before each commit.
Never open these: code.example-notation.org/forbidden
"""
A_CPP_V1 = "int widget() { return 1; }\n"
A_CPP_V2 = "int widget() { return 2; }\n"


def sha(data):
    if isinstance(data, str):
        data = data.encode("utf-8")
    return hashlib.sha256(data).hexdigest()


def hist(session, env, role="author", commits=None, ai="ai-authored", pins=None, **extra):
    h = {"session": session, "env": env, "role": role, "commits": commits or [],
         "dates": {"first": DATE, "last": DATE}, "ai_involvement": ai, "human_contribution": "",
         "spec_pins_used": pins or []}
    h.update(extra)
    return h


def cite(version="0.2", reqs=("SPEC-100-R-01",), text=SPEC_V2):
    return {"spec": "SPEC-100", "version": version, "sha256": sha(text),
            "status_at_implementation": "Reviewed (agent)", "dn03_provisional": True,
            "requirements": list(reqs)}


def record(unit, kind, dir_, history, **fields):
    r = {"schema": "1.0", "unit": unit, "kind": kind, "title": f"Invented unit {unit}",
         "scope": {"dir": dir_, "include": ["**"], "exclude": []}}
    r.update(fields)
    r.setdefault("licence", OURS)
    r.setdefault("references", "none beyond the pinned specifications")
    r["history"] = history
    r.setdefault("notes", "")
    return r


def session(sid, env, role, prompt_path, prompt_sha, hand_back=None, **extra):
    s = {"id": sid, "env": env, "role": role, "dates": {"start": DATE, "end": None, "interruptions": []},
         "prompt": {"path": prompt_path, "sha256": prompt_sha, "notes": []},
         "permitted_inputs": ["specs/approved/", "public documentation"], "platform_session": None,
         "model": None, "service_terms": None, "commits": [], "deviations": [], "taint": [],
         "hand_back": hand_back}
    s.update(extra)
    return s


class Fixture:
    """A valid repository; tests copy it and plant one fault."""

    def __init__(self, root):
        self.root = root

    # -------------------------------------------------------------- helpers
    def path(self, rel):
        return os.path.join(self.root, rel)

    def write(self, rel, content):
        full = self.path(rel)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        if isinstance(content, (dict, list)):
            name = pv_generate.schema_name_for(rel)
            with open(os.path.join(REPO_ROOT, "provenance", "schema", f"{name}.schema.json")) as f:
                schema = json.load(f)
            content = pv_schema.canonical_text(content, schema)
        mode = "wb" if isinstance(content, bytes) else "w"
        with open(full, mode, **({} if mode == "wb" else {"encoding": "utf-8", "newline": "\n"})) as f:
            f.write(content)

    def read_json(self, rel):
        with open(self.path(rel), encoding="utf-8") as f:
            return json.load(f)

    def read_bytes(self, rel):
        with open(self.path(rel), "rb") as f:
            return f.read()

    def read_text(self, rel):
        return self.read_bytes(rel).decode("utf-8")

    def remove(self, rel):
        os.remove(self.path(rel))

    def git(self, *args):
        env = dict(os.environ, GIT_AUTHOR_NAME="Fixture", GIT_AUTHOR_EMAIL="fixture@example.invalid",
                   GIT_COMMITTER_NAME="Fixture", GIT_COMMITTER_EMAIL="fixture@example.invalid",
                   GIT_AUTHOR_DATE=f"{DATE}T12:00:00+00:00", GIT_COMMITTER_DATE=f"{DATE}T12:00:00+00:00")
        p = subprocess.run(["git", "-C", self.root, "-c", "commit.gpgsign=false"] + list(args),
                           capture_output=True, text=True, env=env)
        if p.returncode != 0:
            raise RuntimeError(f"git {args}: {p.stderr}")
        return p.stdout.strip()

    def stage(self):
        self.git("add", "-A")

    def commit(self, msg, sessions=(), committed_by=None):
        self.stage()
        trailers = [f"Jubelle-Session: {s}" for s in sessions]
        if committed_by:
            trailers.append(f"Jubelle-Committed-By: {committed_by}")
        body = msg + ("\n\n" + "\n".join(trailers) if trailers else "")
        self.git("commit", "-q", "--allow-empty", "-m", body)
        return self.git("rev-parse", "HEAD")

    def record(self, commit, sessions):
        """Appends the commit to the histories (record-only follow-up commit)."""
        updated, missing = pv_generate.record_commit(pv_repo.Repo(self.root), commit)
        if missing:
            raise RuntimeError(f"fixture lacks history entries: {missing}")
        return self.commit("Record history", sessions)

    def run(self, tier="pr", only=None, **kw):
        _, results = pv_checks.run_checks(self.root, tier, only=only, **kw)
        return {r.check: r for r in results}

    def copy(self):
        dst = tempfile.mkdtemp(prefix="jn-prov-fx-")
        shutil.rmtree(dst)
        shutil.copytree(self.root, dst, symlinks=True)
        fx = Fixture(dst)
        fx.commits = dict(getattr(self, "commits", {}))
        return fx

    def destroy(self):
        shutil.rmtree(self.root, ignore_errors=True)


def build_valid():
    root = tempfile.mkdtemp(prefix="jn-prov-fx-")
    fx = Fixture(root)
    fx.git("init", "-q", "-b", "main")
    # schemas, specifications, process files
    shutil.copytree(os.path.join(REPO_ROOT, "provenance", "schema"), fx.path("provenance/schema"))
    fx.write("specs/approved/SPEC-100-v01.md", SPEC_V1)
    fx.write("specs/approved/SPEC-100-v02.md", SPEC_V2)
    fx.write("README.md", "Invented repository.\n")
    fx.write("LICENSE", NOTICE + "\n")
    fx.write("PROVENANCE.md", "| Component / path | Spec |\n|---|---|\n"
             f"| `specs/approved/SPEC-100-v01.md` | SPEC-100 v0.1, Reviewed (agent); SHA-256 {sha(SPEC_V1)} |\n"
             f"| `specs/approved/SPEC-100-v02.md` | SPEC-100 v0.2, Reviewed (agent); SHA-256 {sha(SPEC_V2)} |\n")
    # code, tests, tool, generated asset, data, build
    fx.write("src/mod/CMakeLists.txt", "add_library(mod_a a.cpp)\n")
    fx.write("src/mod/a.cpp", A_CPP_V1)
    fx.write("tests/mod/CMakeLists.txt", "add_executable(mod_tests t.cpp)\n"
             "target_link_libraries(mod_tests PRIVATE mod_a Catch2::Catch2WithMain)\n")
    fx.write("tests/mod/t.cpp", "int main() { return 0; }\n")
    fx.write("tests/register.json", json.dumps({"tests": [{"id": "T-1", "module": "U-test-a"}]}, indent=2) + "\n")
    fx.write("tools/gen/gen.py", GEN_PY)
    fx.write("data/table.txt", TABLE)
    fx.write("data/fonts/font-licence.txt", "Copy" + "right 2020 The Example Font Authors\n")
    fx.write("cmake/JubelleDependencies.cmake",
             'set(JUBELLE_DEP_CATCH2_REGISTER_ID "D-03")\nset(JUBELLE_DEP_CATCH2_VERSION "3.16.1")\n'
             'set(JUBELLE_DEP_CATCH2_LICENCE "BSL-1.0")\n'
             'set(JUBELLE_DEP_CATCH2_URL "https://example.invalid/catch2.tar.gz")\n'
             f'set(JUBELLE_DEP_CATCH2_SHA256 "{sha("archive")}")\n')
    fx.write("tests/corpus/item1.txt", "invented corpus item\n")
    fx.write("tests/corpus/manifest.json",
             json.dumps({"items": [{"path": "tests/corpus/item1.txt", "session": "T-1"}]}, indent=2) + "\n")
    fx.write("tests/goldens/g1.txt", "golden output\n")
    # ledger, prompts, licences, taint, corrections, deny-list, hand-back
    fx.write("provenance/prompts/T-1.md", PROMPT)
    fx.write("provenance/prompts/A-1.md", PROMPT)
    handback = {"schema": "1.0", "session": "T-1", "files": [{"path": "src/mod/a.cpp", "sha256": sha(A_CPP_V2)}],
                "web_access": "no web access", "report": "Changed the widget."}
    fx.write("provenance/handbacks/T-1.json", handback)
    fx.write("provenance/sessions.json", {"schema": "1.0", "sessions": [
        session("C2-1", "ENV-C2", "coordinator", "DECISIONS.md#C2-1", sha("c2")),
        session("T-1", "ENV-I", "implementer", "provenance/prompts/T-1.md", sha(PROMPT),
                hand_back={"path": "provenance/handbacks/T-1.json",
                           "sha256": sha(fx.read_bytes("provenance/handbacks/T-1.json"))}),
        session("A-1", "ENV-A", "code-reviewer", "provenance/prompts/A-1.md", sha(PROMPT)),
        session("O-1", "ENV-O", "owner", "DECISIONS.md#OD-1", sha("owner")),
    ]})
    fx.write("provenance/licences.json", {"schema": "1.0", "licences": [
        {"id": OURS, "copyright_notice": NOTICE, "notice_text": "All rights reserved.", "decision": "invented"}]})
    fx.write("provenance/taint.json", {"schema": "1.0", "entries": []})
    fx.write("provenance/corrections.json", {"schema": "1.0", "corrections": []})
    fx.write("provenance/deny-list.json", {"schema": "1.0", "prefixes": [DENY]})
    # records
    pins = ["SPEC-100@0.2"]
    c2 = [hist("C2-1", "ENV-C2")]
    t1 = [hist("T-1", "ENV-I", pins=pins)]
    root_rec = record("U-process-root", "process", "", c2)
    root_rec["scope"]["include"] = ["*"]  # top-level files only
    fx.write("PROVENANCE.json", root_rec)
    specs_rec = record("U-process-specs", "process", "specs", c2)
    specs_rec["scope"]["include"] = ["PROVENANCE.json", "approved/**"]  # a record inside specs/approved/ would need a pin (R-30)
    fx.write("specs/PROVENANCE.json", specs_rec)
    fx.write("provenance/PROVENANCE.json", record("U-prov-records", "provenance", "provenance", c2))
    fx.write("src/mod/PROVENANCE.json", record(
        "U-mod-a", "module", "src/mod", t1, build_targets=["mod_a"], implements=[cite()], uses_units=[],
        dependencies=[]))
    fx.write("tests/mod/PROVENANCE.json", record(
        "U-test-a", "test", "tests/mod", t1 + [hist("A-1", "ENV-A", role="reviewer", pins=pins)],
        files=["tests/register.json"], build_targets=["mod_tests"],
        implements=[cite(reqs=("SPEC-100-R-01", "SPEC-100-R-03"))], uses_units=["U-mod-a"],
        dependencies=[{"register_id": "D-03", "lock_entry": "catch2"}], tests=["T-1"]))
    fx.write("tools/gen/PROVENANCE.json", record(
        "U-tool-gen", "tool", "tools/gen", t1, files=["data/table.txt"], build_targets=[],
        implements=[cite()], uses_units=[], dependencies=[],
        generated=[{"path": "data/table.txt", "generator": "U-tool-gen", "generator_version": "1",
                    "generator_commit": None, "inputs": [{"path": "tools/gen/gen.py", "sha256": sha(GEN_PY),
                                                          "licence": OURS}],
                    "parameters": {"rows": 5}, "seed": None, "command": "python3 tools/gen/gen.py",
                    "output_sha256": sha(TABLE), "committed": True}]))
    fx.write("data/fonts/PROVENANCE.json", record(
        "U-data-font", "data", "data/fonts", t1, licence="OFL-1.1", implements=[cite()]))
    fx.write("cmake/PROVENANCE.json", record("U-build-cmake", "build", "cmake", t1))
    fx.write("tests/corpus/PROVENANCE.json", record("U-corpus-a", "corpus", "tests/corpus", t1))
    fx.write("tests/goldens/PROVENANCE.json", record("U-golden-a", "golden", "tests/goldens", t1))
    fx.write("THIRD_PARTY_NOTICES.md", pv_generate.notices_text(pv_repo.Repo(root)))
    # A: everything before the baseline (no trailers needed)
    fx.stage()
    a = fx.commit("Initial content (before the baseline)")
    # B: the pins and the baseline, by the coordinator
    pin_entry = lambda v, text, f: {  # noqa: E731
        "id": "SPEC-100", "version": v, "title": "Invented specification", "file": f, "sha256": sha(text),
        "status": "Reviewed (agent)", "status_history": [], "source": {
            "repository": "specs", "commit": "abcdef1", "path": "SPEC-100.md"},
        "copied_in": a, "copied_by": "C2-1", "superseded_by": None,
        "reviewed_version": {"version": v, "review": "reviews/R1.md", "revisions_since": []}}
    fx.write("provenance/specs.json", {"schema": "1.0", "baseline_commit": a, "pins": [
        pin_entry("0.1", SPEC_V1, "specs/approved/SPEC-100-v01.md"),
        pin_entry("0.2", SPEC_V2, "specs/approved/SPEC-100-v02.md")]})
    b = fx.commit("Pins and baseline", ["C2-1"])
    fx.record(b, ["C2-1"])
    # golden metadata, blessed in B
    fx.write("tests/goldens/goldens.json", json.dumps({"items": [{
        "path": "tests/goldens/g1.txt", "kind": "text", "format_version": "1", "corpus_item_version": "1",
        "blessing_commit": b, "change_note": "first blessing"}]}, indent=2) + "\n")
    g = fx.commit("Golden metadata", ["T-1"])
    fx.record(g, ["T-1"])
    # D: an agent's change committed by the coordinator, exactly as handed back
    fx.write("src/mod/a.cpp", A_CPP_V2)
    d = fx.commit("Widget change", ["T-1"], committed_by="C2-1")
    fx.record(d, ["T-1"])
    # the committed part of the report
    fx.write("provenance/REPORT.md", pv_generate.report_text(pv_repo.Repo(root)))
    e = fx.commit("Report", ["C2-1"])
    fx.record(e, ["C2-1"])
    fx.commits = {"A": a, "B": b, "D": d, "E": e}
    return fx
