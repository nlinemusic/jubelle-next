# T-M09-DOT-first-sound-fixtures — independent model fixture pack
Owner authorisation: Nick's 31 Dec 2026 evening continuation, priority 7.
Branch: `test/m09-dot-first-sound-fixtures` from `23b77762370690f36fce8530e219990f56e20e27` (T-FS-00 coordinator specification pins only; no FS0 implementation).
Scope: tests/first_sound, one tests/CMakeLists entry and this task record. Build the eight original test-score scenarios in FIRST-SOUND-PLAN §5 using approved SPEC-001 and Reviewed SPEC-060 v0.2. Provide reusable model fixtures and independently derived listening expectations before FS-1–7 implementation. No changes to interfaces, playback, scanner or other agents' assignments. Do not claim rendered audio, performance plan or scan acceptance.

## Results
- Eight reusable model fixtures (plus repeat-disabled variant) and manually derived future playback timings, note counts, articulation lengths, dynamic levels and listening cues in `tests/first_sound/LISTENING-GOLDENS.md`.
- Real pinned Catch2 v3.16.1 SHA-256 verified (D-03); GNU C++20 `-O0 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -DJUBELLE_SINGLE_THREAD=0` on model/core/snapshots and this suite: **1,421 assertions / four cases passed**. Source model validator, exact repeat order, logical nested-tuples/grace positions, tie source, percussion keys, transpositions, counts, canonical text determinism and no mutation.
- Guard clean; PR provenance nine applicable checks passed, nine expected skips. Linux CMake CI not automatically triggered for test-only branches; native platforms not tested.
- The reviewed FS-0 task's published head still contains specification pins and task records, but not shared interface headers or implementation. FS-1–7 are dependent/assigned stages, not duplicate work for this branch. No rendered audio, audio devices or new dependencies; no claim of playback correctness until the future engine consumes these fixtures and an independent reviewer runs tests.
