# T-M03-12 · Backup retention planner

Owner-directed autonomous M03 work on impl/m03-t12-backup-retention
from provisional 05304d54f5cc6779beeca583936150d6b2334f65.
Use pinned SPEC-010 v0.6 R-63, R-64, R-66, R-68 and T-26.
Compute backup need and a post-save rotation plan from verified metadata.
Test a 60-day history, unknown files, recovery references, pinned copies,
writer ordering and preferences. No file deletion or save integration.
Scope is src/persistence, tests/persistence and this record. No added
dependencies. Run persistence, provenance and clean-room checks.
Coordinator review required before integration.
