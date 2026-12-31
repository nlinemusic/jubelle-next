# T-M03-DOT · Unavailable storage and native filename validation
Owner-directed continuation of `4675943a7c54e5b4066fad49ee7ea62a84798600`
on `impl/m03-dot-backup-organization`. Verified branch head and pulled
fast-forward only before work. SPEC-010 v0.6 Reviewed (agent), provisional,
SHA-256 `6787e25201e10df5f8d91446cffa0d755c141cc2f80ecde71d9106f940747d02`.
ENV-I, AI-authored (GPT). Implementation restricted to R-63/R-67. Existing
retention, backup writer and platform code untouched.

## Reproduced defects and corrections

Pre-change scratch harnesses against 4675943 reproduced the first four groups
below; regression coverage is in the updated organization tests.

| Reproduction | Correction |
|---|---|
| Missing project ancestor returned successful zero-byte measurement | Only a missing backup leaf under an existing parent counts as zero. Unavailable storage returns an error. |
| External location recreated an entirely missing application-data ancestor tree | Caller establishes the application-data base; only its backup area and document UUID directory may be created. Reject missing or symlinked immediate parent/base. |
| Candidate selection succeeded after the directory was moved away in the filename-key callback | Recheck immediate parent/backup directory after enumeration and before returning a destination. |
| Windows path helper accepted ADS, trailing dot/space aliases, repeated separators, reserved device components and bare UNC share roots | Validate DOS and UNC component grammar, length, reserved names and share depth before I/O. Compare ordinary and extended namespace aliases in the lexical app-data location check. |

Storage measurement errors now pass directly through the warning manager's
new Result-taking overload: an error never generates a notice or consumes a
project's one-shot warning eligibility. Failed measurements after a warning do
not reset it. Existing numeric observe API remains available. The configurable
decimal 1 GB default remains `[confirm]`; no automatic retention reduction.

## Test evidence

- All 27 persistence CTest-equivalent cases passed via GNU C++20 on Linux
  with strict warnings, non-root UID (1000); CMake not available locally.
- Focused organization, organization stress and retention stress passed
  ASan/UBSan; leak detection disabled due to sandbox restrictions.
- Actual scratch directory rename away/back simulates a disconnected path;
  project and external backups remain intact; no mount tree is rebuilt;
  selection fails while absent; retry succeeds. Post-selection disconnect was
  reproduced deterministically without a sleep. Real POSIX permission denial
  during create, selection and nested measurement; warning after recovery.
- Warning failed/valid measurements before and after first notice, independent
  projects, preserved suppression, prior threshold/stress cases.
- Actual 255-byte composed ASCII name round trip; Arabic and Hebrew Unicode
  native names using a limited fixture; prior CJK/emoji/NFD/collision tests.
  Windows pure DOS/UNC/extended path validation executed on Linux; additional
  Windows-only alias and macOS-only 1024-byte path-limit cases registered in
  existing runners for native CI.
- 200,000 shuffled backup records, 5 policies, 500 recovery digests; 60,000
  distinct versions in reverse order with 30,600 recovery references (including
  repeated references), foreign document and pinned/unknown rows; 4,000
  equal-fractional timestamp ties. Independent expected rotation sets pass.
- 2,048 collision entries, 2,048 warning project/threshold combinations,
  96 concurrent exclusive publications; no defects observed in Astra's
  retention/writer from these tests. Ordinary save and combined testing
  remain Astra's responsibility.
- Clean-room guard and PR-tier provenance passed (9 passes; 9 expected
  pre-baseline/tier skips; pre-existing coordinator pin warnings remain).
- No new dependencies or external source consulted. Path semantics based on
  pinned SPEC-010 and public Windows documentation cited in prior handoff.

## Integration and remaining gaps

Caller must establish a trustworthy application-data base before calling
ensure, retain the volume/directory identity provided by its platform service,
and pass failed storage measurements to the warning tracker. Rechecking path
existence is not an atomic reservation and cannot detect a different volume
mounted at the same path, aliases higher in the tree, a replaced directory
with the same name, or disconnects after the last check. OS handle-based
identity/durability and actual save failure notification belong to integration
and the platform/save owners. No attempt to fabricate that guarantee here.

Actual removable media eject, SMB disconnect, Windows ACL/junction behavior,
NTFS/exFAT/FAT32 and APFS/HFS+ native validation are not tested in Linux.
Full Unicode NFC/case-fold/grapheme service and UI delivery still pending.
For inexpensive native branch smoke testing use existing CI (Windows and
macOS, manual), branch `impl/m03-dot-backup-organization`, platform=both,
flavours=debug; verify exact tested commit and named backup tests. Requires
a write-authorized signed-in GitHub session. No native dispatch performed.

Claude owns review, integration/rebase, approval and copying scan; no merge,
force-push, scanner invocation or modification to other branches.
