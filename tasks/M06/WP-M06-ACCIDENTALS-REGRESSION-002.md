# WP-M06-ACCIDENTALS-REGRESSION-002

Owner-authorized 31 December 2026 continued M06 corrections and independent
regression testing; Dot (GPT), ENV-I. Separate own branch
`impl/m06-dot-accidentals-regression`, exact base
`3b085e4923c2f3c4191527fb27dabe4f77c86d6a` (original M06 package), which was
also included in the newer integration candidate. Checked current task ledger
and branch heads; no separate M06 correction handoff was present. This record
is the owner's continuation assignment, not a coordinator's acceptance.
Scope: existing accidentals module, its own tests and task record only.
Sources: CLEANROOM.md, pinned SPEC-040 v0.3 (Reviewed (agent), provisional),
SPEC-001, SPEC-900, SPEC-901 and original M06 package record; no external
implementation, comparison material, scanner or legacy data consulted.

## Reproduced defect and fix

R-81.2: simultaneous F-sharp in octave 4 plus F-sharp and F-natural
in octave 5 in G major. Both clash signs were displayed, but the letter
record lost the higher octave's conflict when the representative alteration
was equal to the earlier octave's alteration. The next bar's F-sharp6
therefore lacked the Thorough other-octaves reminder. Reproduced with real
Catch2 v3.16.1 on the original implementation (13 assertions, 1 failure,
missing `exit.letters[F]`). Propagate the other octave's conflicted state
regardless of representative alteration. Test requires conflict, reminder,
required signs and exact input-order reversal invariance.

## Added synthetic tests

- R-30 extreme octave arithmetic with both signed 32-bit boundaries already
  passed on baseline; no unnecessary source change.
- R-31, R-32, R-40, R-44 and R-51: hand-derived C to G major domain changes
  on B-flat trumpet, E-flat alto, E-flat baritone and F horn. Includes actual
  written pitch, shared voice state, simultaneous unison, required cancellation,
  mid-bar key reset, next-bar reminder and disabled courtesy.
- R-40, R-42, R-50, R-53, R-54 and R-81: four allowed lookback horizons by
  five intervening rest-bar counts, tied continuation and sounding context,
  all three system-start restatement modes, enabled/disabled distinction.

Actual pinned Catch2 v3.16.1 archive SHA-256
`d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d`
verified. Direct GNU C++20 compile (`-O1 -g -Wall -Wextra -Wpedantic
-Wconversion -Wsign-conversion -Werror -fsanitize=undefined
-fno-sanitize-recover=all`) linked relevant core/model public helpers,
production spelling/reader and approved Catch2 amalgamation. All four
new cases passed: 978 assertions. R-81 case independently failed before
fix as described. The new test target is registered in actual project
CMake. Full project preset CI remains separately required; local CMake,
Ninja and Clang unavailable. Existing standalone seeded property runner
also rerun (see results below).

Courtesy default remains OFF (Q-040-01). No changes to pending S0 context,
style/layout integration, repeat-aware behaviour, keyless and cross-staff
confirmation items; no certification of M06, merge, scan, or cross-platform
qualification. Claude remains reviewer/integrator.

Final property result (existing original oracle, 100,000 seeded cases):
20,697,105 checks, seed 71110731112486, passed. Property executable used
strict GNU warnings, optimized test translation unit and UBSan-instrumented
implementation objects from above; not a reference-machine benchmark.
Clean-room guard clean; PR provenance nine passed/nine expected skips.
