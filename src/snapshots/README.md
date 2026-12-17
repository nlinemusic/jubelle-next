# T-M01-07c integration contract

SPEC-002 v0.4 provisional under DN-03. A document is an executor-owned lifetime
domain. Construct on E, prepare the initial snapshot and publish before exposing
the document. Prepare can allocate and fail before transaction commit. Publish
consumes a draft from that document and generation. No working state is exposed.
Use unique revision numbers within a document. Do not compare across domains.

* [confirm] R-13/R-24. E registers non-owning subscribers lasting through close.
  Callbacks only record and enqueue. The borrowed summary is valid through delivery.
  Pending represents up to 64 region classes per key. For larger sets the injected
  subscriber must union the full summary or conservatively dirty a whole class.
  Consume once per frame tick on E and acquire the latest snapshot then.
* [confirm] R-15/R-19/R-32. Assign distinct slots to simultaneous acquisitions
  (128 per document, no RT use). An overlapping claim is a contract failure.
  Use forJob when changing job kinds. Run inspect periodically on the serialized
  cleanup lane even when idle. Its sampled metrics count the cell and pinned
  revisions once each. Size estimates come from the model. Provision diagnostic
  tickets for peak simultaneous handles. Excess handles stay valid and report
  untracked until dropped but lack age, size and long-hold reporting.
* [confirm] R-21/R-22. One derived bundle per revision. Supply a pure immutable
  result and certify reuse only for an unaffected bundle available at preparation.
  A late computation on an older revision does not update its successor.
* [confirm] R-25 to R-31. Use makeNode for every large immutable payload and
  child, including derived values. Plain shared pointers with synchronous deep
  deleters are unsuitable. The allocator may release small control blocks on E.
  Bound each local destructor and child fanout. Presentation-affine resources
  need an injected destructor posting release to their owner. No GPU backend here.
  schedule must signal asynchronously in bounded time, coalesce concurrent wakes
  and arrange another batch after a wake during execution. Use the same explicit
  pump without threads in single-thread mode. Never overlap batch and inspect.
  Keep services and domain alive after close until all callers, drafts, jobs,
  references and scheduled work have finished. An empty queue alone is insufficient.
* [confirm] R-33. History normally holds operations. If retaining a snapshot,
  call accountHistory on E and keep its counted handle until eviction.

Run jubelle_snapshots_tests with --bench for synthetic nanosecond samples.
Allocation precedes publish timing. The loaded loop targets 1 kHz with 16
readers, sampling up to 100000 acquisitions each. Baseline uses the same target rate. All readers complete a warm-up acquisition before timing. Compare the reported actual rate and p99 change across repeated runs on a dedicated host.
Synthetic close drains the remaining queue. This does not qualify RD-1,
scheduler delay under load, platform budgets or subscriber behavior in production.

## Frame delivery (SPEC-002-R-24)

Create one stable FrameSubscription per document and supersession key on E
before the first publication. It registers itself. Keep the subscription and
its target alive through close. Call frameTick on E with the same increasing
frame number for every key, including frames with no new edits. A duplicate
or older tick does nothing. Even an empty region mask can carry a new revision.

The injected FrameTarget must enqueue without blocking. On success it owns
the submitted work and must preserve coverage when replacing an older job.
On rejection it must release the handle. The subscription carries all dirty
bits forward and acquires a fresh snapshot on the next tick. A pending tick
after close drops the pending mask without submitting. This adapter uses the
64 region classes described above and never retains a borrowed summary.
