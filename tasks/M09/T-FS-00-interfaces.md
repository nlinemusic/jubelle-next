# T-FS-00 First sound, step FS-0: shared types, interfaces and folders
**Branch:** `impl/m09-fs0-interfaces` from `impl/m02-t08-base` `0212896` plus one coordinator commit (this task; SPEC-060 v0.2 and SPEC-070 v0.2 in `specs/approved/`, both Reviewed (agent), so work is provisional; the plan beside this file; pins). **Authorised** by OD-919 and OD-949. Read `tasks/README.md`, `tasks/M09/FIRST-SOUND-PLAN.md` §3, SPEC-060 §4, R-41 and R-57, SPEC-070 R-02, R-24, R-36 and R-51 first.

**Do (step FS-0 only):**
1. The visit, tempo and attack types (SPEC-060); the event, block and attack-ID types as plain values in `core` or a new `audio` module, never in `perform` (SPEC-070-R-02); the source and device interfaces (SPEC-070-R-36, R-51). Interfaces and value types with their invariants, no behaviour of later steps.
2. The directory, build entry and PROVENANCE record of every later step, so that each later agent edits only its own folder; one file and an empty entry per command (`perform`, `render`, `play`) in the command-line tool, each answering "not available yet" with a non-zero exit code.
3. Tests for the value types: ordering, equality, ranges, arithmetic limits, and compile-time checks of what may include what.

**Do not:** implement FS-1 to FS-9; add any library; use or name an audio-device library (OD-951: undecided); edit `src/model`, `src/editing`, `src/selection`, `src/persistence`, `src/accidentals`, `tools/`, `.github/`, `specs/` or `tasks/`. If the model lacks something SPEC-060 §5.2 to §5.6 reads, list it in the report.

**Acceptance:** Linux CI 9/9 green; earlier tests unchanged and passing; guard and `provenance.py check --tier pr` before each commit; push in stages. Trailers in the final paragraph: `Implements: …`, `Authored-In: ENV-I`, `Jubelle-Session: T-FS-00`, `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`. Report in at most 20 lines: the interfaces, what each later step owns, `[confirm]` items, model gaps.

**SPEC-064 and SPEC-077 are still drafts and are not supplied.** Use only what SPEC-060 and SPEC-070 say about them; where that is not enough, mark `[confirm]` and report it.
