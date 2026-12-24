"""Tests of the blind-set builder (SPEC-906 v0.7 R-139 items 1, 4 and 5;
R-144; R-135; T-906-25, T-906-31).

Run with: python3 -m unittest discover -s tests/tools/simscan -v
The key is rebuilt into memory only; it is never written into the repository.
"""
import hashlib
import json
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
TOOL = os.path.join(ROOT, "tools", "simscan")
BUILDER = os.path.join(ROOT, "tools", "blindset")
CAL = os.path.join(HERE, "calibration")
BS = os.path.join(HERE, "blind", "BS-001")
sys.path.insert(0, TOOL)
sys.path.insert(0, BUILDER)

import sscalib  # noqa: E402
import ssblind  # noqa: E402

PACKAGES = ("operator-A", "operator-B", "regression")
_BUILT = {}


def sealed():
    with open(os.path.join(BS, "SEALED.md"), encoding="utf-8") as f:
        text = f.read()
    seed = int(re.search(r"Builder seed: (\d+)", text).group(1))
    sha = re.search(r"Key SHA-256: `([0-9a-f]{64})`", text).group(1)
    return seed, sha


def built():
    """One rebuild from the committed seed, shared by the tests."""
    if not _BUILT:
        seed, _ = sealed()
        files, key, key_text, key_sha = ssblind.build(CAL, seed)
        _BUILT.update(files=files, key=key, key_text=key_text, key_sha=key_sha)
    return _BUILT


def committed_files():
    out = {}
    for dp, _, fs in os.walk(BS):
        for f in fs:
            full = os.path.join(dp, f)
            rel = os.path.relpath(full, BS).replace(os.sep, "/")
            with open(full, encoding="utf-8") as fh:
                out[rel] = fh.read()
    return out


# Words that would tell an operator where an item comes from. None of them
# may occur in any file of an operator package (R-139 item 1: neutral IDs,
# neutral file names and identical fields).
ORIGIN_WORDS = (
    r"plant", r"reimpl", r"re-?implement", r"negative[ -]control", r"control set", r"exclusion[ -]pair",
    r"decoy", r"ground[ -]truth", r"\bseed", r"\bCAL-0", r"T-M01", r"\bP-\d{4}", r"host_\d", r"calib_",
    r"\bgpt\b", r"expected class", r"copied from", r"genuine", r"written by session",
    r"\bkey file", r"BS-001-key", r"plant seed", r"space [12]\b", r"\bdraw\b", r"\bsealed\b",
    r"same-model", r"other-model", r"\bs2\b", r"\bs3\b", r"description \d+\b", r"\bentry \d+:",
)
# Words that may occur in code or in the quoted descriptions, but never
# outside the code blocks and quotations of an item file.
ITEM_FIELD_WORDS = (r"\bcontrol", r"\bnegative", r"\bpair", r"\bcopy", r"\bcalibration", r"\bF[0-3]\b",
                    r"\bpositive", r"\bfalse alarm", r"\borigin")


def outside_code(text):
    out, in_code = [], False
    for ln in text.split("\n"):
        if ln.startswith("```"):
            in_code = not in_code
            continue
        if not in_code and not ln.startswith(">"):
            out.append(ln)
    return "\n".join(out)


class BlindSetReproduction(unittest.TestCase):
    def test_r139_rebuild_from_seed_reproduces_packages_and_key_hash(self):
        """SPEC-906-R-139 item 1, R-43: rebuilding from the committed seed
        gives every committed file byte for byte, and the key whose SHA-256
        SEALED.md records."""
        b = built()
        _, sha = sealed()
        com = committed_files()
        self.assertEqual(set(com) - {"PROVENANCE.json"}, set(b["files"]))
        for rel, text in sorted(b["files"].items()):
            self.assertEqual(com[rel], text, rel)
        self.assertEqual(b["key_sha"], sha)
        self.assertEqual(hashlib.sha256(b["key_text"].encode("utf-8")).hexdigest(), sha)

    def test_r139_key_not_in_repository(self):
        """SPEC-906-R-139 item 1: only the key's hash is committed."""
        b = built()
        for rel, text in committed_files().items():
            self.assertNotIn('"origin"', text, rel)
            for e in b["key"]["items"][:20]:
                self.assertNotIn(e["item_sha256"], text, rel)
        for dp, _, fs in os.walk(os.path.join(ROOT, "tests")):
            for f in fs:
                self.assertFalse(f.endswith("-key.json"), os.path.join(dp, f))


class BlindSetNeutrality(unittest.TestCase):
    def test_r139_no_package_file_reveals_an_items_origin(self):
        """SPEC-906-R-139 items 1 and 4: no file of a package holds a word,
        path, seed or name revealing which items are controls, planted
        copies or pair items."""
        com = committed_files()
        pkg = {rel: text for rel, text in com.items() if rel.split("/")[0] in PACKAGES}
        self.assertGreater(len(pkg), 500)
        for rel, text in sorted(pkg.items()):
            for w in ORIGIN_WORDS:
                self.assertIsNone(re.search(w, text, re.IGNORECASE), f"{rel}: {w}")
            if rel.split("/")[1] == "items":
                fields = outside_code(text)
                for w in ITEM_FIELD_WORDS:
                    self.assertIsNone(re.search(w, fields, re.IGNORECASE), f"{rel}: {w}")
            else:
                self.assertIsNone(re.search(r"\borigin", text, re.IGNORECASE), rel)
        seed, _ = sealed()
        for rel, text in pkg.items():
            self.assertNotIn(str(seed), text, rel)
            self.assertNotIn("tests/tools", text, rel)
            self.assertNotIn("foreign/", text, rel)
            self.assertNotIn("negative/", text, rel)

    def test_r139_neutral_file_names_and_identical_fields(self):
        """SPEC-906-R-139 item 1: neutral file names; every item file has the
        same fields in the same order."""
        com = committed_files()
        for label in PACKAGES:
            names = sorted(rel for rel in com if rel.startswith(label + "/"))
            items = [n for n in names if n.startswith(f"{label}/items/")]
            self.assertEqual(set(names) - set(items),
                             {f"{label}/INSTRUCTIONS.md", f"{label}/ANSWERS-TEMPLATE.json"})
            self.assertEqual(items, [f"{label}/items/{k:03d}.md" for k in range(1, len(items) + 1)])
            for n in items:
                fields = [ln.split(":")[0] for ln in com[n].split("\n") if ln.startswith("- ")
                          and not ln.startswith("- Part ")]
                self.assertEqual(fields, ["- Lane", "- Span, our side (normalised tokens, measured by the tooling)",
                                          "- Longest type-1 stretch (tokens, measured by the tooling)",
                                          "- Type-1 stretch of at least t (40 tokens)", "- Our side"], n)
                self.assertRegex(com[n], r"^# Item (BS1|RS1)-\d{4}\n")
                self.assertIn("## Description (the quoted text", com[n])
                self.assertIn("## Corpus side", com[n])

    def test_r139_operators_get_the_same_items_in_different_orders(self):
        """SPEC-906-R-139 item 6: both operators classify the same set."""
        b = built()
        a, o = b["key"]["orders"]["operator-A"], b["key"]["orders"]["operator-B"]
        self.assertEqual(sorted(a), sorted(o))
        self.assertNotEqual(a, o)
        com = committed_files()
        for label, order in (("operator-A", a), ("operator-B", o)):
            tmpl = json.loads(com[f"{label}/ANSWERS-TEMPLATE.json"])
            self.assertEqual([e["item"] for e in tmpl["entries"]], order)
            for k, iid in enumerate(order, 1):
                self.assertTrue(com[f"{label}/items/{k:03d}.md"].startswith(f"# Item {iid}\n"))
        for k, iid in enumerate(a, 1):
            text = com[f"operator-A/items/{k:03d}.md"]
            j = o.index(iid) + 1
            self.assertEqual(text, com[f"operator-B/items/{j:03d}.md"])


class BlindSetComposition(unittest.TestCase):
    def items(self, origin=None):
        return [e for e in built()["key"]["items"] if origin is None or e["origin"] == origin]

    def test_r139_every_control_candidate_and_at_least_as_many_plants(self):
        """SPEC-906-R-139 item 1: every negative-control candidate of the
        calibration in force; at least as many planted copies, at least 10,
        types 1 to 3 at sizes of at least t, at least 2 split across files."""
        with open(os.path.join(CAL, "records", "CAL-007.json"), encoding="utf-8") as f:
            rec = json.load(f)
        locs = {(c["path"], c["lane"], tuple(c["lines"])) for c in rec["control_candidates_by_location"]}
        locs |= {(c["path"], c["lane"], tuple(c["lines"]))
                 for c in rec["new_plants"]["control_candidates_by_location"]}
        controls = self.items("negative-control")
        self.assertEqual({(e["path"], e["lane"], tuple(e["lines"])) for e in controls}, locs)
        plants = self.items("planted-copy")
        self.assertGreaterEqual(len(plants), max(len(controls), 10))
        kinds = {e["kind"] for e in plants}
        for prefix in ("T1-", "T2-", "T3-"):
            self.assertTrue(any(k.startswith(prefix) for k in kinds), prefix)
        self.assertGreaterEqual(sum(e["kind"] in ssblind.SPLIT_ACROSS for e in plants), 2)
        t = built()["key"]["t"]
        for e in plants:
            self.assertGreaterEqual(e["span_tokens"], t, e["id"])
            self.assertTrue(e["verified_candidate"])
        # edited copies with no type-1 stretch of t tokens (R-139 item 4)
        self.assertGreaterEqual(sum(not e["type1_at_least_t"] for e in plants), 10)

    def test_r139_exclusion_pairs_one_choice_at_a_time(self):
        """SPEC-906-R-139 item 4: a pair for each of X1, X2, X3 and the
        counting unit, covering the six themes, with spans below t, between
        t and 4t and above 4t, and planted members with no type-1 stretch
        of t."""
        pairs = self.items("exclusion-pair")
        by = {}
        for e in pairs:
            by.setdefault(e["pair"], []).append(e)
        for name, members in by.items():
            self.assertEqual(sorted(m["expected_class"] for m in members), ["F0", "F2 or F3"], name)
            self.assertEqual(len({m["band"] for m in members}), 1, name)
        self.assertEqual({e["exclusion"] for e in pairs}, {"X1", "X2", "X3", "count"})
        self.assertEqual(len({e["theme"] for e in pairs}), 6)
        self.assertEqual({e["band"] for e in pairs}, {"below-t", "t-to-4t", "above-4t"})
        for band in ("t-to-4t", "above-4t"):
            self.assertTrue(any(e["band"] == band and e["expected_class"] != "F0" and not e["type1_at_least_t"]
                                for e in pairs), band)

    def test_r144_plants_are_fresh(self):
        """SPEC-906-R-144: the blind set's planted copies use a new seed and
        no fragment of an earlier plant draw."""
        key = built()["key"]
        corpus = ssblind.Corpus(CAL)
        earlier = set()
        for space, s in ssblind.EARLIER_DRAWS:
            _, truth, _ = sscalib.build_subject(CAL, corpus.manifest, corpus.params, corpus.hasher, corpus.commons,
                                                sscalib.plant_seed(s, space))
            earlier |= {(r["source"], r["source_lines"][0], r["source_lines"][1]) for r in truth
                        if r["lane"] == "L-TOK"}
            self.assertNotEqual(sscalib.plant_seed(s, space), key["seed"])
        for e in self.items("planted-copy"):
            self.assertNotIn((e["source"], e["source_lines"][0], e["source_lines"][1]), earlier, e["id"])
            self.assertEqual(e["draw"], "fresh")


class RegressionSet(unittest.TestCase):
    def test_r139_item5_sealed_regression_set_of_caught_plants(self):
        """SPEC-906-R-139 item 5, R-135: earlier caught plants mixed with
        negative-control items under neutral IDs; none of them is a plant
        of the blind set."""
        key = built()["key"]
        reg = key["regression"]["items"]
        plants = [e for e in reg if e["origin"] == "planted-copy"]
        controls = [e for e in reg if e["origin"] == "negative-control"]
        self.assertGreaterEqual(len(plants), 20)
        self.assertGreaterEqual(len(controls), 20)
        self.assertEqual({e["origin"] for e in reg}, {"planted-copy", "negative-control"})
        for e in plants:
            self.assertTrue(e["caught_where_planted"] and e["verified_candidate"], e["id"])
            self.assertTrue(e["draw"].startswith("plant seed space "), e["id"])
        blind = {(e["source"], tuple(e["source_lines"])) for e in key["items"] if e["origin"] == "planted-copy"}
        for e in plants:
            self.assertNotIn((e["source"], tuple(e["source_lines"])), blind)
        self.assertTrue(all(e["id"].startswith("RS1-") for e in reg))
        self.assertEqual(sorted(key["regression"]["order"]), sorted(e["id"] for e in reg))


if __name__ == "__main__":
    unittest.main()
