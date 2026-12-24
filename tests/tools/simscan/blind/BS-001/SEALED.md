# BS-001: sealed key

The answer key of blind set BS-001 and of regression set RS-001 (which item
is which, and the expected classes of the exclusion pairs) is kept outside
this repository, which is public. It is opened only after every item has
been classified and recorded by every operator (SPEC-906 v0.7 R-139 items
1, 4, 5 and 6).

- Key file: BS-001-key.json (not committed)
- Key SHA-256: `b7c549cec0d5575f376a811c373da65b04660cef305f23fc8d6960807b35acde`
- Builder: tools/blindset/ssblind.py, version 1.0
- Builder seed: 2026122404
- Calibration in force: CAL-007
- Blind set: 255 items, the same in operator-A/ and operator-B/ (different orders)
- Regression set: 80 items, in regression/

The planted copies of the blind set are newly drawn under this seed; no
fragment of an earlier plant draw is used (R-144). Rebuilding from the seed
reproduces every file of this folder except PROVENANCE.json, and the key
with this SHA-256:

    python3 tools/blindset/ssblind.py --seed 2026122404 --out DIR --key FILE

Each operator receives only the copy of one package folder (operator-A/,
operator-B/ or regression/), never this file, the seed, the builder or the
key.
