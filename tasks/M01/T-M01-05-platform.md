> **WITHDRAWN 15 Dec 2026 (OD-914).** Outside commits on this task's branch are quarantined and must not be used. Replaced by T-M01-05b / T-M01-06b / T-M01-06c. Kept as the record of the original task.

# T-M01-05 Platform basics: files, atomic replace, clocks, threads
**Branch:** `impl/m01-t05-platform` from `impl/m01-t00-build`. **Owns:** `src/platform/`, `tests/platform/`. Read `tasks/README.md` first.

**Specs:** SPEC-010 R-43 and R-117 (atomic replace and durable saves on Windows and macOS, including the write-through and flush rules) and its C-25 `[confirm]`; SPEC-002 §5.1 (execution contexts and thread priorities), §5.6 (I/O), §5.11 (clocks and determinism), §5.14 (single-threaded mode); SPEC-020 R-133 (flushing the journal folder).

**Do:** an interface in `src/platform/` with Windows and macOS implementations (and a POSIX one for Linux CI): read/write files, atomic replace with backup name, directory flush, monotonic and wall clocks, threads with named priorities. Use only public OS documentation (Microsoft Learn, Apple Developer) and cite the page in a comment for each OS call whose durability behaviour matters.

**Acceptance:** tests per requirement, including a crash-simulation test (kill between write steps, then verify the old or new file is intact; Linux in CI, Windows/macOS manual); sanitizers clean; guard clean.
