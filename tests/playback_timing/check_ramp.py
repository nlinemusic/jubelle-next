"""Compare written tempo changes with the independent Fraction reference."""
import random
import subprocess
import sys
from fractions import Fraction as Q

from timing_reference import GRID, visit

SHAPES = ("linear", "ease-in", "ease-out", "power")


def cases():
    for shape in range(4):
        for a, b in [(120, 60), (60, 120), (97, 97)]:
            for length, begin, end in [(192, 0, 192), (193, 1, 193), (194, 193, 194),
                                       (192, 71, 161), (2, 0, 1), (5, 2, 2)]:
                yield (0, length, begin, end, a, b, 1, shape, 3)
    # Exactly halfway between grid points, and immediately below and above.
    for offset in (-1, 0, 1):
        denominator = 4 * GRID
        speed = 80 * denominator + 2 + offset
        yield (-100, 3, 0, 3, speed, speed, denominator, 0, 1)
    yield (0, 3, 0, 3, 2**63 - 1, 2**63 - 1, 2**58 + 1, 0, 1)
    yield (2**63 - 1, 192, 0, 1, 60, 120, 1, 0, 1)
    for length, begin, end, speed, shape, power in [
            (0, 0, 0, 90, 0, 1), (8, -1, 2, 90, 1, 1), (8, 4, 3, 90, 2, 1),
            (8, 0, 9, 90, 3, 1), (8, 0, 8, 0, 0, 1), (8, 0, 8, 90, 4, 1),
            (8, 0, 8, 90, 3, 0)]:
        yield (0, length, begin, end, speed, 80, 1, shape, power)
    rng = random.Random(601920)
    for _ in range(500):
        length = rng.randint(1, 768)
        begin = rng.randrange(length)
        yield (rng.randint(-10**10, 10**10), length, begin, rng.randint(begin, length),
               rng.randint(30, 250), rng.randint(30, 250), rng.randint(1, 3),
               rng.randrange(4), rng.randint(1, 4))


def expected(start, length, begin, end, a, b, denominator, shape, power):
    try:
        return str(visit(start, Q(length, 192), Q(a, denominator), Q(b, denominator),
                         Q(begin, 192), Q(end, 192), curve=SHAPES[shape], exponent=power))
    except (ValueError, IndexError):
        return "invalid"
    except OverflowError:
        return "overflow"


def main(probe):
    rows = list(cases())
    answers = [expected(*row) for row in rows]
    # An exact integer power beyond the prototype's rational range must fail.
    rows.append((0, 192, 0, 3, 120, 60, 1, 3, 100))
    answers.append("overflow")
    data = "".join(" ".join(map(str, row)) + "\n" for row in rows)
    output = subprocess.run([probe], input=data, text=True, capture_output=True,
                            timeout=30, check=True).stdout.splitlines()
    for row, want, got in zip(rows, answers, output, strict=True):
        if want != got:
            raise AssertionError(f"{row}: expected {want}, got {got}")
    print(f"{len(rows)} ramp vectors passed")


if __name__ == "__main__":
    main(sys.argv[1])
