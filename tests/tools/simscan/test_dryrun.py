"""Tests of the dry-run kit (T-M01-04r; moved to tools/simscan-dryrun in
T-M01-04s; the D4 rehearsal's fixes P1 to P17 in T-M01-04t) and of calibration record CAL-009 (T-M01-04s, as CAL-008 in T-M01-04r;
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
import recount  # noqa: E402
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
        self.assertTrue(m["independent_of_the_scanner"])
        self.assertEqual(m["candidates"], m["agree"])
        self.assertTrue(any(r.get("type1_plant_wholly_inside") for r in m["rows"]))
        rng = random.Random(7)
        for _ in range(200):
            a = [rng.choice("abc") for _ in range(rng.randint(0, 30))]
            b = [rng.choice("abc") for _ in range(rng.randint(0, 30))]
            self.assertEqual(dryrun.lcs_run(a, b), E.longest_common_run(a, b))
            self.assertEqual(recount.longest_run(a, b), E.longest_common_run(a, b))

    def test_SPEC906_R137_rules_recount_shares_no_code_with_the_scanner(self):
        # P5 (T-M01-04t): the recount reads its own tokens, never the scanner's
        with open(os.path.join(DRYRUN, "recount.py"), encoding="utf-8") as f:
            src = f.read()
        for name in ("ssengine", "sstok", "sscalib", "ssrun", "ssblind", "simscan"):
            self.assertNotRegex(src, rf"^\s*(import|from)\s+{name}\b", name)
        text = ("#include <vector>\n\nint f(int a)\n{\n    long acc = 4;   // keep the running value ...\n"
                "    return a + 7.5;\n}\n")
        toks, comments = recount.lex_cpp(text)
        self.assertEqual([t.text for t in toks[:3]], ["#", "include", "<vector>"])  # header-name: one token
        self.assertEqual(recount.plain_words(comments[0][2]), ["keep", "the", "running", "value", "..."])
        # a token region: from the ';' of line 5 (column 17) to the end
        r = recount.recount("ours.cpp", text, "L-TOK", {"first": [5, 17], "last": [7, 1]}, [("far.cpp", text)])
        self.assertEqual(r, {"span": 7, "type1": 7})
        r = recount.recount("ours.cpp", text, "L-HASH", {"first": 5, "last": 5}, [("far.cpp", "long acc = 5;")])
        self.assertEqual(r["span"], 5)
        self.assertEqual(r["type1"], 3)
        self.assertEqual(recount.region_of_packet("- Region, our side: line 4 column 9 to line 8 column 2 (x)"),
                         {"first": [4, 9], "last": [8, 2]})
        self.assertEqual(recount.region_of_packet("- Region, our side: line 4 to line 8 (whole lines)"),
                         {"first": 4, "last": 8})

    def test_SPEC906_R140_item3_packets_show_the_region_to_the_token_and_both_enclosing_units(self):
        b = built()
        key = json.loads(b["key"]["key.json"])
        for e in key["items"]:
            text = b["pkg"][f"operator/items/{e['id']}.md"]
            self.assertIn("- Region, our side: line ", text)
            self.assertIn("## Our side: the enclosing function or block", text)
            self.assertIn("(matched lines marked *)", text)
            # P3: the corpus side always carries matched-line marks
            corpus_part = text.split("## Corpus side 1 of", 1)[1]
            self.assertRegex(corpus_part, r"\n\s*\d+ \* ")
            # P4: both descriptions, each with its ID
            self.assertRegex(text, r"Our side's description ID: DESC-\d\d; corpus side's description ID: DESC-\d\d")
            self.assertNotIn("no plain-language description", text)
            a, b_ = e["our_unit"]
            self.assertLessEqual(a, e["lines"][0])
            self.assertGreaterEqual(b_, e["lines"][1])
            if isinstance(e["region"]["first"], list) and e["region"]["first"][1] > 1:
                line = b["key"][f"subject/{e['path']}"].decode("utf-8").split("\n")[e["region"]["first"][0] - 1]
                if line[:e["region"]["first"][1] - 1].strip():
                    self.assertRegex(text, rf"\n\s*{e['region']['first'][0]} ~ ")

    def test_SPEC906_R143_enforcement(self):
        r = json.loads(built()["pkg"]["checks/automated.json"])["r143"]
        self.assertTrue(r["enforced"])
        self.assertTrue(r["at_or_above_t"]["scan_refused_the_filter"])
        self.assertFalse(r["below_t"]["scan_refused_the_filter"])

    def test_SPEC906_R139_R144_queue_mixed_in_items_and_fresh_plants(self):
        key = json.loads(built()["key"]["key.json"])
        mixed = [e for e in key["items"] if e["mixed_in"]]
        self.assertGreaterEqual(len({e["plant"]["id"] for e in mixed if e["origin"] == "planted-copy"}), 2)
        self.assertGreaterEqual(len({e["path"] for e in mixed if e["origin"] == "negative-control"}), 2)
        self.assertEqual(key["fresh_plants"]["repeats"], 0)
        self.assertGreater(key["fresh_plants"]["excluded_fragments"], 0)
        self.assertEqual(set(key["designated"]) | {"04-independent-recheck", "10-measurements",
                                                   "11-r143-enforcement"}, {c for c, _, _ in dryrun.CASES})
        self.assertTrue(all(v for v in key["designated"].values()))
        ids = [e["id"] for e in key["items"]]
        self.assertEqual(sorted(p[len("operator/items/"):-3] for p in built()["pkg"]
                                if p.startswith("operator/items/")), ids)
        # the gpt2 controls (BS-004m) never appear in the rehearsal
        self.assertFalse(any((e.get("control") or "").endswith("gpt2") for e in key["items"]))

    def test_SPEC906_R139_items_do_not_reveal_origin(self):
        pkg = built()["pkg"]
        with open(os.path.join(DRYRUN, "OPERATOR.md"), encoding="utf-8") as f:
            self.assertEqual(pkg["operator/OPERATOR.md"], f.read())  # P1: the sheet travels with the package
        for p, text in pkg.items():
            if p.startswith("operator/") and p != "operator/OPERATOR.md":
                for word in ("negative/", "host_", "host/", "Invented host file", "reimpl", "// Description ",
                             "planted", "mixed-in", "rehearsal-injected", "gpt"):
                    self.assertNotIn(word, text, (p, word))

    def _opened(self, answers=None, tmp=None):
        b = built()
        pkg, keydir = os.path.join(tmp, "pkg"), os.path.join(tmp, "key")
        if not os.path.isdir(pkg):
            write_tree(pkg, b["pkg"])
            write_tree(keydir, b["key"])
        blank = json.loads(b["pkg"]["operator/ANSWERS-TEMPLATE.json"])
        if answers:
            for a in blank["answers"]:
                a.update(answers.get(a["id"], {}))
        out, gate = dryrun.open_cases(pkg, keydir, blank)
        return pkg, keydir, blank, out, gate

    def test_SPEC906_R140_R142_R146_open_writes_every_case(self):
        b = built()
        key = json.loads(b["key"]["key.json"])
        with tempfile.TemporaryDirectory() as tmp:
            pkg, keydir, blank, out, gate = self._opened(tmp=tmp)
            for name, _, _ in dryrun.CASES:
                self.assertIn(f"{name}/CASE.md", out)
                self.assertIn(f"{name}/record.json", out)
            self.assertTrue(gate["key_hash_matches_sealed"])
            self.assertEqual(gate["status"], "not run")  # nothing classified
            self.assertTrue(all(f["label"] == dryrun.FIXTURE for f in gate["fixtures"]))
            r146 = json.loads(out["12-r146-cycle/record.json"])
            rw = r146["rewrite_chosen_at_once"]
            self.assertTrue(rw["rescan"]["flag_region_clear"])
            self.assertEqual(rw["rescan"]["errors"], [])
            self.assertTrue(rw["deletion"]["covers_flagged_lines"])  # P13
            self.assertIsNotNone(rw["rescan"]["run_id"])
            recheck = json.loads(out["04-independent-recheck/record.json"])
            self.assertEqual(recheck["sample"], recheck["population"])  # first gate: all of them
            g = json.loads(out["08-review-140-1g/record.json"])
            self.assertIn(g["exclusion_changed_eligibility"], ("X2", "X3"))
            # a case the answers produce gets no fixture (an 'unsure' entered as a test fixture)
            q = next(e["id"] for e in key["items"] if not e["mixed_in"] and e["lane"] == "L-TOK")
            _, _, _, out2, gate2 = self._opened({q: {"class": "unsure"}}, tmp=tmp)
            self.assertIsNone(json.loads(out2["01-dispute/record.json"])["fixture"])
            self.assertNotIn("01-dispute", {f["case"] for f in gate2["fixtures"]})

    def test_SPEC906_R147_item4_one_review_per_item_and_fixtures_consistent(self):
        # P7: no item is reviewed twice; every case points to an existing review;
        # an F0 fixture on an L-TOK or L-HASH item is in the R-142 population
        key = json.loads(built()["key"]["key.json"])
        items = {e["id"]: e for e in key["items"]}
        with tempfile.TemporaryDirectory() as tmp:
            _, _, _, out, gate = self._opened(tmp=tmp)
            reviews = json.loads(out["reviews.json"])["reviews"]
            findings = [r["finding"] for r in reviews]
            self.assertEqual(len(findings), len(set(findings)))
            ids = {r["review_id"] for r in reviews}
            for name, _, _ in dryrun.CASES[:9]:
                rec = json.loads(out[f"{name}/record.json"])
                if "review" in rec:
                    self.assertIn(rec["review"], ids, name)
            fixed = [f["item"] for f in gate["fixtures"]]
            self.assertEqual(len(fixed), len(set(fixed)))  # one fixture per item
            pop = json.loads(out["04-independent-recheck/record.json"])["population"]
            for f in gate["fixtures"]:
                v = f["value"]
                cls = v if isinstance(v, str) else (v.get("class") if isinstance(v, dict) else None)
                if cls == "F0" and items[f["item"]]["lane"] in ("L-TOK", "L-HASH"):
                    self.assertIn(f["item"], pop)
            for r in reviews:  # P15
                self.assertTrue(r["reviewer_ledger_id"])
                self.assertTrue(r["ground"] in dryrun.GROUNDS or r["ground"] in dryrun.REFERRALS.values())
            # P14: counters show only work done
            c = gate["consistency"]
            self.assertEqual((c["f2f3_reviews"], c["f2f3_cleared"], c["f2f3_rewritten"], c["f0_rechecked"]),
                             (0, 0, 0, 0))
            self.assertEqual(gate["reviews"]["done"], 0)

    def test_SPEC906_R140_fixtures_can_occur_and_test_their_rule(self):
        key = json.loads(built()["key"]["key.json"])
        items = {e["id"]: e for e in key["items"]}
        q = next(e["id"] for e in key["items"] if not e["mixed_in"] and e["lane"] == "L-TOK")
        answers = {x: {"class": "F3", "ct3_count": 5} for x in items}
        answers[q] = {"class": "F2", "ct3_count": 2}
        with tempfile.TemporaryDirectory() as tmp:
            _, _, _, out, gate = self._opened(answers, tmp=tmp)
            r05 = json.loads(out["05-disputed-exclusion/record.json"])  # P8
            if r05["operator_class"] == "F3":
                self.assertEqual(r05["dispute"]["ground"], "required-by-spec-or-standard")
            else:
                self.assertEqual(r05["dispute"]["ground"], "class-too-low")
            r06 = json.loads(out["06-citation-absent/record.json"])  # P9
            self.assertEqual(r06["ct3_count_after"], r06["ct3_count_before"] + 1)
            self.assertNotIn("name", r06["exclusion"]["feature"])
            self.assertTrue(r06["threshold_crossed"])  # the count-2 item is preferred: 2 -> 3
            r07 = json.loads(out["07-ct3-count-disagreement/record.json"])  # P10
            self.assertTrue(r07["fixture_reviewer_ct3_count"]["material_against_operator"])
            r08 = json.loads(out["08-review-140-1g/record.json"])  # P12
            self.assertFalse(items[r08["item"]]["type1_at_least_t"])
            self.assertFalse(items[r08["item"]]["shares_comment_line"])
            r09 = json.loads(out["09-unresolved-review/record.json"])  # P11
            self.assertEqual(len(r09["fixture_unresolved"]["provisional_alternative_classes"]), 2)
            self.assertNotIn("reviewer_final_class", r09)
            r12 = json.loads(out["12-r146-cycle/record.json"])  # P13
            flagged = {f["item"] for f in r12["open_flags"]}
            self.assertFalse(any(items[x]["mixed_in"] for x in flagged))
            self.assertEqual(flagged, {x for x in items if not items[x]["mixed_in"]})
            self.assertTrue(all(f["review"] for f in r12["open_flags"]))
            self.assertEqual(gate["status"], "matches under review")
        for n in range(0, 8):
            m = dryrun._crossing_count(n)
            self.assertTrue(dryrun._material(n, m), n)

    def test_SPEC906_R140_item4_tally_outcome_and_record_forms(self):
        self.assertEqual(dryrun.outcome("F3", "F3"), ("F3", "agreement"))
        self.assertEqual(dryrun.outcome("F0", "F3"), ("F3", "more-serious-class"))
        self.assertEqual(dryrun.outcome("F2", "unsure"), (None, "pending"))
        self.assertEqual(dryrun.outcome("unsure", "F2"), (None, "pending"))
        self.assertEqual(dryrun.outcome("F0", "F3", "F2"), ("F2", "owner"))
        with tempfile.TemporaryDirectory() as tmp:
            pkg, _, blank, out, _ = self._opened(tmp=tmp)
            cases = os.path.join(tmp, "cases")
            write_tree(cases, out)
            gate, problems, _ = dryrun.tally(cases)
            self.assertEqual(problems, [])
            rv = json.loads(out["reviews.json"])
            rv["reviews"][0]["reviewer_final_class"] = "F3"
            rv["reviews"][1]["ground"] = "made-up"
            rv["reviews"][2].update(reviewer_blind_class="unsure", reviewer_final_class="unsure")
            write_tree(cases, {"reviews.json": dryrun.dumps(rv)})
            gate, problems, files = dryrun.tally(cases)
            self.assertTrue(any("final class recorded without a blind class" in p for p in problems))
            self.assertTrue(any("'made-up'" in p for p in problems))
            self.assertTrue(any("provisional alternative" in p for p in problems))
            self.assertEqual(json.loads(files["reviews.json"])["reviews"][2]["decider"], "pending")
            # the reviewer's package: blind packets carry no operator class or evidence
            pk = dryrun.review_package(pkg, blank, cases)
            self.assertIn("REVIEWER.md", pk)
            self.assertIn("OPERATOR.md", pk)
            for p, text in pk.items():
                if p.startswith("blind/"):
                    self.assertNotIn("operator_evidence", text)
                    self.assertNotIn("referral-", text)
            with open(os.path.join(DRYRUN, "REVIEWER.md"), encoding="utf-8") as f:
                sheet = f.read()
            for n in range(1, 8):  # P1: every section present
                self.assertIn(f"\n## {n}. ", sheet)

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
        # namespaces are transparent
        ns = "namespace n {\n\nint f()\n{\n    return 1;\n}\n\n} // namespace n\n"
        self.assertEqual(dryrun.enclosing_unit(ns, 5, 5, "cpp"), (3, 6))
        # P13: a planted fragment that cuts a function (braces do not balance):
        # the unit by layout covers every flagged line
        cut = ("static long a(long x)\n{\n    long acc = 1;\n        }\n        return t;\n    }\n\n"
               "    void put(int v)\n    {\n        v = 2;\n    return acc;\n}\n\nstatic long b()\n{\n    return 0;\n}\n")
        a, b = dryrun.enclosing_unit(cut, 3, 10, "cpp")
        self.assertEqual((a, b), (1, 12))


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
        now = json.loads(json.dumps(cal009.d2_check(self.rec, self.earlier)))
        # The record holds the tool units' sessions at its making; later tasks
        # (T-M01-04t on the kit and the blind-set builder) add sessions to
        # those units. Every recorded session is still there, the authors
        # check still holds on today's histories, and nothing else differs.
        rec_units = d2["authors_check"]["scanner_generator_filter_units"]
        now_units = now["authors_check"]["scanner_generator_filter_units"]
        self.assertEqual(set(rec_units), set(now_units))
        for unit, sessions in rec_units.items():
            self.assertEqual(now_units[unit][:len(sessions)], sessions, unit)
        self.assertEqual(now["authors_check"]["control_authors_with_history_there"], [])
        self.assertTrue(now["authors_check"]["met"])
        strip = lambda d: {k: (v if k != "authors_check" else  # noqa: E731
                               {a: b for a, b in v.items() if a != "scanner_generator_filter_units"})
                           for k, v in d.items()}
        self.assertEqual(strip(d2), strip(now))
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
