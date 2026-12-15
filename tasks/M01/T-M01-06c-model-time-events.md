# T-M01-06c Model A2: time, voices, events and notes (fresh implementation)
**Branch:** `impl/m01-t06c-model-time` from the reviewed T-M01-06b commit (named in `tasks/REVIEWED.md` and the launch line). **Owns:** `src/model/time/`, `src/model/events/` (new folders; public headers under `include/jubelle/model/`), `tests/model/time/`, `tests/model/events/`, and the entries for them in the model CMake files. You may extend the invariant checker and the primitive-mutation set of T-M01-06b **only by adding new files and registering them**; if a change to a T-M01-06b file is unavoidable, stop and say so. Read `tasks/README.md` first. **Authorised by the owner** (OD-914).

**Boundary:** only SPEC-001 §5.6 (bars, meters, pickups, positions) and §5.7 (voices, events, notes), with the §6.1 to §6.4 rules, §7 invariants and §8.1 primitive mutations that concern them. Organisation objects belong to T-M01-06b (done before you start); attachments and later sections are later tasks.

**Specs:** SPEC-001 v0.5 (`specs/approved/`, Approved (owner)). SPEC-002 §5.8 and §5.11.

**Acceptance:** as T-M01-06b: tests by ID; each invariant broken and detected; at least 10⁵ seeded random sequences over the combined in-scope primitives preserving all invariants (including T-M01-06b's) with earlier values unchanged; presets green; guard and provenance clean; `PROVENANCE.json` for each new unit; report implemented and deferred IDs with reasons.
