# T-M03-10 · Native embedded images

Owner-directed autonomous follow-up on impl/m03-t10-image-assets.
Provisional compatibility base 0ef50d54c7355e6946d47a48aa57651ac738df57.
Use the pinned SPEC-010 v0.6 R-08 to R-12 and R-103, existing
persistence code and synthetic tests. Preserve image bytes, deduplicate
by digest and enforce image budgets in the collector and archive writer.
Test both image formats, invalid inputs, ordering, limits and readback.
Scope is src/persistence, tests/persistence and this task record.
No new dependencies, model traversal, decoding, integration or merge.
Run persistence, clean-room and provenance checks. Coordinator review pending.
