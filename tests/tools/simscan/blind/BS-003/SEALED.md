# BS-003: sealed key

The answer key of blind set BS-003 and of regression set RS-003 (which item
is which, the expected classes of the pair groups and the rule and case
each tests, and the earlier item each regression item re-presents) is kept
outside this repository, which is public. It is opened only after every
item has been classified and recorded by every operator (SPEC-906 v0.9
R-139 items 1, 4, 5 and 6).

- Key file: BS-003-key.json (not committed)
- Key SHA-256: `0dc8fa528fe8657185458d5b4220aecc1b8a09b1d0ab4c12e600fa0a8d33f3a2`
- Builder: tools/blindset/ssblind09.py, version 1.0
- Builder seed: 2026123001
- Calibration in force: CAL-007
- Rules: SPEC-906 v0.9; reference set in force: REF-002 (in every package)
- Blind set: 278 items, the same in operator-A/ and operator-B/ (different orders)
- Regression set: 406 items, in regression/ (v0.8 against v0.9)

The planted copies of the blind set are newly drawn under this seed: none
is a fragment of an earlier plant draw, of BS-001 or of BS-002, none lies
inside or around a fragment of BS-001 or BS-002, and at most 2 in 3 of
any one's lines lie in such fragments; the pair groups are new material
(R-144). Rebuilding from the seed reproduces every file of this folder
except PROVENANCE.json, and the key with this SHA-256:

    python3 tools/blindset/ssblind09.py --seed 2026123001 --out DIR --key FILE

Each operator receives only the copy of one package folder (operator-A/,
operator-B/ or regression/), never this file, the seed, the builder or the
key. Hand a package over as assembled by

    python3 tools/blindset/ssblind09.py --assemble operator-A --out EMPTY_DIR

which adds the approved copy of SPEC-906 v0.9 under reference/specs/
(checked against its pinned SHA-256); REF-002 is already in reference/
(and REF-001 too in regression/, for the v0.8 run). For regression/ under
v0.8 the coordinator also gives SPEC-906 v0.8.
