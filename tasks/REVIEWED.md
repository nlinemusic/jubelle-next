# Reviewed implementation commits (unmerged until the first scan passes)

Cumulative ledger kept by the coordinator (OD-908). A task branch becomes a base for dependent tasks only after its commit is listed here. Nothing listed here is merged until the first required similarity scan passes (OD-902); then the reviewed work is integrated into `main` through the documented review and merge process.

| Task | Branch | Reviewed commit | Reviewed on | Base it was built on | Notes |
|---|---|---|---|---|---|
| T-M01-00 | `impl/m01-t00-build` | `5a730c89557750dc3dcad4bc75d18ca50ff05d08` | 10 Dec 2026, coordinator | `main` 9058526 | Accepted. Linux CI run 48591728447 green (guard, 4 Linux presets, wrong-pin check); 11/11 tests on each Linux preset. **Windows and macOS presets and the manual workflow not yet run** (their acceptance stays open until a manual run). Created the placeholder `src/core`, `src/platform`, `src/model` units beyond its owned paths (needed; accepted). `[confirm]`s carried forward: SPEC-901-R-133 vs manual-only Windows/macOS (kept manual for cost); MSVC has no UBSan; the SPEC-906-R-35 lock-file format (T-M01-03); product version 0.0.1; R-118 FMA check on x86-64; provenance histories to gain their own commit hash (T-M01-03 tooling); provisional D-03 pins. Minor: commit 5a730c8's trailers lack the blank line that makes git parse them. |
