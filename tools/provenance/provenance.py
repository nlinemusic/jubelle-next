#!/usr/bin/env python3
"""Jubelle Next provenance tool (SPEC-906 sections 5.1 to 5.8).

Usage:
  provenance.py check [--tier pr|nightly|milestone|release] [--only PV-nn,...]
                      [--results FILE] [--sbom FILE] [--shipped-dir DIR] [--root DIR]
  provenance.py notices (--write | --check)     THIRD_PARTY_NOTICES.md (R-39)
  provenance.py report (--write | --check)      provenance/REPORT.md, committed part (R-19)
  provenance.py format [--write] [FILE ...]     canonical layout of provenance JSON (R-15)
  provenance.py record-commit COMMIT            append COMMIT to the history entries (R-25)

'check' exits 0 only when no check is 'failed' or 'error' (SPEC-906-R-49).
Python 3 standard library only.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import pv_checks  # noqa: E402
import pv_generate  # noqa: E402
import pv_repo as R  # noqa: E402

DEFAULT_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def cmd_check(args):
    only = set(args.only.split(",")) if args.only else None
    ctx, results = pv_checks.run_checks(args.root, args.tier, only=only, sbom=args.sbom,
                                        shipped_dir=args.shipped_dir)
    state = "pre-baseline" if ctx.pre_baseline else f"baseline {ctx.baseline()}"
    print(f"Provenance checks, tier {args.tier.upper()}, {state}")
    bad = 0
    for r in results:
        title = pv_checks.CHECKS[r.check][0]
        line = f"{r.check} {title}: {r.status} ({r.cases} item(s), {r.duration:.2f} s)"
        if r.reason:
            line += f": {r.reason}"
        print(line)
        groups = {}
        for f in r.findings:
            if f.severity == "pending":
                groups.setdefault((f.rule, f.message, f.fix), []).append(f.path)
            else:
                print(f"  [{f.severity}] {f.text()}")
        for (rule, message, fix), paths in groups.items():
            print(f"  [pending] {r.check} {rule}: {len(paths)} file(s) {message} Fix: {fix}")
            print("            " + ", ".join(paths))
        for part in r.not_run_parts:
            print(f"  [not run] {part}")
        if r.status in ("failed", "error"):
            bad += 1
    counts = {}
    for r in results:
        counts[r.status] = counts.get(r.status, 0) + 1
    print("Summary: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
    if args.results:
        with open(args.results, "w", encoding="utf-8") as f:
            json.dump(pv_checks.result_records(ctx, results), f, indent=2, ensure_ascii=False)
            f.write("\n")
    return 1 if bad else 0


def _write_or_check(repo, path, text, write):
    current = repo.read_bytes(path) if repo.exists(path) else None
    if write:
        with open(os.path.join(repo.root, path), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print(f"wrote {path}")
        return 0
    if current != text.encode("utf-8"):
        print(f"{path} differs from a fresh generation; run with --write")
        return 1
    print(f"{path} is current")
    return 0


def cmd_notices(args):
    repo = R.Repo(args.root)
    return _write_or_check(repo, R.NOTICES_MD, pv_generate.notices_text(repo), args.write)


def cmd_report(args):
    repo = R.Repo(args.root)
    return _write_or_check(repo, R.REPORT_MD, pv_generate.report_text(repo), args.write)


def cmd_format(args):
    repo = R.Repo(args.root)
    paths = args.files or [p for p, _ in pv_checks.provenance_json_files(repo)]
    bad = 0
    for p in paths:
        rel = os.path.relpath(os.path.abspath(p), repo.root).replace(os.sep, "/") if os.path.isabs(p) else p
        if pv_generate.format_file(repo, rel, args.write):
            print(("formatted " if args.write else "not canonical: ") + rel)
            bad += 0 if args.write else 1
    return 1 if bad else 0


def cmd_record_commit(args):
    repo = R.Repo(args.root)
    updated, missing = pv_generate.record_commit(repo, args.commit)
    for unit, sid in updated:
        print(f"recorded in {unit} for session {sid}")
    for unit, sid in missing:
        print(f"{unit} has no history entry for session {sid}: add one (role, env, dates, ai_involvement)")
    return 1 if missing else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description="Jubelle Next provenance tool (SPEC-906)")
    ap.add_argument("--root", default=DEFAULT_ROOT, help="repository root")
    sub = ap.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("check")
    c.add_argument("--tier", default="pr", choices=pv_checks.TIERS)
    c.add_argument("--only")
    c.add_argument("--results")
    c.add_argument("--sbom")
    c.add_argument("--shipped-dir")
    for name in ("notices", "report"):
        p = sub.add_parser(name)
        g = p.add_mutually_exclusive_group(required=True)
        g.add_argument("--write", action="store_true")
        g.add_argument("--check", action="store_true")
    f = sub.add_parser("format")
    f.add_argument("--write", action="store_true")
    f.add_argument("files", nargs="*")
    r = sub.add_parser("record-commit")
    r.add_argument("commit")
    args = ap.parse_args(argv)
    return {"check": cmd_check, "notices": cmd_notices, "report": cmd_report, "format": cmd_format,
            "record-commit": cmd_record_commit}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
