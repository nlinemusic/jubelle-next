"""Independent graph-based oracle for ensemble waits, SPEC-060 R-23 to R-25."""
from collections import defaultdict
from random import Random
import subprocess
import sys


def reference(events):
    pauses = defaultdict(int)
    holds = defaultdict(int)
    intervals = set()
    for a, b, h, p in events:
        if a == b:
            pauses[b] = max(pauses[b], p)
        else:
            intervals.add((a, b, h, p))

    # Explore connected components by pairwise overlap, without a sweep.
    while intervals:
        group = [intervals.pop()]
        for a, b, _, _ in group:
            neighbors = {w for w in intervals if a < w[1] and w[0] < b}
            group.extend(neighbors)
            intervals -= neighbors
        anchor = max(w[1] for w in group)
        holds[anchor] = max(w[2] for w in group)
        pauses[anchor] = max(pauses[anchor], max(w[3] for w in group))

    result = []
    extra = 0
    for anchor in sorted(pauses):
        if holds[anchor] or pauses[anchor]:
            arrival = anchor + extra
            release = arrival + holds[anchor]
            departure = release + pauses[anchor]
            result.extend([anchor, arrival, release, departure])
            extra = departure - anchor
    return [len(result) // 4, *result]


def cases():
    yield []
    yield [(0, 0, 0, 4), (0, 0, 0, 3)]
    yield [(0, 4, 4, 0), (4, 6, 2, 0)]
    yield [(0, 4, 8, 5), (6, 10, 2, 1), (3, 7, 1, 0),
           (5, 5, 0, 2), (10, 10, 0, 3)]
    rng = Random(602325)
    for _ in range(600):
        events = []
        for _ in range(rng.randrange(1, 48)):
            a = rng.randrange(100)
            b = a + rng.randrange(9) if rng.randrange(3) else a
            events.append((a, b, rng.randrange(15) if b > a else 0, rng.randrange(10)))
        yield events
        yield list(reversed(events)) + events[:1]


def main(probe):
    rows = list(cases())
    data = "".join(f"{len(row)} " + " ".join(str(x) for w in row for x in w)
                   + "\n" for row in rows)
    output = subprocess.run([probe], input=data, text=True, stdout=subprocess.PIPE,
                            timeout=30, check=True).stdout.splitlines()
    for events, line in zip(rows, output, strict=True):
        want = reference(events)
        if list(map(int, line.split())) != want:
            raise AssertionError((events, want, line))
    print(f"{len(rows)} ensemble wait maps passed")


if __name__ == "__main__":
    main(sys.argv[1])
