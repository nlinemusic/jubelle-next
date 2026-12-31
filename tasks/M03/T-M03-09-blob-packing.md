# T-M03-09 · Pack opaque values for one native save

Owner-directed independent work on impl/m03-t09-blob-packing.
Use 95086be11cd5e738f5d36f6016bcc92bc5ad04a1 as the provisional
M03 compatibility base only. Coordinator review remains outstanding.
No merge or change to integration status.

Use the implementation repository's pinned SPEC-010 v0.6 R-08 to R-12
and existing native metadata and archive APIs. Implement a per-save
collector for opaque bytes with stable digest references, deterministic
order and limits. Test repeated and distinct binary values, ownership,
failure atomicity and writer round trips. Only src/persistence and
tests/persistence plus this task record. No new dependencies.
Run persistence tests, provenance and clean-room checks.
