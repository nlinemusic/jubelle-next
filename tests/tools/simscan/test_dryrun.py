"""Tests of the dry-run kit (T-M01-04r; moved to tools/simscan-dryrun in
T-M01-04s) and of calibration record CAL-009 (T-M01-04s, as CAL-008 in T-M01-04r;
SPEC-906 v0.10 R-145 D1 to D4, R-105, R-110, R-136, R-139 item 1, R-142,
R-143, R-146, R-147). Nothing here classifies a candidate: the answers used
are the blank template and, in one test, a single 'unsure' entered as a test
fixture."""
import json
import os
import random
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
DRYRUN = os.path.join(ROOT, "tools", "simscan-dryrun")
CAL = os.path.join(HERE, "calibration")
sys.path.insert(0, DRYRUN)

import cal008  # noqa: E402
import cal009  # noqa: E402
import dryrun  # noqa: E402
import sscalib  # noqa: E402
import ssengine as E  # noqa: E402

RECORD = os.path.join(CAL, "records", "CAL-009.json")
FACTS = os.path.join(ROOT, "provenance", "scan", "calibration", "CAL-009-ceiling-facts.md")
_BUILT = {}


def built():
    if not _BUILT:
        _BUILT["pkg"], _BUILT["key"], _BUILT["summary"] = dryrun.build(dryrun.DEFAULT_SEED)
    return _BUILT


def write_tree(base, files):
    dryrun._write_tree(base, files)


class DryRunKit(unittest.TestCase):

    def test_SPEC906_R145_D4_build_is_seeded_and_the_key_is_sealed(self):
        b = built()
        again = dryrun.build(dryrun.DEFAULT_SEED)
        self.assertEqual(again[0], b["pkg"])
        self.assertEqual(again[1]["key.json"], b["key"]["key.json"])
        # R-139 item 1: the key's SHA-256 is in SEALED.md, the key is not in the package
        sha = dryrun.sha256_bytes(b["key"]["key.json"].encode("utf-8"))
        self.assertIn(f"`{sha}`", b["pkg"]["SEALED.md"])
        self.assertFalse(any("key" in p and p != "SEALED.md" for p in b["pkg"]))
        other = dryrun.build(dryrun.DEFAULT_SEED + 1)
        self.assertNotEqual(other[1]["key.json"], b["key"]["key.json"])

    def test_SPEC906_R145_D4_automated_checks_section_7_3(self):
        checks = json.loads(built()["pkg"]["checks/automated.json"])
        self.assertEqual(checks["canary"], "detected")
        self.assertEqual(checks["split_canary"], "detected")
        self.assertEqual(checks["index_check"], "pass")
        self.assertEqual(checks["self_recall"]["found"], checks["self_recall"]["sampled"])
        self.assertEqual(checks["run_errors"], [])
        self.assertEqual(checks["report_validation_errors"], [])  # R-80

    def test_SPEC906_R137_rules_span_and_type1_measurements_verified_independently(self):
        m = json.loads(built()["pkg"]["checks/automated.json"])["measurements"]
        self.assertTrue(m["all_agree"])
        self.assertEqual(m["candidates"], m["agree"])
        self.assertTrue(any(r.get("type1_plant_wholly_inside") for r in m["rows"]))
        rng = random.Random(7)
        for _ in range(200):
            a = [rng.choice("abc") for _ in range(rng.randint(0, 30))]
            b = [rng.choice("abc") for _ in range(rng.randint(0, 30))]
            self.assertEqual(dryrun.lcs_run(a, b), E.longest_common_run(a, b))

    def test_SPEC906_R143_enforcement(self):
        r = json.loads(built()["pkg"]["checks/automated.json"])["r143"]
        self.assertTrue(r["enforced"])
        self.assertTrue(r["at_or_above_t"]["scan_refused_the_filter"])
        self.assertFalse(r["below_t"]["scan_refused_the_filter"])

    def test_SPEC906_R139_R144_queue_mixed_in_items_and_fresh_plants(self):
        key = json.loads(built()["key"]["key.json"])
        mixed = [e for e in key["items"] if e["mixed_in"]]
        self.assertGreaterEqual(sum(e["origin"] == "planted-copy" for e in mixed), 2)
        self.assertGreaterEqual(sum(e["origin"] == "negative-control" for e in mixed), 2)
        self.assertEqual(key["fresh_plants"]["repeats"], 0)
        self.assertGreater(key["fresh_plants"]["excluded_fragments"], 0)
        self.assertEqual(set(key["designated"]) | {"10-measurements", "11-r143-enforcement"},
                         {c for c, _, _ in dryrun.CASES})
        self.assertTrue(all(v for v in key["designated"].values()))
        ids = [e["id"] for e in key["items"]]
        self.assertEqual(sorted(p[len("operator/items/"):-3] for p in built()["pkg"]
                                if p.startswith("operator/items/")), ids)

    def test_SPEC906_R139_items_do_not_reveal_origin(self):
        for p, text in built()["pkg"].items():
            if p.startswith("operator/"):
                for word in ("negative/", "host_", "Invented host file", "reimpl", "// Description ",
                             "planted", "mixed-in", "rehearsal-injected"):
                    self.assertNotIn(word, text, (p, word))

    def test_SPEC906_R140_R142_R146_open_writes_every_case(self):
        b = built()
        with tempfile.TemporaryDirectory() as tmp:
            pkg, keydir = os.path.join(tmp, "pkg"), os.path.join(tmp, "key")
            write_tree(pkg, b["pkg"])
            write_tree(keydir, b["key"])
            blank = json.loads(b["pkg"]["operator/ANSWERS-TEMPLATE.json"])
            out, gate = dryrun.open_cases(pkg, keydir, blank)
            for name, _, _ in dryrun.CASES:
                self.assertIn(f"{name}/CASE.md", out)
                self.assertIn(f"{name}/record.json", out)
            self.assertTrue(gate["key_hash_matches_sealed"])
            self.assertEqual(gate["status"], "not run")  # nothing classified
            self.assertTrue(all(f["label"] == dryrun.FIXTURE for f in gate["fixtures"]))
            r146 = json.loads(out["12-r146-cycle/record.json"])
            self.assertTrue(r146["rewrite_chosen_at_once"]["rescan"]["flag_region_clear"])
            self.assertEqual(r146["rewrite_chosen_at_once"]["rescan"]["errors"], [])
            recheck = json.loads(out["04-independent-recheck/record.json"])
            self.assertEqual(recheck["sample"], recheck["population"])  # first gate: all of them
            g = json.loads(out["08-review-140-1g/record.json"])
            self.assertIn(g["exclusion_changed_eligibility"], ("X2", "X3"))
            # a case the answers produce gets no fixture (an 'unsure' entered as a test fixture)
            q = json.loads(b["key"]["key.json"])["items"][0]["id"]
            for a in blank["answers"]:
                if a["id"] == q:
                    a["class"] = "unsure"
            out2, gate2 = dryrun.open_cases(pkg, keydir, blank)
            self.assertIsNone(json.loads(out2["01-dispute/record.json"])["fixture"])
            self.assertNotIn("01-dispute", {f["case"] for f in gate2["fixtures"]})

    def test_SPEC906_R142_sample_rule(self):
        pop = [f"Q-{n:03d}" for n in range(1, 81)]
        self.assertEqual(dryrun.recheck_sample(pop, 1, first_gate=True), pop)
        self.assertEqual(len(dryrun.recheck_sample(pop, 1, first_gate=False)), 8)
        self.assertEqual(len(dryrun.recheck_sample(pop[:20], 1, first_gate=False)), 5)
        self.assertEqual(dryrun.recheck_sample(pop[:4], 1, first_gate=False), pop[:4])

    def test_SPEC906_R140_item3_citable_items_of_REF002(self):
        c = dryrun.citable_items()
        for item in ("E01-D7", "E03-C2", "E29-C3", "E33-D2", "E06-D6"):
            self.assertIn(item, c)
        for item in ("E14-D1", "E01-D6", "E30-C2", "E04-D1"):
            self.assertNotIn(item, c)
        self.assertTrue(dryrun.citation_supported("REF-002/E03-D1", c))
        self.assertFalse(dryrun.citation_supported("REF-002/E14-D1", c))
        self.assertFalse(dryrun.citation_supported("a public textbook", c))

    def test_SPEC906_R146_enclosing_unit(self):
        text = "int a();\n\nint f(int x)\n{\n    if (x) {\n        return 1;\n    }\n    return 0;\n}\n\nint g();\n"
        self.assertEqual(dryrun.enclosing_unit(text, 6, 6, "cpp"), (3, 9))
        py = "x = 1\n\ndef f(a):\n    b = a\n    return b\n\ny = 2\n"
        self.assertEqual(dryrun.enclosing_unit(py, 4, 4, "python")[0], 3)


class Cal009Record(unittest.TestCase):
    """SPEC-906 v0.10 R-110 under R-145 D1 to D3, R-104, R-136 item 2, R-139
    item 1, R-147 (CAL-009: CAL-008 with the gpt2 control set)."""

    @classmethod
    def setUpClass(cls):
        with open(RECORD, encoding="utf-8") as f:
            cls.rec = json.load(f)
        cls.earlier = [cal008._load(os.path.join(CAL, "records", f"{v}.json")) for v in cal009.EARLIER]
        cls.prior = cls.earlier[-1]

    def test_SPEC906_kit_outside_the_scanner_tool_hash(self):
        # T-M01-04s: the kit is not under tools/simscan, so tool_sha256 is the
        # scanner's own hash again, equal to CAL-007's
        self.assertFalse(os.path.isdir(os.path.join(ROOT, "tools", "simscan", "dryrun")))
        self.assertEqual(E.tool_sha256(), self.earlier[6]["tool_sha256"])
        self.assertEqual(E.tool_sha256(), cal008.scanner_sources_sha256())

    def test_SPEC906_R104_gpt2_set_read_only_inside_the_builder(self):
        keys, authors = sscalib.CONTROL_KEYS, dict(sscalib.CONTROL_SET_AUTHORS)
        with cal009.control_sets_of_the_manifest(CAL):
            self.assertIn(("reimplementations_gpt2", "a"), sscalib.CONTROL_KEYS)
            self.assertEqual(sscalib.CONTROL_KEYS[-1], ("idioms", "b"))
            self.assertEqual(sscalib.CONTROL_SET_AUTHORS["reimplementations_gpt2"], "other-model")
        self.assertEqual((sscalib.CONTROL_KEYS, sscalib.CONTROL_SET_AUTHORS), (keys, authors))
        man = cal008._load(os.path.join(CAL, "manifest.json"))
        self.assertEqual(man["negative_controls"]["reimplementations_gpt2"], "negative/reimpl-gpt2")

    def test_SPEC906_R139_new_control_candidates_listed_not_classified(self):
        n = self.rec["new_control_candidates"]
        self.assertEqual(n, json.loads(json.dumps(cal009.new_control_candidates(self.rec, self.earlier))))
        self.assertEqual(n["count"], len(n["items"]))
        self.assertTrue(n["items"])
        earlier = {(c["path"], c["lane"], tuple(c["lines"])) for e in self.earlier
                   for d in (e, e.get("new_plants") or {}) for c in d.get("control_candidates_by_location", [])}
        for c in n["items"]:
            self.assertNotIn((c["path"], c["lane"], tuple(c["lines"])), earlier)
            self.assertGreater(c["span_tokens"], 0)
            self.assertTrue(c["seeds"])
            self.assertFalse({"class", "proposed_class", "decisive_test"} & set(c), c)
        # every earlier candidate is still formed, so the new ones are the record's others
        r = self.rec["rerun_against_calibration_in_force"]
        self.assertEqual(r["earlier_control_candidates"]["no_longer_formed"], [])
        self.assertEqual(r["control_candidates"], r["earlier_control_candidates"]["candidates_in_force"] + n["count"])

    def test_SPEC906_R110_R139_blind_result_from_the_aggregate(self):
        b = dict(self.rec["blind_set"])
        b.pop("control_items_from")
        agg = cal008._load(os.path.join(cal008.BS003, "RESULT-aggregate.json"))
        with open(os.path.join(cal008.BS003, "SEALED.md"), encoding="utf-8") as f:
            sealed = f.read()
        locs = {(c["path"], c["lane"], tuple(c["lines"])) for d in (self.prior, self.prior["new_plants"])
                for c in d["control_candidates_by_location"]}
        self.assertEqual(b, json.loads(json.dumps(cal008.blind_result(agg, sealed, locs))))
        self.assertTrue(b["key_sha256_agrees_with_sealed_md"])
        self.assertEqual(b["t_cls"]["planted_copy_items"], 120)
        self.assertTrue(b["t_cls"]["met_by_operator_a"])
        t6 = b["t_cal_6"]
        self.assertEqual((t6["classed_f2_or_f3"], t6["control_items"]), (88, 111))
        self.assertTrue(t6["control_items_equal_control_candidates_of_the_record"])
        self.assertTrue(t6["within_ceiling_operator_a"])
        self.assertEqual(b["pair_items"]["items"], 47)
        self.assertNotIn("per_candidate_class", json.dumps(self.rec))

    def test_SPEC906_R147_provisional_status_is_stated_not_claimed(self):
        p = self.rec["provisional_status_r147"]
        self.assertFalse(p["is_passed_calibration"])
        self.assertFalse(p["is_provisional_calibration_now"])
        self.assertTrue(p["conditions_of_r147_item_1_not_yet_met"])
        self.assertTrue(any("new control candidates" in c for c in p["conditions_of_r147_item_1_not_yet_met"]))
        self.assertTrue(self.rec["summary"]["status"].startswith("not passed"))

    def test_SPEC906_R145_D2_D3_checks(self):
        d2 = self.rec["d2_negative_controls"]
        self.assertEqual(d2, json.loads(json.dumps(cal009.d2_check(self.rec, self.earlier))))
        self.assertGreaterEqual(d2["lines_of_control_a"], 2000)
        self.assertEqual(d2["lines_of_control_a"],
                         self.rec["false_alarms"]["per_lane"]["L-TOK"]["a"]["lines"])
        self.assertEqual(d2["new_lines_short_by"], max(0, 300 - d2["lines_never_used_before"]))
        gpt2 = d2["per_set"]["reimplementations_gpt2"]
        self.assertEqual((gpt2["first_used_in"], gpt2["lines_never_used_before"]), ("CAL-009", gpt2["lines"]))
        self.assertEqual(d2["lines_never_used_before"], gpt2["lines"])
        self.assertTrue(d2["authors_check"]["met"])
        self.assertFalse(d2["gap_filled_here"])
        d3 = self.rec["d3_plants"]
        self.assertEqual(d3, json.loads(json.dumps(cal008.d3_check(self.rec))))
        self.assertTrue(d3["met"])

    def test_SPEC906_R136_item2_ceiling_facts_match_the_record(self):
        facts = cal008.ceiling_facts(self.rec)
        rec_facts = {k: v for k, v in self.rec["ceiling_facts"].items() if k not in ("written_in", "decision")}
        in_force = rec_facts.pop("in_force_seed_1_a")
        self.assertEqual(rec_facts, json.loads(json.dumps(facts)))
        a_prior = self.prior["false_alarms"]["per_lane"]["L-TOK"]["a"]
        self.assertEqual(in_force, json.loads(json.dumps(cal008.rate_facts(a_prior["candidates"], a_prior["lines"]))))
        with open(FACTS, encoding="utf-8") as f:
            self.assertEqual(f.read(), cal009.facts_markdown(dict(facts, in_force_seed_1_a=in_force), self.rec))
        a = facts["seed_1"]["a"]
        self.assertAlmostEqual(a["one_sided_95_upper_per_1000"],
                               self.rec["false_alarms"]["per_lane"]["L-TOK"]["proposed_ceiling_per_1000"]["value"],
                               places=2)
        self.assertLess(a["two_sided_95_lower_per_1000"], a["per_1000_lines"])
        self.assertAlmostEqual(cal008.poisson_upper(3, 0.05), 7.7537, places=3)
        self.assertAlmostEqual(cal008.poisson_lower(3, 0.025), 0.6187, places=3)

    def test_SPEC906_R109_rerun_matches_the_calibration_in_force(self):
        r = self.rec["rerun_against_calibration_in_force"]
        self.assertEqual(r["in_force"], "CAL-008")
        self.assertTrue(r["scanner_sources_unchanged"])
        self.assertTrue(r["tool_sha256_equals_cal_007"])
        self.assertEqual(r["tool_sha256_this_record"], E.tool_sha256())
        self.assertTrue(r["manifest_changed"])
        for k in ("per_seed_figures_identical", "new_draw_figures_identical"):
            self.assertTrue(r[k], k)


if __name__ == "__main__":
    unittest.main()
