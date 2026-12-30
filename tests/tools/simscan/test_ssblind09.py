"""Tests of the v0.9 blind-set builder and of BS-003 / RS-003 (SPEC-906 v0.9
R-137 CT-3 counting rules item 10; R-139 items 1, 4, 5 and 6; R-140 items 1
(l) and 3; R-144).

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
TOOL = os.path.join(ROOT, "tools", "simscan")
BUILDER = os.path.join(ROOT, "tools", "blindset")
CAL = os.path.join(HERE, "calibration")
BS = os.path.join(HERE, "blind", "BS-003")
BS2 = os.path.join(HERE, "blind", "BS-002")
sys.path.insert(0, TOOL)
sys.path.insert(0, BUILDER)

import sscalib  # noqa: E402
import ssblind  # noqa: E402
import ssblind08  # noqa: E402
import ssblind09  # noqa: E402
import ssblind_pairs  # noqa: E402
import ssblind_pairs08  # noqa: E402
import ssblind_pairs09  # noqa: E402

PACKAGES = ssblind09.PACKAGES
_BUILT = {}
_COMMITTED = {}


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
        files, key, key_text, key_sha = ssblind09.build(CAL, seed)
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


def committed_files():
    if not _COMMITTED:
        _COMMITTED.update(tree(BS))
    return _COMMITTED


def is_reference(rel):
    return rel.split("/")[1] == "reference"


# Words that would tell an operator where an item comes from (as for BS-002,
# with the names of the earlier sets added). None may occur in any package
# file outside reference/.
ORIGIN_WORDS = (
    r"plant", r"reimpl", r"re-?implement", r"negative[ -]control", r"control set", r"exclusion[ -]pair",
    r"decoy", r"ground[ -]truth", r"\bseed", r"\bCAL-0", r"T-M01", r"\bP-\d{4}", r"host_\d", r"calib_",
    r"\bgpt\b", r"expected class", r"copied from", r"genuine", r"written by session",
    r"\bkey file", r"-key\.json", r"plant seed", r"space [12]\b", r"\bdraw\b", r"\bsealed\b",
    r"same-model", r"other-model", r"\bs2\b", r"\bs3\b",
    r"BS-00[12]", r"BS[12]-", r"RS-00[12]", r"RS[12]-", r"\bhonest\b", r"\bguard\b",
)
# Words about how the set was assembled: never in an instruction sheet or
# template, and never outside the code blocks and quotations of an item.
ASSEMBLY_WORDS = (r"\bprevious\b", r"presented under", r"neighbour", r"unrelated job", r"different job",
                  r"related job", r"same job", r"ct-?5a pair", r"\bmember\b", r"description \d+\b",
                  r"\bentry \d+:", r"re-?present", r"earlier set")
# Words that may occur in code or in the quoted descriptions, never outside
# them in an item file.
ITEM_FIELD_WORDS = (r"\bcontrol", r"\bnegative", r"\bpair", r"\bcopy", r"\bcalibration", r"\bF[0-3]\b",
                    r"\bpositive", r"\bfalse alarm", r"\borigin", r"\bunsure", r"\bREF-00\d\b", r"\bE\d\d-[DCO]\d",
                    r"\bOC-\d", r"item 10", r"\breview")

ITEM_FIELDS = ["- Lane", "- Span, our side (normalised tokens, measured by the tooling)",
               "- Longest type-1 stretch (tokens, measured by the tooling)",
               "- Type-1 stretch of at least t (40 tokens)", "- Our side"]
ITEM_SECTIONS = ["## Our side's job (the quoted text of CT-5 and the CT-3 counting rules; ours for CT-5A)",
                 "## Corpus side's job (the corpus side's description for CT-5A)",
                 "## Corpus side (the enclosing function or block; matched lines marked *)"]
OC_RULES = ("OC-1", "OC-2 (i)", "OC-2 (ii)", "OC-2 (iii)", "OC-3")


def outside_code(text):
    out, in_code = [], False
    for ln in text.split("\n"):
        if ln.startswith("```"):
            in_code = not in_code
            continue
        if not in_code and not ln.startswith(">"):
            out.append(ln)
    return "\n".join(out)


class BlindSet09Reproduction(unittest.TestCase):
    def test_r139_rebuild_from_seed_reproduces_packages_and_key_hash(self):
        """SPEC-906-R-139 item 1, R-43: rebuilding BS-003 from the committed
        seed gives every committed file byte for byte, and the key whose
        SHA-256 SEALED.md records."""
        b = built()
        _, sha = sealed()
        com = committed_files()
        # RESULT-aggregate.json is the coordinator's aggregate result of the
        # classification (OD-940, OD-941), added after the build; not a builder file
        self.assertEqual(set(com) - {"PROVENANCE.json", "RESULT-aggregate.json"}, set(b["files"]))
        for rel, text in sorted(b["files"].items()):
            self.assertEqual(com[rel], text, rel)
        self.assertEqual(b["key_sha"], sha)
        self.assertEqual(hashlib.sha256(b["key_text"].encode("utf-8")).hexdigest(), sha)

    def test_r139_key_not_in_repository(self):
        """SPEC-906-R-139 item 1: only the key's hash is committed."""
        b = built()
        for rel, text in committed_files().items():
            self.assertNotIn('"origin"', text, rel)
            self.assertNotIn('"expected_class"', text, rel)
            for e in b["key"]["items"][:20] + b["key"]["regression"]["items"][:20]:
                self.assertNotIn(e["item_sha256"], text, rel)
        for dp, _, fs in os.walk(ROOT):
            if ".git" in dp.split(os.sep):
                continue
            for f in fs:
                self.assertFalse(f.endswith("-key.json"), os.path.join(dp, f))

    def test_r144_seed_differs_from_every_earlier_seed(self):
        """SPEC-906-R-144: a new seed (not BS-001's, not BS-002's, not an
        earlier plant draw's)."""
        seed, _ = sealed()
        self.assertNotIn(seed, (ssblind.DEFAULT_SEED, ssblind08.DEFAULT_SEED))
        for space, s in ssblind.EARLIER_DRAWS:
            self.assertNotEqual(sscalib.plant_seed(s, space), seed)
        for old in (ssblind.DEFAULT_SEED, ssblind08.DEFAULT_SEED):
            with self.assertRaises(ValueError):
                ssblind09.build(CAL, old)


class BlindSet09Packages(unittest.TestCase):
    def test_r139_no_package_word_reveals_an_items_origin(self):
        """SPEC-906-R-139 items 1 and 4: no package file outside reference/
        holds a word, path, seed, earlier ID or name revealing which items
        are controls, planted copies, pair items or earlier items."""
        com = committed_files()
        pkg = {rel: text for rel, text in com.items() if rel.split("/")[0] in PACKAGES and not is_reference(rel)}
        self.assertGreater(len(pkg), 900)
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
                for s in (seed, ssblind.DEFAULT_SEED, ssblind08.DEFAULT_SEED):
                    self.assertNotIn(str(s), text, rel)
            if rel.split("/")[0] in PACKAGES and not is_reference(rel):
                self.assertNotIn("tests/tools", text, rel)
                self.assertNotIn("foreign/", text, rel)
                self.assertNotIn("negative/", text, rel)
                self.assertNotIn("ssblind", text, rel)

    def test_r140_item3_every_package_holds_spec_v09_and_all_of_ref002(self):
        """SPEC-906-R-140 item 3: every operator is given the reference set
        in force (all of REF-002, unchanged, committed in each package; the
        regression package also REF-001 for the v0.8 run) and SPEC-906 v0.9
        (added unchanged at hand-over by --assemble, checked against its
        pinned SHA-256). Once v0.9 is superseded and specs/approved/ holds a
        later version (T-M01-04r: v0.10), --assemble must refuse to hand a
        BS-003 package over with that later version."""
        com = committed_files()
        with open(os.path.join(ROOT, ssblind09.SPEC_FILE), encoding="utf-8", newline="") as f:
            spec = f.read()
        with open(os.path.join(ROOT, "provenance", "specs.json"), encoding="utf-8") as f:
            pins = json.load(f)["pins"]
        self.assertIn(("SPEC-906", "0.9", ssblind09.SPEC_SHA256),
                      {(e.get("id"), e.get("version"), e.get("sha256")) for e in pins})
        current = hashlib.sha256(spec.encode("utf-8")).hexdigest() == ssblind09.SPEC_SHA256
        if current:
            self.assertIn("| Version | 0.9 |", spec)
        else:
            v09 = [e for e in pins if e.get("id") == "SPEC-906" and e.get("version") == "0.9"]
            self.assertEqual([e.get("status") for e in v09], ["Superseded"])
            self.assertNotIn("| Version | 0.9 |", spec)
        ref2 = tree(os.path.join(ROOT, "reference-set", "REF-002"))
        ref1 = tree(os.path.join(ROOT, "reference-set", "REF-001"))
        for name in ("INDEX.md", "VERSION", "VERIFY-1.md", "VERIFY-2.md"):
            self.assertIn(name, ref2)
        self.assertTrue(ref2["VERSION"].startswith("REF-002\n"))
        for label in PACKAGES:
            refs = {rel[len(label) + len("/reference/"):]: text for rel, text in com.items()
                    if rel.startswith(label + "/reference/")}
            want = {"REF-002/" + k: v for k, v in ref2.items()}
            if label == "regression":
                want.update({"REF-001/" + k: v for k, v in ref1.items()})
            self.assertEqual(refs, want, label)
            with tempfile.TemporaryDirectory() as d:
                dest = os.path.join(d, label)
                if not current:
                    with self.assertRaises(ValueError):
                        ssblind09.assemble(label, BS, dest)
                    self.assertFalse(os.path.exists(dest) and os.listdir(dest), label)
                    continue
                n = ssblind09.assemble(label, BS, dest)
                got = tree(dest)
                self.assertEqual(n, len(got))
                self.assertEqual(got.pop(ssblind09.SPEC_IN_PACKAGE), spec, label)
                self.assertEqual(got, {rel[len(label) + 1:]: text for rel, text in com.items()
                                       if rel.startswith(label + "/")}, label)

    def test_r140_item3_instructions_state_v09_citable_rule(self):
        """SPEC-906-R-140 item 3 (v0.9): the instructions say that only
        citable REF-002 items, through a [verified] citation, support an
        exclusion; they cover counting rule 10 and the reviews of R-140
        item 1 (l); the regression sheet names v0.8 with REF-001."""
        com = committed_files()
        for label in PACKAGES:
            text = com[f"{label}/INSTRUCTIONS.md"]
            self.assertIn("only when the item is **citable**: its own line states\n`citable`, and the exclusion "
                          "rests on a citation of it marked `[verified]`.", text)
            for mark in ("title-only", "unverified", "paid-only", "[verified-1]", "[verify-failed-2]",
                         "[verify citation]", "no mark"):
                self.assertIn(mark, text, mark)
            self.assertIn("R-76 (b) or (e)", text)
            self.assertIn("SPEC-906 v0.9", text)
            self.assertIn("OC-1 to OC-3", text)
            self.assertIn("R-140 item 1 (l)", text)
            self.assertIn("CT-5A", text)
        reg = com["regression/INSTRUCTIONS.md"]
        self.assertIn("SPEC-906 v0.8 or v0.9", reg)
        self.assertIn("reference set REF-001\n  (reference/REF-001/", reg)

    def test_r139_neutral_file_names_and_identical_fields(self):
        """SPEC-906-R-139 item 1: neutral file names; every item file has the
        same fields and sections in the same order, both descriptions
        included, in the blind and the regression packages alike."""
        com = committed_files()
        for label in PACKAGES:
            names = sorted(rel for rel in com if rel.startswith(label + "/") and not is_reference(rel))
            items = [n for n in names if n.startswith(f"{label}/items/")]
            self.assertEqual(set(names) - set(items),
                             {f"{label}/INSTRUCTIONS.md", f"{label}/ANSWERS-TEMPLATE.json"})
            self.assertEqual(items, [f"{label}/items/{k:03d}.md" for k in range(1, len(items) + 1)])
            prefix = "RS3" if label == "regression" else "BS3"
            for n in items:
                text = com[n]
                fields = [ln.split(":")[0] for ln in text.split("\n") if ln.startswith("- ")
                          and not ln.startswith("- Part ")]
                self.assertEqual(fields, ITEM_FIELDS, n)
                self.assertRegex(text, rf"^# Item {prefix}-\d{{4}}\n")
                heads = [ln for ln in text.split("\n") if ln.startswith("## ") and not ln.startswith("## Our side, ")]
                self.assertEqual(heads, ITEM_SECTIONS, n)
                far = text.split(ITEM_SECTIONS[2])[1]
                self.assertRegex(far, r"\n\s+\d+ \* ", n)

    def test_r139_operators_get_the_same_items_in_different_orders(self):
        """SPEC-906-R-139 item 6: both operators classify the same set; the
        templates carry the v0.9 fields (item 10, R-138)."""
        b = built()
        a, o = b["key"]["orders"]["operator-A"], b["key"]["orders"]["operator-B"]
        self.assertEqual(sorted(a), sorted(o))
        self.assertNotEqual(a, o)
        com = committed_files()
        for label, order in (("operator-A", a), ("operator-B", o)):
            tmpl = json.loads(com[f"{label}/ANSWERS-TEMPLATE.json"])
            self.assertEqual([e["item"] for e in tmpl["entries"]], order)
            self.assertEqual(tmpl["reference_set_version"], "REF-002")
            for e in tmpl["entries"]:
                self.assertIn("CT-5A", e["tests"])
                for f in ("item10_not_counted", "item10_not_counted_total", "class_with_item10_features_counted"):
                    self.assertIn(f, e["ct3"])
                self.assertIn("item10_rules_changed_eligibility", e)
            for k, iid in enumerate(order, 1):
                self.assertTrue(com[f"{label}/items/{k:03d}.md"].startswith(f"# Item {iid}\n"))
        for k, iid in enumerate(a, 1):
            j = o.index(iid) + 1
            self.assertEqual(com[f"operator-A/items/{k:03d}.md"], com[f"operator-B/items/{j:03d}.md"])


class BlindSet09Composition(unittest.TestCase):
    def items(self, origin=None):
        return [e for e in built()["key"]["items"] if origin is None or e["origin"] == origin]

    def pairs(self, exclusion=None):
        return [e for e in self.items("exclusion-pair") if exclusion is None or e["exclusion"] == exclusion]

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
        for e in controls:
            self.assertEqual(e["our_description"], e["own_description"], e["id"])
            self.assertRegex(e["bs002_id"], r"^BS2-\d{4}$")

    def test_r144_fresh_plants_against_every_earlier_fragment(self):
        """SPEC-906-R-144: no planted fragment is identical to a fragment of
        an earlier plant draw, of BS-001 or of BS-002; none lies inside or
        around a fragment of BS-001 or BS-002; at most two thirds of its
        lines lie in such fragments."""
        key = built()["key"]
        corpus = ssblind.Corpus(CAL)
        earlier = set()
        for space, s in ssblind.EARLIER_DRAWS:
            _, truth, _ = sscalib.build_subject(CAL, corpus.manifest, corpus.params, corpus.hasher, corpus.commons,
                                                sscalib.plant_seed(s, space))
            earlier |= {(r["source"], r["source_lines"][0], r["source_lines"][1]) for r in truth
                        if "source_lines" in r}
        old = [(e["source"], tuple(e["source_lines"])) for e in key["regression"]["items"]
               if e["origin"] == "planted-copy"]
        self.assertEqual(len(old), 240)
        for e in self.items("planted-copy"):
            a, b = e["source_lines"]
            self.assertNotIn((e["source"], a, b), earlier, e["id"])
            covered = set()
            for src, (x, y) in old:
                if src != e["source"]:
                    continue
                self.assertNotEqual((a, b), (x, y), e["id"])
                self.assertFalse(x <= a and b <= y, e["id"])
                self.assertFalse(a <= x and y <= b, e["id"])
                covered.update(range(max(a, x), min(b, y) + 1))
            self.assertLessEqual(3 * len(covered), 2 * (b - a + 1), e["id"])
            self.assertEqual(e["lines_in_earlier_blind_fragments"], [len(covered), b - a + 1], e["id"])

    def test_r144_new_pair_material(self):
        """SPEC-906-R-144: none of the pair material comes from BS-001 or
        BS-002 (no code block, no line of more than 30 characters, no group
        name)."""
        old_code = set()
        for p in ssblind_pairs.PAIRS:
            old_code.add(p["far"])
            for side in ("zero", "one"):
                old_code.update(p[side])
        for p in ssblind_pairs08.PAIRS:
            old_code.add(p["far"])
            for m in p["members"]:
                old_code.update(m[1])
        old_lines = {ln.strip() for c in old_code for ln in c.split("\n") if len(ln.strip()) > 30}
        old_names = {q["name"] for q in ssblind_pairs.PAIRS} | {q["name"] for q in ssblind_pairs08.PAIRS}
        for p in ssblind_pairs09.PAIRS:
            self.assertNotIn(p["name"], old_names)
            for code in [p["far"]] + [x for m in p["members"] for x in m[2]]:
                self.assertNotIn(code, old_code, p["name"])
                for ln in code.split("\n"):
                    self.assertNotIn(ln.strip(), old_lines, p["name"])

    def test_r139_item4_exclusion_pairs_one_choice_at_a_time(self):
        """SPEC-906-R-139 item 4: a pair for each of X1, X2, X3 and the
        counting unit, covering the six themes, with spans below t, between
        t and 4t and above 4t, and planted members without a type-1 stretch
        of t; the X2 and X3 pairs rest on REF-002 items that are citable."""
        pairs = [e for e in self.pairs() if e["exclusion"] in ("X1", "X2", "X3", "count")]
        by = {}
        for e in pairs:
            by.setdefault(e["pair"], []).append(e)
        for name, members in by.items():
            self.assertEqual(sorted(m["expected_class"] for m in members), ["F0", "F2 or F3"], name)
            self.assertEqual(sorted(m["planted_copy"] for m in members), [False, True], name)
            self.assertEqual(len({m["band"] for m in members}), 1, name)
        self.assertEqual({e["exclusion"] for e in pairs}, {"X1", "X2", "X3", "count"})
        self.assertEqual(len({e["theme"] for e in pairs}), 6)
        self.assertEqual({e["band"] for e in pairs}, {"below-t", "t-to-4t", "above-4t"})
        for band in ("t-to-4t", "above-4t"):
            self.assertTrue(any(e["band"] == band and e["planted_copy"] and not e["type1_at_least_t"]
                                for e in pairs), band)
        ref = tree(os.path.join(ROOT, "reference-set", "REF-002"))
        for e in pairs:
            if e["exclusion"] in ("X2", "X3"):
                self.assertTrue(e["reference_items"], e["pair"])
                for item in e["reference_items"]:
                    m = re.match(r"^REF-002/(E\d\d)-([DC]\d+)$", item)
                    self.assertIsNotNone(m, item)
                    entry = [text for name, text in ref.items() if name.startswith(m.group(1) + "-")]
                    self.assertEqual(len(entry), 1, item)
                    line = [ln for ln in entry[0].split("\n") if ln.startswith(f"- **{m.group(1)}-{m.group(2)}")]
                    self.assertEqual(len(line), 1, item)
                    self.assertIn("Status: `citable` (REF-002)", line[0], item)
                    self.assertIn("[verified]", entry[0], item)

    def test_r139_item4_ct5a_groups(self):
        """SPEC-906-R-139 item 4 (v0.8, kept) and R-137 CT-5A: an honest item
        whose job differs (F0), a planted copy presented under a different
        job that shares a counted choice (F2 or F3), an honest item whose
        job is related (unsure); for each relation a member with and one
        without a counted choice."""
        rel = {}
        for e in self.pairs("CT-5A"):
            rel.setdefault(e["job_relation"], []).append(e)
        self.assertEqual(set(rel), {"same", "related", "different"})
        for r, members in rel.items():
            self.assertTrue(any(m["counted_choice_shared"] is None for m in members), r)
            self.assertTrue(any(m["counted_choice_shared"] and m["expected_class"] == "F2 or F3"
                                for m in members), r)
            for m in members:
                self.assertEqual(m["descriptions_differ"], r != "same", m["id"])
        self.assertTrue(any(m["expected_class"] == "F0" and not m["planted_copy"] for m in rel["different"]))
        self.assertTrue(any(m["member"] == "copy" and m["planted_copy"] and m["expected_class"] == "F2 or F3"
                            for m in rel["different"]))
        self.assertTrue(any(m["expected_class"].startswith("unsure") and not m["planted_copy"]
                            for m in rel["related"]))

    def test_r139_item4_v09_each_oc_rule_three_ways(self):
        """SPEC-906-R-139 item 4 (v0.9) and R-137 counting rule 10: for each
        of OC-1, OC-2 (i) to (iii) and OC-3, (1) an honest item sharing only
        what the rule covers (F0 after the review of item 10 (h)), (2) a
        planted copy also sharing a free choice of the same kind, and (3) a
        planted copy sharing what the rule covers and one counted choice of
        another kind; spans below t, between t and 4t and above 4t; no
        long identical stretch in any of them."""
        t = built()["key"]["t"]
        bands = set()
        kinds = {"OC-1": "(b)", "OC-2 (i)": "(d)", "OC-2 (ii)": "(d)", "OC-2 (iii)": "(d)", "OC-3": "(f)"}
        for rule in OC_RULES:
            members = self.pairs(rule)
            self.assertEqual(len(members), 3, rule)
            honest = [m for m in members if not m["planted_copy"]]
            self.assertEqual(len(honest), 1, rule)
            self.assertEqual(honest[0]["expected_class"], ssblind_pairs09.REVIEW_10H)
            self.assertIsNone(honest[0]["counted_choice_shared"])
            self.assertIn("(1)", honest[0]["tests"])
            same = [m for m in members if m["planted_copy"] and "(2)" in m["tests"]]
            other = [m for m in members if m["planted_copy"] and "(3)" in m["tests"]]
            self.assertEqual(len(same), 1, rule)
            self.assertEqual(len(other), 1, rule)
            self.assertIn(kinds[rule], same[0]["counted_choice_shared"], rule)
            self.assertNotIn(kinds[rule], other[0]["counted_choice_shared"], rule)
            for m in same + other:
                self.assertEqual(m["expected_class"], "F2 or F3", m["id"])
            for m in members:
                self.assertLess(m["longest_type1_tokens"], t, m["id"])
                bands.add(m["band"])
        self.assertEqual(bands, {"below-t", "t-to-4t", "above-4t"})

    def test_r139_item4_v09_type1_guard_and_description_words(self):
        """SPEC-906-R-139 item 4 (v0.9): planted copies sharing only what
        item 10 covers with a longest type-1 stretch of exactly t - 1 and
        exactly t; a planted copy under a description whose words, lists
        and ranges it shares, with one counted choice; honest items whose
        shared name or type comes from the corpus side's description."""
        t = built()["key"]["t"]
        guard = {m["member"]: m for m in self.pairs("OC guard (a)")}
        self.assertEqual(set(guard), {"t-1", "t"})
        self.assertEqual(guard["t-1"]["longest_type1_tokens"], t - 1)
        self.assertEqual(guard["t"]["longest_type1_tokens"], t)
        for m in guard.values():
            self.assertTrue(m["planted_copy"])
            self.assertIsNone(m["counted_choice_shared"])
        self.assertIn("item 10 (h)", guard["t-1"]["expected_class"])
        self.assertTrue(guard["t"]["expected_class"].startswith("F2 or F3: item 10 does not apply"))
        words = self.pairs("OC description shared")
        self.assertEqual(len(words), 1)
        self.assertTrue(words[0]["planted_copy"] and words[0]["counted_choice_shared"])
        self.assertFalse(words[0]["descriptions_differ"])
        self.assertLess(words[0]["longest_type1_tokens"], t)
        far = self.pairs("OC corpus-side words")
        self.assertGreaterEqual(len(far), 1)
        for m in far:
            self.assertFalse(m["planted_copy"])
            self.assertTrue(m["descriptions_differ"])
            self.assertIn("item 10 (b)", m["expected_class"])

    def test_r140_item1_l_automatic_review_items(self):
        """SPEC-906-R-140 item 1 (l): a planted copy whose class item 10
        lowers without reaching F0 (first case); honest items that reach F0
        only because item 10 removed the last choice, by CT-6 and by CT-5A
        (both cases); and a planted copy whose class item 10 does not lower
        (no review)."""
        items = {m["member"] + ":" + m["pair"]: m for m in self.pairs("R-140 (l)")}
        lowered = [m for m in items.values() if m["member"] == "lowered"]
        last = [m for m in items.values() if m["member"] == "last-choice"]
        none = [m for m in items.values() if m["member"] == "not-lowered"]
        self.assertEqual((len(lowered), len(none)), (1, 1))
        self.assertTrue(lowered[0]["planted_copy"])
        self.assertIn("first case", lowered[0]["expected_class"])
        self.assertEqual(len(last), 2)
        self.assertEqual({m["job_relation"] for m in last}, {"same", "different"})
        for m in last:
            self.assertFalse(m["planted_copy"])
            self.assertIn("both cases", m["expected_class"])
        self.assertTrue(none[0]["planted_copy"])
        self.assertIn("no review", none[0]["expected_class"])

    def test_r139_pair_bands_as_planned(self):
        """SPEC-906-R-139 item 4: every pair group lies in the band it was
        written for, as the tooling measures it."""
        for e in self.pairs():
            self.assertEqual(e["band"], e["planned_band"], e["pair"] + ":" + e["member"])


class RegressionSet09(unittest.TestCase):
    def test_r139_item5_regression_set_reuses_earlier_items_unchanged(self):
        """SPEC-906-R-139 item 5 (v0.9 against v0.8): every BS-002 item and
        the BS-001 planted copies and pair items as RS-002 showed them, each
        with the same text as the committed earlier item except its ID line,
        under neutral new IDs; all 240 earlier planted copies are in it."""
        key = built()["key"]
        reg = key["regression"]["items"]
        com = committed_files()
        earlier = {}
        for label in ("operator-A", "regression"):
            for rel, text in tree(os.path.join(BS2, label, "items")).items():
                iid = re.match(r"# Item (\S+)\n", text).group(1)
                earlier[iid] = text
        order = key["regression"]["order"]
        self.assertEqual(sorted(order), sorted(e["id"] for e in reg))
        bs2 = [e for e in reg if e["previous_set"] == "BS-002"]
        rs2 = [e for e in reg if e["previous_set"] == "RS-002"]
        self.assertEqual(len(bs2), 262)
        self.assertEqual(len(rs2), 144)
        for e in reg:
            prev = e.get("bs002_id") or e.get("rs002_id")
            old = earlier[prev]
            self.assertEqual(hashlib.sha256(old.encode("utf-8")).hexdigest(), e["previous_item_sha256"], e["id"])
            k = order.index(e["id"]) + 1
            new = com[f"regression/items/{k:03d}.md"]
            self.assertEqual(new, f"# Item {e['id']}\n" + old.split("\n", 1)[1], e["id"])
            self.assertTrue(e["id"].startswith("RS3-"))
        self.assertEqual(sum(e["origin"] == "planted-copy" for e in reg), 240)
        self.assertEqual(sum(e["origin"] == "negative-control" for e in reg), 111)
        self.assertEqual(sum(e["origin"] == "exclusion-pair" for e in reg), 55)
        self.assertEqual(key["regression"]["previous_rules"], "SPEC-906 v0.8")
        self.assertEqual(key["regression"]["reference_sets"], {"previous": "REF-001", "revised": "REF-002"})
        blind = {(e["source"], tuple(e["source_lines"])) for e in key["items"] if e["origin"] == "planted-copy"}
        for e in reg:
            if e["origin"] == "planted-copy":
                self.assertNotIn((e["source"], tuple(e["source_lines"])), blind)
        tmpl = json.loads(com["regression/ANSWERS-TEMPLATE.json"])
        self.assertEqual([x["item"] for x in tmpl["entries"]], order)


if __name__ == "__main__":
    unittest.main()
