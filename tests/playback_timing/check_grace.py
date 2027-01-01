"""SPEC-060-R-34/35. Compare complete groups to exact rational arithmetic."""
from fractions import Fraction as Q
from itertools import accumulate
from random import Random
import subprocess
import sys

from timing_reference import UNITS, rounded


def reference(duration, speed, placement, flags, gap, stored, values):
    if placement == 0:
        placement = 3 if flags & 2 else (1 if flags & 1 else 2)
    whole = Q(24000 * UNITS, speed)
    weights = values
    if stored >= 0:
        desired = stored
    elif placement == 2:
        desired = rounded(whole * sum(values))
    else:
        weights = [Q(1)] * len(values)
        desired = len(values) * max(40 * UNITS // 1000,
                                    min(90 * UNITS // 1000, rounded(whole / 32)))
    caps = {1: gap // 2 if gap >= 0 else desired,
            2: duration * 2 // 3 if flags & 4 else duration // 2,
            3: duration // 2}
    total = min(desired, caps[placement])
    lengths = [int(total * w / sum(weights)) for w in weights]
    lengths[-1] += total - sum(lengths)
    if min(lengths) <= 0:
        return "invalid"
    first = {1: -total, 2: 0, 3: duration - total}[placement]
    result = [total if placement == 2 else 0,
              first if placement == 1 and gap >= 0 else "-",
              first if placement == 3 else "-"]
    for start, length in zip(accumulate(lengths[:-1], initial=first), lengths, strict=True):
        result.extend((start, length))
    return " ".join(map(str, result))


def main(probe):
    rng = Random(603435)
    rows = []
    answers = []
    for i in range(4096):
        values = [Q(rng.randint(1, 4), rng.choice((16, 24, 32, 48, 56, 64, 120, 168)))
                  for _ in range(rng.randint(1, 8))]
        args = (rng.choice((1, 31, 1123, UNITS // 2, UNITS * 3)),
                rng.choice((3000, 8333, 8334, 18750, 18751, rng.randint(2000, 40000))),
                i % 4, (i // 4) % 8, rng.choice((-1, 0, 41, UNITS)),
                rng.choice((-1, -1, 23, UNITS // 3)))
        rows.append(" ".join(map(str, (*args, len(values), *(
            x for w in values for x in (w.numerator, w.denominator))))))
        answers.append(reference(*args, values))
    actual = subprocess.run([probe], input="\n".join(rows) + "\n", text=True,
                            stdout=subprocess.PIPE, timeout=30, check=True).stdout.splitlines()
    for row, expected, got in zip(rows, answers, actual, strict=True):
        if expected != got:
            raise AssertionError((row, expected, got))
    print(f"{len(rows)} exact grace comparisons passed ({answers.count('invalid')} too short)")


if __name__ == "__main__":
    main(sys.argv[1])
