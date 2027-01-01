"""Compare the C++ adapter to exact fractions, including the binary64 bit pattern."""
from fractions import Fraction
from pathlib import Path
from random import Random
import struct
import subprocess
import sys

from timing_reference import UNITS, at, sample

LIMIT = 1 << 63
RATES = (44100, 48000, 88200, 96000, 176400, 192000)


def vectors():
    for rate in RATES + (1, 47999, 0, 2**32-1):
        half = UNITS // (2*rate) if rate else 0
        for t in (-LIMIT, -LIMIT+1, -UNITS, -half-1, -half, -half+1, -1,
                  0, 1, half-1, half, half+1, UNITS, LIMIT-2, LIMIT-1):
            yield t, rate, 1, 12, 120, 1, 1, 4
    for d, bpm, beat in ((-1, 120, 1), (1, 0, 1), (1, 120, 0), (0, 120, 1)):
        yield 0, 48000, d, 1, bpm, 1, beat, 4
    # Exact half tick, and positive durations crossing the signed limit.
    yield 0, 48000, 1, UNITS*8, 60, 1, 1, 4
    for offset in (-1, 0, 1):
        yield -LIMIT, 48000, LIMIT//2+offset, UNITS, 60, 1, 1, 4
    rng = Random(6019)
    for i in range(12000):
        t = rng.randrange(-LIMIT, LIMIT)
        rate = rng.choice(RATES)
        if i % 3 == 0:
            yield t, rate, rng.randrange(1000), 192, rng.randrange(30, 301), 1, 1, 4
        else:
            terms = [rng.randrange(1, LIMIT) for _ in range(6)]
            if i % 3 == 1:
                terms[1] = 1
            yield t, rate, *terms


def expected(row):
    start, rate, a, b, c, d, e, f = row
    frame = sample(start, rate) if rate else None
    if frame is None or not -LIMIT <= frame < LIMIT:
        frame = "invalid"
    bits = struct.unpack(">Q", struct.pack(">d", float(Fraction(start, UNITS))))[0]
    try:
        end = at(start, Fraction(a, b), Fraction(c, d), Fraction(e, f))
    except ValueError:
        end = "invalid"
    except OverflowError:
        end = "overflow"
    return f"{frame} {bits} {end}"


def main():
    cases = list(vectors())
    payload = "".join(" ".join(map(str, row)) + "\n" for row in cases)
    result = subprocess.run([Path(sys.argv[1]).resolve()], input=payload, text=True,
                            stdout=subprocess.PIPE, check=True)
    for row, actual in zip(cases, result.stdout.splitlines(), strict=True):
        want = expected(row)
        if actual != want:
            raise AssertionError((row, want, actual))
    print(f"{len(cases)} clock vectors passed")


if __name__ == "__main__":
    main()
