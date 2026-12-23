# T-M01-10 M01 candidate branch: join the reviewed M01 work (OD-922)
**Branch:** `cand/m01` (new), started from the reviewed T-M01-06h commit `7c2aaca` (the model stack, which already contains 00, 01, 02, 03, 04, 04b, 04c, 05b, 06b to 06h). **Authorised** by OD-922. Not `main`; nothing goes to `main` before a successful scan.

**Join, by `git merge --no-ff` of these exact reviewed commits (fetch each by its branch name, then merge the commit hash; never fetch with wildcards or `--all`):**
| Task | Branch | Commit |
|---|---|---|
| T-M01-07a logging | `impl/m01-t07a-runtime-log` | `0af4007` |
| T-M01-07b scheduler | `impl/m01-t07b-scheduler` | `a203ec5` |
| T-M01-07c snapshots | `impl/m01-t07c-snapshots` | `126ceb3` |
| T-M01-07d audio boundary | `impl/m01-t07d-audio-boundary` | `c772618` |
| T-M01-07e I/O lanes | `impl/m01-t07e-io-lanes` | `cf839e0` |
| T-M01-07f settings | `impl/m01-t07f-settings` | `a2eb348` |
| T-M01-08a generator plans | `impl/m01-t08a-jg1-plans` | `259a9aa` |
| T-M01-09 Windows CI | `impl/m01-t09-windows-ci` | `f8ba1b2` |
| T-M01-09a portability | `impl/m01-t09a-portability` | `18327f0` |
| T-M01-04h scanner calibration (contains 04e, 04f, 04g) | `impl/m01-t04h-split-canary` | `a9c3c99` |

**Never fetch, open, list or merge** `impl/m01-t05-platform`, `impl/m01-t06-model-structure` (quarantined, OD-914) or `impl/m01-t04d-boilerplate` (not accepted).

**Resolve conflicts** by keeping both sides' behaviour: `add_subdirectory` lines (one each, platform first then the runtime modules in task order); `tasks/` and `provenance/specs.json` take the newest; `src/snapshots/` exists in 06h (a copy) and 07c (the original with later fixes): keep **one** module, taking 07c's newer content and keeping any change 06h's model transactions need (list them); 09a's model edits were made on 06f: re-apply their intent on the 06g/06h code where the text moved. Change nothing else. Each merge commit lists its conflicts and how each was resolved.

**Then:** Linux CI green on all jobs; rebuild `provenance/specs.json` if pins conflict and make `provenance.py check --tier pr` pass; dispatch the manual Windows/macOS workflow on `cand/m01` (`gh workflow run ci-manual.yml --ref cand/m01 -f platform=both`), at most four dispatches, and fix only **portability** errors it shows (MSVC, Apple clang), each fix minimal and listed. Never change a detection parameter or any test's expectation; if a test fails after joining, stop and report it.

**Acceptance:** report the head commit, every conflict and its resolution, every portability fix, CI run IDs and each job's result (Linux, Windows debug/release/asan, macOS debug/release/asan). Guard clean and provenance 0 failed before each commit. Trailers in the final paragraph: `Implements: (none; integration)`, `Authored-In: ENV-I`, `Jubelle-Session: T-M01-10`, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Report ≤ 30 lines.
