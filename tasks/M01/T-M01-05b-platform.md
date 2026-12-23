# T-M01-05b Platform basics: files, atomic replace, clocks, threads (fresh implementation)
**Branch:** `impl/m01-t05b-platform` from the reviewed T-M01-04c commit `ae01f97`. **Owns:** `src/platform/`, `tests/platform/` and the `src/platform` / `tests/platform` entries in `src/CMakeLists.txt` and `tests/CMakeLists.txt`. Nothing else. Read `tasks/README.md` first. **Replaces** the withdrawn T-M01-05 (OD-914): you start from the specifications only. **Authorised by the owner** (OD-914).

**Boundary:** this task is only the platform layer. The score model (`src/model/`, T-M01-06b and T-M01-06c), the core library and the build files outside the CMake entries named above are not yours.

**Specs:** SPEC-010 R-43 and R-117 (atomic replace and durable saves on Windows and macOS, including the write-through and flush rules) and its C-25 `[confirm]`; SPEC-002 §5.1 (execution contexts and thread priorities), §5.6 (I/O), §5.11 (clocks and determinism), §5.14 (single-threaded mode); SPEC-020 R-133 (flushing the journal folder).

**Do:** an interface in `src/platform/` with Windows and macOS implementations (and a POSIX one for Linux CI): read/write files, atomic replace with backup name, directory flush, monotonic and wall clocks, threads with named priorities. Use only public OS documentation (Microsoft Learn, Apple Developer) and cite the page in a comment for each OS call whose durability behaviour matters.

**Acceptance:** tests per requirement, including a crash-simulation test (kill between write steps, then verify the old or new file is intact; Linux in CI, Windows/macOS manual); sanitizers clean; guard clean.
