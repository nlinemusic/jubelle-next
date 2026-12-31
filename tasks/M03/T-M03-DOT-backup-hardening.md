# T-M03-DOT · Backup organization hardening and stress review

Owner-directed follow-up to `c163d2d718aa2bf76267af6049b2abc591837a65`
on `impl/m03-dot-backup-organization`. SPEC-010 v0.6 pinned at SHA-256
`6787e25201e10df5f8d91446cffa0d755c141cc2f80ecde71d9106f940747d02`.
Status Reviewed (agent), provisional. ENV-I, AI-authored (GPT).
Implementation changes only R-63/R-67; tests may exercise R-64/R-66.
No new dependency, merge, force-push, scanner run or cross-branch edits.

## Reproduced and corrected

Independent pre-change scratch reproduction against `c163d2d` returned
success for each of the first five cases; the NUL case actually created a
directory at the truncated name in an isolated temporary fixture. The new
stress test asserts rejection.

| Defect | Correction |
|---|---|
| Embedded NUL in a path could be truncated by an OS file API | reject NUL before filesystem access |
| Trailing separator could hide a final directory symlink | reject non-component-ending backup directories and volume roots |
| Bad application-data root could put backups beside the source, or under the score file path | reject lexical sibling/descendant alias, conservatively compare ASCII path case on Windows; caller still resolves known-folder identity |
| Fitter output could exceed the derived-name budget | validate UTF-8, UTF-16 units, NFC byte bound and NFD measure; require a Unicode NFD-size callback |
| Superscript device-name stem could bypass validation | reject reserved device stems independently of supplied fitter; ASCII repair also covers additional console device names |
| Long ordinary Windows paths were passed directly to the standard filesystem routines | validate DOS/UNC shape, use extended form near MAX_PATH, reject device/dot/NUL paths and excessive length |

Additional hardening: reject malformed or empty name keys, retain bounded
collision search, safely trim reserved-name repairs, return a specific
path-too-long result, classify filesystem errors instead of allowing
expected system exceptions to escape.

## Validation

- All **27 registered persistence cases** passed in a direct GNU C++20
  Debug-equivalent strict-warnings build on Linux. CMake is absent locally.
- Clean-room guard passed; PR-tier provenance: 9 passed, 9 expected pre-baseline/tier skips.
- ASan + UBSan: all three new/updated regression runners passed; LSan
  disabled because process inspection is unavailable in this sandbox.
- **100,000** shuffled backup records checked by an independent
  chronological-ordinal oracle, **five** retention policies (including
  Keep All and limits), **500** recovery digests, unknown/invalid/pinned
  records, future timestamps and **4,000** equivalent fractional stamp ties.
  No out-of-scope retention defect observed.
- **2,048** preoccupied names including case aliases; **96** real concurrent
  verified publications from 8 workers x 12 synchronized rounds, no
  overwritten content, duplicate final paths, temp-file leftovers or
  missing numbers; no writer defect observed.
- Real Unicode filenames (CJK, emoji, decomposed/precomposed accent),
  synthetic expanding case-fold and NFD-size fixtures, ASCII refusal when
  a complete service is unavailable, reserved names, invalid UTF-8, long
  filename and path bounds, Windows DOS/UNC path-shape tests on Linux.
- POSIX permission denial at creation, scan and nested storage accounting;
  injected disk-full during publication and directory removal before save;
  the previous score survives and retry succeeds.
- **2,048** project/threshold combinations, repeat suppression, separate
  sessions, zero and near-maximum thresholds, sparse 1 GB / 1 GB + 1
  logical-byte boundary (Linux, no payload allocation), unknown-file
  accounting and no automatic retention changes.

## Integration and open decisions

- No production Unicode database/service was introduced. The shared fitter
  must perform NFC, full case-folding and grapheme-safe truncation. For
  non-ASCII results it must additionally supply accurate NFD byte size via
  the new optional `BackupNameRules::nfd_size` callback. Existing ASCII
  callers are source-compatible; fail closed if the service is unavailable.
- Windows path conversion is tested as pure logic on Linux; actual
  NTFS/APFS/HFS+, ACL, redirected known-folder, long-path I/O and
  platform-specific durability/reparse-point races still need native
  validation. The conversion covers the backup selector, not a global
  replacement for platform path handling. A path snapshot is not an
  interprocess reservation; the unchanged writer remains the final
  exclusive-publish check. Directory identity and adversarial reparenting
  require a future platform-level handle/identity contract.
- Existing `[confirm]` items remain: configurable decimal 1 GB threshold,
  warning once per project per session, fallback name for volume-root score,
  and custom pin-label policy. Save/UI integration, user-visible messages
  and time-zone conversion remain caller responsibilities.
- No modification to original retention/writer code or platform layer.
  Claude handles final review, rebase, integration and copying scan.

Public documentation used for path namespace semantics (no code copied):
[Microsoft maximum path length](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation)
and [Microsoft naming rules](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file).
