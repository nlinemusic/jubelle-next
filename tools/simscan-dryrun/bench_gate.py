"""T-SCAN-1 synthetic subject only. Run each size in its own Linux process."""
import hashlib
import json
from pathlib import Path
import random
import resource
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/simscan"))
import sscalib
import ssengine as E
import ssrun


def measure(lines):
    if lines not in (10000, 100000, 1000000):
        raise ValueError("unsupported benchmark size")
    cal = str(ROOT / "tests/tools/simscan/calibration")
    rng = random.Random(906)
    files = {}
    for i in range(lines // 1000):
        rows = [f"unsigned table{i}[] = {{"]
        rows.extend(f"  {rng.getrandbits(32)}u," for _ in range(998))
        files[f"table{i}.cpp"] = ("\n".join(rows) + "\n};\n").encode()
    digest = hashlib.sha256()
    for path in sorted(files):
        digest.update(path.encode() + b"\0" + hashlib.sha256(files[path]).digest())
    subject = ssrun.Subject(files, digest.hexdigest())
    start = time.perf_counter()
    manifest, hasher, commons, ix = sscalib.setup(cal, E.Params())
    pool = str(Path(cal) / manifest["canary_pool"])
    run = ssrun.run_scan(ix, hasher, commons, subject, ix.item_digests(), pool, 906,
                         check_calibration=False)
    split, parts = sscalib.split_canary(ix, hasher, commons, subject, pool, 906)
    output = [ssrun.candidates_record(run, ix), run.coverage, run.canary, split, parts,
              run.index_check, run.self_recall, run.errors]
    if run.errors or split != "detected":
        raise RuntimeError((run.errors, split))
    print(json.dumps(dict(lines=lines, seconds=round(time.perf_counter() - start, 3),
                          peak_kib=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
                          candidates=len(output[0]), tool=E.tool_sha256(),
                          output=hashlib.sha256(json.dumps(output, sort_keys=True).encode()).hexdigest())))


if __name__ == "__main__":
    measure(int(sys.argv[1]))
