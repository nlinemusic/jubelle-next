#!/usr/bin/env python3
"""Jubelle Next similarity scanner (SPEC-906 sections 5.9 to 5.16; our own
scanner, owner decision OD-902). Python 3 standard library only; runs
offline.

  simscan.py calibrate --dir CAL_DIR [--seed N] [--version CAL-nnn] [--spec-vocab DIR] --out FILE
      Builds the synthetic subject from the invented calibration corpus,
      scans it and writes the calibration record (R-102 to R-110). Exit 0
      only when every target is met.

  simscan.py index --manifest FILE --root DIR --out INDEX [--commons DIR:CATEGORY ...]
                   [--spec-vocab DIR] [--filter-version CF-nnn]
      Inside the verification environment only (R-59): indexes the corpus
      and records per-item fingerprint counts and digests (R-127) in
      INDEX.digests.json. A category b directory with a SOURCES.json is
      loaded entry by entry with its standard and section (R-76 (b)); a
      filter with an R-76 (c) entry of t or more tokens is refused (R-143).

  simscan.py scan --index INDEX --subject DIR|ARCHIVE --commit HEX --run-id S-YYYYMMDD-nnn
                  --gate GATE --manifest FILE --calibration FILE --canary-pool DIR
                  [--canary-seed N] [--self-recall-seed N] [--triage FILE]
                  [--previous-report FILE] [--accept-skips FILE]
                  --candidates OUT --report OUT
      Runs every lane (procedure 7.3), writes the VE-internal candidates
      record and, only if it passes the validator (R-80), the report.

  simscan.py validate REPORT --subject DIR|ARCHIVE --manifest FILE
      Checks a report against Appendix B and the subject snapshot (R-80).

Exit codes: 0 success; 1 calibration targets missed; 2 usage or input
error; 3 the report failed validation and was not written.
"""
import argparse
import datetime
import hashlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import ssengine as E  # noqa: E402
import ssreport  # noqa: E402
import ssrun  # noqa: E402
import sscalib  # noqa: E402


def _load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def _write(path, text):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def cmd_calibrate(a):
    params = E.Params.from_dict(_load(a.params)) if a.params else E.Params()
    rec = sscalib.calibrate(a.dir, seed=a.seed, params=params, version=a.version, spec_vocab_dir=a.spec_vocab)
    _write(a.out, E.dumps(rec))
    print(f"calibration {rec['version']}: {rec['result']}")
    for f in rec["failures"]:
        print(f"  {f}")
    return 0 if rec["result"] == "pass" else 1


def _commons_for(a, params, hasher):
    commons = E.builtin_commons(params, hasher, a.filter_version)
    for spec in a.commons or []:
        path, _, cat = spec.rpartition(":")
        commons.add_tree(path, cat, params, hasher, f"{os.path.basename(path.rstrip('/'))}/")
    if a.spec_vocab:
        commons.add_vocabulary_from_text(a.spec_vocab, "d")
    return commons


def cmd_index(a):
    params = E.Params.from_dict(_load(a.params)) if a.params else E.Params()
    hasher = E.Hasher(params.hash_seed)
    commons = _commons_for(a, params, hasher)
    problems = commons.r143_problems()
    if problems:  # R-143: a filter version with an entry at or above t is not used
        for p in problems:
            print(p, file=sys.stderr)
        return 2
    ix = E.build_index(_load(a.manifest), a.root, params, hasher, commons)
    ix.commons = commons
    ix.save(a.out)
    digests = {"filter_version": commons.version, "filter_digest": commons.digest(),
               "parameters": params.as_dict(), "items": ix.item_digests()}
    _write(a.out + ".digests.json", E.dumps(digests))
    print(f"indexed {len(ix.files)} corpus file(s) in {len(ix.items)} item(s)")
    return 0


def cmd_scan(a):
    ix = E.Index.load(a.index)
    commons = ix.commons
    hasher = E.Hasher(ix.params.hash_seed)
    manifest = _load(a.manifest)
    recorded = _load(a.index + ".digests.json")["items"]
    subject = ssrun.Subject.from_path(a.subject)
    calibration = _load(a.calibration) if a.calibration else None
    accepted = _load(a.accept_skips) if a.accept_skips else []
    rr = ssrun.run_scan(ix, hasher, commons, subject, recorded, canary_pool=a.canary_pool,
                        canary_seed=a.canary_seed, self_recall_seed=a.self_recall_seed, calibration=calibration,
                        accepted_skips=accepted)
    _write(a.candidates, E.dumps({"run_id": a.run_id, "errors": rr.errors,
                                  "candidates": ssrun.candidates_record(rr, ix)}))
    previous = None
    if a.previous_report:
        with open(a.previous_report, "rb") as f:
            previous = hashlib.sha256(f.read()).hexdigest()
    with open(a.manifest, "rb") as f:
        manifest_sha = hashlib.sha256(f.read()).hexdigest()
    report = ssreport.build_report(rr, ix, subject, run_id=a.run_id, gate=a.gate, commit=a.commit,
                                   corpus_version=manifest.get("corpus_version", "CV-000"),
                                   manifest_sha256=manifest_sha, triage=_load(a.triage) if a.triage else None,
                                   previous_report_sha256=previous)
    text = ssreport.dumps(report)
    errs = ssreport.validate_text(text, subject.line_counts(), manifest.get("projects", []),
                                  expected=ssreport.expected_values(subject, ix.params, manifest_sha, ix.filter_version))
    if errs:
        print("the report failed validation and was not written (SPEC-906-R-80):", file=sys.stderr)
        for e in errs[:20]:
            print(f"  {e}", file=sys.stderr)
        return 3
    _write(a.report, text)
    print(f"{a.run_id}: {report['status']}; canary {report['canary']} (seed {a.canary_seed}); index {report['index_check']}; "
          f"self-recall {report['self_recall']['found']}/{report['self_recall']['sampled']}")
    for e in rr.errors:
        print(f"  run error: {e}")
    print(ssreport.LIMITS)
    return 0


def cmd_validate(a):
    subject = ssrun.Subject.from_path(a.subject)
    manifest = _load(a.manifest)
    with open(a.report, encoding="utf-8") as f:
        errs = ssreport.validate_text(f.read(), subject.line_counts(), manifest.get("projects", []),
                                      expected=ssreport.expected_values(subject))
    for e in errs:
        print(e)
    print("valid" if not errs else f"{len(errs)} problem(s)")
    return 0 if not errs else 3


def main(argv=None):
    ap = argparse.ArgumentParser(description="Jubelle Next similarity scanner (SPEC-906).")
    sub = ap.add_subparsers(dest="cmd", required=True)

    c = sub.add_parser("calibrate")
    c.add_argument("--dir", required=True)
    c.add_argument("--seed", type=int, default=1)
    c.add_argument("--version", default="CAL-001")
    c.add_argument("--params")
    c.add_argument("--spec-vocab")
    c.add_argument("--out", required=True)

    i = sub.add_parser("index")
    i.add_argument("--manifest", required=True)
    i.add_argument("--root", required=True)
    i.add_argument("--out", required=True)
    i.add_argument("--commons", action="append", help="DIR:CATEGORY (a to e), repeatable")
    i.add_argument("--spec-vocab")
    i.add_argument("--filter-version", default=E.FILTER_VERSION)
    i.add_argument("--params")

    s = sub.add_parser("scan")
    s.add_argument("--index", required=True)
    s.add_argument("--subject", required=True)
    s.add_argument("--commit", required=True)
    s.add_argument("--run-id", required=True)
    s.add_argument("--gate", required=True)
    s.add_argument("--manifest", required=True)
    s.add_argument("--calibration")
    s.add_argument("--canary-pool", required=True)
    s.add_argument("--canary-seed", type=int, default=int(datetime.datetime.now(datetime.timezone.utc).timestamp()))
    s.add_argument("--self-recall-seed", type=int, default=0)
    s.add_argument("--triage")
    s.add_argument("--previous-report")
    s.add_argument("--accept-skips")
    s.add_argument("--candidates", required=True)
    s.add_argument("--report", required=True)

    v = sub.add_parser("validate")
    v.add_argument("report")
    v.add_argument("--subject", required=True)
    v.add_argument("--manifest", required=True)

    a = ap.parse_args(argv)
    try:
        return {"calibrate": cmd_calibrate, "index": cmd_index, "scan": cmd_scan, "validate": cmd_validate}[a.cmd](a)
    except (OSError, ValueError, KeyError) as e:
        print(f"simscan: {type(e).__name__}: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
