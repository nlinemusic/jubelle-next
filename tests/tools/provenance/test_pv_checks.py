"""SPEC-906 T-906-01: conformance suite of the provenance checker.

A valid fixture repository (fixture.py) passes every check; each test copies
it, plants one fault and asserts that the right check reports it with the
right file and rule (SPEC-906-R-48 to R-52). Test names carry the SPEC-906
test or requirement IDs they cover.
"""
import json
import os
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fixture as F  # noqa: E402
from fixture import pv_checks, pv_generate, pv_repo, pv_schema  # noqa: E402

VALID = None


def setUpModule():
    global VALID
    VALID = F.build_valid()


def tearDownModule():
    if VALID:
        VALID.destroy()


class Base(unittest.TestCase):
    def setUp(self):
        self.fx = VALID.copy()

    def tearDown(self):
        self.fx.destroy()

    def run_one(self, check, tier="pr", **kw):
        return self.fx.run(tier, only={check}, **kw)[check]

    def assertFails(self, check, path_part, rule, tier="pr", **kw):
        self.fx.stage()
        r = self.run_one(check, tier, **kw)
        self.assertEqual(r.status, "failed", f"{check} should fail: {r.reason} {[f.text() for f in r.findings]}")
        hits = [f for f in r.failures() if path_part in (f.path or "") and f.rule == rule]
        self.assertTrue(hits, f"expected a {rule} failure on {path_part}; got {[f.text() for f in r.findings]}")
        for f in r.failures():  # SPEC-906-R-50: plain messages name the file, the rule and a fix
            self.assertTrue(f.rule.startswith("SPEC-906-R-") and f.message, f.text())
        return r

    def assertPasses(self, check, tier="pr", **kw):
        self.fx.stage()
        r = self.run_one(check, tier, **kw)
        self.assertEqual(r.status, "passed", f"{check}: {r.reason} {[f.text() for f in r.findings]}")
        return r

    def edit_json(self, rel, fn):
        data = self.fx.read_json(rel)
        fn(data)
        self.fx.write(rel, data)

    def add_session(self, s):
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"].append(s))


def scan_record(commit, status="no match", canary="detected"):
    return {"schema": "1.0", "run_id": "S-2026-12-10-001", "gate": "M01",
            "subject": {"commit": commit, "snapshot_sha256": F.sha("snap"), "spec_snapshot_commit": None},
            "canary": canary, "index_check": "pass", "self_recall": {"found": 20, "sampled": 20},
            "status": status, "split_canary": "detected", "findings": [],
            "calibration": {"result": "pass"},
            "counts": {lane: dict(candidates=0, F0=0, F1=0, F2=0, F3=0, pending=0)
                       for lane in ("L-TOK", "L-HASH", "L-TXT")},
            "consistency": dict(f0_population=0, f0_rechecked=0, calibration_items=4),
            "gate_evidence": dict(kind="first", result="pass", open_flags=[], reclassify=[],
                                  validated=True, reviews_complete=True, owner_batch=True,
                                  D1=True, D2=True, D3=True, D4=True, investigations=True)}


def write_sbom(fx, shipped_sha=None):
    shipped = tempfile.mkdtemp(prefix="jn-prov-ship-")
    with open(os.path.join(shipped, "app"), "wb") as f:
        f.write(b"binary")
    sbom = os.path.join(shipped, "sbom.spdx.json")
    with open(sbom, "w") as f:
        json.dump({"spdxVersion": "SPDX-2.3", "packages": [], "files": [
            {"fileName": "./app", "checksums": [{"algorithm": "SHA256",
                                                 "checksumValue": shipped_sha or F.sha(b"binary")}]}]}, f)
    return sbom, shipped


class ValidFixture(Base):
    def test_T906_01_valid_fixture_passes_every_check_at_every_tier(self):
        head = self.fx.git("rev-parse", "HEAD")
        self.fx.write("provenance/scan/S-1.json", scan_record(head))
        self.fx.stage()
        sbom, shipped = write_sbom(self.fx)
        for tier in pv_checks.TIERS:
            res = self.fx.run(tier, sbom=sbom, shipped_dir=shipped)
            for cid, r in res.items():
                self.assertIn(r.status, ("passed", "skipped"), f"{tier} {cid}: {r.reason} "
                              f"{[f.text() for f in r.findings]}")
                self.assertFalse(r.failures())
                if r.status == "skipped":
                    self.assertNotIn(tier, pv_checks.CHECKS[cid][2])
        self.assertEqual({k: r.status for k, r in self.fx.run("release", sbom=sbom, shipped_dir=shipped).items()},
                         {k: "passed" for k in pv_checks.CHECKS})

    def test_SPEC906_R48_every_check_has_a_result_record(self):
        ctx, results = pv_checks.run_checks(self.fx.root, "pr")
        recs = pv_checks.result_records(ctx, results)
        self.assertEqual([r["test_id"] for r in recs], [f"T-906-{c}" for c in pv_checks.CHECKS])
        for r in recs:
            for key in ("requirements", "commit", "tree_clean", "platform", "status", "cases", "duration_s",
                        "runner"):
                self.assertIn(key, r)


class PV01Coverage(Base):
    def test_T906_02_file_outside_every_scope_fails(self):
        self.fx.write("orphan/x.txt", "x\n")
        self.assertFails("PV-01", "orphan/x.txt", "SPEC-906-R-01")

    def test_T906_02_file_in_two_equal_scopes_fails(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d.__setitem__("files", ["README.md"]))
        self.edit_json("tools/gen/PROVENANCE.json", lambda d: d["files"].append("README.md"))
        self.assertFails("PV-01", "README.md", "SPEC-906-R-02")

    def test_T906_02_untracked_build_output_is_ignored(self):
        os.makedirs(self.fx.path("build"))
        with open(self.fx.path("build/out.o"), "w") as f:
            f.write("object")
        with open(self.fx.path(".git/info/exclude"), "a") as f:
            f.write("build/\n")
        self.assertPasses("PV-01")

    def test_SPEC906_R02_files_entry_must_be_tracked(self):
        self.edit_json("tools/gen/PROVENANCE.json", lambda d: d["files"].append("data/missing.txt"))
        self.assertFails("PV-01", "tools/gen/PROVENANCE.json", "SPEC-906-R-02")

    def test_SPEC906_R02_explicit_file_outranks_directory_claim(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d.__setitem__("files", ["tests/mod/t.cpp"]))
        self.assertPasses("PV-01")


class PV02WellFormed(Base):
    def test_SPEC906_R15_invalid_json_fails(self):
        with open(self.fx.path("src/mod/PROVENANCE.json"), "a") as f:
            f.write("{")
        self.assertFails("PV-02", "src/mod/PROVENANCE.json", "SPEC-906-R-15")

    def test_SPEC906_R05_missing_required_field_fails(self):
        data = self.fx.read_json("src/mod/PROVENANCE.json")
        del data["licence"]
        with open(self.fx.path("src/mod/PROVENANCE.json"), "w") as f:
            f.write(json.dumps(data, indent=2) + "\n")
        self.assertFails("PV-02", "src/mod/PROVENANCE.json", "SPEC-906-R-05")

    def test_SPEC906_R15_non_canonical_layout_fails(self):
        data = self.fx.read_json("cmake/PROVENANCE.json")
        with open(self.fx.path("cmake/PROVENANCE.json"), "w") as f:
            f.write(json.dumps(data, indent=4, sort_keys=True) + "\n")
        self.assertFails("PV-02", "cmake/PROVENANCE.json", "SPEC-906-R-15")

    def test_SPEC906_R15_byte_order_mark_and_crlf_fail(self):
        raw = self.fx.read_bytes("cmake/PROVENANCE.json")
        with open(self.fx.path("cmake/PROVENANCE.json"), "wb") as f:
            f.write(b"\xef\xbb\xbf" + raw)
        self.assertFails("PV-02", "cmake/PROVENANCE.json", "SPEC-906-R-15")
        with open(self.fx.path("cmake/PROVENANCE.json"), "wb") as f:
            f.write(raw.replace(b"\n", b"\r\n"))
        self.assertFails("PV-02", "cmake/PROVENANCE.json", "SPEC-906-R-15")

    def test_SPEC906_R18_unknown_major_version_fails(self):
        self.edit_json("cmake/PROVENANCE.json", lambda d: d.__setitem__("schema", "2.0"))
        self.assertFails("PV-02", "cmake/PROVENANCE.json", "SPEC-906-R-18")

    def test_SPEC906_R18_ledger_validates_against_its_schema(self):
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"][0].__setitem__("role", "wizard"))
        self.assertFails("PV-02", "provenance/sessions.json", "SPEC-906-R-18")

    def test_SPEC906_R03_duplicate_unit_id_fails(self):
        self.edit_json("cmake/PROVENANCE.json", lambda d: d.__setitem__("unit", "U-mod-a"))
        self.assertFails("PV-02", "PROVENANCE.json", "SPEC-906-R-03")

    def test_SPEC906_R15_formatter_output_is_canonical_and_idempotent(self):
        data = self.fx.read_json("cmake/PROVENANCE.json")
        with open(self.fx.path("cmake/PROVENANCE.json"), "w") as f:
            f.write(json.dumps(data, indent=4, sort_keys=True) + "\n")
        repo = pv_repo.Repo(self.fx.root)
        self.assertTrue(pv_generate.format_file(repo, "cmake/PROVENANCE.json", write=True))
        self.assertFalse(pv_generate.format_file(repo, "cmake/PROVENANCE.json", write=True))
        self.assertPasses("PV-02")


class PV03ApprovedCopies(Base):
    def test_T906_03_changed_byte_in_copy_fails(self):
        with open(self.fx.path("specs/approved/SPEC-100-v02.md"), "a") as f:
            f.write(" ")
        self.assertFails("PV-03", "specs/approved/SPEC-100-v02.md", "SPEC-906-R-30")

    def test_T906_03_copy_without_pin_fails(self):
        self.fx.write("specs/approved/SPEC-101.md", "# SPEC-101\n")
        self.assertFails("PV-03", "specs/approved/SPEC-101.md", "SPEC-906-R-30")

    def test_T906_03_old_version_removed_from_tree_is_verified_from_history(self):
        self.fx.remove("specs/approved/SPEC-100-v01.md")
        self.fx.write("PROVENANCE.md", self.fx.read_text("PROVENANCE.md"))
        self.assertPasses("PV-03")

    def test_SPEC906_R31_pin_not_verifiable_at_copied_in_fails(self):
        d = self.fx.commits["D"]
        self.edit_json("provenance/specs.json", lambda s: s["pins"][0].__setitem__("file",
                                                                                   "specs/approved/SPEC-100-x.md"))
        self.edit_json("provenance/specs.json", lambda s: s["pins"][1].__setitem__("copied_in", d))
        r = self.assertFails("PV-03", "provenance/specs.json", "SPEC-906-R-31")
        self.assertTrue(any("missing at its copied_in" in f.message for f in r.failures()))

    def test_SPEC906_R30_pin_status_not_allowed_fails(self):
        self.edit_json("provenance/specs.json", lambda s: s["pins"][1].__setitem__("status", "Draft"))
        self.assertFails("PV-03", "provenance/specs.json", "SPEC-906-R-30")

    def test_SPEC906_R30_two_pins_same_version_different_hash_fail(self):
        def dup(s):
            p = dict(s["pins"][1])
            p["sha256"] = F.sha("other")
            s["pins"].append(p)
        self.edit_json("provenance/specs.json", dup)
        r = self.assertFails("PV-03", "provenance/specs.json", "SPEC-906-R-30")
        self.assertTrue(any("two pins claim" in f.message for f in r.failures()))

    def test_SPEC906_R17_provenance_md_disagreeing_with_specs_json_fails(self):
        text = self.fx.read_text("PROVENANCE.md").replace(F.sha(F.SPEC_V2), F.sha("x"))
        self.fx.write("PROVENANCE.md", text)
        self.assertFails("PV-03", "PROVENANCE.md", "SPEC-906-R-17")

    def test_SPEC906_R134_pin_later_than_reviewed_version_warns_at_pr_fails_at_milestone(self):
        self.edit_json("provenance/specs.json",
                       lambda s: s["pins"][1]["reviewed_version"].__setitem__("version", "0.1"))
        r = self.assertPasses("PV-03")
        self.assertTrue(any(f.severity == "warning" and f.rule == "SPEC-906-R-134" for f in r.findings))
        self.assertFails("PV-03", "provenance/specs.json", "SPEC-906-R-134", tier="milestone")


class PV04SpecCitations(Base):
    def test_SPEC906_R06_code_unit_without_pin_fails(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d.__setitem__("implements", []))
        self.assertFails("PV-04", "src/mod/PROVENANCE.json", "SPEC-906-R-06")

    def test_SPEC906_R32_cited_pin_not_in_specs_json_fails(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d["implements"][0].__setitem__("sha256", F.sha("x")))
        self.assertFails("PV-04", "src/mod/PROVENANCE.json", "SPEC-906-R-32")

    def test_T906_03_requirement_absent_from_pinned_text_fails(self):
        self.edit_json("src/mod/PROVENANCE.json",
                       lambda d: d["implements"][0].__setitem__("requirements", ["SPEC-100-R-09"]))
        self.assertFails("PV-04", "src/mod/PROVENANCE.json", "SPEC-906-R-32")

    def test_SPEC906_R32_requirement_prefix_does_not_match_longer_id(self):
        self.edit_json("src/mod/PROVENANCE.json",
                       lambda d: d["implements"][0].__setitem__("requirements", ["SPEC-100-R-0"]))
        self.assertFails("PV-04", "src/mod/PROVENANCE.json", "SPEC-906-R-32")

    def test_T906_03_stale_pin_warns_at_pr_and_fails_at_milestone(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d.__setitem__(
            "implements", [F.cite("0.1", ("SPEC-100-R-01",), F.SPEC_V1)]))
        r = self.assertPasses("PV-04")
        warn = [f for f in r.findings if f.severity == "warning" and f.rule == "SPEC-906-R-33"]
        self.assertTrue(warn)
        self.assertIn("added: SPEC-100-R-03", warn[0].message)
        self.assertIn("changed: SPEC-100-R-02", warn[0].message)
        self.assertFails("PV-04", "src/mod/PROVENANCE.json", "SPEC-906-R-33", tier="milestone")

    def test_SPEC906_R33_stale_pin_with_recorded_review_passes_at_milestone(self):
        def fn(d):
            d["implements"] = [F.cite("0.1", ("SPEC-100-R-01",), F.SPEC_V1)]
            d["history"].append(F.hist("A-1", "ENV-A", role="reviewer", pins=["SPEC-100@0.2"]))
        self.edit_json("src/mod/PROVENANCE.json", fn)
        self.assertPasses("PV-04", tier="milestone")


class PV05SessionsAndClasses(Base):
    def test_T906_04_history_from_env_c_on_a_module_fails(self):
        self.add_session(F.session("C-1", "ENV-C", "coordinator", "DECISIONS.md#C-1", F.sha("c")))
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d["history"].append(F.hist("C-1", "ENV-C")))
        self.assertFails("PV-05", "src/mod/PROVENANCE.json", "SPEC-906-R-22")

    def test_T906_04_env_v_as_reviewer_fails(self):
        self.add_session(F.session("V-1", "ENV-V", "operator", "DECISIONS.md#V-1", F.sha("v")))
        self.edit_json("src/mod/PROVENANCE.json",
                       lambda d: d["history"].append(F.hist("V-1", "ENV-V", role="reviewer")))
        self.assertFails("PV-05", "src/mod/PROVENANCE.json", "SPEC-906-R-22")

    def test_SPEC906_R22_env_i_may_not_author_provenance_records(self):
        self.edit_json("provenance/PROVENANCE.json", lambda d: d["history"].append(F.hist("T-1", "ENV-I")))
        self.assertFails("PV-05", "provenance/PROVENANCE.json", "SPEC-906-R-22")

    def test_T906_04_prompt_whose_bytes_changed_fails(self):
        self.fx.write("provenance/prompts/T-1.md", F.PROMPT + "extra\n")
        self.assertFails("PV-05", "provenance/prompts/T-1.md", "SPEC-906-R-23")

    def test_T906_04_ledger_class_changed_fails_even_with_a_correction(self):
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"][2].__setitem__("env", "ENV-I"))
        self.edit_json("tests/mod/PROVENANCE.json", lambda d: d["history"][1].__setitem__("env", "ENV-I"))
        self.edit_json("provenance/corrections.json", lambda d: d["corrections"].append({
            "target": {"session": "A-1"}, "field": "env", "wrong": "ENV-A", "corrected": "ENV-I",
            "evidence": "invented", "date": F.DATE, "reviewer": "O-1"}))
        self.fx.commit("Change a fixed field", ["C2-1"])
        self.assertFails("PV-05", "provenance/sessions.json", "SPEC-906-R-27")

    def test_T906_24_deviation_without_outcome_fails_and_no_effect_passes(self):
        dev = {"date": F.DATE, "what": "opened a page", "reviewed_by": None, "outcome": None}
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"][1]["deviations"].append(dev))
        self.assertFails("PV-05", "src/mod/PROVENANCE.json", "SPEC-906-R-131")
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"][1]["deviations"][0].update(
            {"reviewed_by": "O-1", "outcome": "no-effect", "reason": "a licence page of a registered dependency"}))
        self.assertPasses("PV-05")

    def test_SPEC906_R20_history_session_not_in_ledger_fails(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d["history"].append(F.hist("X-9", "ENV-I")))
        self.assertFails("PV-05", "src/mod/PROVENANCE.json", "SPEC-906-R-20")

    def test_SPEC906_R08_history_class_differs_from_ledger_fails(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d["history"][0].__setitem__("env", "ENV-O"))
        self.assertFails("PV-05", "src/mod/PROVENANCE.json", "SPEC-906-R-08")

    def test_T906_13_tainted_session_on_affected_unit_fails_other_unit_passes(self):
        self.edit_json("provenance/taint.json", lambda d: d["entries"].append({
            "id": "TA-1", "who": "A-1", "units": ["U-mod-a"], "findings": ["F-1"], "how": "viewed-flagged-region",
            "date": "2026-12-01", "recorded_by": "C2-1"}))
        self.assertPasses("PV-05")  # A-1 reviews U-test-a only
        self.edit_json("src/mod/PROVENANCE.json",
                       lambda d: d["history"].append(F.hist("A-1", "ENV-A", role="reviewer")))
        self.assertFails("PV-05", "src/mod/PROVENANCE.json", "SPEC-906-R-89")

    def test_T906_20_rewriter_with_earlier_history_is_not_fresh(self):
        def fn(d):
            d["history"][0]["dates"]["first"] = "2026-12-01"
            d["history"].append(F.hist("T-1", "ENV-I", role="rewriter", finding="F-S-1"))
        self.edit_json("src/mod/PROVENANCE.json", fn)
        self.assertFails("PV-05", "src/mod/PROVENANCE.json", "SPEC-906-R-126")

    def test_T906_20_fresh_rewriter_passes(self):
        self.add_session(F.session("T-2", "ENV-I", "rewriter", "provenance/prompts/T-1.md", F.sha(F.PROMPT)))
        self.edit_json("src/mod/PROVENANCE.json",
                       lambda d: d["history"].append(F.hist("T-2", "ENV-I", role="rewriter", finding="F-S-1")))
        self.assertPasses("PV-05")


class PV06CommitAttribution(Base):
    def test_T906_05_commit_without_trailer_fails(self):
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        c = self.fx.commit("No trailer")
        self.assertFails("PV-06", c, "SPEC-906-R-24")

    def test_T906_24_commit_without_trailer_passes_after_reviewed_correction(self):
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        c = self.fx.commit("No trailer")
        self.edit_json("provenance/corrections.json", lambda d: d["corrections"].append({
            "target": {"commit": c}, "field": "Jubelle-Session", "wrong": None, "corrected": ["T-1"],
            "evidence": "hand-back provenance/handbacks/T-1.json", "date": F.DATE, "reviewer": "O-1"}))
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d["history"][0]["commits"].append(c))
        y = self.fx.commit("Correction", ["C2-1"])
        self.fx.record(y, ["C2-1"])
        self.assertPasses("PV-06")

    def test_T906_05_trailer_naming_unknown_session_fails(self):
        self.fx.write("README.md", "changed\n")
        c = self.fx.commit("Unknown session", ["Z-9"])
        self.assertFails("PV-06", c, "SPEC-906-R-24")

    def test_T906_05_changed_unit_without_history_entry_fails(self):
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        self.fx.commit("Unrecorded change", ["T-1"])
        self.assertFails("PV-06", "src/mod/PROVENANCE.json", "SPEC-906-R-25")

    def test_SPEC906_R25_record_commit_appends_the_history_entry(self):
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        c = self.fx.commit("Change", ["T-1"])
        self.fx.record(c, ["T-1"])
        self.assertIn(c, self.fx.read_json("src/mod/PROVENANCE.json")["history"][0]["commits"])
        self.assertPasses("PV-06")

    def test_SPEC906_R24_coordinator_commit_changing_a_module_fails(self):
        def fn(d):
            d["history"].append(F.hist("C2-1", "ENV-C2"))
        self.edit_json("src/mod/PROVENANCE.json", fn)
        self.fx.commit("Prepare", ["C2-1"])
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        c = self.fx.commit("Coordinator edits code", ["C2-1"])
        self.fx.record(c, ["C2-1"])
        self.assertFails("PV-06", c, "SPEC-906-R-24")


class PV07Dependencies(Base):
    def test_T906_06_lock_entry_without_register_id_fails(self):
        text = self.fx.read_text("cmake/JubelleDependencies.cmake")
        self.fx.write("cmake/JubelleDependencies.cmake", text.replace('"D-03"', '""'))
        self.assertFails("PV-07", "cmake/JubelleDependencies.cmake", "SPEC-906-R-35")

    def test_SPEC906_R35_record_dependency_not_in_lock_fails(self):
        self.edit_json("tests/mod/PROVENANCE.json", lambda d: d["dependencies"].append(
            {"register_id": "D-09", "lock_entry": "zlib"}))
        self.assertFails("PV-07", "tests/mod/PROVENANCE.json", "SPEC-906-R-35")

    def test_T906_06_component_used_but_not_declared_fails(self):
        self.fx.write("src/mod/CMakeLists.txt",
                      "add_library(mod_a a.cpp)\ntarget_link_libraries(mod_a PRIVATE Catch2::Catch2)\n")
        self.assertFails("PV-07", "src/mod/PROVENANCE.json", "SPEC-906-R-37")

    def test_SPEC906_R37_declared_but_unused_component_fails(self):
        self.fx.write("tests/mod/CMakeLists.txt", "add_executable(mod_tests t.cpp)\n")
        self.assertFails("PV-07", "tests/mod/PROVENANCE.json", "SPEC-906-R-37")

    def test_SPEC906_R09_unknown_uses_unit_fails(self):
        self.edit_json("tests/mod/PROVENANCE.json", lambda d: d["uses_units"].append("U-mod-nowhere"))
        self.assertFails("PV-07", "tests/mod/PROVENANCE.json", "SPEC-906-R-09")

    def test_T906_06_register_parts_are_reported_not_run(self):
        r = self.assertPasses("PV-07")
        self.assertTrue(any("DEPENDENCIES.md" in p for p in r.not_run_parts))


class PV08GeneratedAssets(Base):
    def test_T906_07_hand_edited_generated_file_fails(self):
        self.fx.write("data/table.txt", F.TABLE + "9 81\n")
        self.assertFails("PV-08", "data/table.txt", "SPEC-906-R-44")

    def test_T906_07_generator_output_change_without_new_version_fails(self):
        self.fx.write("tools/gen/gen.py", F.GEN_PY.replace("range(5)", "range(6)"))
        r = self.assertFails("PV-08", "data/table.txt", "SPEC-906-R-44")
        self.assertTrue(any("regeneration gives" in f.message for f in r.failures()))

    def test_T906_07_missing_seed_fails(self):
        self.edit_json("tools/gen/PROVENANCE.json", lambda d: d["generated"][0].pop("seed"))
        self.assertFails("PV-08", "data/table.txt", "SPEC-906-R-43")

    def test_SPEC906_R42_generator_must_be_a_tool_unit(self):
        self.edit_json("tools/gen/PROVENANCE.json",
                       lambda d: d["generated"][0].__setitem__("generator", "U-mod-a"))
        self.assertFails("PV-08", "data/table.txt", "SPEC-906-R-42")


class PV09CorpusAndGoldens(Base):
    def test_SPEC906_R45_corpus_item_without_manifest_entry_fails(self):
        self.fx.write("tests/corpus/item2.txt", "another\n")
        self.assertFails("PV-09", "tests/corpus/item2.txt", "SPEC-906-R-45")

    def test_SPEC906_R45_corpus_item_by_unknown_or_forbidden_session_fails(self):
        self.fx.write("tests/corpus/manifest.json", json.dumps(
            {"items": [{"path": "tests/corpus/item1.txt", "session": "C2-1"}]}) + "\n")
        self.assertFails("PV-09", "tests/corpus/item1.txt", "SPEC-906-R-45")
        self.fx.write("tests/corpus/manifest.json", json.dumps(
            {"items": [{"path": "tests/corpus/item1.txt", "session": "Q-7"}]}) + "\n")
        self.assertFails("PV-09", "tests/corpus/item1.txt", "SPEC-906-R-45")

    def test_SPEC906_R46_golden_metadata_incomplete_or_unattributed_blessing_fails(self):
        meta = self.fx.read_json("tests/goldens/goldens.json")
        meta["items"][0]["blessing_commit"] = ""
        self.fx.write("tests/goldens/goldens.json", json.dumps(meta) + "\n")
        self.assertFails("PV-09", "tests/goldens/g1.txt", "SPEC-906-R-46")
        meta["items"][0]["blessing_commit"] = self.fx.commits["A"]  # no trailer
        self.fx.write("tests/goldens/goldens.json", json.dumps(meta) + "\n")
        self.assertFails("PV-09", "tests/goldens/g1.txt", "SPEC-906-R-46")


class PV10Tests(Base):
    def test_SPEC906_R11_record_test_list_differs_from_register_fails(self):
        self.edit_json("tests/mod/PROVENANCE.json", lambda d: d["tests"].append("T-2"))
        self.assertFails("PV-10", "tests/mod/PROVENANCE.json", "SPEC-906-R-11")

    def test_SPEC906_R11_owning_module_without_record_fails(self):
        self.fx.write("tests/register.json", json.dumps({"tests": [
            {"id": "T-1", "module": "U-test-a"}, {"id": "T-3", "module": "U-gone"}]}) + "\n")
        self.assertFails("PV-10", "tests/register.json", "SPEC-906-R-11")


class PV11LicenceText(Base):
    def test_T906_08_copyleft_notice_text_fails(self):
        self.fx.write("src/mod/b.cpp", f"// {F.PHRASES['copyleft']}\n")
        self.assertFails("PV-11", "src/mod/b.cpp:1", "SPEC-906-R-41")

    def test_T906_08_foreign_spdx_identifier_fails(self):
        self.fx.write("src/mod/b.cpp", f"// {F.PHRASES['spdx_foreign']}\n")
        self.assertFails("PV-11", "src/mod/b.cpp:1", "SPEC-906-R-41")

    def test_T906_08_foreign_copyright_line_fails(self):
        self.fx.write("src/mod/b.cpp", f"// {F.PHRASES['copyright_foreign']}\n")
        self.assertFails("PV-11", "src/mod/b.cpp:1", "SPEC-906-R-41")

    def test_T906_08_deny_listed_url_in_code_and_in_record_fails(self):
        self.fx.write("src/mod/b.cpp", f"// see {F.PHRASES['deny_url']}\n")
        self.assertFails("PV-11", "src/mod/b.cpp:1", "SPEC-906-R-41")
        self.fx.remove("src/mod/b.cpp")
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d.__setitem__("references", [{
            "title": "x", "edition": "", "url": F.PHRASES["deny_url"], "retrieved": F.DATE}]))
        self.assertFails("PV-11", "src/mod/PROVENANCE.json", "SPEC-906-R-41")

    def test_T906_08_ofl_notice_in_a_font_data_unit_is_not_flagged(self):
        self.assertPasses("PV-11")
        self.fx.write("src/mod/font-licence.txt", self.fx.read_text("data/fonts/font-licence.txt"))
        self.assertFails("PV-11", "src/mod/font-licence.txt:1", "SPEC-906-R-41")

    def test_SPEC906_R41_process_units_are_exempt_from_items_2_and_4(self):
        self.fx.write("README.md", f"Forbidden: {F.PHRASES['deny_url']} and {F.PHRASES['copyleft']}\n")
        self.assertPasses("PV-11")


class PV12Notices(Base):
    def test_T906_09_shipped_component_without_notice_fails_at_release(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d["dependencies"].append(
            {"register_id": "D-03", "lock_entry": "catch2"}))
        self.assertFails("PV-12", "THIRD_PARTY_NOTICES.md", "SPEC-906-R-39", tier="release")

    def test_T906_09_notice_for_unshipped_component_fails(self):
        self.fx.write("THIRD_PARTY_NOTICES.md", "# Third-party notices\n\n## Components shipped in the product\n\n"
                      "### D-07 example 1.0\n")
        self.assertFails("PV-12", "THIRD_PARTY_NOTICES.md", "SPEC-906-R-39", tier="release")

    def test_SPEC906_R39_regenerated_notices_list_shipped_components(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d["dependencies"].append(
            {"register_id": "D-03", "lock_entry": "catch2"}))
        self.fx.write("THIRD_PARTY_NOTICES.md", pv_generate.notices_text(pv_repo.Repo(self.fx.root)))
        self.assertPasses("PV-12", tier="release")


class PV13NoClaims(Base):
    def test_T906_08_claim_phrase_in_a_record_fails(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d.__setitem__("notes", F.PHRASES["claim"]))
        self.assertFails("PV-13", "src/mod/PROVENANCE.json", "SPEC-906-R-13")


class PV14Report(Base):
    def test_SPEC906_R19_hand_edited_report_fails(self):
        with open(self.fx.path("provenance/REPORT.md"), "a") as f:
            f.write("edited\n")
        self.assertFails("PV-14", "provenance/REPORT.md", "SPEC-906-R-19")

    def test_SPEC906_R19_report_not_regenerated_after_record_change_fails(self):
        self.edit_json("src/mod/PROVENANCE.json", lambda d: d.__setitem__("title", "Renamed"))
        self.assertFails("PV-14", "provenance/REPORT.md", "SPEC-906-R-19")

    def test_SPEC906_R19_report_opens_with_the_statement(self):
        text = self.fx.read_text("provenance/REPORT.md")
        self.assertIn(pv_checks.REPORT_STATEMENT, text.split("\n## ")[0])


class PV15Sbom(Base):
    def test_T906_09_release_without_sbom_fails(self):
        self.assertFails("PV-15", "no --sbom", "SPEC-906-R-40", tier="release")

    def test_T906_09_sbom_hash_mismatch_fails(self):
        sbom, shipped = write_sbom(self.fx, shipped_sha=F.sha("other"))
        self.assertFails("PV-15", sbom, "SPEC-906-R-40", tier="release", sbom=sbom, shipped_dir=shipped)


class PV16ScanStatus(Base):
    def test_T906_32_provisional(self):
        head = self.fx.git("rev-parse", "HEAD")
        path = "provenance/scan/S-1.json"
        record = scan_record(head)
        e = record["gate_evidence"]
        e.update(result="provisional", label="provisional calibration: second operator outstanding",
                 merge_decision="OD-940")
        record["consistency"]["provisional_reviews"] = 0
        record["calibration"]["result"] = "provisional"
        self.fx.write(path, record)
        self.assertPasses("PV-16", tier="milestone")
        for field, bad in (("open_flags", ["x"]), ("D1", False), ("merge_decision", ""),
                           ("kind", "later"), ("label", ""), ("reclassify", ["y"])):
            saved = e[field]
            e[field] = bad
            self.fx.write(path, record)
            self.assertFails("PV-16", path, "SPEC-906-R-97", tier="milestone")
            e[field] = saved
        record["counts"]["L-TOK"].update(candidates=1, F0=1)
        self.fx.write(path, record)
        self.assertFails("PV-16", path, "SPEC-906-R-97", tier="milestone")

    def test_T906_40_rehearsal_not_a_real_gate(self):
        head = self.fx.git("rev-parse", "HEAD")
        record = scan_record(head)
        record["package"] = "rehearsal"
        self.fx.write("tests/tools/simscan/dryrun-records/example.json", json.dumps(record))
        self.assertFails("PV-16", "provenance/scan", "SPEC-906-R-97", tier="milestone")
        self.fx.write("provenance/scan/example.json", record)
        self.assertFails("PV-16", "provenance/scan", "SPEC-906-R-97", tier="milestone")

    def test_T906_32_prior_open_flag_blocks_clean_commit(self):
        old = scan_record(self.fx.commits["A"])
        old["gate_evidence"]["open_flags"] = ["earlier"]
        self.fx.write("provenance/scan/old.json", old)
        path = "provenance/scan/current.json"
        self.fx.write(path, scan_record(self.fx.git("rev-parse", "HEAD")))
        self.assertFails("PV-16", path, "SPEC-906-R-97", tier="release")

    def test_T906_32_committed_decisions(self):
        head = self.fx.git("rev-parse", "HEAD")
        path = "provenance/scan/S-1.json"
        record = scan_record(head)
        record["counts"]["L-TOK"].update(candidates=1, F1=1)
        self.fx.write(path, record)
        missing = self.assertFails("PV-16", path, "SPEC-906-R-97", tier="milestone")
        self.assertTrue(any("does not cover the population" in f.message for f in missing.failures()))
        row = dict(id="F-" + record["run_id"] + "-001", run_id=record["run_id"], commit=head,
                   lane="L-TOK", path="src/x.cpp", lines=[1, 2], group=["G1"], operator="A",
                   classified_on="2026-12-10", date="2026-12-10", reason="idiom", decider="owner",
                   tests=dict.fromkeys("CT1 CT2 CT3 CT4 CT5 CT5A CT6 CT7".split(), "yes"),
                   dispute=None, route=None)
        record["gate_evidence"]["private_counts"] = {"L-TOK": {"F0": 0, "F1": 1}}
        self.fx.write(path, record)
        self.assertPasses("PV-16", tier="milestone")
        for bad in ({"F0": 1, "F1": 0}, {"F0": 0, "F1": True}, {"F0": -1, "F1": 2}):
            record["gate_evidence"]["private_counts"]["L-TOK"] = bad
            self.fx.write(path, record)
            self.assertFails("PV-16", path, "SPEC-906-R-97", tier="milestone")
        record["gate_evidence"]["private_counts"] = {}
        record["consistency"].update(f2f3_cleared=1, f2f3_reviews=1)
        self.fx.write(path, record)
        row.update(route="cleared", dispute=dict(reviewer="B", reviewer_final_class="F1",
                   reviewer_blind_class="F1", resolved_on="2026-12-10", outcome_class="F1", decider="owner"))
        for c in ("F1", "F2"):
            row["class"] = c
            self.fx.write("provenance/scan/findings.json", dict(schema="1.0", findings=[row]))
            if c == "F1":
                self.assertPasses("PV-16", tier="milestone")
            else:
                flagged = self.assertFails("PV-16", path, "SPEC-906-R-97", tier="milestone")
                self.assertTrue(any("open finding" in f.message for f in flagged.failures()))

    def test_T906_14_no_scan_record_fails(self):
        self.assertFails("PV-16", "provenance/scan", "SPEC-906-R-97", tier="milestone")

    def test_T906_14_record_for_another_commit_fails(self):
        self.fx.write("provenance/scan/S-1.json", scan_record(self.fx.commits["A"]))
        self.assertFails("PV-16", "provenance/scan", "SPEC-906-R-97", tier="milestone")

    def test_T906_14_matches_under_review_or_missed_canary_fails(self):
        head = self.fx.git("rev-parse", "HEAD")
        self.fx.write("provenance/scan/S-1.json", scan_record(head, status="matches under review"))
        self.assertFails("PV-16", "provenance/scan/S-1.json", "SPEC-906-R-97", tier="milestone")
        self.fx.write("provenance/scan/S-1.json", scan_record(head, canary="missed"))
        self.assertFails("PV-16", "provenance/scan/S-1.json", "SPEC-906-R-97", tier="milestone")

    def test_T906_14_no_match_record_committed_after_the_scanned_commit_passes(self):
        head = self.fx.git("rev-parse", "HEAD")
        self.fx.write("provenance/scan/S-1.json", scan_record(head))
        self.fx.commit("Scan record", ["C2-1"])
        self.assertPasses("PV-16", tier="milestone")


FENCE = "`" * 3


class PV17PromptContent(Base):
    def test_T906_19_prompt_with_code_block_fails_then_passes_with_review(self):
        prompt = F.PROMPT + f"{FENCE}\nint widget();\n{FENCE}\n"
        self.fx.write("provenance/prompts/T-1.md", prompt)
        self.edit_json("provenance/sessions.json",
                       lambda d: d["sessions"][1]["prompt"].__setitem__("sha256", F.sha(prompt)))
        self.assertFails("PV-17", "provenance/prompts/T-1.md", "SPEC-906-R-125")
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"][1]["prompt"].__setitem__(
            "review", {"reviewer": "A-1", "date": F.DATE, "outcome": "not-design-content"}))
        self.assertPasses("PV-17")

    def test_T906_19_code_like_lines_without_fence_fail(self):
        self.fx.write("provenance/prompts/A-1.md", F.PROMPT + "for (int i = 0; i < n; ++i) { total += v[i]; }\n")
        self.assertFails("PV-17", "provenance/prompts/A-1.md", "SPEC-906-R-125")

    def test_T906_19_paths_commands_tables_and_emphasis_are_not_code(self):
        text = ("**Hard limits (clean room):**\n| Task | Branch | State |\n|---|---|---|\n"
                "Push with `git -c push.negotiate=true push -q origin impl/m01-x` (starts CI; check the result).\n"
                "See [the guide](https://docs.example.invalid/guide) and run python3 tools/check.py --tier pr.\n")
        self.assertEqual(pv_checks.code_like_lines(text), [])

    def test_T906_19_review_by_tainted_reviewer_does_not_count(self):
        prompt = F.PROMPT + f"{FENCE}\nx = 1;\n{FENCE}\n"
        self.fx.write("provenance/prompts/T-1.md", prompt)
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"][1]["prompt"].update(
            {"sha256": F.sha(prompt), "review": {"reviewer": "A-1", "date": F.DATE,
                                                 "outcome": "not-design-content"}}))
        self.edit_json("provenance/taint.json", lambda d: d["entries"].append({
            "id": "TA-1", "who": "A-1", "units": ["U-mod-a"], "findings": [], "how": "viewed-foreign-text",
            "date": F.DATE, "recorded_by": "C2-1"}))
        self.assertFails("PV-17", "provenance/prompts/T-1.md", "SPEC-906-R-125")


class PV18HandBacks(Base):
    def _coordinator_commit(self, content, extra=None):
        self.fx.write("src/mod/a.cpp", content)
        if extra:
            self.fx.write(extra, "extra\n")
        return self.fx.commit("Committed for the agent", ["T-1"], committed_by="C2-1")

    def test_T906_22_coordinator_commit_changing_one_byte_fails(self):
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        self.fx.commit("Revert", ["T-1"])
        c = self._coordinator_commit(F.A_CPP_V2.replace("2", "3"))
        self.assertFails("PV-18", c, "SPEC-906-R-128")

    def test_T906_22_coordinator_commit_adding_a_file_not_in_hand_back_fails(self):
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        self.fx.commit("Revert", ["T-1"])
        c = self._coordinator_commit(F.A_CPP_V2, extra="src/mod/extra.txt")
        self.assertFails("PV-18", c, "SPEC-906-R-128")

    def test_T906_22_commit_of_two_hand_backs_equals_their_union(self):
        hb2 = {"schema": "1.0", "session": "T-2", "files": [{"path": "tests/mod/t.cpp", "sha256": F.sha("int x;\n")}],
               "web_access": "no web access"}
        self.fx.write("provenance/handbacks/T-2.json", hb2)
        hb_sha = F.sha(self.fx.read_bytes("provenance/handbacks/T-2.json"))
        self.add_session(F.session("T-2", "ENV-I", "implementer", "provenance/prompts/T-1.md", F.sha(F.PROMPT),
                                   hand_back={"path": "provenance/handbacks/T-2.json", "sha256": hb_sha}))
        self.fx.write("src/mod/a.cpp", F.A_CPP_V1)
        self.fx.commit("Prepare", ["T-1"])
        self.fx.write("src/mod/a.cpp", F.A_CPP_V2)
        self.fx.write("tests/mod/t.cpp", "int x;\n")
        self.fx.commit("Two hand-backs", ["T-1", "T-2"], committed_by="C2-1")
        self.assertPasses("PV-18")

    def test_T906_23_hand_back_without_url_list_fails(self):
        data = self.fx.read_json("provenance/handbacks/T-1.json")
        del data["web_access"]
        with open(self.fx.path("provenance/handbacks/T-1.json"), "w") as f:
            json.dump(data, f)
        self.assertFails("PV-18", "provenance/handbacks/T-1.json", "SPEC-906-R-129")

    def test_T906_23_hand_back_listing_deny_listed_url_fails(self):
        self.edit_json("provenance/handbacks/T-1.json", lambda d: d.__setitem__(
            "web_access", {"urls": [F.PHRASES["deny_url"]], "searches": []}))
        self.assertFails("PV-18", "provenance/handbacks/T-1.json", "SPEC-906-R-129")

    def test_SPEC906_R128_authoring_commit_without_stored_hand_back_fails(self):
        self.edit_json("provenance/sessions.json", lambda d: d["sessions"][1].__setitem__("hand_back", None))
        self.fx.commit("Ledger", ["C2-1"])
        self.assertFails("PV-18", self.fx.commits["D"], "SPEC-906-R-128")


class FailClosed(Base):
    def test_SPEC906_R49_missing_schema_is_error(self):
        self.fx.remove("provenance/schema/unit-record.schema.json")
        self.fx.stage()
        self.assertEqual(self.run_one("PV-02").status, "error")

    def test_SPEC906_R49_missing_ledger_after_baseline_is_error(self):
        self.fx.remove("provenance/sessions.json")
        self.fx.stage()
        for cid in ("PV-05", "PV-06", "PV-17", "PV-18"):
            self.assertEqual(self.run_one(cid).status, "error", cid)

    def test_SPEC906_R49_shallow_history_is_error(self):
        shallow = tempfile.mkdtemp(prefix="jn-prov-sh-")
        try:
            subprocess.run(["git", "clone", "-q", "--depth", "2", "file://" + self.fx.root, shallow], check=True,
                           capture_output=True)
            _, results = pv_checks.run_checks(shallow, "pr", only={"PV-06"})
            self.assertEqual(results[0].status, "error")
        finally:
            subprocess.run(["rm", "-rf", shallow])

    def test_SPEC906_R49_exit_status_is_non_zero_on_failure(self):
        self.fx.write("orphan/x.txt", "x\n")
        self.fx.stage()
        p = subprocess.run([sys.executable, os.path.join(F.TOOL_DIR, "provenance.py"), "--root", self.fx.root,
                            "check", "--only", "PV-01"], capture_output=True, text=True)
        self.assertEqual(p.returncode, 1, p.stdout)
        self.assertIn("orphan/x.txt", p.stdout)


class PreBaseline(Base):
    """Until provenance/specs.json records a baseline (SPEC-906-R-24)."""

    def setUp(self):
        super().setUp()
        self.fx.remove("provenance/specs.json")
        self.fx.stage()

    def test_SPEC906_R24_coordinator_inputs_missing_are_skipped_with_the_file_named(self):
        self.fx.remove("provenance/sessions.json")
        self.fx.stage()
        r = self.run_one("PV-05")
        self.assertEqual(r.status, "skipped")
        self.assertIn("provenance/sessions.json", r.reason)

    def test_C906_05_pins_come_from_provenance_md(self):
        self.assertPasses("PV-04")
        r = self.assertPasses("PV-03")
        self.assertTrue(any("PROVENANCE.md" in p for p in r.not_run_parts))
        with open(self.fx.path("specs/approved/SPEC-100-v02.md"), "a") as f:
            f.write(" ")
        self.assertFails("PV-03", "specs/approved/SPEC-100-v02.md", "SPEC-906-R-30")

    def test_SPEC906_R01_unattributed_coordinator_file_is_pending_attributed_file_fails(self):
        self.fx.write("tasks/T-9.md", "task\n")
        self.fx.commit("Coordinator file")
        r = self.assertPasses("PV-01")
        self.assertTrue(any(f.severity == "pending" and f.path == "tasks/T-9.md" for f in r.findings))
        self.fx.write("tasks/T-10.md", "task\n")
        self.fx.commit("Agent file", ["T-1"])
        self.assertFails("PV-01", "tasks/T-10.md", "SPEC-906-R-01")


class CleanroomGuardCoverage(Base):
    """C-906-01: which planted faults the existing tools/cleanroom_guard.py also catches."""

    def test_C906_01_guard_catches_licence_text_only(self):
        guard = os.path.join(F.REPO_ROOT, "tools", "cleanroom_guard.py")

        def guard_flags():
            return subprocess.run([sys.executable, guard, self.fx.root], capture_output=True).returncode != 0

        self.assertFalse(guard_flags())
        self.fx.write("src/mod/b.cpp", f"// {F.PHRASES['copyleft']}\n")
        self.assertTrue(guard_flags())  # PV-11 item 2: also caught by the guard
        self.fx.write("src/mod/b.cpp", f"// {F.PHRASES['copyright_foreign']}\n// {F.PHRASES['deny_url']}\n")
        self.fx.write("orphan/x.txt", "x\n")
        self.assertFalse(guard_flags())  # PV-11 items 3 and 4, PV-01: not caught by the guard


if __name__ == "__main__":
    unittest.main()
