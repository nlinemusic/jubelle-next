"""Compare written tempo changes with the independent Fraction reference."""
from decimal import Decimal, ROUND_HALF_UP, localcontext
import random
import subprocess
import sys
from fractions import Fraction as Q

from timing_reference import GRID, at, visit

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


def fractional(row):
    # SPEC-060-R-20, SPEC-002-R-118: compare quantized non-integral powers.
    start, length, begin, end, a, b, denominator, _, power, divisor = row
    if power <= 0:
        return "invalid"
    units = []
    with localcontext() as ctx:
        ctx.prec = 70
        exponent = Decimal(power) / divisor
        for left in range(begin - begin % 3, end, 3):
            right = min(left + 3, length)
            u = Decimal(left + right) / (2 * length)
            bpm = (a + (b - a) * u**exponent) / denominator
            speed = int((bpm * GRID).to_integral_value(rounding=ROUND_HALF_UP))
            units.append(str(speed))
            span = Q(min(right, end) - max(begin, left), 192)
            start = at(start, span, Q(speed, GRID))
    return " ".join([*units, str(start)])


def main(probe):
    rows = list(cases())
    answers = [expected(*row) for row in rows]
    # An exact integer power beyond the prototype's rational range must fail.
    rows.append((0, 192, 0, 3, 120, 60, 1, 3, 100))
    answers.append("overflow")
    rows = [(*row, 1) for row in rows]
    rng = random.Random(6020)
    for power, divisor in [(1, 2), (1, 3), (2, 3), (3, 2), (13, 7), (17, 4),
                           (101, 100), (1, 1000), (1001, 2), (-1, 2)]:
        for _ in range(12):
            length = rng.randint(3, 384)
            begin = rng.randrange(length)
            row = (-123, length, begin, rng.randint(begin + 1, length),
                   rng.randint(40, 200), rng.randint(40, 200), 1, 3, power, divisor)
            rows.append(row)
            answers.append(fractional(row))
    data = "".join(" ".join(map(str, row)) + "\n" for row in rows)
    output = subprocess.run([probe], input=data, text=True, capture_output=True,
                            timeout=30, check=True).stdout.splitlines()
    for row, want, got in zip(rows, answers, output, strict=True):
        if want != got:
            raise AssertionError(f"{row}: expected {want}, got {got}")
    print(f"{len(rows)} ramp vectors passed")


if __name__ == "__main__":
    main(sys.argv[1])
