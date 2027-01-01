"""Synthetic records only. No classifications of scanner material."""
import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools/simscan-dryrun"))
import gate as G


def evidence(c):
    return {"class": c, "reason": "idiom", "oc_exclusions": [],
            "tests": dict.fromkeys((*G.kit.ssreport.TEST_IDS, "CT5A"), "no"),
            "triggers": dict.fromkeys(G.TRIGGERS, False)}


def reviewer():
    return dict(id="B", env="ENV-V", history=[], isolated=True, coordinator=False, reference="REF-002")


class DecisionTests(unittest.TestCase):
    def setUp(self):
        self.p = {"fields": {"lane": "L-TOK", "type1_at_least_t": False}}
        self.view, self.key = G.queue({"C": self.p}, [(k, self.p) for k in ("plant", "control")*2], {}, 8)
        self.answers = {q: evidence("F2" if kind == "plant" else "F1")
                        for q, (kind, _, _) in self.key.items()}
        self.real = next(q for q in self.view if self.key[q][0] == "real")
        self.reviews, self.rewrites = {}, {}

    def review(self, q, c):
        blind = dict(evidence(c), packet=G.digest(self.view[q]))
        self.reviews[q] = dict(person=reviewer(), blind=blind, final=evidence(c),
                               blind_sha256=G.digest(blind), answer_sha256=G.digest(self.answers[q]))

    def result(self, provisional=False, **options):
        return G.reduce_gate(self.view, self.key, self.answers, self.reviews, self.rewrites,
                             operator="A", run_id="run", seed=9, first=True,
                             provisional=provisional, history=[], **options)

    def test_repeats_and_neutrality(self):
        rows = {i: self.p for i in range(250)}
        view, key = G.queue(rows, [("plant", self.p), ("control", self.p)]*2,
                            {i: (G.digest(p), "F1") for i, p in rows.items()}, 88)
        self.assertEqual(len(view), 274)
        self.assertTrue(all(v == self.p for v in view.values()))
        self.assertEqual(sum(k[0] == "repeat" for k in key.values()), 20)

    def test_provisional(self):
        self.assertEqual(len(self.result(True)["pending"]), 5)
        for q, a in self.answers.items():
            self.review(q, a["class"])
        self.assertFalse(self.result(True)["pending"])
        self.assertEqual(self.result(True)["consistency"]["provisional_reviews"], 1)
        self.reviews[self.real]["person"]["isolated"] = False
        self.assertIn(self.real, self.result(True)["pending"])

    def test_f0_and_discrepancy(self):
        self.answers[self.real] = evidence("F0")
        self.assertIn("recheck", self.result()["reviews"][self.real])
        self.review(self.real, "F2")
        self.assertTrue(any("cascade" in r for r in self.result()["reviews"].values()))

    def test_review_bound_to_packet(self):
        q = self.real
        self.review(q, "F1")
        review = self.reviews[q]
        self.assertTrue(G.complete(self.view[q], "A", self.answers[q], review))
        self.assertFalse(G.complete(dict(self.view[q], changed=True), "A", self.answers[q], review))
        for field in ("blind", "final"):
            incomplete = dict(review[field], tests={})
            bad = {**review, field: incomplete}
            bad["blind_sha256"] = G.digest(bad["blind"])
            self.assertFalse(G.complete(self.view[q], "A", self.answers[q], bad))
        for field in ("reason", "tests", "class"):
            row = evidence("F1")
            del row[field]
            self.assertFalse(G.evidence(row))

    def test_clearance(self):
        q = self.real
        for c in G.HIGH:
            self.answers[q] = evidence(c)
            self.assertIn(q, self.result()["pending"])
            self.review(q, "F0")
            self.assertIn(q, self.result()["pending"])
            self.reviews[q]["owner"] = dict(record="OD", reason="fixture", **{"class": "F0"})
            self.assertEqual(self.result()["routes"]["C"], "cleared")
            self.reviews[q]["final"]["tests"] = {}
            self.assertIn(q, self.result()["pending"])

    def test_rewrite(self):
        self.answers[self.real] = evidence("F3")
        record = dict(finding="C", chosen_by="owner", deletion="e"*40, unit="u", session="D",
                      env="ENV-I", reviewer="E", fresh=True, historyless=True, template=True,
                      review_clean=True, taint=[], rescan=dict(run_id="other", unit="u", all_lanes=True,
                                                            validated=True, classes=["F1"]))
        self.rewrites["C"] = record
        self.assertEqual(self.result()["routes"]["C"], "rewritten")
        self.assertIn(self.real, self.result(True)["pending"])
        for k in record:
            self.rewrites["C"] = {i: v for i, v in record.items() if i != k}
            self.assertIn(self.real, self.result()["pending"])
        self.rewrites["C"] = record
        record["rescan"]["all_lanes"] = False
        self.assertFalse(G.rewritten(record, "run", "C"))
        self.assertIn(self.real, self.result()["pending"])
        record["rescan"]["all_lanes"] = True
        record["rescan"]["classes"].append("F2")
        self.assertIn(self.real, self.result()["pending"])

    def test_disclosure(self):
        b = dict(evidence("F1"), packet=G.digest(self.p))
        for bad in [dict(id="A"), dict(history=["x"]), dict(coordinator=True), dict(reference="other")]:
            with self.assertRaises(ValueError):
                G.disclose(self.p, "A", {**reviewer(), **bad}, b, {})
        self.assertEqual(G.disclose(self.p, "A", reviewer(), b, {})["blind_sha256"], G.digest(b))

    def test_control_still_requires_review_without_cascade(self):
        q = next(q for q, k in self.key.items() if k[0] == "control")
        self.answers[q] = evidence("F2")
        self.assertIn("m", self.result()["reviews"][q])
        self.assertIn(q, self.result()["pending"])
        self.assertNotIn(self.real, self.result()["reviews"])
        self.review(q, "F2")
        self.assertNotIn(q, self.result()["pending"])
        self.assertEqual(self.result()["discrepancies"], 0)

    def test_changed_final_recheck_escalates_even_after_blind_f0(self):
        self.answers[self.real] = evidence("F0")
        self.review(self.real, "F0")
        self.reviews[self.real]["final"] = evidence("F3")
        result = self.result()
        self.assertIn(self.real, result["pending"])
        for q, (kind, _, _) in self.key.items():
            if kind == "control":
                self.assertIn("cascade", result["reviews"][q])

    def test_disputed_sample_without_resolution_escalates(self):
        self.answers[self.real] = evidence("F0")
        self.answers[self.real]["triggers"]["a"] = True
        self.review(self.real, "F0")
        self.assertIn("cascade", self.result()["reviews"][self.real])

    def test_gate_control_rate_keeps_review_and_real_flags(self):
        self.answers[self.real] = evidence("F2")
        controls = [q for q, k in self.key.items() if k[0] == "control"]
        for q, c in zip(controls, ("F2", "F3")):
            self.answers[q] = evidence(c)
            self.assertIn(q, self.result()["pending"])
            self.review(q, c)
        for provisional in (True, False):
            r = self.result(provisional)
            self.assertEqual(r["control_false_alarms"], dict(accused=2, classified=2))
            self.assertEqual(r["discrepancies"], 0)
            self.assertEqual(r["consistency"]["calibration_items_correct"], 2)
            self.assertTrue(set(controls).isdisjoint(r["pending"]))
            self.assertIn(self.real, r["pending"])
            self.assertFalse(r["routes"])
        self.assertNotIn("control_false_alarms", self.result()["consistency"])
        self.reviews[controls[0]]["person"]["isolated"] = False
        self.assertIn(controls[0], self.result()["pending"])

    def test_gate_unfinished_control_is_not_a_negative(self):
        q = next(q for q, k in self.key.items() if k[0] == "control")
        for c in ("pending", "unsure"):
            self.answers[q] = evidence(c)
            self.review(q, "F2")
            r = self.result()
            self.assertEqual(r["control_false_alarms"], dict(accused=0, classified=1))
            self.assertIn(q, r["pending"])

    def test_gate_missed_copy_requires_investigation(self):
        q = next(q for q, k in self.key.items() if k[0] == "plant")
        for c in ("F0", "F1"):
            self.answers[q] = evidence(c)
            self.review(q, c)
            r = self.result()
            self.assertIn(q, r["pending"])
            self.assertIn("cascade", r["reviews"][self.real])
            self.review(q, "F3")
            self.assertIn(q, self.result()["pending"])
            self.reviews[q]["investigation"] = "fixture record"
            r = self.result()
            self.assertNotIn(q, r["pending"])
            self.assertIn(self.real, r["pending"])
            self.assertNotIn(q, r["decisions"])

    def test_automatic_review_packets_hide_trigger(self):
        packet = dict(self.p, ground=None)
        for trigger in "adefghijklmn":
            self.assertEqual(G.rules.reviewer_packet(packet, trigger, "private"), packet)
        for trigger in "bc":
            with self.assertRaises(ValueError):
                G.rules.reviewer_packet(packet, trigger, "private")
            self.assertEqual(G.rules.reviewer_packet(packet, trigger, "other-evidence")["ground"],
                             "other-evidence")
        self.assertIsNone(packet["ground"])

    def test_ordinary_convergence_requires_counterfactual(self):
        q = self.real
        answer = self.answers[q]
        answer["oc_exclusions"] = ["OC-1"]
        self.review(q, "F1")
        self.assertIn(q, self.result()["pending"])
        answer["class_with_all_features"] = "F2"
        self.assertIn("l", self.result()["reviews"][q])
        self.review(q, "F1")
        self.assertEqual(self.result()["consistency"]["ordinary_convergence_reviews"], 1)
        self.assertNotIn(q, self.result()["pending"])
        answer["oc_exclusions"] = ["OC-2(iv)"]
        self.review(q, "F1")
        self.assertIn(q, self.result()["pending"])
        self.assertNotIn(q, self.result(blind_rules="0.10")["pending"])
        with self.assertRaises(ValueError):
            self.result(blind_rules="unknown")

    def test_comment_threshold_is_inclusive(self):
        sign = G.rules.comment_sign
        for words, chars, expected in ((7, 49, False), (8, 49, True), (7, 50, True), (7, 51, True)):
            body = "a "*(words-1) + "b"*(chars-2*(words-1))
            body = "  " + body.replace(" ", "  \n")
            self.assertEqual(sign(body, matching_code=True, commons=False), expected)
            self.assertFalse(sign(body, matching_code=False, commons=False))
            self.assertFalse(sign(body, matching_code=True, commons=True))

    def test_independent_token_counts(self):
        import sstok
        import recount
        for source, expected in (("#include <n/x.h>", ["#", "include", "<n/x.h>"]),
                                 ("x < n > y", ["x", "<", "n", ">", "y"])):
            self.assertEqual([t.text for t in sstok.lex_cpp(source).tokens], expected)
            self.assertEqual([t.text for t in recount.lex_cpp(source)[0]], expected)
        body = 'one 7. ... "two words"'
        expected = ["one", "7.", "...", '"', "two", "words", '"']
        tokens = sstok.lex_generic(body, line_comments=(), block=None, quotes=()).tokens
        self.assertEqual([t.text for t in tokens], expected)
        self.assertEqual(recount.plain_words(body), expected)
        body = 'word_2 1e+3 >>= "a b"'
        expected = ["word_2", "1e", "+", "3", ">>=", '"', "a", "b", '"']
        tokens = sstok.lex_generic(body, line_comments=(), block=None, quotes=()).tokens
        self.assertEqual([t.text for t in tokens], expected)
        self.assertEqual(recount.plain_words(body), expected)

    def test_rehearsal_destinations_checked_before_writing(self):
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as temp:
            base = Path(temp)
            for dest in (base / "provenance/scan", base / "provenance/a/../scan"):
                with self.assertRaises(ValueError):
                    G.kit._write_tree(dest, {"record.json": "{}"})
            with self.assertRaises(ValueError):
                G.kit._write_tree(base, {"a": "a", "provenance/scan/b": "b"})
            self.assertFalse((base / "a").exists())
            G.kit._write_tree(base, {"dryrun-records/record.json": "{}"})
            self.assertTrue((base / "dryrun-records/record.json").exists())

    def test_nested_classification_and_fragment_review(self):
        text = 'void f() {\n if (x) {\n  emit("}");\n }\n finish();\n}'
        block = G.block(text, 3, 3, "cpp")
        self.assertEqual(block["classification_region"], [1, 3])
        self.assertEqual(block["region"], [2, 2])
        self.assertFalse(block["boundary_review"])
        self.assertEqual(G.block(text, 3, 5, "cpp")["text"], text)
        py = "def f():\n    if x:\n        emit()\n    finish()"
        self.assertEqual(G.block(py, 3, 3, "python")["classification_region"], [1, 2])
        broken = G.block("void f() {\n  emit();", 2, 2, "cpp")
        self.assertTrue(broken["boundary_review"])
        self.view[self.real]["ours"] = broken
        self.assertIn(self.real, self.result()["pending"])

    def test_missed_sample_closes_only_after_complete_investigation(self):
        q = next(k for k, v in self.key.items() if v[0] == "plant")
        self.answers[q] = evidence("F0")
        for item, answer in self.answers.items():
            self.review(item, "F2" if item == q else answer["class"])
        self.assertEqual(self.result(True)["consistency"]["f0_rechecked"], 0)
        self.reviews[q]["investigation"] = "fixture"
        r = self.result(True)
        self.assertFalse(r["pending"])
        for k in ("f0_population", "f0_rechecked", "f0_recheck_changed"):
            self.assertEqual(r["consistency"][k], 1)

    def test_evidence_vocabulary_and_uncertainty(self):
        for tests in ({"junk": "yes"}, dict.fromkeys(evidence("F1")["tests"], "not-applied"),
                      dict(evidence("F1")["tests"], CT1="junk")):
            self.assertFalse(G.evidence(dict(evidence("F1"), tests=tests)))
        self.assertFalse(G.evidence(dict(evidence("F1"), reason="junk")))
        self.review(self.real, "F1")
        self.reviews[self.real]["final"]["tests"]["CT1"] = "unsure"
        self.assertIn(self.real, self.result(True)["pending"])

    def test_explicit_dispute_requires_matching_ground_packet(self):
        q = self.real
        for trigger in ("b", "c"):
            self.answers[q] = evidence("F1")
            self.answers[q]["triggers"][trigger] = True
            self.review(q, "F1")
            review = self.reviews[q]
            self.assertIn(q, self.result()["pending"])
            review.update(trigger=trigger, ground="other-evidence")
            self.assertIn(q, self.result()["pending"])
            packet = G.rules.reviewer_packet(self.view[q], trigger, review["ground"])
            review["blind"]["packet"] = G.digest(packet)
            review["blind_sha256"] = G.digest(review["blind"])
            self.assertNotIn(q, self.result()["pending"])

    def test_uncertain_region_needs_individual_decision(self):
        q = self.real
        self.view[q]["ours"] = {"boundary_review": True}
        self.review(q, "F1")
        self.assertIn(q, self.result()["pending"])
        self.reviews[q]["owner"] = {"class": "F1", "reason": "fixture", "record": "OD"}
        self.assertNotIn(q, self.result()["pending"])

    def test_restrict_cpp_packet(self):
        with self.assertRaisesRegex(ValueError, "shared boundary"):
            G.block("void a() {} void f() {\n use();\n} void b() {}", 2, 2, "cpp")
        for text in ("int private_data; void f() {\n bar();\n}",
                     "void f() {\n bar();\n} // unrelated private comment"):
            with self.assertRaisesRegex(ValueError, "shared boundary"):
                G.block(text, 2, 2, "cpp")
        loop = "void f() {\n for (int i=0;\n i<n;\n ++i) {\n use(i);\n }\n}"
        self.assertTrue(G.block(loop, 5, 5, "cpp")["text"].lstrip().startswith("for"))

    def test_automatic(self):
        self.view[self.real]["fields"]["type1_at_least_t"] = True
        self.assertIn(self.real, self.result()["pending"])
        self.view[self.real]["fields"]["type1_at_least_t"] = False
        for trigger in G.TRIGGERS:
            self.answers[self.real] = evidence("F1")
            self.answers[self.real]["triggers"][trigger] = True
            self.assertIn(self.real, self.result()["pending"])


class GateRunTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import gate_run as R
        from datetime import date
        cls.r = R
        cls.date = date(2026, 12, 31)
        cal = Path(__file__).parent / "calibration"
        manifest, hasher, commons, ix = R.sscalib.setup(str(cal), R.E.Params())
        ix.commons = commons
        cls.ix, cls.manifest = ix, manifest
        cls.cal = dict(checks=dict.fromkeys(R.REQUIRED, True), date=cls.date.isoformat(),
                       version="CAL-999", filter_version=ix.filter_version, filter_digest=commons.digest(),
                       parameters=ix.params.as_dict(), tool_sha256=R.E.tool_sha256(), result="provisional",
                       label=R.LABEL, second_operator="outstanding")
        cls.ctx = dict(kind="first", prior_gates=0, reclassify=[], blindly_reclassified=[],
                       other_open_flags=[], owner_batch=True)

    def test_preflight(self):
        self.r.preflight(self.cal, self.ctx, self.ix, self.date)
        for k in self.r.REQUIRED:
            with self.assertRaises(ValueError):
                self.r.preflight(dict(self.cal, checks={**self.cal["checks"], k: False}),
                                 self.ctx, self.ix, self.date)
        for change in (dict(label=""), dict(second_operator="failed"), dict(tool_sha256="x"),
                       dict(filter_digest="bad"), dict(date="2025-12-01")):
            with self.assertRaises(ValueError):
                self.r.preflight({**self.cal, **change}, self.ctx, self.ix, self.date)
        for k in ("later", "remediation"):
            with self.assertRaises(ValueError):
                self.r.preflight(self.cal, dict(self.ctx, kind=k), self.ix, self.date)

    def test_remediation_requires_exact_first_run_finding(self):
        first = "S-20261231-001"
        finding = f"F-{first}-001"
        linked = dict(self.ctx, kind="remediation", first_run=first,
                      first_flags=[finding], finding=finding, first_calibration=self.cal["version"])
        self.r.preflight(self.cal, linked, self.ix, self.date)
        for change in (dict(first_run="S-20261231-002"), dict(first_flags=finding),
                       dict(first_flags=[]), dict(first_calibration="CAL-998"),
                       dict(finding=None, first_flags=[None]),
                       dict(finding=f"F-{first}-000", first_flags=[f"F-{first}-000"])):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "unlinked"):
                self.r.preflight(self.cal, dict(linked, **change), self.ix, self.date)

    def test_prior_gate_count_and_input_refusals(self):
        with self.assertRaisesRegex(ValueError, "provisional scope"):
            self.r.preflight(self.cal, dict(self.ctx, prior_gates=1), self.ix, self.date)
        for key in self.ctx:
            ctx = self.ctx.copy()
            del ctx[key]
            with self.assertRaisesRegex(ValueError, "context requires " + key):
                self.r.preflight(self.cal, ctx, self.ix, self.date)
        for cal in (None, {}, dict(self.cal, checks=None)):
            with self.assertRaisesRegex(ValueError, "calibration|structure"):
                self.r.preflight(cal, self.ctx, self.ix, self.date)

    def test_second_operator(self):
        previous = {"x": "F1", "y": "F2"}
        self.assertTrue(self.r.package_b(previous, [10, 1, 19], [10, 1, 20], 9, 10,
                                         pair_misses=1)["invalidated"])
        self.assertEqual(self.r.package_b(previous, [9, 1, 1], [10, 1, 1], 1, 10, pair_misses=0)["reclassify"], ["x"])
        self.assertFalse(self.r.package_b(previous, [10, 1, 19], [10, 1, 20], 9, 10, pair_misses=0)["invalidated"])
        self.assertTrue(self.r.package_b(previous, [10, 1, 19], [10, 1, 20], 10, 10, pair_misses=0)["invalidated"])

    def test_report_round_trip(self):
        R = self.r
        subject = G.kit._subject_of({"src/u.cpp": b"\n"})
        run = R.ssrun.RunResult()
        run.canary = run.split_canary = "detected"
        run.self_recall = dict(found=1, sampled=1)
        run.index_check = "pass"
        run.calibration, run.context, run.date = self.cal, self.ctx.copy(), self.date
        run.input_digest = R._inputs(subject, self.cal, self.ctx)
        for row in run.coverage.values():
            row["files_examined"] = 1
        counts = dict.fromkeys(G.COUNTS, 0)
        counts.update(reference_set_version="REF-002", calibration_items=4, calibration_items_correct=4)
        result = dict(consistency=counts, routes={}, decisions={}, pending=[],
                      first=True, provisional=True, real_ids=[], run_id="S-20261231-001")

        run.tally_digest = G.digest(result)

        def finish():
            return R.finish(run, self.ix, subject, result, run_id="S-20261231-001", gate_id="M01",
                            commit="a"*40, manifest=self.manifest, manifest_sha256="b"*64)
        subject.files["src/u.cpp"] = b"x"
        with self.assertRaisesRegex(ValueError, "subject"):
            finish()
        subject.files["src/u.cpp"] = b"\n"
        run.calibration = dict(self.cal, version="CAL-998")
        with self.assertRaisesRegex(ValueError, "calibration"):
            finish()
        run.calibration = self.cal
        report, line = finish()
        self.assertIn(R.LABEL, line)
        self.assertEqual(report["status"], "no match")
        record = R.committed_record(run, report, merge_decision="OD-940")
        self.assertTrue(record["gate_evidence"]["validated"])
        self.assertEqual(record["gate_evidence"]["merge_decision"], "OD-940")
        for change in (dict(status="not run"), dict(private_note="fixture"),
                       dict(subject=dict(report["subject"], commit="c"*40))):
            with self.assertRaisesRegex(ValueError, "since validation"):
                R.committed_record(run, dict(report, **change))
        run.context["other_open_flags"] = ["new"]
        with self.assertRaisesRegex(ValueError, "since validation"):
            R.committed_record(run, report)
        run.context["other_open_flags"] = []
        run.calibration = dict(self.cal, version="CAL-998")
        with self.assertRaisesRegex(ValueError, "since validation"):
            R.committed_record(run, report)
        run.calibration = self.cal
        report["calibration"]["result"] = "pass"
        self.assertEqual(record["calibration"]["result"], "provisional")
        with self.assertRaises(ValueError):
            R.validate(report, self.cal, counts, {}, [], {})
        for field, value in (("other_open_flags", ["open"]), ("owner_batch", False)):
            run.context[field] = value
            self.assertEqual(finish()[0]["status"], "matches under review", field)
            run.context[field] = self.ctx[field]
        result["pending"] = ["unresolved"]
        run.tally_digest = G.digest(result)
        self.assertEqual(finish()[0]["status"], "matches under review")
        result["pending"] = []
        run.tally_digest = G.digest(result)
        run.context["reclassify"] = ["a"]
        self.assertEqual(finish()[0]["status"], "matches under review")
        run.context["reclassify"] = []
        self.assertEqual(finish()[0]["status"], "no match")
        clean, _ = finish()
        run.tally_digest = None
        with self.assertRaisesRegex(ValueError, "unbound"):
            finish()
        with self.assertRaisesRegex(ValueError, "since validation"):
            R.committed_record(run, clean)
        run.tally_digest = G.digest(result)
        clean["split_canary"] = "missed"
        with self.assertRaisesRegex(ValueError, "split canary"):
            R.validate(clean, self.cal, counts, subject.line_counts(), self.manifest["projects"], {})
        run.split_canary = "missed"
        self.assertEqual(finish()[0]["status"], "not run")

    def test_engine_to_report(self):
        # Same generated numeric workload as the performance harness. No blind material.
        import random
        rng = random.Random(906)
        files = {}
        for n in range(4):
            rows = [f"unsigned table{n}[] = {{"]
            rows += [f"{rng.getrandbits(32)}u," for _ in range(998)]
            files[f"src/table{n}.cpp"] = ("\n".join(rows) + "\n};\n").encode()
        subject = G.kit._subject_of(files)
        R = self.r
        pool = str(Path(__file__).parent / "calibration/canary")
        from unittest.mock import patch
        with patch.object(R.sscalib, "split_canary", return_value=("missed", [])):
            failed = R.scan(self.ix, subject, self.ix.item_digests(), pool, 906, self.cal, self.ctx, self.date)
        self.assertIn("split canary missed", failed.errors)
        failed.errors.clear()
        with self.assertRaisesRegex(ValueError, "failed run"):
            R.prepare(failed, self.ix, subject, {}, None, {}, 42)
        run = R.scan(self.ix, subject, self.ix.item_digests(), pool, 906, self.cal, self.ctx, self.date)
        self.assertEqual(run.errors, [])
        self.assertEqual(run.split_canary, "detected")
        self.assertTrue(run.candidates)
        with self.assertRaises(ValueError):
            R.finish(run, self.ix, subject, {}, run_id="S-20261231-001", gate_id="M01",
                     commit="a"*40, manifest=self.manifest, manifest_sha256="b"*64)
        changed = G.kit._subject_of(dict(files, **{"src/table0.cpp": b"different"}))
        with self.assertRaisesRegex(ValueError, "subject"):
            R.prepare(run, self.ix, changed, {}, None, {}, 42)
        rows = R.ssrun.candidates_record(run, self.ix)
        fake = [(k, rows[i], b"", b"") for i, k in enumerate(("control", "plant")*2)]

        def fixture(row, data, others):
            region = ("void fixture() {}", 1, 1, "cpp")
            return G.packet(row, region, region, {"text": "pin", "requirements": ["SPEC-906-R-97"]},
                            [], [], None)

        with patch.object(G, "inject", return_value=fake):
            view, key = R.prepare(run, self.ix, subject, {}, fixture, {}, 42)
        answers = {q: evidence("F2" if key[q][0] == "plant" else "F1") for q in view}
        reviews = {}
        for q, a in answers.items():
            b = dict(a, packet=G.digest(view[q]))
            reviews[q] = dict(person=reviewer(), blind=b, final=a, blind_sha256=G.digest(b),
                              answer_sha256=G.digest(a))
        run_id = "S-20261231-001"

        def report():
            reduction = R.tally(run, view, key, answers, reviews, {}, operator="A", run_id=run_id,
                                recheck_seed=1, history=[])
            return R.finish(run, self.ix, subject, reduction, run_id=run_id, gate_id="M01",
                            commit="a"*40, manifest=self.manifest, manifest_sha256="b"*64)[0]
        clean = report()
        self.assertEqual(clean["status"], "no match")
        self.assertTrue(R.committed_record(run, clean)["gate_evidence"]["validated"])
        with self.assertRaisesRegex(ValueError, "changed queue"):
            R.tally(run, {}, key, answers, reviews, {}, operator="A", run_id=run_id,
                    recheck_seed=1, history=[])
        self.assertIsNone(run.tally_digest)
        with self.assertRaisesRegex(ValueError, "since validation"):
            R.committed_record(run, clean)
        reviews.pop(next(q for q in view if key[q][0] == "real"))
        self.assertEqual(report()["status"], "matches under review")
        view.pop(next(iter(view)))
        with self.assertRaises(ValueError):
            report()


class FindingTests(unittest.TestCase):
    def test_redaction_and_clearance(self):
        import gate_records as records
        run = "S-20261231-001"
        report = {"run_id": run, "subject": {"commit": "d"*40}}
        row = dict(path="src/example.cpp", lines=[1, 2], lane="L-TOK", groups=["G1"], id="C-0001")
        answer = evidence("F2")
        answer["tests"] = dict.fromkeys("CT1 CT2 CT3 CT4 CT5 CT5A CT6 CT7".split(), "yes")
        answer.update(reason="long-verbatim", notes="PRIVATE_MARKER")
        packet = {"text": "PRIVATE_MARKER"}
        blind = dict(evidence("F0"), packet=G.digest(packet))
        review = dict(person=reviewer(), blind=blind, final=evidence("F0"),
                      blind_sha256=G.digest(blind), answer_sha256=G.digest(answer),
                      raised_by="f2f3-review", ground="f2f3-review", decider="owner",
                      owner={"class": "F0", "reason": "idiom", "record": "OD"})
        dates = dict.fromkeys(("classified", "raised", "decided"), "2026-12-31")

        def make():
            return records.finding(row, report, 1, answer, "A", review, None, packet, {"A", "B"}, dates,
                                   subject_lines={"src/example.cpp": 2})

        row["lines"] = [1, 3]
        with self.assertRaises(ValueError):
            make()
        row["lines"] = [1, 2]
        result = make()
        self.assertNotIn("PRIVATE_MARKER", str(result))
        self.assertEqual(result["route"], "cleared")
        self.assertEqual(result["class"], "F0")
        review["ground"] = "PRIVATE_MARKER"
        with self.assertRaises(ValueError):
            make()
        review["ground"] = "f2f3-review"
        review.pop("owner")
        with self.assertRaises(ValueError):
            make()

        answer["class"] = "F1"
        review["owner"] = {"class": "F1", "reason": "idiom", "record": "OD"}
        for boundary in (True, False):
            packet["ours"] = {"boundary_review": boundary}
            answer["triggers"]["a"] = not boundary
            review["answer_sha256"] = G.digest(answer)
            blind["packet"] = G.digest(packet)
            review["blind_sha256"] = G.digest(blind)
            self.assertEqual(make()["route"], "cleared")
        answer["triggers"]["a"] = False
        review["answer_sha256"] = G.digest(answer)
        with self.assertRaises(ValueError):
            make()
