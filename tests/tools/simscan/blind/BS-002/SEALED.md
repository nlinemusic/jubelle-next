# BS-002: sealed key

The answer key of blind set BS-002 and of regression set RS-002 (which item
is which, the expected classes of the pair groups, and the BS-001 item
each regression item re-presents) is kept outside this repository, which
is public. It is opened only after every item has been classified and
recorded by every operator (SPEC-906 v0.8 R-139 items 1, 4, 5 and 6).

- Key file: BS-002-key.json (not committed)
- Key SHA-256: `3a9783983694d0f990ca11d37d52217325d3bc604f0b9261bbabd3d825385744`
- Builder: tools/blindset/ssblind08.py, version 1.0
- Builder seed: 2026122801
- Calibration in force: CAL-007
- Rules: SPEC-906 v0.8; reference set in force: REF-001 (in every package)
- Blind set: 262 items, the same in operator-A/ and operator-B/ (different orders)
- Regression set: 204 items, in regression/ (v0.7 against v0.8)

The planted copies of the blind set are newly drawn under this seed; no
planted fragment of an earlier plant draw or of BS-001 is used, and the
pair groups are new material (R-144). Rebuilding from the seed reproduces
every file of this folder except PROVENANCE.json, and the key with this
SHA-256:

    python3 tools/blindset/ssblind08.py --seed 2026122801 --out DIR --key FILE

Each operator receives only the copy of one package folder (operator-A/,
operator-B/ or regression/), never this file, the seed, the builder or the
key. Hand a package over as assembled by

    python3 tools/blindset/ssblind08.py --assemble operator-A --out EMPTY_DIR

which adds the approved copy of SPEC-906 v0.8 under reference/specs/
(checked against its pinned SHA-256); REF-001 is already in reference/.
