# T-M01-03 Provenance checks and third-party notices
**Branch:** `impl/m01-t03-provenance` from the reviewed T-M01-02 commit `94d5a22` (stacked on T-M01-00 and T-M01-01, so the checks run against real unit records and the CI matrix edits do not conflict). **Owns:** `tools/provenance/`, `provenance/` (repository-wide records), `tests/tools/provenance/`, one new CI step. Do **not** modify `tools/cleanroom_guard.py` (report anything it misses instead). Read `tasks/README.md` first.

**Specs:** SPEC-906 §5.1–5.8 (units, record fields, format and location, session ledger and commit trailers, approved-spec pins and the `specs/approved/` hash check against `PROVENANCE.md`, dependencies and notices, generated assets) and §5.8's checks **PV-01 to PV-18**, plus §5.19 (R-123 to R-134) where they concern these checks; SPEC-901 §5.22–5.23 (where the checks run).

**Do:** a Python 3 tool (standard library only) that runs every PV check that applies to this repository and fails closed with a clear message; generation of `THIRD_PARTY_NOTICES.md` from the records; a CI step on every push.

**Acceptance:** each PV check has tests with a planted violation and a clean case (SPEC-906 T-906-xx where named); running it on the branch passes; guard clean.
