# Jubelle Next: implementation provenance

Every component of this repository is recorded here.

| Component / path | Originating specification(s) (ID, version, SHA-256 of the copy in `specs/approved/`) | Authoring environment and session | Dependencies | Licence | Tests | External references used | History |
|---|---|---|---|---|---|---|---|
| `CLEANROOM.md`, `README.md`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `tools/cleanroom_guard.py` | SPEC-000 (process) | ENV-C coordinator, 1 Dec 2026 (process and tooling only, no product code) | none (Python 3 standard library) | proprietary | guard self-test (a deliberately bad sample file is rejected), run 1 Dec 2026 | none | initial commit |

## Environments
- **ENV-C:** coordinator session. Contaminated (it read MuseScore source before 1 Dec 2026). Writes process and tooling only.
- **ENV-I:** fresh implementation sessions. They read only this repository and public documentation.
- **ENV-O:** the owner.

## AI involvement
All code is written by AI agents (Anthropic Claude) under the owner's direction, from specifications the owner commissions and approves. The human contributions (requirements, decisions, reviews, edits) are recorded in the specification repository's `PROVENANCE.md`. See the legal-risk register, LR-01.
