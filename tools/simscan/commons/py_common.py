# CF-002 boilerplate, R-76 (c): Python idioms
import collections
import hashlib
import json
import logging
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from dataclasses import dataclass, field
from pathlib import Path

log = logging.getLogger(__name__)


# P01 read a text file, whole and lines
def p01(path):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    with open(path, encoding="utf-8") as f:
        lines = [line.rstrip("\n") for line in f]
    return text, lines


# P02 write a text file
def p02(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


# P03 read and write bytes
def p03(path, data):
    with open(path, "wb") as f:
        f.write(data)
    with open(path, "rb") as f:
        return f.read()


# P04 pathlib read, write and glob
def p04(root):
    base = Path(root)
    for p in sorted(base.glob("**/*.py")):
        p.read_text(encoding="utf-8")
    out = base / "out.txt"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("", encoding="utf-8")
    return out.exists()


# P05 walk a directory tree
def p05(root):
    found = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(d for d in dirnames if not d.startswith("."))
        for name in sorted(filenames):
            found.append(os.path.relpath(os.path.join(dirpath, name), root))
    return found


# P06 hash a file in chunks
def p06(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


# P07 dictionary get, setdefault and counting
def p07(items):
    counts = {}
    groups = {}
    for x in items:
        counts[x] = counts.get(x, 0) + 1
        groups.setdefault(x % 10, []).append(x)
    return counts, groups


# P08 defaultdict and Counter
def p08(items):
    groups = collections.defaultdict(list)
    for x in items:
        groups[x % 10].append(x)
    counts = collections.Counter(items)
    return groups, counts.most_common(3)


# P09 comprehensions for list, dict and set
def p09(items):
    squares = [x * x for x in items if x > 0]
    index = {x: i for i, x in enumerate(items)}
    unique = {x for x in items}
    return squares, index, unique


# P10 sorted with a key and reverse
def p10(items):
    by_name = sorted(items, key=lambda x: x["name"])
    by_two = sorted(items, key=lambda x: (x["rank"], x["name"]), reverse=True)
    items.sort(key=lambda x: x["rank"])
    return by_name, by_two


# P11 enumerate and zip loops
def p11(a, b):
    total = 0
    for i, x in enumerate(a):
        total += i * x
    for x, y in zip(a, b):
        total += x * y
    return total


# P12 any, all, min, max and sum
def p12(items):
    if not items:
        return None
    return any(x < 0 for x in items), all(x >= 0 for x in items), min(items), max(items), sum(items)


# P13 linear search with next and a default
def p13(items, value):
    return next((i for i, x in enumerate(items) if x == value), -1)


# P14 deduplicate keeping order
def p14(items):
    seen = set()
    out = []
    for x in items:
        if x not in seen:
            seen.add(x)
            out.append(x)
    return out


# P15 chunk a list into fixed sizes
def p15(items, size):
    return [items[i:i + size] for i in range(0, len(items), size)]


# P16 flatten a list of lists
def p16(nested):
    return [x for sub in nested for x in sub]


# P17 string split, strip and join
def p17(text):
    parts = [p.strip() for p in text.split(",") if p.strip()]
    return ", ".join(parts)


# P18 regular expression compile and match
PATTERN = re.compile(r"^(\w+)=(.*)$")


def p18(lines):
    out = {}
    for line in lines:
        m = PATTERN.match(line)
        if m:
            out[m.group(1)] = m.group(2)
    return out


# P19 load and dump JSON
def p19(path, data):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2)
    with open(path, encoding="utf-8") as f:
        return json.load(f)


# P20 run a command and capture output
def p20(args, cwd=None):
    result = subprocess.run(args, cwd=cwd, capture_output=True, text=True, check=False)
    if result.returncode != 0:
        print(result.stderr, file=sys.stderr)
    return result.returncode, result.stdout


# P21 temporary directory and cleanup
def p21():
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "a.txt")
        p02(path, "")
        return os.path.exists(path)


# P22 copy, move and remove files
def p22(src, dst):
    os.makedirs(os.path.dirname(dst) or ".", exist_ok=True)
    shutil.copyfile(src, dst)
    if os.path.exists(dst):
        os.remove(dst)
    shutil.rmtree(dst + ".d", ignore_errors=True)


# P23 try, except, else and finally
def p23(path):
    try:
        f = open(path, encoding="utf-8")
    except OSError as e:
        log.warning("cannot open %s: %s", path, e)
        return None
    else:
        with f:
            return f.read()
    finally:
        pass


# P24 custom exception class
class Error(Exception):
    pass


# P25 dataclass with defaults
@dataclass
class Item:
    name: str
    value: int = 0
    tags: list = field(default_factory=list)


# P26 class with properties
class Box:
    def __init__(self, value=0):
        self._value = value

    @property
    def value(self):
        return self._value

    @value.setter
    def value(self, v):
        self._value = v

    def __len__(self):
        return 1

    def __iter__(self):
        return iter([self._value])

    def __hash__(self):
        return hash(self._value)


# P27 context manager class
class Timer:
    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        return False


# P28 generator function
def p28(items):
    for x in items:
        if x is not None:
            yield x


# P29 logging set-up
def p29(verbose):
    logging.basicConfig(level=logging.DEBUG if verbose else logging.INFO,
                        format="%(levelname)s %(message)s")


# P30 environment variable with default
def p30():
    return os.environ.get("HOME", ""), os.getenv("PATH", "")


# P31 unittest case with set-up and assertions
class Tests(unittest.TestCase):
    def setUp(self):
        self.items = [3, 1, 2]

    def test_sorted(self):
        self.assertEqual(sorted(self.items), [1, 2, 3])
        self.assertTrue(self.items)
        self.assertIn(1, self.items)
        with self.assertRaises(ValueError):
            int("x")


# P32 script entry point
if __name__ == "__main__":
    unittest.main()
