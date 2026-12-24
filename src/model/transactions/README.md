# Model transactions (T-M01-06h, initial stage)

Owner authorized GPT to take over unfinished M01 implementation on 21 Dec 2026,
with independent Claude review afterward. This branch starts from the green
06g commit 2dffefef (pending coordinator acceptance). The runtime snapshot
implementation and tests are copied without changes from the reviewed 07c
commit 0a59099; the branch does not merge either implementation into main.

The writer alone publishes validated revisions. Preparation mutates a private
persistent Score, checks the actual preconditions, and allocates all subscriber
queue nodes before publication. Each subscriber consumes snapshots in commit
order without executing its own subscriber logic on the writer.

Background requests use provisional_id(i) for i in [0, provisional_count).
Tokens are remapped by the writer, including ownership lists, reference fields,
anchors and Set values; background allocation primitives are refused.
The extreme top of the ID range is checked for overlap with real IDs.

Undo and redo replay exact primitives, retaining the allocator high-water
mark. A history manager and its policy are outside this layer. Save stamps
publish separately and never create Undo steps.

Outstanding:
- SPEC-001-R-180: general transactions conservatively validate the full
  document. Restricted paths cover metadata, allocation and the isolated
  pitch edits described below.
  Existing validator layers remain for older unit fixtures. Production
  document creation and save use the complete document validator.
- SPEC-001-R-176/R-178: broad dirty regions (both old and new full-flow
  ranges) are safe for consumers; narrow per-staff invalidation is later.
- SPEC-002-R-31: publication accounting is a lower-bound estimate pending
  measurement of exclusive persistent node sizes. R-183/R-184 performance
  and reclamation budgets require the reference scores.
- SPEC-001-R-007: Save As document-ID and history policy needs confirmation in
  the history layer. Queue and reader handles have to be released before
  destruction of the runtime domain, as in the reviewed snapshot API.

## T-M01-06i isolated pitch validation

ModelDocument starts with a fully validated score. After a single successful
note_pitch Set, validation reads the resulting object, event and reverse
references. A pitched note alone in its event, without a written override,
string assignment or tie in either direction, needs only rational and
concert-range checks. A pitch Set cannot alter pitch kind, ownership,
timing or references. If any condition fails, the full validator determines
the outcome and supplies diagnostics. Check level 2 always uses full
validation. Mixed edits and ReplaceItems stay on the general path.
Undo, redo and rebases all apply the same preconditions and checks.
