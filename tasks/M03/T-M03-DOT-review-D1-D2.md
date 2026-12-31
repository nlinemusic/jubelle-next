# Review corrections D1/D2 (31 December 2026, OD-949)

Claude's owner-relayed handoff FIX-2026-12-31.md. ENV-I GPT, exact base
29a86f36b6e3282243d607eab9132cb88fd827a7; own branch
impl/m03-dot-review-fixes. SPEC-010 v0.6 R-63/R-66 (Reviewed (agent),
provisional, SHA-256
6787e25201e10df5f8d91446cffa0d755c141cc2f80ecde71d9106f940747d02).
CLEANROOM read. No changes to Astra's retention, writer, platform,
scanner, other agents' branches, licensing, or dependencies.

## Corrections

- D1: directory enumeration counts every entry, but skips unknown
  names that cannot be represented in UTF-8 or whose existing-name
  key is outside the shared/default ASCII policy (unsupported_name).
  Actual storage failures, allocation failure and candidate-policy
  failures remain errors. Candidate selection additionally probes the
  actual path with symlink_status (no following symlinks) to avoid
  native aliases or a concurrent publication. Numbered retry accounts
  for skipped entries plus at most 32 extra probes for concurrent
  creates. The existing exclusive writer remains the final arbiter;
  this is not a reservation. Unknown files/directories are untouched.
- D2: **[confirm]** until shared Unicode fitting arrives, the built-in
  ASCII fitter uses `Backup-` plus the first 16 hex digits of SHA-256
  of the exact UTF-8 folder name (or bounded `B-` + digest prefix when
  the suffix budget is very small). E.g. Für Elise uses
  `Backup-5ef0dad42fecf44a 2026-12-31 05-34-00.jnx`. The actual
  folder/UUID location, local date/time, extension, pin labels and
  numbered collision suffix are unchanged. No invented transliteration
  or normalization, no identity or uniqueness claim for a shortened
  digest. Invalid UTF-8 source names remain invalid. A supplied complete
  Unicode fitter/key/NFD callback still preserves Unicode as before.
- D3 applies when the notation files are next touched; not part of
  the explicitly isolated backup correction branch.
- D4: new regressions are Catch2 test cases named with requirement
  IDs. Existing standalone runners' now-obsolete expected refusal
  was corrected without a broad test-framework conversion.

## Verification

GNU C++20 local direct build with -Wall -Wextra -Wpedantic -Wconversion
-Wsign-conversion -Werror. Exact pre-adopted Catch2 v3.16.1 pinned tarball
SHA-256 d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
verified; local build used its unmodified amalgamation. D1/D2 Catch2:
111 assertions, 3 cases passed. Includes actual Unicode unrelated file,
directory and raw invalid UTF-8 native filename where supported, correct
ASCII collision handling, operational policy errors, accented/Greek/
Japanese folder names with hand-computed digest expectations, actual
verified backup publications, pin/number/budget and concurrent create
regression. Existing organization, organization stress, retention,
retention stress and backup-write runners passed locally; 2,048
collision/notice combinations, 96 concurrent publications, 200,000
shuffled records and 60,000 unique versions. No production changes to
retention or writing. Native Win/macOS not run for this correction.

Local Dot cloud has no CMake, Ninja or Clang; package-manager installation
was unavailable (no root lock). The branch's existing Linux CI executes
the real project presets; final preset-build confirmation is pending
CI rather than pretending the local direct GNU build was a preset.
No scanning or final integration performed.

## Remaining owner/coordinator decision

The fallback is provisional [confirm], not a replacement for Unicode
NFC/case-fold/grapheme handling. Native alias checks protect the current
filesystem, not all equivalence classes on a different filesystem.
The full service should preserve the readable folder name and enforce
cross-platform equivalence when supplied. No automatic renaming,
deletion or migration of fallback backups.

Clean-room guard clean. PR-tier provenance: 9 passed, 9 expected skips;
the newly used existing Catch2 D-03 pin is explicitly recorded in the
test unit's dependencies. No new dependency was adopted.
