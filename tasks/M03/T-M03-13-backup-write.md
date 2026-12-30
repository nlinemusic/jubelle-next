# T-M03-13 · Verified backup publication

Owner-directed independent coding from provisional ef31efa0a355e1551b9a6e7e1600c4314cda8e99.
Branch impl/m03-t13-backup-write. Use pinned SPEC-010 v0.6 R-63 through
R-65 and R-117, the platform file interface and native verification.
Create an intact prior version in a caller-selected backup folder without
overwriting collisions. Test real files, readback and injected failures.
Scope is src/platform, src/persistence, tests/persistence and this record.
No automatic deletion of backups, main save integration, dependencies or merge.
Run persistence, guard and provenance checks. Coordinator review pending.
