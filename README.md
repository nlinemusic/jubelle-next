# Jubelle Next (private, proprietary)

The implementation repository of Jubelle Next, an independent professional music notation application for Windows and macOS.

- Rules: `CLEANROOM.md`. Specifications come from the separate `jubelle-next-specs` repository and are copied into `specs/approved/`.
- Records: `PROVENANCE.md` (where each component came from), `THIRD_PARTY_NOTICES.md` (dependencies and their licences).
- Guard: `python3 tools/cleanroom_guard.py` must report "clean" before every commit.

Status: foundation only. No engine or application code yet; implementation starts once the relevant specifications are reviewed.
