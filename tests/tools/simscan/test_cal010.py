"""Only abstract score rows. No keys, operator material or blind builders."""
import json
from pathlib import Path
import sys
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools/simscan-dryrun"))
import cal010 as C


class Builder(unittest.TestCase):
    def test_tool_history_preserves_first_occurrence(self):
        import cal008
        from unittest.mock import patch
        record = dict(unit="fixture", history=[dict(session=s) for s in ("Z", "A", "Z")])
        with patch.object(cal008, "_load", return_value=record):
            self.assertEqual(cal008._histories(next(iter(cal008.TOOL_UNITS))), ("fixture", ["Z", "A"]))

    def test_boundaries(self):
        self.assertTrue(all(C.scored([1, 1, 19], [1, 1, 20], 9, 10).values()))
        for hits in ([0, 1, 20], [1, 0, 20], [1, 1, 18]):
            self.assertFalse(C.scored(hits, [1, 1, 20], 0, 10)["t_cls"])
        self.assertFalse(C.scored([1]*3, [1]*3, 100, 111)["t_cal_6"])

    def rows(self):
        return [dict(id=i, plant=i != 4, source=f"BS-{i:03d}", sentence_order=True,
                     old="F2", new="F2", oc2_iv=True, clarification=False) for i in range(1, 5)]

    def test_regression_never_offsets_a_loss(self):
        rows = self.rows()
        rows[0]["new"] = "F1"
        rows[1]["old"] = "F1"
        result = C.regress(rows, False)
        self.assertFalse(result["resolved"])
        self.assertEqual(result["lost"], 1)
        self.assertEqual(result["oc2_iv_lowered"], 1)
        self.assertEqual(result["old_sensitivity"], result["new_sensitivity"])
        self.assertNotIn("lost_ids", result)

    def test_owner_limits(self):
        prior = json.loads(C.BASE.read_bytes())
        lanes, decision = C.owner_limits(prior)
        self.assertEqual(lanes["L-TOK"]["a"]["ceiling_per_1000"], 16.4)
        self.assertFalse(decision["reopen"])
        self.assertEqual(decision["hash_ceiling"], 0)
        prior["control_candidates_by_location"].append(dict(lane="L-HASH", path="other"))
        self.assertTrue(C.owner_limits(prior)[1]["reopen"])

    def synthetic_annex(self):
        d = json.loads(C.BASE.read_bytes())
        locations = {C.location(x) for x in d["control_candidates_by_location"]}
        new = {C.location(x) for x in d["new_control_candidates"]["items"]}
        private = dict(operators=["A"], earlier_rates=[], sets={},
                       regression=dict(key_sha256="a"*64, items=self.rows()))
        answer = dict.fromkeys(C.FIELDS, "PRIVATE_MARKER")
        answer.update(evidence="PRIVATE_MARKER", disputed=False)
        for name, subset, n in zip(C.GROUPS, (locations-new, new), (120, 11)):
            rows = [dict(kind="plant", type=1+i%3) for i in range(n)]
            rows.extend(dict(kind="control", location=x) for x in sorted(subset))
            for i, row in enumerate(rows):
                row.update(id=f"PRIVATE_MARKER{i}", answers={"A": {**answer, "class": "F2" if i < n else "F0"}})
            private["sets"][name] = dict(items=rows, key_sha256=d["blind_set"]["key_sha256"])
        private["commitments"] = {k: v["key_sha256"] for k, v in private["sets"].items()}
        private["commitments"]["regression"] = "a"*64
        return private

    def test_duplicate_fields_and_invalid_flags(self):
        with self.assertRaises(ValueError):
            json.loads('{"answers":{"class":"F0","class":"F3"}}', object_pairs_hook=C.unique_fields)
        private = self.synthetic_annex()
        answer = private["sets"][C.GROUPS[0]]["items"][0]["answers"]["A"]
        for field in ("disputed", "unresolved"):
            answer[field] = 0
            with self.assertRaises(ValueError):
                C.build(private)
            answer[field] = False
        for field in ("plant", "sentence_order", "oc2_iv", "clarification"):
            rows = self.rows()
            rows[0][field] = "false"
            with self.assertRaises(ValueError):
                C.regress(rows, False)
        with self.assertRaises(ValueError):
            C.regress(self.rows(), "false")

    def test_pair_miss_is_independent_of_ordinary_rate(self):
        from copy import deepcopy
        private = self.synthetic_annex()
        private["operators"].append("B")
        for group in private["sets"].values():
            for row in group["items"]:
                row["answers"]["B"] = deepcopy(row["answers"]["A"])
        rows = private["sets"][C.GROUPS[0]]["items"]
        for expected, source in (("F0", rows[0]), ("F2/F3", rows[-1])):
            rows.append(dict(kind="pair", exclusion="PRIVATE_MARKER", expected=expected,
                             id="pair-"+expected, answers=deepcopy(source["answers"])))
        rows[-1]["answers"]["B"]["class"] = "F3"
        rows[-1]["dispute_review"] = "PRIVATE_MARKER"
        result = C.build(private)
        self.assertNotIn("PRIVATE_MARKER", json.dumps(result))
        a, b = (result["per_operator"][k] for k in private["operators"])
        self.assertFalse(a["t_cls"])
        self.assertTrue(b["t_cls"])
        self.assertEqual((a["missed"], b["missed"]), (1, 0))
        self.assertEqual((a["pair_misses"], b["pair_misses"]), (1, 0))
        for op in (a, b):
            self.assertEqual(op["pair_alarms"], 1)
            self.assertEqual(op["classified_rate"], 0)
            self.assertEqual(op["controls"], 118)
            self.assertTrue(op["pair_review_required"])
        rows[-1]["answers"]["B"]["unresolved"] = True
        self.assertFalse(C.build(private)["per_operator"]["B"]["t_cls"])
        rows[-1]["expected"] = "unknown"
        with self.assertRaises(ValueError):
            C.build(private)

    def combined_annex(self):
        private = self.synthetic_annex()
        private["specification"] = "0.11"
        private["regression"].update(coverage_gaps=[], prior_pairs=True)
        for row in private["regression"]["items"]:
            row.update(rules=["Q-P16"], disputed=True)
            if row["source"] == "BS-004":
                row["source"] = "BS-004m"
            row["columns"] = {v: {"class": "F2", "baseline": v, "blind": True,
                                 "evidence": "PRIVATE_MARKER", "reference": "REF-002"}
                              for v in C.VERSIONS}
        return private

    def test_T906_42_middle_loss_survives_recovery(self):
        private = self.combined_annex()
        row = private["regression"]["items"][0]
        row["columns"]["0.10"]["class"] = "F1"
        result = C.build(private)
        self.assertEqual(result["result"], "awaiting-review")
        self.assertNotIn("PRIVATE_MARKER", json.dumps(result))
        self.assertNotIn("lost_ids", json.dumps(result))
        summary = result["regression"]
        self.assertFalse(summary["resolved"])
        pairs = summary["comparisons"]
        self.assertEqual(pairs["0.9-0.10"]["lost"], 1)
        self.assertEqual(pairs["0.10-0.11"]["changes"]["Q-P16"], 1)
        self.assertEqual(pairs["0.9-0.11"]["lost"], 0)
        resolution = dict(investigation="fixture", owner_decision="fixture")
        row["resolutions"] = {"0.9-0.11": resolution}
        self.assertFalse(C.combined(private["regression"])["resolved"])
        row["resolutions"]["0.9-0.10"] = resolution
        self.assertTrue(C.combined(private["regression"])["resolved"])

    def test_T906_42_refuse_incomplete_comparison(self):
        for field in ("0.9", "0.10", "0.11"):
            private = self.combined_annex()
            del private["regression"]["items"][0]["columns"][field]
            with self.assertRaises(ValueError):
                C.build(private)
        for change in (dict(coverage_gaps=["missing"]), dict(prior_pairs=False)):
            private = self.combined_annex()
            private["regression"].update(change)
            with self.assertRaises(ValueError):
                C.build(private)
        private = self.combined_annex()
        private["regression"]["items"][0]["columns"]["0.10"]["blind"] = False
        with self.assertRaises(ValueError):
            C.build(private)

    def test_T906_41_rate_boundary(self):
        prior = json.loads(C.BASE.read_bytes())
        for n in (32, 33):
            prior["false_alarms"]["per_lane"]["L-TOK"]["a"].update(lines=2000, candidates=n)
            self.assertEqual(C.owner_limits(prior)[0]["L-TOK"]["a"]["exceeded"], n == 33)

    def test_sealed(self):
        private = self.synthetic_annex()
        rows = private["sets"]["BS-004m"]["items"]
        record = C.build(private)
        self.assertEqual(record["result"], "awaiting-review")
        self.assertEqual(record["per_operator"]["A"]["controls"], 118)
        self.assertNotIn("PRIVATE_MARKER", json.dumps(record))
        rows[0]["answers"]["A"]["evidence"] = ""
        with self.assertRaises(ValueError):
            C.build(private)
        rows[0]["answers"]["A"]["evidence"] = "PRIVATE_MARKER"
        with self.assertRaisesRegex(ValueError, "missing"):
            C.build({})
        rows.pop()
        with self.assertRaises(ValueError):
            C.build(private)
