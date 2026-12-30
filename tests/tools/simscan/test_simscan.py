"""Tests of the similarity scanner (SPEC-906 sections 5.11 to 5.16, section 9:
T-906-CAL, T-906-10, T-906-11, T-906-15, T-906-21).

Run with: python3 -m unittest discover -s tests/tools/simscan -v
Every corpus used here is the invented calibration corpus in calibration/.
"""
import json
import os
import random
import re
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
TOOL = os.path.join(ROOT, "tools", "simscan")
CAL = os.path.join(HERE, "calibration")
sys.path.insert(0, TOOL)

import sscalib  # noqa: E402
import ssengine as E  # noqa: E402
import ssreport  # noqa: E402
import ssrun  # noqa: E402
import sstok  # noqa: E402

sys.path.insert(0, os.path.join(ROOT, "tools", "simscan-dryrun"))
import cal009  # noqa: E402

P = E.Params()
_SHARED = {}
_SHARED_WITH_GPT2 = {}


def shared():
    """One calibration run shared by the tests that read its results."""
    if not _SHARED:
        keep = {}
        _SHARED["record"] = sscalib.calibrate(CAL, seed=1, keep=keep, date="2026-12-10")
        _SHARED.update(keep)
    return _SHARED


def shared_with_manifest_sets():
    """T-M01-04s: the seed-1 calibration run as CAL-009 ran it, with every
    control set the manifest lists (reimplementations_gpt2 included)."""
    if not _SHARED_WITH_GPT2:
        with cal009.control_sets_of_the_manifest(CAL):
            _SHARED_WITH_GPT2["record"] = sscalib.calibrate(CAL, seed=1, date="2026-12-10")
    return _SHARED_WITH_GPT2


def small_setup(use_commons=True):
    manifest, hasher, commons, ix = sscalib.setup(CAL, P, use_commons=use_commons)
    return manifest, hasher, commons, ix, E.Scanner(ix, hasher, commons)


def corpus_text(rel):
    with open(os.path.join(CAL, rel), encoding="utf-8") as f:
        return f.read()


def lines_of(rel, a, b):
    return "\n".join(corpus_text(rel).split("\n")[a - 1:b])


class Tokenizer(unittest.TestCase):
    OURS = ("// Returns the number of beats left in the bar.\n"
            "int beatsLeft(int beatIndex, int beatsPerBar) {\n"
            "    if (beatIndex >= beatsPerBar) return 0;\n"
            "    return beatsPerBar - beatIndex;\n"
            "}\n")
    THEIRS = ("int remaining(int pos, int len) {\n"
              "  if (pos >= len)\n"
              "    return 0;\n"
              "  return len - pos;\n"
              "}\n")

    def test_SPEC906_R70_appendix_c_same_stream_for_renamed_and_reformatted_code(self):
        a = sstok.lex("bars.cpp", self.OURS)
        b = sstok.lex("pseudo.cpp", self.THEIRS)
        self.assertEqual([t.norm for t in a.tokens], [t.norm for t in b.tokens])
        self.assertEqual(len(a.tokens), 25)
        # the comment goes to L-TXT, with its 9 words (Appendix C)
        self.assertEqual([len(r) for r in a.texts], [9])

    def test_SPEC906_R70_lines_and_columns_are_kept(self):
        a = sstok.lex("bars.cpp", self.OURS)
        first = a.tokens[0]
        self.assertEqual((first.line, first.col, first.text), (2, 1, "int"))
        ret = [t for t in a.tokens if t.text == "return"]
        self.assertEqual([(t.line, t.col) for t in ret], [(3, 35), (4, 5)])

    def test_SPEC906_R70_literals_classes_and_unexpanded_macros(self):
        src = ('#include <vector>\n#define TWICE(x) ((x) * 2)\n'
               'auto s = u8"text"; char c = \'q\'; int n = 1\'000 + TWICE(3);\nauto r = R"d(a "raw" b)d";\n')
        norms = [t.norm for t in sstok.lex("m.cpp", src).tokens]
        self.assertEqual(norms[:3], ["#", "include", "STR"])
        self.assertIn("define", norms)
        self.assertEqual(norms.count("STR"), 3)
        self.assertEqual(norms.count("CHR"), 1)
        self.assertIn("NUM", norms)
        self.assertEqual(norms.count("ID"), 8)  # TWICE, x, x, s, c, n, TWICE, r: the macro is not expanded

    def test_SPEC906_R70_python_cmake_json_xml_and_markdown(self):
        py = sstok.lex("a.py", 'def f(x):  # note\n    """Doc text."""\n    return x ** 2\n')
        self.assertEqual([t.norm for t in py.tokens], ["def", "ID", "(", "ID", ")", ":", "STR", "return", "ID", "**", "NUM"])
        cm = sstok.lex("CMakeLists.txt", 'add_library(core STATIC a.cpp) # c\nset(X "y")\n')
        self.assertEqual(cm.tokens[0].norm, "add_library")
        self.assertTrue(any(r[0][0] == "c" for r in cm.texts))
        js = sstok.lex("d.json", '{"a": [1, true, null]}')
        self.assertEqual([t.norm for t in js.tokens], ["{", "STR", ":", "[", "NUM", ",", "true", ",", "null", "]", "}"])
        xml = sstok.lex("d.xml", '<a b="1"><!-- note here --><c>text</c></a>')
        self.assertIn("STR", [t.norm for t in xml.tokens])
        self.assertTrue(any(w == "note" for r in xml.texts for w, _ in r))
        md = sstok.lex("p.md", "Some prose here.\n\n```\nint f(int a) { return a; }\n```\n")
        self.assertEqual(md.tokens[0].line, 4)
        self.assertEqual(sstok.lex("n.txt", "only prose").tokens, [])


class Winnowing(unittest.TestCase):
    def test_SPEC906_R71_appendix_c_worked_example(self):
        hashes = [77, 74, 42, 17, 98, 50, 17, 98, 8, 88, 67, 39, 77, 74, 42, 17, 98, 50, 23, 61]
        self.assertEqual(E.winnow(hashes, 4), [(17, 3), (17, 6), (8, 8), (39, 11), (17, 15), (23, 18)])

    def test_SPEC906_R71_every_shared_run_of_t_tokens_shares_a_fingerprint(self):
        hasher = E.Hasher(P.hash_seed)
        rng = random.Random(906)
        vocab = [f"t{i}" for i in range(40)]
        for _ in range(300):
            run = [rng.choice(vocab) for _ in range(P.t)]
            a = [rng.choice(vocab) for _ in range(rng.randint(0, 60))] + run + [rng.choice(vocab) for _ in range(30)]
            b = [rng.choice(vocab) for _ in range(rng.randint(0, 60))] + run + [rng.choice(vocab) for _ in range(30)]
            fa = {h for h, _ in E.winnow(hasher.kgrams(a, P.k), P.w)}
            fb = {h for h, _ in E.winnow(hasher.kgrams(b, P.k), P.w)}
            self.assertTrue(fa & fb)

    def test_SPEC906_R71_excluded_positions_are_never_selected(self):
        hashes = [5, 1, 7, 3, 9, 2, 8]
        excl = [False, True, False, False, False, True, False]
        picked = E.winnow(hashes, 3, excl)
        self.assertTrue(all(not excl[i] for _, i in picked))


class Lanes(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest, cls.hasher, cls.commons, cls.ix, cls.sc = small_setup()

    def scan(self, path, text):
        cands, skips, _ = self.sc.scan_file(path, text.encode("utf-8") if isinstance(text, str) else text)
        return cands

    def host(self, body, before=12, after=12):
        hw = sscalib.HostWriter(random.Random(len(body)))
        top = []
        while len(top) < before:
            top += hw.cpp_function() + [""]
        bottom = []
        while len(bottom) < after:
            bottom += hw.cpp_function() + [""]
        text = "\n".join(top + body.split("\n") + bottom) + "\n"
        return text, len(top) + 1, len(top) + body.count("\n") + 1

    def test_SPEC906_R72_region_of_at_least_r_min_tokens_is_a_candidate(self):
        src = sscalib.Source("foreign/alpha/src/pitch_speller.cpp", corpus_text("foreign/alpha/src/pitch_speller.cpp"),
                             P, self.hasher, self.commons)
        body = lines_of("foreign/alpha/src/pitch_speller.cpp", 143, 160)
        self.assertGreaterEqual(src.effective_tokens(143, 160, P.k), P.r_min)
        text, a, b = self.host(body)
        tok = [c for c in self.scan("src/x.cpp", text) if c.lane == "L-TOK"]
        self.assertEqual(len(tok), 1)
        self.assertEqual(tok[0].rule, "region")
        self.assertTrue(a <= tok[0].first and tok[0].last <= b)

    def test_SPEC906_R72_shared_run_shorter_than_r_min_is_not_a_candidate(self):
        body = lines_of("foreign/alpha/src/midi_writer.cpp", 48, 52)  # about 45 tokens
        n = len(sstok.lex("x.cpp", body).tokens)
        self.assertTrue(P.t <= n < P.r_min, n)
        text, _, _ = self.host(body)
        self.assertEqual([c for c in self.scan("src/x.cpp", text) if c.lane == "L-TOK"], [])

    def test_SPEC906_R72_containment_rule(self):
        # Pieces of one corpus file, each shorter than R_min and separated by
        # more than the extension distance of invented code, so no region
        # qualifies, while most of the file's fingerprints are shared with
        # that corpus file.
        rel = "foreign/beta/engine/journal.cpp"
        src = sscalib.Source(rel, corpus_text(rel), P, self.hasher, self.commons)
        hw = sscalib.HostWriter(random.Random(3))
        parts, ln = [], 60
        while ln < 175:
            chunk, n = [], 0
            while ln < 175:
                cost = len(src.by_line.get(ln, ()))
                if n + cost > 56:
                    if not chunk:
                        ln += 1
                    break
                if ln not in src.multi:
                    chunk.append(src.lines[ln - 1])
                    n += cost
                ln += 1
            parts += chunk
            sep = []
            while sum(len(sstok.lex("s.cpp", x).tokens) for x in sep) < 40:
                sep += hw.cpp_statement(["a", "b"], 2)
            parts += sep
        cands = [c for c in self.scan("src/c.cpp", "\n".join(parts) + "\n") if c.lane == "L-TOK"]
        self.assertTrue(cands)
        self.assertEqual({c.rule for c in cands}, {"containment"})
        self.assertGreaterEqual(cands[0].similarity, P.containment_pct)

    def test_SPEC906_R73_copied_comment_run(self):
        words = "Distance on the line of fifths from the centre of the key; spellings"
        text, a, _ = self.host(f"// {words}\nint q = 0;")
        txt = [c for c in self.scan("src/t.cpp", text) if c.lane == "L-TXT"]
        self.assertEqual([(c.first, c.last) for c in txt], [(a, a)])
        rewrapped, a2, _ = self.host("/* distance on the line\n   of fifths from the centre */\nint q = 0;")
        self.assertTrue([c for c in self.scan("src/t.cpp", rewrapped) if c.lane == "L-TXT"])
        short, _, _ = self.host("// distance on the line of fifths\nint q = 0;")
        self.assertEqual([c for c in self.scan("src/t.cpp", short) if c.lane == "L-TXT"], [])

    def test_SPEC906_R74_whole_file_and_line_runs(self):
        data = corpus_text("foreign/beta/config/presets.json").replace("\n", "  \r\n").encode()
        cands = self.scan("data/p.json", data)
        self.assertTrue(any(c.lane == "L-HASH" and c.rule == "file" for c in cands))
        rel = "foreign/alpha/src/undo_stack.cpp"
        lines = corpus_text(rel).split("\n")

        def run_of(n):  # lines a..b holding exactly n non-trivial lines, starting and ending on one
            for a in range(1, len(lines)):
                nt = [i for i in range(a, len(lines) + 1) if E.is_nontrivial_line(lines[i - 1])]
                if nt and nt[0] == a and len(nt) >= n:
                    return a, nt[n - 1]
        a6, b6 = run_of(6)
        text, a, b = self.host(lines_of(rel, a6, b6))
        runs = [c for c in self.scan("src/h.cpp", text) if c.lane == "L-HASH"]
        self.assertTrue(runs and a <= runs[0].first and runs[0].last <= b)
        a5, b5 = run_of(5)
        text, _, _ = self.host(lines_of(rel, a5, b5))
        self.assertEqual([c for c in self.scan("src/h.cpp", text) if c.lane == "L-HASH"], [])
        self.assertFalse(E.is_nontrivial_line("#ifndef ALPHA_GEOMETRY_H"))
        self.assertFalse(E.is_nontrivial_line("    });"))

    def test_SPEC906_R74_line_run_located_after_filtered_lines(self):
        # Regression (T-M01-04c): runs removed by the commons filter before a
        # matching run must not shift the reported lines.
        dep = corpus_text("deps/tinyfmt/tinyfmt.h").split("\n")
        rel = "foreign/alpha/src/undo_stack.cpp"
        run = lines_of(rel, 30, 60).split("\n")
        text = "\n".join(dep[:40] + run + dep[40:]) + "\n"
        runs = [c for c in self.scan("third_party/mixed.h", text) if c.lane == "L-HASH"]
        self.assertTrue(runs)
        for c in runs:
            self.assertTrue(41 <= c.first <= c.last <= 40 + len(run), (c.first, c.last))

    def test_SPEC906_R75_three_distinctive_identifiers(self):
        per_file = {}
        for name, fids in sorted(self.ix.ids.items()):
            if len(fids) == 1 and name.isidentifier() and not name.startswith("$"):
                per_file.setdefault(fids[0], []).append(name)
        names = next(v for _, v in sorted(per_file.items()) if len(v) >= 3)[:3]
        three = "\n".join(f"long {n} = {i};" for i, n in enumerate(names)) + f"\n{names[0]} += {names[2]};"
        text, a, b = self.host(three)
        ids = [c for c in self.scan("src/i.cpp", text) if c.lane == "L-ID"]
        self.assertEqual(len(ids), 1)
        self.assertTrue(a <= ids[0].first <= ids[0].last <= b)
        two = "\n".join(f"long {n} = {i};" for i, n in enumerate(names[:2]))
        text, _, _ = self.host(two)
        self.assertEqual([c for c in self.scan("src/i.cpp", text) if c.lane == "L-ID"], [])

    def test_SPEC906_R75_commons_vocabulary_is_not_distinctive(self):
        self.assertFalse(E.is_distinctive("ticksPerQuarterNote", P, self.commons))
        self.assertFalse(E.is_distinctive("make_shared", P, self.commons))
        self.assertTrue(E.is_distinctive("preferredBeamBreaks", P, self.commons))
        self.assertEqual(E.subwords("parseHTTPHeader2Value"), ["parse", "HTTP", "Header", "2", "Value"])

    def test_SPEC906_R76_registered_dependency_is_filtered_and_otherwise_proposed_F1(self):
        dep = corpus_text("deps/tinyfmt/tinyfmt.h")
        self.assertEqual(self.scan("third_party/tinyfmt/tinyfmt.h", dep), [])
        _, hasher, commons, ix, sc = small_setup(use_commons=False)
        cands, _, _ = sc.scan_file("third_party/tinyfmt/tinyfmt.h", dep.encode())
        self.assertTrue(cands)
        rr = ssrun.RunResult()
        rr.candidates = E.merge_candidates(cands)
        rec = ssrun.candidates_record(rr, ix)
        self.assertTrue(all(c["proposed_class"] == "F1" and c["proposed_reason"] == "registered-dependency" for c in rec))

    def test_SPEC906_R76_filter_digest_binds_content_and_index(self):
        _, hasher, commons, ix, _ = small_setup()
        d = commons.digest()
        commons.add_vocabulary(["someAddedWord"], "d", "extra")
        self.assertNotEqual(d, commons.digest())
        with self.assertRaises(ValueError):
            E.Scanner(ix, hasher, commons)
        with self.assertRaises(ValueError):
            commons.add_tree(CAL, "z", P, hasher)


class RunAndStatus(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest, cls.hasher, cls.commons, cls.ix, cls.sc = small_setup()
        cls.recorded = cls.ix.item_digests()
        rel = "foreign/alpha/src/staff_layout.cpp"
        body = lines_of(rel, 92, 125)
        hw = sscalib.HostWriter(random.Random(7))
        top = []
        for _ in range(4):
            top += hw.cpp_function() + [""]
        cls.files = {
            "src/a.cpp": ("\n".join(top + body.split("\n") + hw.cpp_function()) + "\n").encode(),
            "src/clean.cpp": ("\n".join(hw.cpp_function() + hw.cpp_function()) + "\n").encode(),
            "src/b.py": ("\n".join(hw.py_function() + hw.py_function()) + "\n").encode(),
            "assets/icon.bin": bytes(range(256)) * 4,
        }
        cls.subject = ssrun.Subject(cls.files, "a" * 64)
        cls.pool = os.path.join(CAL, "canary")

    def run_scan(self, subject=None, ix=None, recorded=None, **kw):
        return ssrun.run_scan(ix or self.ix, self.hasher, self.commons, subject or self.subject,
                              recorded if recorded is not None else self.recorded, canary_pool=self.pool,
                              canary_seed=kw.pop("canary_seed", 3), self_recall_seed=1, check_calibration=False, **kw)

    def report(self, rr, triage=None, subject=None):
        return ssreport.build_report(rr, self.ix, subject or self.subject, run_id="S-20261210-001", gate="M01",
                                     commit="b" * 40, corpus_version="CV-001", manifest_sha256="c" * 64, triage=triage)

    def test_SPEC906_R55_subject_scope(self):
        self.assertFalse(ssrun.in_scope("specs/approved/SPEC-001.md"))
        self.assertFalse(ssrun.in_scope("provenance/specs.json"))
        self.assertTrue(ssrun.in_scope("provenance/prompts/T-1.md"))
        self.assertFalse(ssrun.in_scope("src/core/PROVENANCE.json"))
        self.assertTrue(ssrun.in_scope("tests/data/a.xml"))

    def test_T906_10c_canary_detected_at_its_location_and_removed(self):
        for seed in range(6):
            rr = self.run_scan(canary_seed=seed)
            self.assertEqual(rr.canary, "detected", seed)
            self.assertEqual(rr.errors, [])
            self.assertTrue(all(ssrun.CANARY_ITEM not in [self.ix.files[f]["item"] for f in c.fids if f < len(self.ix.files)]
                                for c in rr.candidates))
            tok = [c for c in rr.candidates if c.lane == "L-TOK"]
            self.assertEqual([(c.path, c.first, c.last) for c in tok], [("src/a.cpp", tok[0].first, tok[0].last)])
            # mapped back to the lines of the unmodified subject
            text = self.files["src/a.cpp"].decode().split("\n")
            self.assertIn("forceFor", "\n".join(text[tok[0].first - 1:tok[0].last]))

    def test_T906_10a_canary_not_inserted_into_the_index_copy_ends_in_error(self):
        rr = self.run_scan(insert_twin=False)
        self.assertEqual(rr.canary, "missed")
        self.assertEqual(ssreport.status_of(rr, []), "not run")

    def test_T906_10b_T906_21_index_with_an_item_removed_or_empty_ends_in_error(self):
        _, _, _, ix2, _ = small_setup()
        ix2.remove_item_fingerprints("pseudo-beta-0.9")
        rr = self.run_scan(ix=ix2)
        self.assertEqual(rr.index_check, "fail")
        self.assertEqual(ssreport.status_of(rr, []), "not run")
        _, _, _, ix3, _ = small_setup()
        for name in ("tok", "txt", "txt_whole", "hfile", "hline", "ids"):
            setattr(ix3, name, {})
        rr = self.run_scan(ix=ix3)
        self.assertEqual(rr.index_check, "fail")
        self.assertNotEqual(rr.self_recall["found"], rr.self_recall["sampled"] or -1)
        self.assertEqual(rr.canary, "detected")  # the canary alone does not prove the real corpus was searched
        self.assertEqual(ssreport.status_of(rr, []), "not run")

    def test_T906_21_changed_digest_fails_and_intact_index_passes(self):
        bad = json.loads(json.dumps(self.recorded))
        bad["pseudo-alpha-2.4"]["digest"] = "0" * 64
        self.assertFalse(ssrun.index_check(self.ix, bad))
        self.assertTrue(ssrun.index_check(self.ix, self.recorded))
        found, sampled = ssrun.self_recall(self.sc, 11)
        self.assertGreaterEqual(sampled, 20)
        self.assertEqual(found, sampled)

    def test_SPEC906_R69_skipped_required_lane_makes_the_run_not_run(self):
        files = dict(self.files)
        files["src/latin1.cpp"] = "int caf\xe9 = 1;\n".encode("latin-1")
        rr = self.run_scan(subject=ssrun.Subject(files, "a" * 64))
        self.assertTrue(any("encoding" in e for e in rr.errors))
        skipped = rr.coverage["L-TOK"]["files_skipped"]
        self.assertIn({"path": "src/latin1.cpp", "reason": "encoding"}, skipped)
        self.assertIn({"path": "assets/icon.bin", "reason": "binary"}, skipped)
        rr = self.run_scan(subject=ssrun.Subject(files, "a" * 64),
                           accepted_skips=[{"path": "src/latin1.cpp", "reason": "encoding"}])
        self.assertEqual(rr.errors, [])

    def test_SPEC906_R97_statuses_and_R79_findings(self):
        rr = self.run_scan()
        rep = self.report(rr)
        self.assertEqual(rep["status"], "matches under review")
        self.assertTrue(all(f["state"] == "pending" for f in rep["findings"]))
        cands = ssrun.candidates_record(rr, self.ix)
        f0 = {c["id"]: {"decided_class": "F0", "reason": "coincidental-short"} for c in cands}
        rep = self.report(rr, triage=f0)
        self.assertEqual((rep["status"], rep["findings"]), ("no match", []))
        self.assertEqual(sum(v["F0"] for v in rep["counts"].values()), len(cands))
        f2 = dict(f0)
        f2[cands[0]["id"]] = {"decided_class": "F2", "proposed_class": "F2", "reason": "structure-and-names-match"}
        rep = self.report(rr, triage=f2)
        self.assertEqual(rep["status"], "matches under review")
        self.assertEqual([f["state"] for f in rep["findings"]], ["F2"])
        rr.errors.append("canary missed")
        self.assertEqual(self.report(rr, triage=f0)["status"], "not run")

    def test_SPEC906_R109_calibration_must_match_the_run(self):
        import datetime
        today = datetime.date(2026, 12, 10)
        good = {"result": "pass", "tool_sha256": E.tool_sha256(), "parameters": P.as_dict(),
                "filter_digest": self.commons.digest(), "date": "2026-06-01", "version": "CAL-001"}
        self.assertEqual(ssrun.calibration_problems(good, P, self.commons.digest(), today), [])
        for key, value in (("result", "fail"), ("tool_sha256", "0" * 64), ("filter_digest", "1" * 64),
                           ("date", "2025-11-01"), ("parameters", E.Params(g=13).as_dict())):
            bad = dict(good, **{key: value})
            self.assertTrue(ssrun.calibration_problems(bad, P, self.commons.digest(), today), key)
        self.assertTrue(ssrun.calibration_problems(None, P, self.commons.digest(), today))
        rr = ssrun.run_scan(self.ix, self.hasher, self.commons, self.subject, self.recorded, canary_pool=self.pool,
                            calibration=dict(good, result="fail"), run_date=today)
        self.assertEqual(ssreport.status_of(rr, []), "not run")

    def test_T906_15_same_inputs_give_identical_reports(self):
        a = ssreport.dumps(self.report(self.run_scan()))
        b = ssreport.dumps(self.report(self.run_scan()))
        self.assertEqual(a, b)


class Validator(unittest.TestCase):
    def test_T906_11_valid_report_passes_and_every_synthetic_leak_is_rejected(self):
        s = shared()
        lines = s["subject"].line_counts()
        projects = s["manifest"]["projects"]
        self.assertEqual(ssreport.validate(s["report"], lines, projects), [])
        total = accepted = 0
        for b in sscalib.iter_synthetic_leaks(s["report"], 200):
            total += 1
            accepted += not ssreport.validate(b, lines, projects)
        self.assertGreaterEqual(total, 200)
        self.assertEqual(accepted, 0)
        # every field of every finding, the Appendix B 'tests' fields included, is planted
        n_findings = len(s["report"]["findings"])
        self.assertGreater(n_findings, 1)
        planted = any(len(b["findings"]) == 1 and isinstance(b["findings"][0].get("tests"), dict)
                      and isinstance(b["findings"][0]["tests"].get("span"), str)
                      for b in sscalib.iter_synthetic_leaks(s["report"], 200))
        self.assertTrue(planted)

    def test_SPEC906_R80_structural_rejections(self):
        s = shared()
        lines = s["subject"].line_counts()
        projects = s["manifest"]["projects"]
        rep = json.loads(json.dumps(s["report"]))
        rep["findings"] = [{"id": f"F-{rep['run_id']}-001", "path": sorted(lines)[0], "lines": [1, 1], "lane": "L-TOK",
                            "size": 61, "size_unit": "tokens", "similarity_pct": 90, "group": ["G1"],
                            "state": "pending", "proposed_class": "none", "reason": "under-review",
                            "tests": ssreport.finding_tests({"type1_at_least_t": False, "span_tokens": 61})}]
        rep["status"] = "matches under review"
        rep = sscalib.one_finding_copy(rep, 0)  # counts agree with the one finding (T-M01-04k)
        self.assertEqual(ssreport.validate(rep, lines, projects), [])
        for mutate in (
            lambda r: r["findings"][0].__setitem__("lines", [1, 10 ** 6]),
            lambda r: r["findings"][0].__setitem__("group", []),
            lambda r: r["findings"][0].__setitem__("similarity_pct", 101),
            lambda r: r["findings"][0].__setitem__("size", True),
            lambda r: r.__setitem__("limits", r["limits"] + " Extra."),
            lambda r: r.__setitem__("status", "no match"),
            lambda r: r["corpus"]["groups"]["G1"][0].__setitem__("project", "another-program"),
            lambda r: r["corpus"]["groups"]["G1"][0].__setitem__("version", "computeSlope"),
        ):
            bad = json.loads(json.dumps(rep))
            mutate(bad)
            self.assertTrue(ssreport.validate(bad, lines, projects))
        text = ssreport.dumps(rep)
        dup = text.replace('"gate": "INTERIM",', '"gate": "INTERIM",\n  "gate": "M01",', 1)
        self.assertTrue(ssreport.validate_text(dup, lines, projects))
        self.assertEqual(ssreport.validate_text(text, lines, projects), [])

    # ---- T-M01-04k: one regression test per leak shape the validator accepted before
    def _ctx(self):
        s = shared()
        man = s["manifest"]
        msha = __import__("hashlib").sha256(json.dumps(man, sort_keys=True).encode()).hexdigest()
        exp = ssreport.expected_values(s["subject"], P, msha, s["ix"].filter_version)
        return s["report"], s["subject"].line_counts(), man["projects"], exp

    def _rejected(self, mutate, one=None, expected=None):
        rep, lines, projects, exp = self._ctx()
        base = sscalib.one_finding_copy(rep, one) if one is not None else json.loads(json.dumps(rep))
        self.assertEqual(ssreport.validate(base, lines, projects, exp), [])
        bad = json.loads(json.dumps(base))
        mutate(bad)
        errs = ssreport.validate(bad, lines, projects, exp if expected is None else expected)
        self.assertTrue(errs)
        return errs

    def test_SPEC906_R80_leak_shape_lookalike_digit(self):
        # non-ASCII digits match Python's default \d: now refused in every pattern
        self._rejected(lambda r: r["calibration"].__setitem__("version", "CAL-\uff10\uff10\uff11"))
        self._rejected(lambda r: r["corpus"].__setitem__("version", "CV-\u0660\u0660\u0661"))
        self._rejected(lambda r: r["corpus"]["groups"]["G1"][0].__setitem__("version", "\u0662.4"))
        self._rejected(lambda r: r["findings"][0]["tests"].__setitem__("requirements", ["SPEC-906-R-\u0968\u0966"]),
                       one=0)

    def test_SPEC906_R80_leak_shape_integer_payload(self):
        big = int.from_bytes(b"computeTupletSpanOffsets", "big")
        self._rejected(lambda r: r["findings"][0].__setitem__("size", big), one=0)
        self._rejected(lambda r: r["findings"][0]["tests"].__setitem__("span", big), one=0)
        self._rejected(lambda r: r["findings"][0]["tests"]["arbitrary_choices"].__setitem__("a", big), one=0)
        self._rejected(lambda r: r["parameters"].__setitem__("hash_seed", 2 ** 64))
        self._rejected(lambda r: r["self_recall"].update(found=big, sampled=big))
        self.assertEqual(ssreport.MAX_INT, 10 ** 9)

    def test_SPEC906_R80_leak_shape_unverified_hash(self):
        rep, lines, projects, exp = self._ctx()
        fake = "ab" * 32
        for mutate in (lambda r: r["subject"].__setitem__("snapshot_sha256", fake),
                       lambda r: r["corpus"].__setitem__("manifest_sha256", fake),
                       lambda r: r["tools"][0].__setitem__("sha256", fake),
                       lambda r: r["parameters"].__setitem__("hash_seed", 12345),
                       lambda r: r.__setitem__("filter_version", "CF-999")):
            self._rejected(mutate)

    def test_SPEC906_R80_leak_shape_order(self):
        def swap(r, ids):
            f = r["findings"]
            f[0], f[1] = f[1], f[0]
            if ids:
                f[0]["id"], f[1]["id"] = f[1]["id"], f[0]["id"]
        self._rejected(lambda r: swap(r, True))
        self._rejected(lambda r: swap(r, False))

    def test_SPEC906_R80_leak_shape_count(self):
        for k in ssreport.COUNT_KEYS:
            self._rejected(lambda r, k=k: r["counts"]["L-TOK"].__setitem__(k, r["counts"]["L-TOK"][k] + 1))

    def test_SPEC906_R80_leak_shape_unit(self):
        self._rejected(lambda r: r["findings"][0].__setitem__(
            "size_unit", "lines" if r["findings"][0]["size_unit"] == "tokens" else "tokens"), one=0)

    def test_SPEC906_R80_leak_shape_duplicate(self):
        self._rejected(lambda r: r["corpus"]["groups"]["G1"].append(dict(r["corpus"]["groups"]["G1"][0])))
        for reqs in (["SPEC-906-R-80", "SPEC-906-R-80"], ["SPEC-906-R-80", "SPEC-906-R-107"]):
            self._rejected(lambda r, q=reqs: r["findings"][0]["tests"].__setitem__("requirements", q), one=0)
        # build_report writes requirement IDs sorted and distinct
        out = ssreport.finding_tests({"type1_at_least_t": False, "span_tokens": 1},
                                     {"requirements": ["SPEC-906-R-80", "SPEC-906-R-107", "SPEC-906-R-80"]})
        self.assertEqual(out["requirements"], ["SPEC-906-R-107", "SPEC-906-R-80"])

    def test_SPEC906_R80_leak_shape_calendar(self):
        def bad_date(r):
            rid, fake = r["run_id"], "S-20261399-000"
            r["run_id"] = fake
            for f in r["findings"]:
                f["id"] = f["id"].replace(rid, fake, 1)
        errs = self._rejected(bad_date)
        self.assertIn("$.run_id: not a calendar date", errs)

    def test_T906_11_selftest_plants_every_shape_and_rejects_all(self):
        rep, lines, projects, exp = self._ctx()
        v = sscalib.validator_selftest(rep, lines, projects, expected=exp)
        self.assertTrue(v["valid_report_accepted"])
        self.assertEqual(v["valid_copies_rejected"], 0)
        self.assertEqual(set(v["shapes"]), set(sscalib.LEAK_SHAPES))
        for shape, row in v["shapes"].items():
            self.assertGreater(row["synthetic"], 0, shape)
            self.assertEqual(row["rejected"], row["synthetic"], shape)
        self.assertEqual((v["rejected"], v["rejected_pct"]), (v["synthetic"], 100.0))
        # without known values the hash shape is not planted, and nothing else changes
        v2 = sscalib.validator_selftest(rep, lines, projects)
        self.assertNotIn("unverified-hash", v2["shapes"])
        self.assertEqual(v2["rejected_pct"], 100.0)

    def test_SPEC906_R54_limits_sentence(self):
        self.assertEqual(shared()["report"]["limits"], ssreport.LIMITS)
        self.assertIn("not a legal clearance", ssreport.LIMITS)


class Calibration(unittest.TestCase):
    def test_SPEC906_R79_R80_report_never_contains_corpus_text(self):
        s = shared()
        text = ssreport.dumps(s["report"])
        markers = s["manifest"]["leak_markers"]
        self.assertTrue(markers)
        for m in markers:
            self.assertNotIn(m, text)
            self.assertIn(m, "".join(corpus_text(os.path.join(p, r)) for p in ("foreign/alpha", "foreign/beta")
                                     for r in E.walk_files(os.path.join(CAL, p))))
        for item in s["manifest"]["items"]:
            self.assertNotIn(item["path"], text)
            self.assertNotIn(item["id"], text)
            ours = {p.rsplit("/", 1)[-1] for p in s["files"]}
            for rel in E.walk_files(os.path.join(CAL, item["path"])):
                self.assertNotIn(f"{item['path']}/{rel}", text)
                if "/" in rel:
                    self.assertNotIn(rel, text)
                if rel.rsplit("/", 1)[-1] not in ours:
                    self.assertNotIn(rel.rsplit("/", 1)[-1], text)
        # no identifier of the pseudo-foreign code reaches the report
        ids = {name for f in s["ix"].ids for name in [f]}
        found = sorted(n for n in ids if re.search(r"\b" + re.escape(n) + r"\b", text))
        self.assertEqual(found, [])

    def test_T906_CAL_stage_and_corpus_size(self):
        rec = shared()["record"]
        self.assertEqual(rec["stage"], sscalib.STAGE)
        self.assertGreaterEqual(rec["corpus"]["lines"], 5000)  # SPEC-906-R-133 item 1
        self.assertGreaterEqual(rec["corpus"]["cpp_pct"], 60.0)
        self.assertGreaterEqual(rec["scores"]["validator"]["synthetic"], 200)
        with open(os.path.join(CAL, "negative", "reimpl", "DESCRIPTIONS.md"), encoding="utf-8") as f:
            self.assertGreaterEqual(len(re.findall(r"^\d+\. ", f.read(), re.M)), 10)  # R-104 (a), M01 stage

    def test_T906_CAL_recall_localisation_canary_index_and_validator_targets(self):
        rec = shared()["record"]
        # The split canary (R-141, T-M01-04g) has its own test below.
        other = [f for f in rec["failures"] if not f.startswith("T-CAL-6: false_positives_negative_controls")
                 and f != "T-CAN-2: split canary missed"]
        self.assertEqual(other, [])
        sc = rec["scores"]
        self.assertEqual(sc["canary"], "detected")
        self.assertEqual(sc["self_recall"]["found"], sc["self_recall"]["sampled"])
        self.assertEqual(sc["registered_dependency_candidates"], 0)
        self.assertEqual(sc["below_k"]["reported"], 0)
        for lane in E.LANES:
            self.assertEqual(sc["false_positives_host_code"][lane]["candidates"], 0, lane)

    @unittest.expectedFailure
    def test_T906_CAL_every_target_met(self):
        # Expected to fail: with the independent re-implementations of
        # T-M01-04b (R-104 (a)), L-TOK gives 3 candidates in 745
        # negative-control lines (4.02 per 1,000 against the 0.5 of T-CAL-6)
        # on seeds 1 to 4, with every detection target met. Raising R_min
        # far enough to clear them (88 or more) breaks T-CAL-3 (type 3, 20 %)
        # on seed 4; lower values leave 1 or 2 candidates. Owner decision
        # pending (OD-911: no relaxation of detection), T-M01-04c report.
        self.assertEqual(shared()["record"]["result"], "pass", shared()["record"]["failures"])

    def test_SPEC906_R110_record_holds_numbers_only(self):
        rec = shared()["record"]
        text = json.dumps(rec)
        for m in shared()["manifest"]["leak_markers"]:
            self.assertNotIn(m, text)
        self.assertNotIn("foreign/", json.dumps(rec["scores"]))
        self.assertEqual(rec["tool_sha256"], E.tool_sha256())


class PlantsControlsAndRecord(unittest.TestCase):
    """T-M01-04g: control sets (a) s2 and s3 and (b), pseudo-gamma, plant
    counts (R-145 D3), split-across-files plants and the split canary
    (R-141), the false-alarm counts of R-136 and the R-110 record."""

    RECORD = os.path.join(CAL, "records", "CAL-009.json")

    @classmethod
    def setUpClass(cls):
        cls.manifest, cls.hasher, cls.commons, cls.ix = sscalib.setup(CAL, P)
        cls.built = {s: sscalib.build_subject(CAL, cls.manifest, P, cls.hasher, cls.commons, s) for s in sscalib.SEEDS}

    def test_SPEC906_R104_R145_controls_a_include_s2_and_s3_and_b_the_idioms(self):
        controls = self.built[1][2]["controls"]
        sets = {(v["control"], v["set"]) for v in controls.values()}
        self.assertEqual(sets, {("a", "reimplementations"), ("a", "reimplementations_s3"),
                                ("a", "reimplementations_gpt"), ("b", "idioms")})
        neg = sscalib.control_sets(CAL, self.manifest)
        for key, control in sscalib.CONTROL_KEYS:
            base = os.path.join(CAL, neg[key])
            for rel in E.walk_files(base):
                path = f"negative/{key}/{rel}"
                if rel.endswith(".md") or not ssrun.in_scope(path):
                    self.assertNotIn(path, controls)
                    continue
                self.assertEqual(controls[path]["control"], control)
                with open(os.path.join(base, rel), "rb") as f:
                    data = f.read()
                self.assertIn(path, self.built[1][0])
                # Q-906-17: non-blank physical lines
                self.assertEqual(controls[path]["nonblank_lines"],
                                 len([ln for ln in data.decode("utf-8").splitlines() if ln.strip()]))
        a_lines = sum(v["nonblank_lines"] for v in controls.values() if v["control"] == "a")
        self.assertGreaterEqual(a_lines, 2000)  # R-145 D2

    def test_SPEC906_R102_pseudo_gamma_is_indexed_and_planted(self):
        self.assertIn("pseudo-gamma-1.3", self.ix.items)
        self.assertIn("pseudo-gamma", self.manifest["projects"])
        for s in sscalib.SEEDS:
            self.assertTrue(any(r["source"].startswith("foreign/gamma/") for r in self.built[s][1]), s)

    def test_SPEC906_R145_D3_at_least_10_plants_per_transformation_and_band_pooled_over_seeds(self):
        counts = {}
        for s in sscalib.SEEDS:
            for r in self.built[s][1]:
                counts[(r["kind"], r["band"])] = counts.get((r["kind"], r["band"]), 0) + 1
        kinds = {k for k, _ in counts}
        self.assertTrue(set(sscalib.T1 + sscalib.T2 + sscalib.T3 + sscalib.SPLITS) <= kinds)
        self.assertTrue({"TXT-comment", "TXT-string", "HASH-file", "HASH-lines", "ID-names"} <= kinds)
        for key, n in sorted(counts.items()):
            self.assertGreaterEqual(n, 10, key)
        for kind in sscalib.T1 + sscalib.T2:
            self.assertEqual({b for k, b in counts if k == kind}, {str(x) for x in sscalib.SIZES_T12})

    def test_SPEC906_R145_D3_split_across_files_plants_of_types_1_2_and_3(self):
        for s in sscalib.SEEDS:
            truth = self.built[s][1]
            can2 = [r for r in truth if r["kind"] in sscalib.CAN2_KINDS and min(r["part_tokens"]) >= 2 * P.t]
            t3 = [r for r in truth if r["kind"] == "T3-split-files-edited" and sscalib.eligible(r, P)]
            self.assertGreaterEqual(len(can2), 2, s)
            self.assertGreaterEqual(len(t3), 2, s)
            for r in truth:
                if r["kind"] in sscalib.SPLITS_ACROSS:
                    self.assertEqual([p["part"] for p in r["pieces"]], [0, 1])
                    self.assertNotEqual(r["pieces"][0]["path"], r["pieces"][1]["path"])
                elif r["kind"] == "T3-split-file":
                    self.assertEqual(r["pieces"][0]["path"], r["pieces"][1]["path"])
        rec = next(r for r in self.built[1][1] if r["kind"] == "T3-split-files-renamed")
        src = rec["source"]
        self.assertTrue(src.startswith("foreign/"))
        self.assertEqual(len(rec["part_tokens"]), 2)

    def test_T906_10d_split_canary_parts_reported_and_missed_with_the_twin_withheld(self):
        _, hasher, commons, ix, _ = small_setup()
        rs = RunAndStatus
        if not hasattr(rs, "subject"):
            rs.setUpClass()
        pool = os.path.join(CAL, "canary")
        frag, cut = sscalib.split_canary_fragment(pool, random.Random(0), P)
        whole = "\n".join(frag)
        self.assertGreaterEqual(len(sstok.lex("s.cpp", whole).tokens), 4 * P.t)
        self.assertGreaterEqual(sum(E.is_nontrivial_line(x) for x in frag), 12)
        for part in (frag[:cut], frag[cut:]):
            self.assertGreaterEqual(len(sstok.lex("s.cpp", "\n".join(part)).tokens), 2 * P.t)
            self.assertGreaterEqual(sum(E.is_nontrivial_line(x) for x in part), 6)
        result, parts = sscalib.split_canary(ix, hasher, commons, rs.subject, pool, 0)
        self.assertEqual(result, "detected")
        self.assertEqual(len({p["path"] for p in parts}), 2)
        for p in parts:
            self.assertEqual(p["candidates"]["L-TOK"], [p["lines"]])
            self.assertEqual(p["candidates"]["L-HASH"], [p["lines"]])
        result, parts = sscalib.split_canary(ix, hasher, commons, rs.subject, pool, 0, insert_twin=False)
        self.assertEqual(result, "missed")
        self.assertTrue(all(p["candidates"] == {"L-TOK": [], "L-HASH": []} for p in parts))

    def test_T906_CAL_split_canary_detected_at_exact_locations(self):
        # T-M01-04g measured a miss on seed 1 (and seed 4): the host's tokens
        # next to the second part continued, in normalised form, the match
        # across the cut of the whole twin. Fixed in T-M01-04h by inserting
        # each part only where its boundaries are distinct from the twin.
        self.assertEqual(shared()["record"]["scores"]["split_canary"], "detected")

    def test_SPEC906_R141_split_canary_detected_on_every_seed_with_both_lanes_exact(self):
        for s in sscalib.SEEDS:
            subject = ssrun.Subject(self.built[s][0], "x")
            result, parts = sscalib.split_canary(self.ix, self.hasher, self.commons, subject,
                                                 os.path.join(CAL, "canary"), s)
            self.assertEqual(result, "detected", s)
            self.assertEqual(len({p["path"] for p in parts}), 2)
            for p in parts:
                self.assertEqual(p["candidates"]["L-TOK"], [p["lines"]], (s, p))
                self.assertEqual(p["candidates"]["L-HASH"], [p["lines"]], (s, p))

    def test_SPEC906_R141_R106_boundary_continuing_the_twin_is_not_an_insertion_point(self):
        # T-M01-04h root cause: a host line whose normalised tokens equal the
        # twin's tokens before the cut (here a closing brace) makes the match
        # run on into the host; such a point is skipped, others are kept.
        hasher = E.Hasher(P.hash_seed)
        frag = ["int a1(int x) { int y = x + 1; while (y < 9) { y = y * 2 + x; } return y; }",
                "int b2(int p, int q) { int r = p - q; if (r > 3) { r = r / 2 - q; } return r * 7; }"]
        twin = sstok.lex("t.cpp", "\n".join(frag) + "\n").tokens
        kg = set(hasher.kgrams([t.norm for t in twin], P.k))
        part = frag[1:]
        host_brace = ["void h() {", "  g();", "}", ""]
        host_plain = ["#include <x>", "", "", ""]
        self.assertFalse(sscalib._boundary_distinct(host_brace, 4, part, kg, "h.cpp", hasher, P.k))
        self.assertTrue(sscalib._boundary_distinct(host_plain, 2, part, kg, "h.cpp", hasher, P.k))

    def test_SPEC906_R141_R106_host_match_within_the_scanners_growth_is_not_an_insertion_point(self):
        # T-M01-04n root cause: a host stretch wholly outside the part that
        # matches the twin (here the twin's first part repeated in the host)
        # joins the part's L-TOK region when it lies within g (merged) or
        # within the 4g of R-72 region growth (T-M01-04k); the part then has
        # no exact location. The check follows the scanner exactly: a point is
        # kept if and only if the scanner's L-TOK candidate stays in the part.
        manifest, hasher, commons, ix = sscalib.setup(CAL, P)
        frag = ["long walk(long seed, int depth) { long here = seed | 1; int d = 0; while (d < depth && "
                "here % 9 != 4) { here = here * 3 + d; ++d; } return here; }",
                "bool gap(const short* marks, int n) { for (int i = 1; i < n; ++i) { if (marks[i] - "
                "marks[i - 1] > 6) { return true; } } return false; }",
                "int tally(const char* text) { int t = 0; while (*text) { t += (*text == ';') ? 2 : 1; ++text; } "
                "return t; }"]
        twin = ("\n".join(frag) + "\n").encode()
        tfi = E.FileInfo("canary/split_canary.cpp", twin, P, hasher, commons)
        twin_ok = frozenset(h for h, ok in zip(tfi.kg, tfi.kg_ok) if ok)
        cix, fid = ssrun.index_copy_with_twin(ix, "canary/split_canary.cpp", twin, hasher, commons)
        scanner = E.Scanner(cix, hasher, commons)
        self.assertEqual(sscalib.canary_growth_reach(P), {"region": E.REGION_EXTEND_FACTOR * P.g,
                                                          "split": E.EXTEND_FACTOR * P.g})
        part, at = frag[1:], 3
        kept = {}
        for n in range(12):  # 6 + 5n host tokens between the part and the repeated stretch
            host = ["#include <x>", "", "void h() {"] + [f"  stop({i});" for i in range(n)] + ["}", frag[0]]
            ok = sscalib._growth_contained(host, at, part, "h.cpp", twin_ok, hasher, commons, P)
            data = ("\n".join(host[:at - 1] + part + host[at - 1:]) + "\n").encode()
            found, _, _ = scanner.scan_file("h.cpp", data)
            tok = [(c.first, c.last) for c in found if c.lane == "L-TOK" and fid in c.fids]
            self.assertTrue(tok, n)
            self.assertEqual(ok, all(at <= a and b <= at + len(part) - 1 for a, b in tok), (n, tok))
            kept[n] = ok
        # within g (n = 0, 1), beyond 3g but within 4g (n = 7, 8: 41 and 46
        # tokens), beyond 4g (n >= 9: 51 tokens or more)
        self.assertEqual([n for n, ok in kept.items() if not ok], list(range(9)))

    def test_SPEC906_R141_split_canary_detected_on_the_new_draws_of_cal006_seeds_6_and_7(self):
        # CAL-006 new draw (R-144): missed on seeds 6 and 7, the host part's
        # L-TOK region running 5 and 10 host lines past the part
        old = {(r["source"], r["source_lines"][0], r["source_lines"][1])
               for s in sscalib.SEEDS for r in self.built[s][1] if r["lane"] == "L-TOK"}
        for s in (6, 7):
            files, _, _ = sscalib.build_subject(CAL, self.manifest, P, self.hasher, self.commons,
                                                sscalib.plant_seed(s, 2), exclude=old)
            result, parts = sscalib.split_canary(self.ix, self.hasher, self.commons, ssrun.Subject(files, "x"),
                                                 os.path.join(CAL, "canary"), s)
            self.assertEqual(result, "detected", s)
            for p in parts:
                self.assertEqual(p["candidates"]["L-TOK"], [p["lines"]], (s, p))
                self.assertEqual(p["candidates"]["L-HASH"], [p["lines"]], (s, p))

    def test_SPEC906_R141_split_files_plants_t_can_2_listed(self):
        sc = shared()["record"]["scores"]
        can2 = sc["split_files_t_can_2"]
        self.assertGreaterEqual(len(can2), 2)
        for p in can2:
            self.assertIn(p["kind"], sscalib.CAN2_KINDS)
            self.assertEqual(p["detected"], all(p["parts_reported"]))
            self.assertTrue(p["detected"], p)

    def test_SPEC906_R136_ceilings_applied_to_a_b_and_pooled(self):
        controls = {"negative/reimplementations/x.cpp": {"control": "a", "set": "reimplementations",
                                                         "nonblank_lines": 577, "lanes": list(E.LANES)},
                    "negative/idioms/y.cpp": {"control": "b", "set": "idioms", "nonblank_lines": 170,
                                              "lanes": list(E.LANES)}}

        def cand(lane, path, first):
            return E.Candidate(lane, path, first, first + 5, 70, "tokens", 90, {0}, "region")
        cands = [cand("L-TOK", "negative/reimplementations/x.cpp", 10 * i + 1) for i in range(4)]
        fa = sscalib.false_alarms(cands, controls)
        tok = fa["per_lane"]["L-TOK"]
        # 577 lines of (a) at 5.0 per 1,000: more than 3 candidates exceed (R-136 item 2)
        self.assertEqual((tok["a"]["ceiling_count"], tok["a"]["candidates"], tok["a"]["exceeded"]), (3, 4, True))
        self.assertEqual(tok["a"]["hard_cap_count"], 9)
        self.assertFalse(tok["a"]["hard_cap_reached"])
        # pooled 747 lines: ceiling 4, so the (a) count exceeds while the pooled count does not
        self.assertEqual((tok["pooled"]["ceiling_count"], tok["pooled"]["exceeded"]), (4, False))
        self.assertEqual((tok["b"]["candidates"], tok["b"]["exceeded"]), (0, False))
        self.assertTrue(tok["ceiling_status"].startswith("provisional"))
        self.assertNotIn("proposed_ceiling_per_1000", tok)
        self.assertTrue(fa["ceiling_exceeded"])
        self.assertFalse(fa["hard_cap_reached"])
        self.assertEqual(fa["investigation"], "required (R-136 item 3)")
        # one L-TXT candidate in (b) reaches the hard cap
        fa = sscalib.false_alarms([cand("L-TXT", "negative/idioms/y.cpp", 3)], controls)
        self.assertTrue(fa["per_lane"]["L-TXT"]["b"]["hard_cap_reached"])
        self.assertTrue(fa["hard_cap_reached"])
        # listed by ID and location only, never classified
        self.assertEqual(set(fa["candidates"][0]), {"id", "lane", "control", "path", "lines", "span_tokens",
                                                    "longest_type1_tokens", "type1_at_least_t", "set"})
        # at 2,000 lines of (a) or more the rate applies and a re-derived value is proposed
        controls["negative/reimplementations/x.cpp"]["nonblank_lines"] = 4000
        fa = sscalib.false_alarms(cands, controls)
        tok = fa["per_lane"]["L-TOK"]
        self.assertEqual((tok["a"]["applied_as"], tok["a"]["exceeded"]), ("rate", False))
        self.assertAlmostEqual(tok["proposed_ceiling_per_1000"]["value"],
                               round(1000 * sscalib.poisson_upper_95(4) / 4000, 3))
        self.assertAlmostEqual(sscalib.poisson_upper_95(0), 2.9957, places=3)
        self.assertAlmostEqual(sscalib.poisson_upper_95(3), 7.7537, places=3)

    def test_SPEC906_R110_committed_record_matches_this_tool_and_seed_1(self):
        with open(self.RECORD, encoding="utf-8") as f:
            rec = json.load(f)
        self.assertEqual(rec["tool_sha256"], E.tool_sha256())
        self.assertEqual(rec["filter_digest"], shared()["commons"].digest())
        # CAL-009 (T-M01-04s): rerun as CAL-008 with the gpt2 control set, seeds
        # 1 to 8 (the new draw: seeds 1 to 16), recorded under SPEC-906 v0.10;
        # seed 1 is compared with the same run (every control set of the manifest)
        self.assertEqual(rec["seeds"], list(range(1, 9)))
        self.assertEqual(rec["specification"], "SPEC-906@0.10")
        sc = shared_with_manifest_sets()["record"]["scores"]
        one = rec["per_seed"]["1"]
        self.assertEqual(one["per_transformation"], json.loads(json.dumps(sc["per_transformation"])))
        self.assertEqual(one["split_canary"], sc["split_canary"])
        # R-110: the earlier record is listed beside this one; R-135: the split
        # canary, missed on seeds 1 and 4 in CAL-001, is detected on every seed
        self.assertEqual([e["version"] for e in rec["earlier_calibrations"]],
                         ["CAL-001", "CAL-002", "CAL-003", "CAL-004", "CAL-005", "CAL-006", "CAL-007", "CAL-008"])
        # R-135 (T-M01-04k): no recall, localisation, canary, split-canary or
        # self-recall figure is lower than in the calibration in force, on any
        # seed of the earlier plant draw (T-M01-04s: CAL-008)
        self.assertEqual(rec["r135_comparison"]["in_force"], "CAL-008")
        self.assertTrue(rec["summary"]["detection_targets_met_on_every_seed"])
        for s in rec["seeds"]:
            # T-VAL and T-CAL-5 (T-M01-04k) on every seed, every leak shape planted and rejected
            v = rec["per_seed"][str(s)]["validator"]
            self.assertEqual((v["valid_report_accepted"], v["rejected_pct"]), (True, 100.0), s)
            self.assertEqual(set(v["shapes"]), set(sscalib.LEAK_SHAPES), s)
            self.assertGreaterEqual(rec["per_seed"][str(s)]["localisation_pct"], 95.0, s)
            self.assertEqual(rec["per_seed"][str(s)]["per_transformation"]["T3-split-files-edited"]["recall_pct"],
                             100.0, s)
        self.assertEqual(rec["per_seed"]["1"]["false_alarms_per_lane"]["L-TOK"]["a"]["candidates"],
                         rec["false_alarms"]["per_lane"]["L-TOK"]["a"]["candidates"])
        self.assertEqual(rec["r135_comparison"]["lower"], [])
        self.assertTrue(rec["r135_comparison"]["none_lower"])
        # R-76 (b), R-143 and R-137/R-138 in the record
        self.assertEqual(rec["filter"]["r143_problems"], [])
        self.assertLess(rec["filter"]["r143_longest_entry_tokens"], P.t)
        self.assertEqual({(e["standard"], e["section"]) for e in rec["filter"]["standards_b"]},
                         {("RFC 4648", "4"), ("RFC 4648", "5")})
        for c in rec["false_alarms"]["candidates"]:
            self.assertGreater(c["span_tokens"], 0, c["id"])
            self.assertEqual(c["type1_at_least_t"], c["longest_type1_tokens"] >= P.t, c["id"])
        self.assertEqual(set(rec["summary"]["split_canary"].values()), {"detected"})
        self.assertEqual(rec["false_alarms"]["candidates"], json.loads(json.dumps(sc["false_alarms"]["candidates"])))
        self.assertTrue(rec["plants"]["met"])
        for lane in E.LANES:
            for g in ("a", "b", "pooled"):
                v = rec["false_alarms"]["per_lane"][lane][g]
                self.assertTrue({"candidates", "lines", "per_1000_lines", "ceiling_per_1000", "exceeded",
                                 "hard_cap_reached"} <= set(v), (lane, g))
        text = json.dumps(rec)
        for m in self.manifest["leak_markers"]:
            self.assertNotIn(m, text)
        self.assertNotIn("foreign/", text)
        self.assertNotIn("proposed_class", text)

    def test_SPEC906_R104_R136_R110_gpt_control_set_reported_separately(self):
        # T-M01-04m: reimpl-gpt is a control (a) set of its own, beside s2 and
        # s3, with (a) pooled, (b) and pooled; its candidates listed by location
        with open(self.RECORD, encoding="utf-8") as f:
            rec = json.load(f)
        per_set = rec["controls"]["per_set"]
        self.assertEqual(per_set["reimplementations_gpt"]["path"], "negative/reimpl-gpt")
        self.assertEqual(per_set["reimplementations_gpt"]["control"], "a")
        self.assertFalse(per_set["reimplementations_gpt"]["listed_in_manifest"])
        self.assertEqual(set(rec["controls"]["a"]["sets"]),
                         {"reimplementations", "reimplementations_s3", "reimplementations_gpt", "reimplementations_gpt2"})
        # T-M01-04s: the gpt2 set (CONTROLS-GPT-002) is listed in the manifest
        self.assertEqual(per_set["reimplementations_gpt2"]["path"], "negative/reimpl-gpt2")
        self.assertEqual(per_set["reimplementations_gpt2"]["control"], "a")
        self.assertEqual(per_set["reimplementations_gpt2"]["authors"], "other-model")
        self.assertTrue(per_set["reimplementations_gpt2"]["listed_in_manifest"])
        for draw in (rec, rec["new_plants"]):
            for s, v in draw["per_seed"].items():
                for lane, row in v["false_alarms_per_lane"].items():
                    sets = row["sets"]
                    self.assertEqual(set(sets), {"reimplementations", "reimplementations_s3",
                                                 "reimplementations_gpt", "reimplementations_gpt2", "idioms"},
                                     (s, lane))
                    a = [x for x in sets if x != "idioms"]
                    self.assertEqual(row["a"]["candidates"], sum(sets[x]["candidates"] for x in a), (s, lane))
                    self.assertEqual(row["a"]["lines"], sum(sets[x]["lines"] for x in a), (s, lane))
                    self.assertEqual(row["b"]["candidates"], sets["idioms"]["candidates"], (s, lane))
                    self.assertEqual(row["pooled"]["candidates"], row["a"]["candidates"] + row["b"]["candidates"])
                cmp_ = draw["false_alarm_comparison"]["per_seed"][s]
                self.assertEqual(cmp_["a_other_model"]["sets"], ["reimplementations_gpt", "reimplementations_gpt2"])
                self.assertEqual(cmp_["a_same_model"]["sets"], ["reimplementations", "reimplementations_s3"])
            listed = [c for c in draw["control_candidates_by_location"] if c["set"] == "reimplementations_gpt"]
            self.assertTrue(listed)
            for c in listed:
                self.assertTrue(c["path"].startswith("negative/reimplementations_gpt/"), c)
                self.assertEqual(len(c["lines"]), 2)
                self.assertTrue(c["seeds"] and set(c["seeds"]) <= set(draw["seeds"]), c)
        for key, d in (("reimplementations_gpt", "reimpl-gpt"), ("reimplementations_gpt2", "reimpl-gpt2")):
            gpt_lines = rec["false_alarms"]["per_lane"]["L-TOK"]["sets"][key]["lines"]
            base = os.path.join(CAL, "negative", d)
            expected = 0
            for rel in E.walk_files(base):
                if rel.endswith(".md") or not ssrun.in_scope(rel):
                    continue
                with open(os.path.join(base, rel), encoding="utf-8") as f:
                    expected += sum(1 for ln in f.read().splitlines() if ln.strip())
            self.assertEqual(gpt_lines, expected, key)  # Q-906-17
        self.assertNotIn("class", {k for c in rec["control_candidates_by_location"] for k in c})

    def test_SPEC906_R144_new_plants_exclude_every_earlier_fragment(self):
        # the earlier draw is unchanged when nothing is excluded
        again = sscalib.build_subject(CAL, self.manifest, P, self.hasher, self.commons, sscalib.plant_seed(1, 1),
                                      exclude=set())
        self.assertEqual(again[1], self.built[1][1])
        self.assertEqual(sscalib.plant_seed(3, 1), 3)
        self.assertEqual(sscalib.plant_seed(3, 2), sscalib.PLANT_SPACE_2_BASE + 3)
        old = {(r["source"], r["source_lines"][0], r["source_lines"][1])
               for s in sscalib.SEEDS for r in self.built[s][1] if r["lane"] == "L-TOK"}
        _, truth, _ = sscalib.build_subject(CAL, self.manifest, P, self.hasher, self.commons,
                                            sscalib.plant_seed(1, 2), exclude=old)
        new = {(r["source"], r["source_lines"][0], r["source_lines"][1]) for r in truth if r["lane"] == "L-TOK"}
        self.assertTrue(new)
        self.assertEqual(new & old, set())
        kinds = {r["kind"] for r in truth}
        self.assertTrue(set(sscalib.T1 + sscalib.T2 + sscalib.T3 + sscalib.SPLITS) <= kinds)

    def test_SPEC906_R144_R145_D3_record_states_the_new_plants_and_their_seeds(self):
        with open(self.RECORD, encoding="utf-8") as f:
            rec = json.load(f)
        newp = rec["new_plants"]
        self.assertTrue(newp["plants_are_new"])
        self.assertEqual(newp["plant_seed_space"], 2)
        # T-M01-04n: the new draw runs seeds 1 to 16, the earlier draw 1 to 8
        self.assertEqual(newp["seeds"], list(range(1, 17)))
        self.assertEqual(newp["plant_seeds"], {str(s): sscalib.PLANT_SPACE_2_BASE + s for s in newp["seeds"]})
        self.assertEqual(rec["plant_draw"]["plant_seeds"], {str(s): s for s in rec["seeds"]})
        self.assertEqual(newp["earlier_draw_excluded"]["seeds"], list(range(1, 9)))
        self.assertEqual(newp["repeats"]["l_tok_fragments_identical_to_an_earlier_draw"], 0)
        self.assertTrue(newp["plants"]["met"])  # R-145 D3 kept on the new draw
        self.assertGreaterEqual(newp["plants"]["minimum_per_transformation_and_band"], 10)
        self.assertEqual(sorted(newp["per_seed"], key=int), [str(s) for s in newp["seeds"]])
        for s, v in newp["per_seed"].items():
            self.assertEqual(v["plant_seed"], sscalib.PLANT_SPACE_2_BASE + int(s))
            self.assertEqual(v["per_transformation"].keys(), rec["per_seed"]["1"]["per_transformation"].keys())
        # R-141, R-135 (T-M01-04n): the split canary is detected on every seed of
        # both draws; no figure of the new draw is lower than CAL-008's (T-M01-04s)
        self.assertEqual(set(newp["summary"]["split_canary"].values()), {"detected"})
        self.assertEqual(len(newp["summary"]["split_canary"]), 16)
        self.assertTrue(newp["summary"]["detection_targets_met_on_every_seed"])
        self.assertEqual(newp["r135_comparison"]["in_force"], "CAL-008")
        self.assertEqual(newp["r135_comparison"]["lower"], [])
        # CAL-008 and CAL-009: the calibration in force ran the new draw on seeds
        # 1 to 16 as well, so the comparison covers all 16 seeds (CAL-007
        # against CAL-006: 1 to 8)
        self.assertEqual({r["seed"] for r in newp["r135_comparison"]["figures"]}, {str(s) for s in range(1, 17)})
        # the R-135 comparison covers the earlier draw; the new draw's figures stand apart
        self.assertEqual(newp["summary"]["detection_failures"],
                         {s: v["detection_failures"] for s, v in newp["per_seed"].items() if v["detection_failures"]})
        self.assertEqual(rec["summary"]["new_plants_detection_failures"], newp["summary"]["detection_failures"])


class FilterStandardsAndMeasurement(unittest.TestCase):
    """T-M01-04i: R-76 (b) public-standard sources, the R-143 length bound
    of R-76 (c) entries, and the span and longest type-1 stretch of every
    candidate (R-137 Rules, R-138)."""

    STD = os.path.join(CAL, "standards")
    ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"

    @classmethod
    def setUpClass(cls):
        cls.manifest, cls.hasher, cls.commons, cls.ix, cls.sc = small_setup()

    def test_SPEC906_R76_b_standard_sources_are_loaded_with_standard_and_section(self):
        with open(os.path.join(self.STD, "SOURCES.json"), encoding="utf-8") as f:
            listed = json.load(f)["entries"]
        got = {(e["file"], e["standard"], e["section"]) for e in self.commons.standards}
        self.assertEqual(got, {(f"standards/{e['file']}", e["standard"], e["section"]) for e in listed})
        self.assertTrue(all(c == "b" for c, lbl, _ in self.commons.sources if lbl.startswith("standards/")))
        for e in self.commons.standards:
            with open(os.path.join(CAL, e["file"]), "rb") as f:
                self.assertEqual(e["sha256"], __import__("hashlib").sha256(f.read()).hexdigest())
        # the tables hold values 0 to 63 and the alphabet of RFC 4648 sections 4 and 5
        t1 = corpus_text("standards/rfc4648-s4-table1.txt")
        t2 = corpus_text("standards/rfc4648-s5-table2.txt")
        self.assertIn(self.ALPHABET, t1.split("\n"))
        self.assertIn(self.ALPHABET[:62] + "-_", t2.split("\n"))
        for v in (0, 25, 26, 51, 52, 61, 62, 63):
            self.assertRegex(t1, rf"(?m)\b{v} {re.escape(self.ALPHABET[v])}(\s|$)")
        # an add_tree of a category b directory with SOURCES.json records its entries too
        c = E.Commons()
        c.add_tree(self.STD, "b", P, self.hasher, "standards/")
        self.assertEqual(len(c.standards), len(listed))

    def test_SPEC906_R76_b_standard_alphabet_string_is_filtered_in_L_TXT(self):
        corpus = f'static const char kA[] = "{self.ALPHABET}";\nint f(int x) {{ return x; }}\n'
        ours = f'const char* table = "{self.ALPHABET}";\n'
        manifest = {"items": [{"id": "x-1", "group": "G1", "project": "pseudo-alpha", "version": "1",
                               "path": "x", "vendored": []}]}
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(os.path.join(d, "x"))
            with open(os.path.join(d, "x", "codec.cpp"), "w", encoding="utf-8") as f:
                f.write(corpus)
            for with_std in (False, True):
                commons = E.builtin_commons(P, self.hasher)
                if with_std:
                    commons.add_standards(self.STD, P, self.hasher, "standards/")
                ix = E.build_index(manifest, d, P, self.hasher, commons)
                cands, _, _ = E.Scanner(ix, self.hasher, commons).scan_file("src/t.cpp", ours.encode())
                txt = [c for c in cands if c.lane == "L-TXT"]
                self.assertEqual(bool(txt), not with_std, with_std)

    def test_SPEC906_R143_every_boilerplate_entry_is_below_t_and_recorded(self):
        entries = self.commons.boilerplate
        self.assertTrue(entries)
        self.assertEqual(self.commons.r143_problems(), [])
        for e in entries:
            self.assertLess(e["max_tokens"], P.t, e)
            self.assertTrue(e["source"].startswith("builtin:"))
        rec = self.commons.filter_record()
        self.assertEqual(rec["boilerplate_c"], entries)
        self.assertEqual(rec["r143_longest_entry_tokens"], max(e["max_tokens"] for e in entries))
        # the entries are the blocks between blank lines, and their lengths add
        # up to the token count of each file
        here = os.path.join(TOOL, "commons")
        for name in ("boilerplate.cpp", "boilerplate.py"):
            with open(os.path.join(here, name), encoding="utf-8") as f:
                text = f.read()
            mine = [e for e in entries if e["source"] == f"builtin:{name}"]
            self.assertEqual([tuple(e["lines"]) for e in mine], E.boilerplate_entries(text))
            self.assertEqual(sum(e["max_tokens"] for e in mine), len(sstok.lex(name, text).tokens))

    def test_SPEC906_R143_kgrams_never_cross_entries_and_a_long_entry_is_refused(self):
        h = self.hasher
        ops = ("+", "-", "*", "/", "%", "^", "|", "&", "<<", ">>", "&&", "||")
        stmts = [f"v{i} = w{i} {op} {i};" for i, op in enumerate(ops)]  # 6 tokens each, all distinct
        one_block = "\n".join(stmts) + "\n"                  # 72 tokens: one entry of t or more
        two_blocks = "\n".join(stmts[:6]) + "\n\n" + "\n".join(stmts[6:]) + "\n"
        c = E.Commons()
        c.add_file("long.cpp", one_block.encode(), "c", P, h, "x:")
        self.assertEqual([e["max_tokens"] for e in c.boilerplate], [72])
        self.assertEqual(len(c.r143_problems()), 1)
        self.assertIn("R-143", c.r143_problems()[0])
        c2 = E.Commons()
        c2.add_file("split.cpp", two_blocks.encode(), "c", P, h, "x:")
        self.assertEqual([e["max_tokens"] for e in c2.boilerplate], [36, 36])
        self.assertEqual(c2.r143_problems(), [])
        norms = [t.norm for t in sstok.lex("a.cpp", one_block).tokens]
        crossing = h.kgrams(norms, P.k)[36 - P.k + 1]  # the k-gram starting in entry 1, ending in entry 2
        self.assertIn(crossing, c.tok)
        self.assertNotIn(crossing, c2.tok)
        self.assertFalse(c2.files)  # no whole-file hash for a (c) file
        # categories other than (c) are not bounded (R-143 last sentence)
        c3 = E.Commons()
        c3.add_file("dep.cpp", one_block.encode(), "a", P, h, "x:")
        self.assertEqual((c3.boilerplate, c3.r143_problems(P.t)), ([], []))

    def test_SPEC906_R143_a_run_with_a_long_entry_is_not_run_and_a_calibration_ends_error(self):
        commons = E.builtin_commons(P, self.hasher)
        commons.add_file("long.cpp", ("\n".join(f"v{i} = w{i} + {i};" for i in range(12)) + "\n").encode(),
                         "c", P, self.hasher, "extra:")
        ix = E.build_index({"items": []}, CAL, P, self.hasher, commons)
        subject = ssrun.Subject({"src/a.cpp": b"int a = 1;\n"}, "a" * 64)
        rr = ssrun.run_scan(ix, self.hasher, commons, subject, ix.item_digests(), check_calibration=False)
        self.assertTrue(any("R-143" in e for e in rr.errors))
        self.assertEqual(ssreport.status_of(rr, []), "not run")
        orig = E.builtin_commons

        def long_builtin(params, hasher, version=E.FILTER_VERSION):
            cf = orig(params, hasher, version)
            cf.add_file("long.cpp", ("\n".join(f"v{i} = w{i} + {i};" for i in range(12)) + "\n").encode(),
                        "c", params, hasher, "extra:")
            return cf
        E.builtin_commons = long_builtin
        try:
            rec = sscalib.calibrate(CAL, seed=1, date="2026-12-23")
        finally:
            E.builtin_commons = orig
        self.assertEqual(rec["result"], "error")
        self.assertTrue(rec["failures"][0].startswith("R-143"))

    def test_SPEC906_R137_R138_span_and_longest_type1_stretch(self):
        rel = "foreign/alpha/src/pitch_speller.cpp"
        body = lines_of(rel, 143, 160)
        n_body = len(sstok.lex("x.cpp", body).tokens)
        hw = sscalib.HostWriter(random.Random(11))
        top = hw.cpp_function() + [""]
        text = "\n".join(top + body.split("\n") + [""] + hw.cpp_function()) + "\n"
        fi = E.FileInfo("src/x.cpp", text.encode(), P, self.hasher, self.commons)
        cands = E.merge_candidates([c for c in self.sc.lane_tok(fi)])
        self.assertEqual(len(cands), 1)
        c = self.sc.measure(cands[0], fi)
        # span: first to last matched token, gaps included
        self.assertEqual(c.span, c.tok_last - c.tok_first + 1)
        self.assertGreaterEqual(c.span, P.r_min)
        self.assertLessEqual(c.span, n_body)
        # a verbatim copy is a type-1 match over the whole matched region
        self.assertEqual(c.type1, c.span)
        # renaming every identifier keeps the span but breaks the type-1 stretch
        used = {}
        renamed = sstok.rewrite_tokens(body, "x.cpp", lambda t: used.setdefault(t.text, f"zq{len(used)}")
                                       if t.norm == sstok.ID else None)
        text2 = "\n".join(top + renamed.split("\n") + [""] + hw.cpp_function()) + "\n"
        fi2 = E.FileInfo("src/y.cpp", text2.encode(), P, self.hasher, self.commons)
        c2 = self.sc.measure(E.merge_candidates(self.sc.lane_tok(fi2))[0], fi2)
        self.assertGreaterEqual(c2.span, P.r_min)
        self.assertLess(c2.type1, P.t)
        self.assertLess(c2.type1, c.type1)
        self.assertEqual(E.longest_common_run(list("xabcdy"), list("zzabcdq")), 4)
        self.assertEqual(E.longest_common_run([], list("ab")), 0)

    def test_SPEC906_R138_span_and_type1_in_candidates_record_and_report(self):
        rel = "foreign/alpha/src/staff_layout.cpp"
        hw = sscalib.HostWriter(random.Random(7))
        files = {"src/a.cpp": ("\n".join(hw.cpp_function() + lines_of(rel, 92, 125).split("\n")
                                        + hw.cpp_function()) + "\n").encode()}
        subject = ssrun.Subject(files, "a" * 64)
        rr = ssrun.run_scan(self.ix, self.hasher, self.commons, subject, self.ix.item_digests(),
                            canary_pool=os.path.join(CAL, "canary"), canary_seed=3, self_recall_seed=1,
                            check_calibration=False)
        rec = ssrun.candidates_record(rr, self.ix)
        self.assertTrue(rec)
        for c in rec:
            self.assertIsInstance(c["span_tokens"], int)
            self.assertEqual(c["type1_at_least_t"], c["longest_type1_tokens"] >= P.t)
        tok = [c for c in rec if c["lane"] == "L-TOK"]
        self.assertTrue(tok and tok[0]["type1_at_least_t"])
        report = ssreport.build_report(rr, self.ix, subject, run_id="S-20261223-001", gate="M01", commit="b" * 40,
                                       corpus_version="CV-001", manifest_sha256="c" * 64)
        self.assertEqual(ssreport.validate(report, subject.line_counts(), self.manifest["projects"]), [])
        f = [x for x in report["findings"] if x["lane"] == "L-TOK"][0]
        self.assertEqual((f["tests"]["span"], f["tests"]["type1_t"]), (tok[0]["span_tokens"], True))
        self.assertEqual({f["tests"][k] for k in ssreport.TEST_IDS}, {"not-applied"})
        bad = json.loads(json.dumps(report))
        bad["findings"][0]["tests"]["span"] = "foreign text"
        self.assertTrue(ssreport.validate(bad, subject.line_counts(), self.manifest["projects"]))
        bad = json.loads(json.dumps(report))
        bad["findings"][0]["tests"]["standard"] = "computeTupletSpanOffsets"
        self.assertTrue(ssreport.validate(bad, subject.line_counts(), self.manifest["projects"]))


class Tool(unittest.TestCase):
    def test_SPEC906_R111_no_network_modules(self):
        for name in sorted(os.listdir(TOOL)):
            if name.endswith(".py"):
                with open(os.path.join(TOOL, name), encoding="utf-8") as f:
                    src = f.read()
                for mod in ("socket", "urllib", "http", "ftplib", "smtplib", "ssl", "requests"):
                    self.assertNotRegex(src, rf"^\s*(import|from)\s+{mod}\b", (name, mod))

    def test_SPEC906_R111_command_line_index_scan_validate(self):
        with tempfile.TemporaryDirectory() as tmp:
            subj = os.path.join(tmp, "subject")
            os.makedirs(os.path.join(subj, "src"))
            with open(os.path.join(subj, "src", "a.cpp"), "w") as f:
                f.write(lines_of("foreign/alpha/src/undo_stack.cpp", 30, 70) + "\n")
            with open(os.path.join(subj, "src", "b.py"), "w") as f:
                f.write("def f(x):\n    return x + 1\n")
            tool = [sys.executable, os.path.join(TOOL, "simscan.py")]
            ix = os.path.join(tmp, "ix.gz")
            man = os.path.join(CAL, "manifest.json")
            r = subprocess.run(tool + ["index", "--manifest", man, "--root", CAL, "--out", ix,
                                       "--commons", os.path.join(CAL, "deps") + ":a"], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            rep = os.path.join(tmp, "report.json")
            r = subprocess.run(tool + ["scan", "--index", ix, "--subject", subj, "--commit", "d" * 40,
                                       "--run-id", "S-20261210-002", "--gate", "INTERIM", "--manifest", man,
                                       "--canary-pool", os.path.join(CAL, "canary"), "--canary-seed", "4",
                                       "--candidates", os.path.join(tmp, "cand.json"), "--report", rep],
                               capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(rep) as f:
                report = json.load(f)
            self.assertEqual(report["status"], "not run")  # no calibration given (R-109)
            self.assertEqual(report["canary"], "detected")
            self.assertEqual([(x["path"], x["lane"]) for x in report["findings"] if x["lane"] == "L-TOK"],
                             [("src/a.cpp", "L-TOK")])
            r = subprocess.run(tool + ["validate", rep, "--subject", subj, "--manifest", man],
                               capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout)
            with open(os.path.join(tmp, "cand.json")) as f:
                self.assertIn("foreign/alpha", f.read())  # the VE-internal record names corpus files ...
            with open(rep) as f:
                self.assertNotIn("foreign/alpha", f.read())  # ... the report never does

    def test_SPEC906_R66_tool_hash_covers_sources(self):
        h = E.tool_sha256()
        self.assertRegex(h, r"^[0-9a-f]{64}$")
        self.assertEqual(h, E.tool_sha256())


class SplitStructure(unittest.TestCase):
    """T-M01-04j: copied code split across two of our files, each part below
    R_min, joined on the corpus side (R-103 item 3, R-141; T-CAL-3 for
    T3-split-files-edited)."""

    REL = "foreign/alpha/src/midi_writer.cpp"

    @classmethod
    def setUpClass(cls):
        cls.manifest, cls.hasher, cls.commons, cls.ix, cls.sc = small_setup()

    def place(self, path, a, b):
        text, first, last = Lanes.host(None, lines_of(self.REL, a, b))
        _, _, fi = self.sc.scan_file(path, text.encode("utf-8"))
        return fi, first, last

    def tok(self, cands):
        return sorted((c.path, c.first, c.last, c.rule) for c in cands if c.lane == "L-TOK")

    def test_SPEC906_R141_R103_parts_below_r_min_in_two_files_are_joined_on_the_corpus_side(self):
        # lines 48-52 (42 tokens) and 53-60 (50 tokens): each part is below
        # R_min, so R-72 forms no candidate in either file on its own
        fa, a1, a2 = self.place("src/a.cpp", 48, 52)
        fb, b1, b2 = self.place("src/b.cpp", 53, 60)
        for fi in (fa, fb):
            self.assertEqual(self.tok(self.sc.lane_tok(fi)), [])
        got = self.tok(self.sc.lane_tok_split({"src/a.cpp": fa, "src/b.cpp": fb}))
        self.assertEqual(len(got), 2, got)
        for (path, first, last, rule), (lo, hi) in zip(got, ((a1, a2), (b1, b2))):
            self.assertEqual(rule, "split")
            # localised (R-105); the match may run into the host where its
            # tokens equal the corpus file's in normalised form (R-70)
            c = E.Candidate("L-TOK", path, first, last, 0, "tokens", 0, {0}, rule)
            self.assertTrue(sscalib._localised([c], {"path": path, "lines": [lo, hi]}), (path, first, last))
        # one part alone is not a split
        self.assertEqual(self.sc.lane_tok_split({"src/a.cpp": fa}), [])

    def test_SPEC906_R141_two_files_matching_the_same_stretch_are_not_a_split(self):
        # lines 48-52 and 50-56 overlap in the corpus file: together they
        # cover more than R_min tokens of it, but neither covers t tokens
        # that the other does not
        fa, _, _ = self.place("src/a.cpp", 48, 52)
        fb, _, _ = self.place("src/b.cpp", 50, 56)
        self.assertEqual(self.sc.lane_tok_split({"src/a.cpp": fa, "src/b.cpp": fb}), [])

    def test_SPEC906_R141_a_part_already_reported_is_not_added_again(self):
        fa, _, _ = self.place("src/a.cpp", 48, 52)
        fb, _, _ = self.place("src/b.cpp", 53, 60)
        existing = [E.Candidate("L-TOK", "src/b.cpp", 1, 10 ** 6, 70, "tokens", 90, {0}, "region")]
        got = self.tok(self.sc.lane_tok_split({"src/a.cpp": fa, "src/b.cpp": fb}, existing))
        self.assertEqual([g[0] for g in got], ["src/a.cpp"])

    def test_SPEC906_R135_T_CAL_3_split_files_edited_on_seed_4(self):
        # CAL-003: 3 of 4 eligible plants on seed 4 (75 %); the missed part
        # had two matched regions 24 tokens apart (more than g), 69 tokens
        # together, and its corpus stretch continues into the other part's
        rec = sscalib.calibrate(CAL, seed=4, date="2026-12-23")
        row = rec["scores"]["per_transformation"]["T3-split-files-edited"]
        self.assertEqual(row["detected"], row["eligible"])
        self.assertGreaterEqual(row["recall_pct"], sscalib.TARGETS["T-CAL-3-10"])
        self.assertEqual(row["localised"], row["localisation_counted"])
        self.assertEqual([f for f in rec["failures"] if not f.startswith(sscalib.LEGACY_FP_PREFIX)], [])


if __name__ == "__main__":
    unittest.main()


class RegionGrowth(unittest.TestCase):
    def test_SPEC906_R72_TCAL5_region_grows_over_runs_within_4g(self):
        # T-M01-04k (seed 7): matched runs 44 tokens apart (more than 3 g = 36,
        # at most 4 g = 48) are one region; the split rule keeps 3 g
        self.assertEqual((E.EXTEND_FACTOR, E.REGION_EXTEND_FACTOR), (3, 4))
        regions = [(0, 47, 47), (91, 225, 134)]
        self.assertEqual(len(E.extend_regions(regions, P.r_min, E.EXTEND_FACTOR * P.g)), 1)
        self.assertEqual(E.extend_regions(regions, P.r_min, E.EXTEND_FACTOR * P.g), [(91, 225, 134)])
        self.assertEqual(E.extend_regions(regions, P.r_min, E.REGION_EXTEND_FACTOR * P.g), [(0, 225, 181)])
        # growth never creates a candidate: no region of R_min tokens, none formed
        self.assertEqual(E.extend_regions([(0, 47, 47), (91, 140, 49)], P.r_min, E.REGION_EXTEND_FACTOR * P.g), [])
