"""Tests of the mini blind-set builder and of BS-004m (SPEC-906 v0.10 R-145
D1; R-137, R-139 item 1, R-140 item 3, R-144): the new control candidates of
CAL-009 mixed with newly drawn planted copies, for blind classification.

Run with: python3 -m unittest discover -s tests/tools/simscan -v
The key is rebuilt into memory only; it is never written into the repository.
"""
import hashlib
import json
import os
import re
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
BUILDER = os.path.join(ROOT, "tools", "blindset")
CAL = os.path.join(HERE, "calibration")
BS = os.path.join(HERE, "blind", "BS-004m")
sys.path.insert(0, BUILDER)

import ssblind_m  # noqa: E402  (puts tools/simscan on the path)
import sscalib  # noqa: E402

_BUILT = {}


def sealed():
    with open(os.path.join(BS, "SEALED.md"), encoding="utf-8") as f:
        text = f.read()
    seed = int(re.search(r"Builder seed: (\d+)", text).group(1))
    sha = re.search(r"Key SHA-256: `([0-9a-f]{64})`", text).group(1)
    return seed, sha


def built():
    """One rebuild from the committed seed (about a minute: BS-003 and the
    earlier draws are rebuilt for the R-144 exclusions)."""
    if not _BUILT:
        seed, _ = sealed()
        files, key, key_text, key_sha = ssblind_m.build(CAL, seed)
        _BUILT.update(files=files, key=key, key_text=key_text, key_sha=key_sha)
    return _BUILT


def tree(base):
    out = {}
    for dp, _, fs in os.walk(base):
        for f in fs:
            full = os.path.join(dp, f)
            rel = os.path.relpath(full, base).replace(os.sep, "/")
            if rel == "PROVENANCE.json":
                continue
            with open(full, encoding="utf-8", newline="") as fh:
                out[rel] = fh.read()
    return out


class MiniBlindSet(unittest.TestCase):

    def test_SPEC906_R139_item1_rebuild_is_byte_identical_and_sealed(self):
        b = built()
        self.assertEqual(tree(BS), b["files"])
        _, sha = sealed()
        self.assertEqual(b["key_sha"], sha)
        self.assertEqual(hashlib.sha256(b["key_text"].encode("utf-8")).hexdigest(), sha)
        self.assertFalse(any("key" in p.lower() and p != "SEALED.md" for p in b["files"]))

    def test_SPEC906_R145_D1_every_new_control_candidate_of_CAL009_is_in_the_set(self):
        with open(os.path.join(CAL, "records", "CAL-009.json"), encoding="utf-8") as f:
            rec = json.load(f)
        want = {(c["path"], tuple(c["lines"])) for c in rec["new_control_candidates"]["items"]}
        self.assertEqual(len(want), 7)
        got = {(e["path"], tuple(e["lines"])) for e in built()["key"]["items"] if e["origin"] == "negative-control"}
        self.assertEqual(got, want)
        names = sorted(os.path.basename(p)[:3] for p, _ in want)
        self.assertEqual(names, ["h04", "h15", "h19", "h20", "h21", "h26", "h29"])

    def test_SPEC906_R139_item1_plants_types_sizes_and_split(self):
        key = built()["key"]
        t = key["t"]
        plants = [e for e in key["items"] if e["origin"] == "planted-copy"]
        controls = [e for e in key["items"] if e["origin"] == "negative-control"]
        self.assertGreaterEqual(len(plants), max(10, len(controls)))
        kinds = {e["kind"] for e in plants}
        for prefix in ("T1-", "T2-", "T3-"):
            self.assertTrue(any(k.startswith(prefix) for k in kinds), prefix)
        self.assertGreaterEqual(sum(e["kind"] in ("T3-split-files",) and e["parts"] == 2 for e in plants), 2)
        self.assertTrue(all(e["span_tokens"] >= t for e in plants))
        # no visible field separates the controls: bands and type-1 >= t occur on both sides
        for e in controls:
            self.assertTrue(any(p["band"] == e["band"] for p in plants), e["band"])
        self.assertTrue(any(p["type1_at_least_t"] for p in plants))
        self.assertTrue(any(not p["type1_at_least_t"] for p in plants))
        self.assertEqual(sum(p["descriptions_differ"] for p in plants),
                         key["blindness"]["plants_presented_under_another_description"])

    def test_SPEC906_R144_plants_are_fresh(self):
        key = built()["key"]
        self.assertTrue(ssblind_m._seed_is_new(key["seed"]))
        self.assertEqual(key["earlier_sets_rebuilt"]["BS-003"],
                         "0dc8fa528fe8657185458d5b4220aecc1b8a09b1d0ab4c12e600fa0a8d33f3a2")
        self.assertGreater(key["earlier_sets_rebuilt"]["d4_rehearsal_fragments"], 0)
        for e in key["items"]:
            if e["origin"] == "planted-copy":
                inside, n = e["lines_in_earlier_blind_fragments"]
                self.assertLessEqual(inside * 3, n * 2)
        with self.assertRaises(ValueError):
            ssblind_m.build(CAL, sscalib.plant_seed(1, 1))

    def test_SPEC906_R139_package_reveals_no_origin(self):
        files = built()["files"]
        for p, text in files.items():
            if p.startswith("operator-A/items/") or p in ("operator-A/INSTRUCTIONS.md",
                                                           "operator-A/ANSWERS-TEMPLATE.json"):
                for word in ("gpt", "h04_", "h15_", "h19_", "h20_", "h21_", "h26_", "h29_", "reimpl", "planted",
                             "negative/", "host_", "Invented host file", "CONTROLS-GPT", "// Description "):
                    self.assertNotIn(word, text, (p, word))
        items = [p for p in files if p.startswith("operator-A/items/")]
        self.assertEqual(len(items), len(built()["key"]["items"]))

    def test_SPEC906_R140_item3_assemble_adds_the_pinned_specification(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest = os.path.join(tmp, "pkg")
            n = ssblind_m.assemble(BS, dest)
            self.assertGreater(n, 3)
            with open(os.path.join(dest, ssblind_m.SPEC_IN_PACKAGE), "rb") as f:
                self.assertEqual(hashlib.sha256(f.read()).hexdigest(), ssblind_m.SPEC_SHA256)
            self.assertTrue(os.path.isfile(os.path.join(dest, "reference", "REF-002", "INDEX.md")))
            self.assertFalse(os.path.exists(os.path.join(dest, "SEALED.md")))


if __name__ == "__main__":
    unittest.main()
