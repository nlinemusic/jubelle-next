# BS-004m: sealed key

The answer key of the mini blind set BS-004m (which item is which, and for
each planted copy the fragment and transformation it was drawn with) is
kept outside this repository, which is public. It is opened only after
every item has been classified and recorded (SPEC-906 v0.10 R-139 item 1).

- Key file: BS-004m-key.json (not committed)
- Key SHA-256: `67a1c89890b9a944e4f6e1c10c3c5f8b59d3bf20f9a0b2e0cce9a0726e849b81`
- Builder: tools/blindset/ssblind_m.py, version 1.0
- Builder seed: 2026123041
- Calibration in force: CAL-009 (the set holds every new control candidate it
  lists for blind classification, mixed with newly drawn planted copies)
- Rules: SPEC-906 v0.10; reference set in force: REF-002 (in the package)
- Items: 18, in operator-A/

The planted copies are newly drawn under this seed (R-144): none is a
fragment of an earlier calibration plant draw, of BS-001, BS-002 or
BS-003, or of the D4 rehearsal of 30 Dec 2026; none lies inside or around
a fragment of those blind sets or of the rehearsal; and at most 2 in 3 of
any one's lines lie in such fragments. Rebuilding from the seed reproduces
every file of this folder except PROVENANCE.json, and the key with this
SHA-256:

    python3 tools/blindset/ssblind_m.py --seed 2026123041 --out DIR --key FILE

The operator receives only a copy of operator-A/, never this file, the seed,
the builder or the key. Hand it over as assembled by

    python3 tools/blindset/ssblind_m.py --assemble --out EMPTY_DIR

which adds the approved copy of SPEC-906 v0.10 under reference/specs/
(checked against its pinned SHA-256); REF-002 is already in reference/.
