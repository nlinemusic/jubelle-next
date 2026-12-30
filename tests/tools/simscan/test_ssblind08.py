"""Tests of the v0.8 blind-set builder and of BS-002 / RS-002 (SPEC-906 v0.8
R-139 items 1, 4, 5 and 6; R-140 item 3; R-144; R-137 CT-5A).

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
BS = os.path.join(HERE, "blind", "BS-002")
BS1 = os.path.join(HERE, "blind", "BS-001")
sys.path.insert(0, TOOL)
sys.path.insert(0, BUILDER)

import sscalib  # noqa: E402
import ssblind  # noqa: E402
import ssblind08  # noqa: E402
import ssblind_pairs  # noqa: E402
import ssblind_pairs08  # noqa: E402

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
        files, key, key_text, key_sha = ssblind08.build(CAL, seed)
        _BUILT.update(files=files, key=key, key_text=key_text, key_sha=key_sha)
    return _BUILT


def tree(base):
    out = {}
    for dp, _, fs in os.walk(base):
        for f in fs:
            full = os.path.join(dp, f)
            rel = os.path.relpath(full, base).replace(os.sep, "/")
            with open(full, encoding="utf-8", newline="") as fh:
                out[rel] = fh.read()
    return out


_COMMITTED = {}


def committed_files():
    if not _COMMITTED:
        _COMMITTED.update(tree(BS))
    return _COMMITTED


def is_reference(rel):
    return rel.split("/")[1] == "reference"


# Words that would tell an operator where an item comes from. None of them
# may occur in any file of an operator package outside reference/ (R-139
# item 1: neutral IDs, neutral file names and identical fields). reference/
# holds unchanged copies of SPEC-906 v0.8 and REF-001, the same in every
# package, and says nothing about any item.
ORIGIN_WORDS = (
    r"plant", r"reimpl", r"re-?implement", r"negative[ -]control", r"control set", r"exclusion[ -]pair",
    r"decoy", r"ground[ -]truth", r"\bseed", r"\bCAL-0", r"T-M01", r"\bP-\d{4}", r"host_\d", r"calib_",
    r"\bgpt\b", r"expected class", r"copied from", r"genuine", r"written by session",
    r"\bkey file", r"-key\.json", r"plant seed", r"space [12]\b", r"\bdraw\b", r"\bsealed\b",
    r"same-model", r"other-model", r"\bs2\b", r"\bs3\b",
    r"BS-001", r"BS1-",
)
# Words about how this set was assembled (v0.8): never in an instruction
# sheet or template, and never outside the code blocks and quotations of an
# item file (descriptions and code may use them in their ordinary sense).
ASSEMBLY_WORDS = (r"\bprevious\b", r"presented under", r"neighbour", r"unrelated job", r"different job",
                  r"related job", r"same job", r"ct-?5a pair", r"\bmember\b", r"description \d+\b",
                  r"\bentry \d+:")
# Words that may occur in code or in the quoted descriptions, but never
# outside the code blocks and quotations of an item file.
ITEM_FIELD_WORDS = (r"\bcontrol", r"\bnegative", r"\bpair", r"\bcopy", r"\bcalibration", r"\bF[0-3]\b",
                    r"\bpositive", r"\bfalse alarm", r"\borigin", r"\bunsure", r"\bREF-001\b", r"\bE\d\d-[DCO]\d")

ITEM_FIELDS = ["- Lane", "- Span, our side (normalised tokens, measured by the tooling)",
               "- Longest type-1 stretch (tokens, measured by the tooling)",
               "- Type-1 stretch of at least t (40 tokens)", "- Our side"]
ITEM_SECTIONS = ["## Our side's job (the quoted text of CT-5 and the CT-3 counting rules; ours for CT-5A)",
                 "## Corpus side's job (the corpus side's description for CT-5A)",
                 "## Corpus side (the enclosing function or block; matched lines marked *)"]


def outside_code(text):
    out, in_code = [], False
    for ln in text.split("\n"):
        if ln.startswith("```"):
            in_code = not in_code
            continue
        if not in_code and not ln.startswith(">"):
            out.append(ln)
    return "\n".join(out)


class BlindSet08Reproduction(unittest.TestCase):
    def test_r139_rebuild_from_seed_reproduces_packages_and_key_hash(self):
        """SPEC-906-R-139 item 1, R-43: rebuilding BS-002 from the committed
        seed gives every committed file byte for byte, and the key whose
        SHA-256 SEALED.md records."""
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
            for e in b["key"]["items"][:20] + b["key"]["regression"]["items"][:20]:
                self.assertNotIn(e["item_sha256"], text, rel)
        for dp, _, fs in os.walk(ROOT):
            if ".git" in dp.split(os.sep):
                continue
            for f in fs:
                self.assertFalse(f.endswith("-key.json"), os.path.join(dp, f))

    def test_r144_seed_differs_from_every_earlier_seed(self):
        """SPEC-906-R-144: a new seed."""
        seed, _ = sealed()
        self.assertNotEqual(seed, ssblind.DEFAULT_SEED)
        for space, s in ssblind.EARLIER_DRAWS:
            self.assertNotEqual(sscalib.plant_seed(s, space), seed)
        with self.assertRaises(ValueError):
            ssblind08.build(CAL, ssblind.DEFAULT_SEED)


class BlindSet08Packages(unittest.TestCase):
    def test_r139_no_package_word_reveals_an_items_origin(self):
        """SPEC-906-R-139 items 1 and 4: no package file outside reference/
        holds a word, path, seed or name revealing which items are
        controls, planted copies or pair items, or how a description was
        chosen."""
        com = committed_files()
        pkg = {rel: text for rel, text in com.items() if rel.split("/")[0] in PACKAGES and not is_reference(rel)}
        self.assertGreater(len(pkg), 400)
        for rel, text in sorted(pkg.items()):
            for w in ORIGIN_WORDS:
                self.assertIsNone(re.search(w, text, re.IGNORECASE), f"{rel}: {w}")
            if rel.split("/")[1] == "items":
                fields = outside_code(text)
                for w in ITEM_FIELD_WORDS + ASSEMBLY_WORDS:
                    self.assertIsNone(re.search(w, fields, re.IGNORECASE), f"{rel}: {w}")
            else:
                self.assertIsNone(re.search(r"\borigin", text, re.IGNORECASE), rel)
                for w in ASSEMBLY_WORDS:
                    self.assertIsNone(re.search(w, text, re.IGNORECASE), f"{rel}: {w}")
        seed, _ = sealed()
        for rel, text in com.items():
            if rel.split("/")[0] in PACKAGES:
                self.assertNotIn(str(seed), text, rel)
                self.assertNotIn(str(ssblind.DEFAULT_SEED), text, rel)
            if rel.split("/")[0] in PACKAGES and not is_reference(rel):
                self.assertNotIn("tests/tools", text, rel)
                self.assertNotIn("foreign/", text, rel)
                self.assertNotIn("negative/", text, rel)

    def test_r140_item3_every_package_holds_spec_v08_and_all_of_ref001(self):
        """SPEC-906-R-140 item 3: every operator is given the reference set
        in force (all of REF-001, unchanged, committed in each package) and
        SPEC-906 v0.8 (added unchanged at hand-over by --assemble, checked
        against its pinned SHA-256). Once v0.8 is superseded and
        specs/approved/ holds a later version (T-M01-04q), --assemble must
        refuse to hand a BS-002 package over with that later version."""
        import tempfile
        com = committed_files()
        with open(os.path.join(ROOT, ssblind08.SPEC_FILE), encoding="utf-8", newline="") as f:
            spec = f.read()
        with open(os.path.join(ROOT, "provenance", "specs.json"), encoding="utf-8") as f:
            pins = json.load(f)
        pins = pins["pins"]
        self.assertIn(("SPEC-906", "0.8", ssblind08.SPEC_SHA256),
                      {(e.get("id"), e.get("version"), e.get("sha256")) for e in pins})
        current = hashlib.sha256(spec.encode("utf-8")).hexdigest() == ssblind08.SPEC_SHA256
        if current:
            self.assertIn("| Version | 0.8 |", spec)
        else:
            v08 = [e for e in pins if e.get("id") == "SPEC-906" and e.get("version") == "0.8"]
            self.assertEqual([e.get("status") for e in v08], ["Superseded"])
            self.assertNotIn("| Version | 0.8 |", spec)
        ref = tree(os.path.join(ROOT, ssblind08.REF_DIR))
        self.assertIn("INDEX.md", ref)
        self.assertIn("VERSION", ref)
        for label in PACKAGES:
            refs = {rel[len(label) + len("/reference/"):]: text for rel, text in com.items()
                    if rel.startswith(label + "/reference/")}
            self.assertEqual(refs, {"REF-001/" + k: v for k, v in ref.items()}, label)
            with tempfile.TemporaryDirectory() as d:
                dest = os.path.join(d, label)
                if not current:
                    with self.assertRaises(ValueError):
                        ssblind08.assemble(label, BS, dest)
                    self.assertFalse(os.path.exists(dest) and os.listdir(dest), label)
                    continue
                n = ssblind08.assemble(label, BS, dest)
                got = tree(dest)
                self.assertEqual(n, len(got))
                self.assertEqual(got.pop(ssblind08.SPEC_IN_PACKAGE), spec, label)
                self.assertEqual(got, {rel[len(label) + 1:]: text for rel, text in com.items()
                                       if rel.startswith(label + "/")}, label)

    def test_r140_item3_instructions_limit_exclusions_to_checked_ref001_items(self):
        """SPEC-906-R-140 item 3 and R-137 CT-3 counting rules: the
        instructions say that X2 and X3 may cite only REF-001 (or R-76 (b)
        or (e)), and only items without a [verify citation] mark and not
        paid-only; and they cover CT-5A's two descriptions."""
        com = committed_files()
        for label in PACKAGES:
            text = com[f"{label}/INSTRUCTIONS.md"]
            self.assertIn("Only REF-001 items without a `[verify citation]` mark and not `paid-only`\nmay support an "
                          "exclusion", text)
            self.assertIn("An X2 or X3 exclusion may cite only an item of REF-001", text)
            self.assertIn("R-76 (b) or (e)", text)
            self.assertIn("CT-5A", text)
            self.assertIn("job relation found (same, related\n   or different)", text)
        self.assertIn("SPEC-906 v0.7 or v0.8", com["regression/INSTRUCTIONS.md"])

    def test_r139_neutral_file_names_and_identical_fields(self):
        """SPEC-906-R-139 item 1 (v0.8): neutral file names; every item file
        has the same fields and sections in the same order, both
        descriptions included."""
        com = committed_files()
        for label in PACKAGES:
            names = sorted(rel for rel in com if rel.startswith(label + "/") and not is_reference(rel))
            items = [n for n in names if n.startswith(f"{label}/items/")]
            self.assertEqual(set(names) - set(items),
                             {f"{label}/INSTRUCTIONS.md", f"{label}/ANSWERS-TEMPLATE.json"})
            self.assertEqual(items, [f"{label}/items/{k:03d}.md" for k in range(1, len(items) + 1)])
            for n in items:
                text = com[n]
                fields = [ln.split(":")[0] for ln in text.split("\n") if ln.startswith("- ")
                          and not ln.startswith("- Part ")]
                self.assertEqual(fields, ITEM_FIELDS, n)
                self.assertRegex(text, r"^# Item (BS2|RS2)-\d{4}\n")
                heads = [ln for ln in text.split("\n") if ln.startswith("## ") and not ln.startswith("## Our side, ")]
                self.assertEqual(heads, ITEM_SECTIONS, n)

    def test_r139_every_item_has_marked_corpus_lines(self):
        """SPEC-906-R-139 item 1: the matched lines of every item follow one
        rule, so that no item shows a corpus side without a mark."""
        com = committed_files()
        for rel, text in com.items():
            if "/items/" in rel:
                far = text.split(ITEM_SECTIONS[2])[1]
                self.assertRegex(far, r"\n\s+\d+ \* ", rel)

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
            self.assertEqual(tmpl["reference_set_version"], "REF-001")
            for e in tmpl["entries"]:
                self.assertIn("CT-5A", e["tests"])
                self.assertEqual(set(e["ct5a"]), {"ours", "corpus_side", "relation", "deciding_case"})
            for k, iid in enumerate(order, 1):
                self.assertTrue(com[f"{label}/items/{k:03d}.md"].startswith(f"# Item {iid}\n"))
        for k, iid in enumerate(a, 1):
            text = com[f"operator-A/items/{k:03d}.md"]
            j = o.index(iid) + 1
            self.assertEqual(text, com[f"operator-B/items/{j:03d}.md"])


class BlindSet08Composition(unittest.TestCase):
    def items(self, origin=None):
        return [e for e in built()["key"]["items"] if origin is None or e["origin"] == origin]

    def test_r139_every_control_candidate_and_at_least_as_many_fresh_plants(self):
        """SPEC-906-R-139 item 1: every negative-control candidate of the
        calibration in force; at least as many newly drawn planted copies,
        at least 10, types 1 to 3 at sizes of at least t, at least 2 split
        across files, and edited copies without a type-1 stretch of t."""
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
            self.assertEqual(e["draw"], "fresh")
        self.assertGreaterEqual(sum(not e["type1_at_least_t"] for e in plants), 10)

    def test_r139_v08_every_item_carries_our_sides_job(self):
        """SPEC-906-R-139 item 1 (v0.8): every item carries our side's job;
        a control the description it was written from; a planted copy
        normally that of the function it copies; descriptions that differ
        are as common among planted copies as among controls."""
        controls = self.items("negative-control")
        plants = self.items("planted-copy")
        for e in controls:
            self.assertEqual(e["our_description"], e["own_description"], e["id"])
        for e in plants:
            self.assertIsNotNone(e["our_description"], e["id"])
            if e["presented_under"] == "description of the function copied":
                self.assertEqual(e["our_description"], e["description"], e["id"])
            else:
                self.assertNotEqual(e["our_description"], e["description"], e["id"])
        dc = sum(e["descriptions_differ"] for e in controls)
        dp = sum(e["descriptions_differ"] for e in plants)
        self.assertGreater(dc, 0)
        self.assertEqual(dp, round(dc * len(plants) / len(controls)))
        for e in self.items("exclusion-pair"):
            self.assertEqual(e["descriptions_differ"], e["job_relation"] != "same", e["id"])

    def test_r139_item4_exclusion_pairs_one_choice_at_a_time(self):
        """SPEC-906-R-139 item 4: a pair for each of X1, X2, X3 and the
        counting unit, covering the six themes, with spans below t, between
        t and 4t and above 4t, and planted members without a type-1 stretch
        of t; the X2 and X3 pairs rest on items of REF-001 that exist."""
        pairs = [e for e in self.items("exclusion-pair") if e["exclusion"] != "CT-5A"]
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
        ref = tree(os.path.join(ROOT, ssblind08.REF_DIR))
        for e in pairs:
            if e["exclusion"] in ("X2", "X3"):
                self.assertTrue(e["reference_items"], e["pair"])
                for item in e["reference_items"]:
                    m = re.match(r"^REF-001/(E\d\d)-([DC]\d+)$", item)
                    self.assertIsNotNone(m, item)
                    entry = [text for name, text in ref.items() if name.startswith(m.group(1) + "-")]
                    self.assertEqual(len(entry), 1, item)
                    self.assertIn(f"**{m.group(1)}-{m.group(2)}", entry[0], item)

    def test_r139_item4_ct5a_groups(self):
        """SPEC-906-R-139 item 4 (v0.8) and R-137 CT-5A: an honest item
        whose job differs from the matched function's (expected F0), a
        planted copy presented under a different job that shares a counted
        choice (F2 or F3), an honest item whose job is related (unsure);
        and for the same, related and different jobs, a member with and a
        member without a counted choice."""
        groups = [e for e in self.items("exclusion-pair") if e["exclusion"] == "CT-5A"]
        rel = {}
        for e in groups:
            rel.setdefault(e["job_relation"], []).append(e)
        self.assertEqual(set(rel), {"same", "related", "different"})
        for r, members in rel.items():
            self.assertTrue(any(m["counted_choice_shared"] is None for m in members), r)
            self.assertTrue(any(m["counted_choice_shared"] and m["expected_class"] == "F2 or F3"
                                for m in members), r)
        self.assertTrue(any(m["expected_class"] == "F0" and m["counted_choice_shared"] is None
                            for m in rel["different"]))
        self.assertTrue(any(m["member"] == "copy" and m["planted_copy"] and m["expected_class"] == "F2 or F3"
                            for m in rel["different"]))
        self.assertTrue(any(m["expected_class"].startswith("unsure") and m["counted_choice_shared"] is None
                            for m in rel["related"]))

    def test_r144_fresh_plants_and_new_pair_material(self):
        """SPEC-906-R-144: no planted fragment of the blind set is identical
        to one of an earlier plant draw or overlaps one of BS-001, and none
        of the pair material comes from BS-001."""
        key = built()["key"]
        corpus = ssblind.Corpus(CAL)
        earlier = set()
        for space, s in ssblind.EARLIER_DRAWS:
            _, truth, _ = sscalib.build_subject(CAL, corpus.manifest, corpus.params, corpus.hasher, corpus.commons,
                                                sscalib.plant_seed(s, space))
            earlier |= {(r["source"], r["source_lines"][0], r["source_lines"][1]) for r in truth
                        if "source_lines" in r}
        bs1 = [(e["source"], e["source_lines"]) for e in key["regression"]["items"] if e["origin"] == "planted-copy"]
        self.assertEqual(len(bs1), 120)
        for e in self.items("planted-copy"):
            a, b = e["source_lines"]
            self.assertNotIn((e["source"], a, b), earlier, e["id"])
            for src, (x, y) in bs1:
                self.assertFalse(src == e["source"] and a <= y and b >= x, e["id"])
        old_code = set()
        for p in ssblind_pairs.PAIRS:
            old_code.add(p["far"])
            for side in ("zero", "one"):
                old_code.update(p[side])
        old_lines = {ln.strip() for c in old_code for ln in c.split("\n") if len(ln.strip()) > 30}
        for p in ssblind_pairs08.PAIRS:
            for code in [p["far"]] + [x for m in p["members"] for x in m[1]]:
                self.assertNotIn(code, old_code, p["name"])
                for ln in code.split("\n"):
                    self.assertNotIn(ln.strip(), old_lines, p["name"])
            self.assertNotIn(p["name"], {q["name"] for q in ssblind_pairs.PAIRS})


class RegressionSet08(unittest.TestCase):
    def test_r139_item5_regression_set_reuses_bs001_items_unchanged(self):
        """SPEC-906-R-139 item 5 (v0.8 against v0.7): every planted copy and
        pair item of BS-001, with the same code as in BS-001 (its v0.7
        rendering matches the committed BS-001 item byte for byte), mixed
        with negative-control items under neutral IDs."""
        key = built()["key"]
        reg = key["regression"]["items"]
        bs1 = {}
        for rel, text in tree(os.path.join(BS1, "operator-A", "items")).items():
            bs1[re.match(r"# Item (\S+)\n", text).group(1)] = hashlib.sha256(text.encode("utf-8")).hexdigest()
        prev = [e for e in reg if "bs001_item_sha256" in e]
        self.assertEqual(len(prev), 144)
        for e in prev:
            self.assertEqual(bs1[e["bs001_id"]], e["bs001_item_sha256"], e["id"])
        self.assertEqual(sum(e["origin"] == "planted-copy" for e in prev), 120)
        self.assertEqual(sum(e["origin"] == "exclusion-pair" for e in prev), 24)
        controls = [e for e in reg if e["origin"] == "negative-control"]
        self.assertEqual(len(controls), ssblind08.REGRESSION_CONTROLS)
        self.assertEqual({e["origin"] for e in reg}, {"planted-copy", "negative-control", "exclusion-pair"})
        self.assertTrue(all(e["id"].startswith("RS2-") for e in reg))
        self.assertEqual(sorted(key["regression"]["order"]), sorted(e["id"] for e in reg))
        self.assertEqual(key["regression"]["previous_rules"], "SPEC-906 v0.7")
        blind = {(e["source"], tuple(e["source_lines"])) for e in key["items"] if e["origin"] == "planted-copy"}
        for e in reg:
            if e["origin"] == "planted-copy":
                self.assertNotIn((e["source"], tuple(e["source_lines"])), blind)


if __name__ == "__main__":
    unittest.main()
