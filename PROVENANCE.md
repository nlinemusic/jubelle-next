# Jubelle Next: implementation provenance

Every component of this repository is recorded here.

| Component / path | Originating specification(s) (ID, version, SHA-256 of the copy in `specs/approved/`) | Authoring environment and session | Dependencies | Licence | Tests | External references used | History |
|---|---|---|---|---|---|---|---|
| `CLEANROOM.md`, `README.md`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `tools/cleanroom_guard.py` | SPEC-000 (process) | ENV-C coordinator, 1 Dec 2026 (process and tooling only, no product code) | none (Python 3 standard library) | proprietary | guard self-test (a deliberately bad sample file is rejected), run 1 Dec 2026 | none | initial commit |
| `specs/approved/SPEC-001-score-data-model.md` | SPEC-001 v0.4, Reviewed (agent), **not yet approved by the owner**; SHA-256 d895e6a1a9eed58326a20ac06c47b05d66a733f176016caace0b2f5d3fb94071 (updated after consistency pass A-XREF-2; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit bfeabe6 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-020-undo-journal-recovery.md` | SPEC-020 v0.5, Reviewed (agent), **not yet approved by the owner**; SHA-256 8dcb70aed22c66cb625e43b4bb1d9858989c3497ecba67388cbebf8bf33c0987 (updated after consistency pass A-XREF-2; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit bfeabe6 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-010-native-project-format.md` | SPEC-010 v0.4, Reviewed (agent), **not yet approved by the owner**; SHA-256 0811efdb8ab4a8c85c69d3c7b8b2ad6bdba2dbe2d7f26877f3cb61c5f87ac4e4 (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-021-editing-operations.md` | SPEC-021 v0.5, Reviewed (agent), **not yet approved by the owner**; SHA-256 8964a6b6be287c34db44e1a75179515d71f1577bcb106ff6e0a091f1734121cf (updated after consistency pass A-XREF-2; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit bfeabe6 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-002-engine-runtime.md` | SPEC-002 v0.2, Reviewed (agent) after R6, **not yet approved by the owner**; SHA-256 2ca9f27837319a6bf9ebe2f6d282d112df89170ef3706a56d676e50c61de4875 | copied by ENV-C2 from jubelle-next-specs commit befc823 | — | proprietary (spec text) | — | — | imported 4 Dec 2026 |
| `specs/approved/SPEC-901-test-strategy.md` | SPEC-901 v0.3, Reviewed (agent), **not yet approved by the owner**; SHA-256 8a82b4a6a8f555f2cc0b7db429243d342030fb17e5626fee8563bad0c8bd713b (updated after consistency pass A-XREF-1; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit 722df18 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-900-performance-budgets.md` | SPEC-900 v0.4, Reviewed (agent), **not yet approved by the owner**; SHA-256 90ae135fb6a0f939084a3021e768f7af849bdde0451b67684a559221235f83bd (updated after consistency pass A-XREF-2; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit bfeabe6 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-141-linked-passages.md` | SPEC-141 v0.3, Reviewed (agent), **not yet approved by the owner**; SHA-256 ee43f7a0f86e15d075876788bd4077e5cfa15db07086b1dbb769816f1e3023f0 (updated after consistency pass A-XREF-2; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit bfeabe6 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-023-selection-clipboard-find.md` | SPEC-023 v0.3, Reviewed (agent), **not yet approved by the owner**; SHA-256 f84727f4436fde3cf45ecbe2ac36eb25a47adc1e96edaa2ccdc5494f640a5759 (updated after consistency pass A-XREF-2; earlier version superseded) | copied by ENV-C2 from jubelle-next-specs commit bfeabe6 | — | proprietary (spec text) | — | — | updated 6 Dec 2026 |
| `specs/approved/SPEC-906-provenance-and-similarity-scan.md` | SPEC-906 v0.2, Reviewed (agent) after R11, **not yet approved by the owner**; SHA-256 7a7830a5799ba836c4d8c661608d3adde664ef73bd4bd2c166a1272f160f9863 | copied by ENV-C2 from jubelle-next-specs commit 3d9640e | — | proprietary (spec text) | — | — | imported 8 Dec 2026 |

## Environments
- **ENV-C:** coordinator session. Contaminated (it read MuseScore source before 1 Dec 2026). Writes process and tooling only.
- **ENV-C2:** coordinator session 2 (from 4 Dec 2026). Has not read the legacy repository, but is treated like ENV-C: process and tooling only.
- **ENV-I:** fresh implementation sessions. They read only this repository and public documentation.
- **ENV-O:** the owner.

## AI involvement
All code is written by AI agents (Anthropic Claude) under the owner's direction, from specifications the owner commissions and approves. The human contributions (requirements, decisions, reviews, edits) are recorded in the specification repository's `PROVENANCE.md`. See the legal-risk register, LR-01.
