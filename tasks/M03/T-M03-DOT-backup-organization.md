# T-M03-DOT · Backup organization and storage warning

Owner/Claude coordination confirmed 30 Dec 2026: branch
`impl/m03-dot-backup-organization` from
`ed705bab9a4f7c147c86833a7800dccff29864c7`. Scope reserved for Dot:
SPEC-010 v0.6 R-63 and R-67. Pin SHA-256
`6787e25201e10df5f8d91446cffa0d755c141cc2f80ecde71d9106f940747d02`;
Reviewed (agent), provisional. ENV-I, AI-authored (GPT).
No merge or force-push; review, integration and copying scan are Claude's.

New `backup_organization.h/.cpp` and `backup_organization_test.cpp`;
build and module/test provenance records updated. Existing backup
retention and publication implementations remain unchanged.

- R-63: choose project Backups or app-data backup area/UUID;
  create only when required; do not resurrect a vanished project.
  Generate local wall-clock name, collision number before pin reason,
  and original native extension. Directory snapshot keys select a
  free name; the existing exclusive writer still prevents replacement
  and retries a race with a fresh number/nonce. Names never decide
  retention order; existing planner uses manifest writer stamps.
- R-67: sum logical file sizes recursively without following symlinks;
  unknown regular files are counted but never changed. An incomplete
  scan fails, rather than claiming a falsely low total. Return a
  typed per-project advisory once per application session, with the
  reduce-project-retention action; no automatic retention changes.

[confirm] 1 GB is decimal 1,000,000,000 bytes, configurable; one warning
per project per session; root-volume score uses score stem where
there is no folder name; English pin reasons, custom Unicode or
parenthesized labels need the shared version-history name policy.
R-107/R-110 Unicode normalization, grapheme fitting and full case
folding are passed through shared name-policy callbacks; the default
ASCII-only implementation refuses names it cannot safely compare.
Shared Unicode service and OS time-zone conversion remain integration
requirements, not claimed complete here. The UI/Save caller owns
project classification, time-zone conversion, invocation on I/O,
warning delivery, and retention settings. No automatic deletion.

Regression tests exercise project and external folder locations,
collision numbers/case, pin reasons, local dates, root/path validation,
length limits, Unicode policy hooks, symlink/file refusals, metadata
accounting, warning threshold and stable project UUID, and a real
exclusive-writer collision and retry. Direct GNU C++20 build with strict
warnings passed all 25 persistence cases on Linux; CMake is unavailable
on the current computer. Windows/macOS and full Unicode service
remain unverified. The new regression runner also passed AddressSanitizer
+ UndefinedBehaviorSanitizer (LeakSanitizer disabled because the sandbox
does not permit its process inspection). Clean-room guard passed; PR-tier
provenance checks passed (9 passed, 9 pre-baseline/tier skips) after fetching
only the approved base branch's full history. Similarity scan not run by Dot.
No external code or new dependencies.
