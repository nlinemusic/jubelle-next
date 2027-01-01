"""Independent exact timing reference for SPEC-060 v0.2, R-17 through R-20."""
from fractions import Fraction as Q

UNITS = 705_600_000
GRID = 1 << 20
STEP = Q(1, 64)


def exact(value):
    if type(value) not in (int, Q):
        raise TypeError("use integer or rational inputs")
    return Q(value)


def rounded(value):
    return (value + Q(1, 2)) // 1


def time64(value):
    if type(value) is not int or not -(1 << 63) <= value < (1 << 63):
        raise OverflowError("invalid plan time")
    return value


def sample(time, rate):
    if type(rate) is not int or rate <= 0:
        raise ValueError("invalid sample rate")
    return rounded(Q(time64(time) * rate, UNITS))


def at(start, distance, bpm, beat=Q(1, 4)):
    """Measure from the segment origin. Distance and beat are in whole notes."""
    distance, bpm, beat = map(exact, (distance, bpm, beat))
    if distance < 0 or bpm <= 0 or beat <= 0:
        raise ValueError("invalid segment")
    return time64(time64(start) + rounded(distance * 60 * UNITS / (bpm * beat)))


def ramp(length, initial, target, curve="linear", exponent=1):
    """Yield written start, end, and quarter BPM. Only integral powers supported."""
    length, initial, target = map(exact, (length, initial, target))
    if min(length, initial, target) <= 0:
        raise ValueError("positive span and tempi required")
    if type(exponent) is not int or exponent <= 0:
        raise ValueError("expected a positive integer power")
    left = Q(0)
    while left < length:
        right = min(left + STEP, length)
        u = (left + right) / (2 * length)
        if curve == "linear":
            weight = u
        elif curve == "ease-in":
            weight = u*u
        elif curve == "ease-out":
            weight = 1 - (1-u)**2
        elif curve == "power":
            weight = u**exponent
        else:
            raise ValueError("unknown curve")
        yield left, right, Q(rounded((initial + (target-initial)*weight)*GRID), GRID)
        left = right


def visit(start, length, initial, target, enter, leave, **options):
    """Clip after sampling the written curve so a jump never restarts a ramp."""
    enter, leave = exact(enter), exact(leave)
    if not 0 <= enter <= leave <= exact(length):
        raise ValueError("invalid visit")
    time = time64(start)
    for a, b, speed in ramp(length, initial, target, **options):
        if a >= leave:
            break
        span = min(b, leave) - max(a, enter)
        if span > 0:
            time = at(time, span, speed)
    return time


def check_frames(expected, actual):
    """Compare full ordered (event ID, frame) sequences, including simultaneous attacks."""
    from itertools import zip_longest
    for index, (want, got) in enumerate(zip_longest(expected, actual)):
        if want != got:
            raise AssertionError(f"event {index}: expected {want!r}, got {got!r}")
