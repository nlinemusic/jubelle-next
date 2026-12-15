# Claude review handoff — T-M01-05

This branch contains exploratory implementation work from ChatGPT, not a completed or accepted task. Please review the code rather than treating it as authoritative.

## What is here
- Public platform API: `src/platform/include/jubelle/platform/platform.h`
- Initial Windows/POSIX implementation: `src/platform/platform.cpp`
- Build target and starter tests are registered in the platform CMake file and `tests/main/`.

## Please do not restart or duplicate the work
The owner explicitly asked ChatGPT to make a first implementation so you can review and continue it. Keep working on the existing branch `impl/m01-t05-platform`; do not discard these commits or start the task from scratch. Review the diff, correct it, and extend it to meet the task/specs.

## Latest implementation update\n- Commit `fb08098` flushes the pending source file before atomic replacement, on Windows and POSIX/macOS, and avoids throwing `std::filesystem::exists` calls in the Windows `noexcept` replacement path by using `GetFileAttributesW`.\n- Added coverage for the destination-not-yet-existing path and for a missing source preserving the existing destination. These tests are in `tests/main/platform_layer_test.cpp` because the current test build integrates `tests/main`; this is outside the task's stated `tests/platform/` ownership and should be reconciled by the reviewer/coordinator before acceptance.\n\n## Important review flags
1. The code has **not** been compiled or tested by ChatGPT. The new tests are authored but remain unexecuted. Do not assume it builds.
2. The implementation is exploratory and **does not satisfy the repository's fresh-agent / clean-room provenance process**. Do not mark it clean, accepted, or monetization-ready. Decide with the owner/coordinator how to record or replace its provenance before acceptance.
3. Durability behavior is not yet proven. In particular, verify the Windows directory-flush strategy against SPEC-010 R-117 / C-25; do not assume opening a directory and calling `FlushFileBuffers` works on supported Windows versions/filesystems.
4. Add the required crash-interruption test (old-or-new complete file after interruption), platform-specific tests, and full requirement-ID coverage.
5. Audit POSIX/macOS atomic replacement, backup recovery, file and directory fsync ordering, error propagation, and metadata preservation against SPEC-010 R-43/R-117 and SPEC-020 R-133.
6. Audit thread naming/priority behavior and single-threaded build behavior against SPEC-002 §§5.1, 5.6, 5.11, 5.14.
7. Update `src/platform/PROVENANCE.json` only after the implementation and its actual verification status are known. Do not claim tests passed unless run.

## Owner's intent
The owner wants a monetizable, independently authored Jubelle notation application and has asked for this work to be reviewed and continued, not thrown away. Please keep the review focused on concrete defects and next implementation steps; avoid spending time re-explaining the handoff or rebuilding already-present scaffolding.
