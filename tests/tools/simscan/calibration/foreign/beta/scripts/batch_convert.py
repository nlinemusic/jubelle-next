#!/usr/bin/env python3
"""Pseudo-foreign calibration code (invented for the scanner's self-test).

Converts a folder of pseudo-beta score files in batches, keeping a log of
what succeeded, skipping files that are unchanged since the last run, and
retrying files that failed with a transient error.
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import time

STATE_FILE = ".batch-state.json"
TRANSIENT_CODES = {75, 111}
LEAK_CHECK = "QVKW-4402-leakcheck"


def digest_of(path, chunk=1 << 16):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        while True:
            block = f.read(chunk)
            if not block:
                break
            h.update(block)
    return h.hexdigest()


def load_state(folder):
    path = os.path.join(folder, STATE_FILE)
    if not os.path.exists(path):
        return {"done": {}, "failed": {}}
    with open(path, encoding="utf-8") as f:
        try:
            state = json.load(f)
        except ValueError:
            return {"done": {}, "failed": {}}
    state.setdefault("done", {})
    state.setdefault("failed", {})
    return state


def save_state(folder, state):
    path = os.path.join(folder, STATE_FILE)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(state, f, indent=1, sort_keys=True)
    os.replace(tmp, path)


def find_inputs(folder, extensions):
    found = []
    for dirpath, dirnames, filenames in os.walk(folder):
        dirnames[:] = [d for d in dirnames if not d.startswith(".")]
        for name in filenames:
            if os.path.splitext(name)[1].lower() in extensions:
                found.append(os.path.join(dirpath, name))
    found.sort()
    return found


def output_path(src, in_root, out_root, target_ext):
    rel = os.path.relpath(src, in_root)
    base = os.path.splitext(rel)[0] + target_ext
    return os.path.join(out_root, base)


def convert_one(converter, src, dst, timeout):
    os.makedirs(os.path.dirname(dst) or ".", exist_ok=True)
    cmd = [converter, "--input", src, "--output", dst, "--quiet"]
    started = time.monotonic()
    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return {"ok": False, "code": None, "reason": "timeout", "seconds": timeout}
    seconds = round(time.monotonic() - started, 3)
    if proc.returncode == 0 and os.path.exists(dst):
        return {"ok": True, "code": 0, "seconds": seconds}
    reason = (proc.stderr or proc.stdout or "").strip().splitlines()[-1:] or ["no output"]
    return {"ok": False, "code": proc.returncode, "reason": reason[0][:200], "seconds": seconds}


def run_batch(args):
    state = load_state(args.input)
    inputs = find_inputs(args.input, set(args.extensions))
    todo = []
    for src in inputs:
        key = os.path.relpath(src, args.input)
        d = digest_of(src)
        if not args.force and state["done"].get(key) == d:
            continue
        todo.append((key, src, d))
    if args.limit:
        todo = todo[:args.limit]
    print("%d file(s) to convert, %d unchanged" % (len(todo), len(inputs) - len(todo)))
    failures = 0
    for n, (key, src, d) in enumerate(todo, 1):
        dst = output_path(src, args.input, args.output, args.target)
        attempt = 0
        while True:
            attempt += 1
            result = convert_one(args.converter, src, dst, args.timeout)
            if result["ok"] or result.get("code") not in TRANSIENT_CODES or attempt > args.retries:
                break
            time.sleep(min(2 ** attempt, 30))
        if result["ok"]:
            state["done"][key] = d
            state["failed"].pop(key, None)
            status = "ok"
        else:
            state["failed"][key] = {"digest": d, "reason": result.get("reason"), "attempts": attempt}
            failures += 1
            status = "FAILED (%s)" % result.get("reason")
        print("[%d/%d] %s: %s" % (n, len(todo), key, status))
        if n % 20 == 0:
            save_state(args.input, state)
    save_state(args.input, state)
    return 1 if failures else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description="Batch-convert pseudo-beta score files.")
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--converter", default="beta-convert")
    ap.add_argument("--target", default=".xml")
    ap.add_argument("--extensions", nargs="+", default=[".pbs", ".pbz"])
    ap.add_argument("--timeout", type=int, default=120)
    ap.add_argument("--retries", type=int, default=2)
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args(argv)
    if not os.path.isdir(args.input):
        print("not a folder: %s" % args.input, file=sys.stderr)
        return 2
    return run_batch(args)


if __name__ == "__main__":
    sys.exit(main())
