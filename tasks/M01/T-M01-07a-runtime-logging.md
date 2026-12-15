# T-M01-07a Runtime A1: logging (SPEC-002 §5.10) (implementation by the outside agent Astra, parallel stream)
**Branch:** `impl/m01-t07a-runtime-log` from the reviewed T-M01-05b commit `3c07c33` plus one coordinator commit (this task file, `specs/approved/`, provenance pins). **Authorised by the owner** (OD-916, 15 Dec 2026): a second implementation stream, run by GPT Astra, in parallel with Claude's model stream (T-M01-06b, 06c). **For this one task only; any further Astra task needs the owner's separate authorisation.** Read `tasks/README.md` and `tasks/LAUNCH-PREAMBLE.md` first; both bind you exactly as they bind every ENV-I agent (where they say "Claude", read "you"). **You are not a reviewer and not a decision-maker**; the coordinator reviews your result and the owner decides.

**Owns (nothing else; if you need anything else, stop and say so in your report):**
- `src/runtime/` (new module `jubelle_runtime`; this task adds `src/runtime/log/`, `src/runtime/CMakeLists.txt`, public headers under `src/runtime/include/jubelle/runtime/`);
- `tests/runtime/` (including `tests/runtime/CMakeLists.txt`);
- a `PROVENANCE.json` in each new unit directory;
- exactly **one added line each** in the root `CMakeLists.txt` (`add_subdirectory(src/runtime)`, directly after the `add_subdirectory(src/platform)` line) and in `tests/CMakeLists.txt` (`add_subdirectory(runtime)`, last). No other edit to those files.

**Must not touch:** `src/model/` and `tests/model/` (owned by Claude's active tasks T-M01-06b and 06c), `src/core/`, `src/platform/`, `src/cli/`, `tools/`, `cmake/`, `.github/`, `specs/`, `tasks/`, `PROVENANCE.md`, `provenance/specs.json`, `provenance/sessions.json`. If code you need from `jubelle_core` or `jubelle_platform` is missing or the wrong shape, **do not change it**: write the smallest local adapter inside your own directory, mark it `[confirm]`, and list it in your report. A change to shared code is made only by the coordinator, after the owner agrees.

**Boundary:** only SPEC-002 §5.10, requirements **R-99 to R-112 and R-114**, with the §6 invariants, §7 behaviours and §8/§9 targets and tests that concern logging only (R-166 is the producer-cost target; find the logging test IDs in §9). **Out of scope:** R-113 (Diagnostics view, "Open logs folder": application shell), the task scheduler (a later task, T-M01-07b, **not authorised**), settings, crash reports and Report a Bug, and any JSON library (**write the JSON Lines output yourself; no new dependency**). Where R-10 (thread and context names), R-67 (clocks) or R-86 (Fatal) point to code owned by other tasks, use the interfaces in `jubelle_platform` and `jubelle_core` as they exist on your base; define what is missing locally and mark it `[confirm]`.

**Specs:** SPEC-002 v0.4 (`specs/approved/`). Status: **Reviewed (agent), not owner-approved**; used provisionally under DN-03; say so in your provenance record. SPEC-001 R-155 as cited by R-103. Folder `specs/approved/` holds pinned copies, not only owner-approved ones.

**Do:** levels, record structure, default levels and the detailed-logging switch (R-99 to R-101); privacy by construction: allowed parameter types, redaction, path tokens, third-party message passthrough (R-102 to R-105); the 5,000-record in-memory ring (R-106); rotated JSON Lines files under an injected application-data root, never in project folders or on a network (R-107); the build-time-checked message registry (R-108); the allocation-free RT log path through a pre-allocated SPSC ring drained by the log writer (R-109); the non-blocking bounded multi-producer queue with its drop and eviction rules (R-110); rate limiting at 20 records per second per key (R-111); write-failure handling with the 30-second retry and a recorded gap (R-112); developer-only sinks that cannot exist in Release builds (R-114). Time and the file system are **injected**, so every rule is testable without sleeping and without a real disk fault.

**Acceptance:** tests named by requirement ID (`TEST_CASE("SPEC-002-R-110 …")`); R-166 measured and **reported with the command and the numbers**, not asserted from the code; concurrency tests (many producers, full queue, drain) green on the sanitizer, single-thread and TSan presets in CI; a test showing that no score content, file name or user text can reach a record through the public API (compile-time where possible); guard clean; `provenance.py check --tier pr` 0 failed; `PROVENANCE.json` for each new unit. Windows and macOS are not yet in CI: write portable code and say plainly that those platforms are untested. Never report a test as passing that you did not run.

**Provenance and commits:** session id `T-M01-07a`; environment `ENV-I`; in each `PROVENANCE.json` name the agent in the AI-involvement field ("GPT Astra" and the model version it reports). Every commit message ends with these trailers in a final paragraph:
```
Implements: SPEC-002 (requirement IDs of the commit)
Authored-In: ENV-I
Jubelle-Session: T-M01-07a
AI-Agent: GPT Astra (<model version as reported>)
```
There is no Claude co-author line for this task. The coordinator checks that the provenance tooling accepts this form before the first review; if it does not, the coordinator proposes a tooling fix to the owner (it is not made silently).

**Report** (≤ 40 lines, as `tasks/README.md` rule 9): requirement IDs implemented or deferred with reasons; every `[confirm]`; every local adapter; files changed; commands run and real counts; CI run IDs for each pushed commit; anything unsure.
