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

    def test_sealed(self):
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
