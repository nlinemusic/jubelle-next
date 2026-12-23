"""Boilerplate list for the commons filter, SPEC-906-R-76 (c): common Python
shapes written from general programming knowledge."""
# Each entry is a block of lines between blank lines and has fewer than
# t = 40 normalised tokens (SPEC-906-R-143); k-grams never cross entries.
import argparse
import json
import os
import sys


class Name:
    def __init__(self, value=None):
        self.value = value

    def __repr__(self):
        return f"{self.__class__.__name__}({self.value!r})"

    def __eq__(self, other):
        return isinstance(other, Name) and self.value == other.value


def read_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def write_json(path, data):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2, sort_keys=True)

        f.write("\n")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="*")

    parser.add_argument("-v", "--verbose", action="store_true")
    args = parser.parse_args(argv)
    for path in args.paths:
        if not os.path.exists(path):

            print(f"missing: {path}", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
