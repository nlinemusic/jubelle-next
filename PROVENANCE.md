# Jubelle Next: implementation provenance

Every component of this repository is recorded here.

| Component / path | Originating specification(s) (ID, version, SHA-256 of the copy in `specs/approved/`) | Authoring environment and session | Dependencies | Licence | Tests | External references used | History |
|---|---|---|---|---|---|---|---|
| `CLEANROOM.md`, `README.md`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `tools/cleanroom_guard.py` | SPEC-000 (process) | ENV-C coordinator, 1 Dec 2026 (process and tooling only, no product code) | none (Python 3 standard library) | proprietary | guard self-test (a deliberately bad sample file is rejected), run 1 Dec 2026 | none | initial commit |
| `specs/approved/SPEC-001-score-data-model.md` | SPEC-001 v0.3, Reviewed (agent), **not yet approved by the owner**; SHA-256 73309f0a1e025a17ac424f27ce17adb6655c0ded4bc3aa2ee2801893261b8a3f (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-020-undo-journal-recovery.md` | SPEC-020 v0.4, Reviewed (agent), **not yet approved by the owner**; SHA-256 7ec5f856f3ea2f69a88a7a87c847ac56a040437d35694aa6bbd82763aced0ab7 (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-010-native-project-format.md` | SPEC-010 v0.4, Reviewed (agent), **not yet approved by the owner**; SHA-256 0811efdb8ab4a8c85c69d3c7b8b2ad6bdba2dbe2d7f26877f3cb61c5f87ac4e4 (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-021-editing-operations.md` | SPEC-021 v0.4, Reviewed (agent), **not yet approved by the owner**; SHA-256 f7bedb192ed5f3f911fd22726c9f3baa6686d8a92bdb310be6086c54e81b2eae (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-002-engine-runtime.md` | SPEC-002 v0.2, Reviewed (agent) after R6, **not yet approved by the owner**; SHA-256 2ca9f27837319a6bf9ebe2f6d282d112df89170ef3706a56d676e50c61de4875 | copied by ENV-C2 from jubelle-next-specs commit befc823 | — | proprietary (spec text) | — | — | imported 4 Dec 2026 |
| `specs/approved/SPEC-901-test-strategy.md` | SPEC-901 v0.3, Reviewed (agent), **not yet approved by the owner**; SHA-256 8a82b4a6a8f555f2cc0b7db429243d342030fb17e5626fee8563bad0c8bd713b (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-900-performance-budgets.md` | SPEC-900 v0.3, Reviewed (agent), **not yet approved by the owner**; SHA-256 7251605a913a6745528a2d32761d0b0860dca6be1ec47ee1ee44d8c09e4bb343 (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-141-linked-passages.md` | SPEC-141 v0.2, Reviewed (agent) after R10, **not yet approved by the owner**; SHA-256 4ecad1b8b02df21ee6a137cae34fb5208190bf9f7f35c5feebcc8329aa2b61f5 | copied by ENV-C2 from jubelle-next-specs commit 7afc91e | — | proprietary (spec text) | — | — | imported 5 Dec 2026 |
| `specs/approved/SPEC-023-selection-clipboard-find.md` | SPEC-023 v0.2, Reviewed (agent) after R9, **not yet approved by the owner**; SHA-256 47cb7271f92d64074cccf030b34e48ba4a64fb512678877eb7a01e165dcdea26 | copied by ENV-C2 from jubelle-next-specs commit 77dfe54 | — | proprietary (spec text) | — | — | imported 5 Dec 2026 |

## Environments
- **ENV-C:** coordinator session. Contaminated (it read MuseScore source before 1 Dec 2026). Writes process and tooling only.
- **ENV-C2:** coordinator session 2 (from 4 Dec 2026). Has not read the legacy repository, but is treated like ENV-C: process and tooling only.
- **ENV-I:** fresh implementation sessions. They read only this repository and public documentation.
- **ENV-O:** the owner.

## AI involvement
All code is written by AI agents (Anthropic Claude) under the owner's direction, from specifications the owner commissions and approves. The human contributions (requirements, decisions, reviews, edits) are recorded in the specification repository's `PROVENANCE.md`. See the legal-risk register, LR-01.
