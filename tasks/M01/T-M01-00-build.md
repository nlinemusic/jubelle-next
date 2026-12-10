# T-M01-00 Build system, CI and test harness
**Branch:** `impl/m01-t00-build` from `main`. **Owns:** `CMakeLists.txt`, `CMakePresets.json`, `cmake/`, `.github/workflows/`, `src/cli/`, `tests/CMakeLists.txt`, `tests/main/`, `.clang-format`, `.editorconfig`. Read `tasks/README.md` first.

**Specs:** the architecture's build decisions as summarised in this task (CMake, pinned source archives with SHA-256, Catch2), SPEC-901 (CI tiers §5.2 and R-160 zero spending), SPEC-002 §5.9 (build flavours) and §5.14 (single-threaded mode), SPEC-906 §5.6 (pinned dependencies).

**Do:**
- CMake (≥ 3.25), C++20, presets: `windows-msvc` (x64), `macos-clang` (universal), `linux-clang` (CI and tests only), each with Debug, Release and an ASan+UBSan flavour; a `single-thread` option (SPEC-002 §5.14).
- A dependency fetcher in `cmake/` that downloads pinned source archives by URL, checks SHA-256, caches them, and fails on mismatch. First dependency: **Catch2 v3** (BSL-1.0; register D-03, coordinator's choice of the two candidates) for tests.
- Empty libraries `jubelle_core`, `jubelle_platform`, `jubelle_model` (one placeholder source each) and a `jubelle-cli` executable that prints its version and exits 0.
- `ctest` runs all tests; one smoke test per library.
- GitHub Actions: Linux build+tests+sanitizers on every push to `impl/**`; Windows and macOS jobs **manual (`workflow_dispatch`) only** to stay within the free allowance (no paid runners, no larger runners). Add `python3 tools/cleanroom_guard.py` as a CI step.
- `.clang-format` (your choice of a common style, stated in the report).

**Acceptance:** builds and tests pass on Linux in CI and with the Windows and macOS presets when run manually; a changed SHA-256 makes configuration fail; guard clean; `PROVENANCE.json` for `cmake/` and `src/cli/`.
