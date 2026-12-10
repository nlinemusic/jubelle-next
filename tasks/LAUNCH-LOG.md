# Launch log (ENV-I)
Each implementation agent received `tasks/LAUNCH-PREAMBLE.md` verbatim, then the launch line below. Its task file and `tasks/README.md` are its complete instructions.

| Task | Date | Worktree and branch | Base | Launch line additions |
|---|---|---|---|---|
| T-M01-00 | 10 Dec 2026 | `/home/claude/jn-t00`, `impl/m01-t00-build` | `main` 9058526 | Tools here: cmake 3.28, ninja, g++ 13, clang++ 18, python3, 2 cores; build and test the Linux preset only; Windows/macOS presets and manual CI jobs correct by construction from public documentation, reported as not run; small commits with trailers; push the branch (starts Linux CI); report plus final hash. |
| T-M01-01 | 10 Dec 2026 | `/home/claude/jn-t01`, `impl/m01-t01-core-values` | reviewed T-M01-00 `5a730c8` + coordinator commit 932d1fd (refreshes `tasks/` only) | May also edit `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`, and add headers under `src/core/include/jubelle/core/`; build and test with `linux-clang-debug`, `-asan`, `-single-thread`; trailers in a final paragraph after a blank line; push the branch; report plus final hash. |
