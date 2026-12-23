> **WITHDRAWN 15 Dec 2026 (OD-914).** Outside commits on this task's branch are quarantined and must not be used. Replaced by T-M01-05b / T-M01-06b / T-M01-06c. Kept as the record of the original task.

# T-M01-06 Model A: score structure, time, events and notes
**Branch:** `impl/m01-t06-model-structure` from the reviewed T-M01-04c commit `ae01f97` (top of the reviewed stack; it contains the core values of T-M01-01 and the persistent containers of T-M01-02). **Owns:** `src/model/`, `tests/model/`, and the `src/model` entries in `src/CMakeLists.txt`/`tests/CMakeLists.txt`. Read `tasks/README.md` first. **Authorised by the owner** (OD-912, OD-913: score-model implementation against SPEC-001 v0.5).

**Specs:** SPEC-001 **v0.5** (`specs/approved/`, Approved (owner)): §3 (design principles), §4 (glossary), §5.1–§5.7 (value types, score root, score and project metadata, flows, players/instruments/staves, time: bars, meters, pickups, positions; voices, events and notes), §6.1–§6.4 (IDs, references, deletion policies, copy semantics) for those objects, §7 invariants that concern only those objects, §8.1 primitive mutations for those objects, §8.5 errors, §9 (derived versus stored: store only what §9 says is stored). SPEC-002 §5.8 (results and errors) and §5.11 (deterministic order), as already used by `jubelle_core`.

**Do:**
1. The immutable score value for the objects above, built on `jubelle_core` (exact rationals, IDs, `Result`, persistent vector and map): every field the requirements list, with its type and default; IDs and references exactly as §6.
2. The primitive mutations of §8.1 for these objects, each returning a new score value (old values unchanged, structural sharing), each checked against the invariants it can break; failures returned as the §8.5 errors, never thrown.
3. An **invariant checker** for the invariants in scope (full check of a score, plus the incremental check each primitive needs); later tasks extend it.
4. Deletion policies (§6.3) and copy semantics (§6.4) for these objects.
5. Leave attachments, spanners, structure/navigation, tempo, key signatures (§5.8–§5.12) and layouts, condensing and Jubelle data (§5.13–§5.15) to T-M01-07 and T-M01-08; where an object here must refer to them, define the reference type only and mark it.

**Acceptance:**
- Tests named by requirement and invariant ID for everything in scope; each invariant has at least one test that breaks it and checks the checker reports it.
- Property tests: at least 10⁵ random primitive-operation sequences (seeded, reproducible) preserving every in-scope invariant, and old score values unchanged after later mutations.
- Equality and copy behave as §6.4 and R-208 (document equality) require for the objects in scope.
- Sanitizer, single-thread and TSan presets green in CI; guard clean; `provenance.py check --tier pr` 0 failed; a `PROVENANCE.json` for each new unit.
- Report the list of in-scope requirement and invariant IDs, implemented or deferred, with the reason for each deferral.
