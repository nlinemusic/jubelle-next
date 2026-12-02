# Jubelle Next: implementation environment rules

This repository holds the **implementation** of Jubelle Next. It is private and proprietary.

## May enter this repository
1. Specifications copied from `jubelle-next-specs` once in `Reviewed (agent)` or `Approved (owner)` status, placed in `specs/approved/`, each with its SHA-256 recorded in `PROVENANCE.md`.
2. Code written by fresh implementation sessions from those specifications and public documentation (language standards, OS SDK documentation, the public documentation of dependencies listed as Adopted in the specification repository's `DEPENDENCIES.md`).
3. Third-party code **only** as pinned dependencies listed as Adopted, fetched from upstream, with licence files kept and noted in `THIRD_PARTY_NOTICES.md`.

## Must never enter this repository
- MuseScore code, data or resources, or anything derived from them; any part of the legacy `nlinemusic/stavelle` repository (all branches, including `engine/next` and `legacy/*`).
- Legacy implementation notes, engine documents, audits that name MuseScore internals.
- GPL/AGPL code; dependencies not Adopted in the register.

## Implementation sessions
- Fresh sessions. Read only this repository and public documentation.
- Each change cites the specification requirement IDs it implements (commit trailer `Implements: SPEC-NNN-R-xx`).
- Commit trailers record the authoring environment (`Authored-In: ENV-I`, session ID) and the AI involvement.

## Automated guards (`tools/cleanroom_guard.py`, run in CI and before each commit)
- Rejects files containing denylisted identifiers or paths (namespaces, module paths and product-internal names of MuseScore and other GPL notation software).
- Rejects new files under `third_party/` unless they are listed in `THIRD_PARTY_NOTICES.md`.
- Rejects licence headers other than the project's own and the Adopted dependencies'.
