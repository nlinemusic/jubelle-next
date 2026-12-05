# Jubelle Next: implementation provenance

Every component of this repository is recorded here.

| Component / path | Originating specification(s) (ID, version, SHA-256 of the copy in `specs/approved/`) | Authoring environment and session | Dependencies | Licence | Tests | External references used | History |
|---|---|---|---|---|---|---|---|
| `CLEANROOM.md`, `README.md`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `tools/cleanroom_guard.py` | SPEC-000 (process) | ENV-C coordinator, 1 Dec 2026 (process and tooling only, no product code) | none (Python 3 standard library) | proprietary | guard self-test (a deliberately bad sample file is rejected), run 1 Dec 2026 | none | initial commit |
| `specs/approved/SPEC-001-score-data-model.md` | SPEC-001 v0.2, Reviewed (agent), **not yet approved by the owner**; SHA-256 aa1d27b85d776f5c17e8a3955e002faf44d792a891defca8069ab424a345f1a5 | copied by ENV-C from jubelle-next-specs commit 4766025 | — | proprietary (spec text) | — | — | imported 1 Dec 2026 |
| `specs/approved/SPEC-020-undo-journal-recovery.md` | SPEC-020 v0.3, Reviewed (agent) after R4, **not yet approved by the owner**; SHA-256 57f5abed78101758421f20254f3dedd11eeadaa6ba0497367c3e86a36a9869f3 | copied by ENV-C2 from jubelle-next-specs commit c0b89d5 | — | proprietary (spec text) | — | — | imported 4 Dec 2026 |
| `specs/approved/SPEC-010-native-project-format.md` | SPEC-010 v0.3, Reviewed (agent) after R3, **not yet approved by the owner**; SHA-256 88de77c9e190d9c2251655252f84ffe534eb2dcbc39e26f359559875ccfaf9c6 | copied by ENV-C2 from jubelle-next-specs commit 2b6ba5b | — | proprietary (spec text) | — | — | imported 4 Dec 2026 |
| `specs/approved/SPEC-021-editing-operations.md` | SPEC-021 v0.3, Reviewed (agent) after R5, **not yet approved by the owner**; SHA-256 e44dabddf083b36b96c61385eff12cfaff60ea429dd7eb800a6b3f5f7a656921 | copied by ENV-C2 from jubelle-next-specs commit 9dd1f99 | — | proprietary (spec text) | — | — | imported 4 Dec 2026 |
| `specs/approved/SPEC-002-engine-runtime.md` | SPEC-002 v0.2, Reviewed (agent) after R6, **not yet approved by the owner**; SHA-256 2ca9f27837319a6bf9ebe2f6d282d112df89170ef3706a56d676e50c61de4875 | copied by ENV-C2 from jubelle-next-specs commit befc823 | — | proprietary (spec text) | — | — | imported 4 Dec 2026 |
| `specs/approved/SPEC-901-test-strategy.md` | SPEC-901 v0.2, Reviewed (agent) after R7, **not yet approved by the owner**; SHA-256 5eca76474503aa4163f0c2c319cf33d893327a4b670b5b98b738cbe9159959e3 | copied by ENV-C2 from jubelle-next-specs commit 1339af0 | — | proprietary (spec text) | — | — | imported 5 Dec 2026 |
| `specs/approved/SPEC-900-performance-budgets.md` | SPEC-900 v0.2, Reviewed (agent) after R8, **not yet approved by the owner**; SHA-256 25ffb548bc1296c4c2631ba73bfc0e736460307508b4a2acce099522180712a5 | copied by ENV-C2 from jubelle-next-specs commit 1f958c6 | — | proprietary (spec text) | — | — | imported 5 Dec 2026 |
| `specs/approved/SPEC-141-linked-passages.md` | SPEC-141 v0.2, Reviewed (agent) after R10, **not yet approved by the owner**; SHA-256 4ecad1b8b02df21ee6a137cae34fb5208190bf9f7f35c5feebcc8329aa2b61f5 | copied by ENV-C2 from jubelle-next-specs commit 7afc91e | — | proprietary (spec text) | — | — | imported 5 Dec 2026 |
| `specs/approved/SPEC-023-selection-clipboard-find.md` | SPEC-023 v0.2, Reviewed (agent) after R9, **not yet approved by the owner**; SHA-256 47cb7271f92d64074cccf030b34e48ba4a64fb512678877eb7a01e165dcdea26 | copied by ENV-C2 from jubelle-next-specs commit 77dfe54 | — | proprietary (spec text) | — | — | imported 5 Dec 2026 |

## Environments
- **ENV-C:** coordinator session. Contaminated (it read MuseScore source before 1 Dec 2026). Writes process and tooling only.
- **ENV-C2:** coordinator session 2 (from 4 Dec 2026). Has not read the legacy repository, but is treated like ENV-C: process and tooling only.
- **ENV-I:** fresh implementation sessions. They read only this repository and public documentation.
- **ENV-O:** the owner.

## AI involvement
All code is written by AI agents (Anthropic Claude) under the owner's direction, from specifications the owner commissions and approves. The human contributions (requirements, decisions, reviews, edits) are recorded in the specification repository's `PROVENANCE.md`. See the legal-risk register, LR-01.
