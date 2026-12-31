# T-M02-07 review notes for the coordinator

Integration agent (ENV-I) facts per merged branch. Reporting only; provenance is not judged here. "Claimed" = IDs in the branch's `Implements:` trailers; "named in tests" = the ID (or a range covering it) appears in the branch's test files or ctest names. Note: `inputs/user/2026-12-31 Owner coordination update - Astra and Dot.md`, cited by the task file, is not in this worktree; `tasks/README.md` and `tasks/REVIEWED.md` were used instead.

## Integration-wide
- Merge order as tasked: astra-sel, dot-filters, dot-test-chord, dot-test-jazz, astra-m03, dot-backup (normal merge commits; resolutions in each message). Then one adaptation commit (`src/selection`, one test line).
- **Build defects found in the outside branches, as merged** (Clang, warnings are errors):
  1. astra-sel `src/selection/query.cpp` (beat folding, ~line 89): `Rational::integer(cycles)` with a 64-bit `cycles` and a 32-bit parameter (`-Wshorten-64-to-32`); with a plain cast an out-of-range beat count would wrap although the overflow check just above uses the 64-bit limit. **Fixed** without a cast: `Rational::from_integer(cycles)` (exact 64-bit) and the subsequent `multiply`, both refused with `return {}` on failure like the neighbouring arithmetic in that function. Astra is fixing the same point on its own branch (A1); the two fixes will need to be reconciled at the next merge.
  2. dot-test-jazz `tests/selection/jazz_marking_regression_test.cpp:121`: `int` index into a vector (`-Wsign-conversion`); cast to `size_t`. Build fix only, no expectation changed.
  3. Model API: the selection branches predate T-M01-13. Mechanical migration to `ObjectRef` / `get<T>()` / `alt_*` for boxed attachment content; one pointer-identity test in `Index::locate` became an ID comparison. Details in commit "Selection: migrate the outside selection branches to ObjectRef".
  `src/persistence` does not use the model; it needed no migration.
- Tests after integration (Release, this container): 635 ctest entries, all pass; the editing latency test `SPEC-021-R-205 SPEC-021-R-207` failed once under `ctest -j2` load and passed when run alone (timing under load, not a merge effect). Two SPEC-002-R-90 allocation-failure tests are skipped, as on the base. New entries: 5 selection, 27 persistence, 6 platform Catch2 cases.
- Two selection implementations now coexist: see `reviews-in/T-M02-07-selection-reconciliation.md`.
- The branches bring their own task files into `tasks/M02/` and `tasks/M03/` (Astra- and Dot-written, unchanged by me).

## astra-sel (impl/m02-selection-seeds b3996ca; 8 commits from cf0a9b4, incl. accepted 9e8496e)
- Files: `src/selection/*` (new unit), `tests/selection/{CMakeLists.txt,PROVENANCE.json,selection_test.cpp}`, root and tests `CMakeLists.txt` (+1 line each), 7 `tasks/M02/T-M02-03-*.md`.
- Claimed: 63 IDs (SPEC-023 R-04..R-90, R-164..R-166; SPEC-001-R-166). Named in tests: R-51..R-57, R-65, R-66, R-69, R-70, R-87 (comments in `selection_test.cpp`); the rest are covered only under the single ctest "SPEC-023 selection and structured Find and Select" (2361 checks), not by name (README rule 4).
- `[confirm]`: 4 in code, more in `src/selection/README.md` (chord rank of mixed/unpitched events, missing playing ranges, cross-staff slur staff, ...).
- Out of scope: none found outside `src/selection`/`tests/selection`. Platform code: none.
- Build defect 1 above. Trailers: `AI-Agent: GPT`/`GPT-6.2`, sessions T-M02-03-*.

## dot-filters (impl/m02-dot-selection-filters 59f1d3b; 1 commit on Astra's cc9be75)
- Files: new `src/selection/simple_filters.{cpp,h}`, `simple_filter_internal.h`, `tests/selection/simple_filter_test.cpp`; edits to Astra's `selection.h` (7 criterion types in `CriterionValue`) and `query.cpp` (dispatch, 25 lines), CMake and PROVENANCE; `tasks/M02/T-M02-DOT-selection-filters.md`.
- Claimed: SPEC-023-R-65 (C10, C11, C13, C19, C22), R-61, R-62, R-166. Named in tests: R-65 only (ctest name); R-61, R-62, R-166 not named.
- `[confirm]`: none in code. Code outside own files: the shared query dispatch in Astra's `query.cpp` (described by Dot as "minimal shared dispatch"). Platform code: none. 518 assertions.

## dot-test-chord (test/m02-dot-chord-selection abdfac7; 1 commit on Astra's c0e5462)
- Files: `tests/selection/chord_position_regression_test.cpp`, CMake, PROVENANCE, `tasks/M02/T-M02-DOT-chord-selection-regression.md`. Test-only.
- Claimed: SPEC-023-R-65, R-81, R-87, SPEC-021-R-018; all named (two ctest entries, 65,738 checks + spec-order case). The spec-order case passes against the integrated engine.
- `[confirm]`: none. Platform code: none.

## dot-test-jazz (test/m02-dot-jazz-markings 603eea2; 1 commit on Astra's 8134f36)
- Files: `tests/selection/jazz_marking_regression_test.cpp`, CMake, PROVENANCE, `tasks/M02/T-M02-DOT-jazz-regression.md`. Test-only.
- Claimed: SPEC-023-R-65, R-71, R-81, R-87, R-89; none named in the test file or ctest name ("SPEC-023 independent jazz marking selection", 485 checks). Unlike the other selection tests it does not link `Threads::Threads` (builds and passes here).
- Build defect 2 above. `[confirm]`: none. Platform code: none.

## astra-m03 (impl/m03-t14-recovery-collisions a88ee6a; 19 commits from 55ad6fa, T-M03-01..14)
- Files: new `src/persistence` (17 files + 5 headers), `tests/persistence` (9), `src/platform` (`file.h`, `file_common.cpp`, `file_internal.h`, `file_posix.cpp`, `file_windows.cpp`, new `file_publish.cpp`, CMake, PROVENANCE), `tests/platform/file_test.cpp` (+6 cases), root/tests CMake, 6 `tasks/M03/*.md`.
- Claimed: 29 SPEC-010 IDs (R-06..R-14, R-18, R-22, R-31, R-32, R-36..R-38, R-41..R-43, R-58, R-59, R-63..R-66, R-68, R-103, R-108, R-117). Not named in tests: R-65, R-108.
- `[confirm]`: 10.
- Out of scope: changes to the accepted `src/platform` file layer (save staging, publishing without overwrite) — outside a new-unit scope; for the coordinator to judge against the M03 task files.
- **Platform-specific code not built here:** `file_windows.cpp` changes, `#ifdef _WIN32` sections in `tests/platform/file_test.cpp`, `#if defined(__APPLE__)` / `RENAME_NOREPLACE` branch in the POSIX publish path. Only Linux was built; Windows/macOS (ci-manual) not run.

## dot-backup (impl/m03-dot-backup-organization 29a86f3; 3 commits from Astra's ed705ba)
- Files: new `src/persistence/backup_organization.cpp`, `backup_path_internal.h`, `include/jubelle/persistence/backup_organization.h`; `tests/persistence/backup_organization_test.cpp`, `backup_organization_stress_test.cpp`, `backup_retention_stress_test.cpp`; persistence CMake and PROVENANCE; 3 `tasks/M03/T-M03-DOT-*.md`.
- Claimed: SPEC-010-R-63, R-67; both named (ctest "SPEC-010 R-63 R-67 backup organization", "... stress"). The third suite is named "SPEC-010 T-26 large backup history stress" (Astra's retention planner, stress only). Note: R-63 is also claimed by Astra's T-M03-12/13 (retention, backup write); the two parts split folder/name (Dot) from retention/publication (Astra).
- `[confirm]`: 7 (decimal GB threshold for R-67, volume-root score with no parent name, custom labels with parentheses or non-ASCII, ...).
- **Platform-specific code not built here:** 9 `#if defined(_WIN32)` sections, `__APPLE__` and `__linux__` branches, `<unistd.h>` use in `backup_organization.cpp` (storage measurement, path rules). PROVENANCE cites two public Microsoft Learn pages (path length, naming).
