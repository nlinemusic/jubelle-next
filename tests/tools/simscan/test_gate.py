"""Synthetic records only. No classifications of scanner material."""
import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools/simscan-dryrun"))
import gate as G


def evidence(c):
    return {"class": c, "reason": "fixture", "tests": {"CT-1": "fixture"},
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

    def result(self, provisional=False):
        return G.reduce_gate(self.view, self.key, self.answers, self.reviews, self.rewrites,
                             operator="A", run_id="run", seed=9, first=True,
                             provisional=provisional, history=[])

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
        record["rescan"]["classes"].append("F2")
        self.assertIn(self.real, self.result()["pending"])

    def test_disclosure(self):
        b = dict(evidence("F1"), packet=G.digest(self.p))
        for bad in [dict(id="A"), dict(history=["x"]), dict(coordinator=True), dict(reference="other")]:
            with self.assertRaises(ValueError):
                G.disclose(self.p, "A", {**reviewer(), **bad}, b, {})
        self.assertEqual(G.disclose(self.p, "A", reviewer(), b, {})["blind_sha256"], G.digest(b))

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

    def test_second_operator(self):
        previous = {"x": "F1", "y": "F2"}
        self.assertEqual(self.r.package_b(previous, [9, 1, 1], [10, 1, 1], 1, 10)["reclassify"], ["x"])
        self.assertFalse(self.r.package_b(previous, [10, 1, 19], [10, 1, 20], 9, 10)["invalidated"])
        self.assertTrue(self.r.package_b(previous, [10, 1, 19], [10, 1, 20], 10, 10)["invalidated"])

    def test_report_round_trip(self):
        R = self.r
        subject = G.kit._subject_of({"src/u.cpp": b"\n"})
        run = R.ssrun.RunResult()
        run.canary = run.split_canary = "detected"
        run.self_recall = dict(found=1, sampled=1)
        run.index_check = "pass"
        run.calibration, run.context, run.date = self.cal, self.ctx.copy(), self.date
        for row in run.coverage.values():
            row["files_examined"] = 1
        counts = dict.fromkeys(G.COUNTS, 0)
        counts.update(reference_set_version="REF-002", calibration_items=4, calibration_items_correct=4)
        result = dict(consistency=counts, routes={}, decisions={}, pending=[])

        def finish():
            return R.finish(run, self.ix, subject, result, run_id="S-20261231-001", gate_id="M01",
                            commit="a"*40, manifest=self.manifest, manifest_sha256="b"*64)
        report, line = finish()
        self.assertIn(R.LABEL, line)
        self.assertEqual(report["status"], "no match")
        report["calibration"]["result"] = "pass"
        with self.assertRaises(ValueError):
            R.validate(report, self.cal, counts, {}, [], {})
        run.context["reclassify"] = ["a"]
        self.assertEqual(finish()[0]["status"], "matches under review")
        run.split_canary = "missed"
        self.assertEqual(finish()[0]["status"], "not run")
