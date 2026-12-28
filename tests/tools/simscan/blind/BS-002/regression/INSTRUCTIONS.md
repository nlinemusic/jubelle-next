# Classification package RS-002

This package holds 204 items for classification under the rules version named below. Work from this
package only: its items, and the reference material in reference/
(SPEC-906 v0.8 and the whole of reference set REF-001, R-140 item 3). Do not
open the project repository, any other package or any other material, and
do not communicate with any other operator about these items until every
answer has been handed in.

## What each item is

Each file under items/ is one candidate: a region of our code (one part, or
two parts in two different files of ours) and the corpus-side function or
block it matched, with the matched lines marked *. The lane, the span and
the longest type-1 stretch were measured by the tooling (R-137 Rules); do
not judge them again. Each item carries two plain-language descriptions,
each to be quoted verbatim:

- our side's job: the quoted text that CT-5 and the CT-3 counting rules
  use, and our side's description for CT-5A (R-137, R-139 item 1);
- the corpus side's job: the description of the corpus-side function, the
  corpus side's description for CT-5A.

The two descriptions may be the same text or different texts; that says
nothing about an item.

## The reference set

reference/REF-001/ is the reference set in force (R-140 item 3). Read
reference/REF-001/E00-how-to-use.md, INDEX.md, VERSION and CHECK.md first.
An X2 or X3 exclusion may cite only an item of REF-001 (by entry and item,
for example REF-001/E03-D1, with the source and section it names) or a
source admitted under R-76 (b) or (e), and only within the item's defining
operations or convention; an optional choice (an On item) stays counted.
Only REF-001 items without a `[verify citation]` mark and not `paid-only`
may support an exclusion: cite an item only through a citation of it that
carries neither mark; an item with no such citation supports no exclusion,
and the feature is counted. Any other citation for X2 or X3 is void and the
feature is counted. Record the reference-set version (REF-001) in every
entry.

## What to do

1. Classify every item by the tests of R-137 of SPEC-906 v0.8, in the order
   CT-1 to CT-7 (CT-4 before CT-5, CT-5A and CT-6), applying the CT-3
   counting rules (X1 to X3, items 1 to 9) and the Rules paragraph (the
   type-1 review; `unsure`).
2. Record, for every item, the evidence that R-138 requires (in the answer
   file, one entry per item, the fields of the template), including every
   counted decision with its kinds, occurrences, our lines and its reason,
   every excluded feature with its exclusion and its REF-001 item or other
   admitted source, the unique decision total and the counts by kind; for
   CT-5, the mapping to the quoted words and the alternatives considered;
   for CT-5A, both quoted descriptions, the inputs, result and rule of
   each with the quoted words, and the job relation found (same, related
   or different) with the case that decided it.
3. Where the rules make a classification disputed (an `unsure` answer, for
   example where CT-5A finds the jobs related; a type-1 stretch of at least
   t with F0 or F1; an exclusion of the kind of counting rule 9), record the
   class you would propose and mark the entry `disputed`; do not resolve it
   yourself (R-140).
4. Work through the items in the order of the file names. Hand in the
   completed answer file to the coordinator; keep no other copy.

Items are independent: classify each on its own evidence. Two items may
show the same corpus-side function; that says nothing about either.

## Files

- items/NNN.md: the items, in the order you should take them.
- ANSWERS-TEMPLATE.json: one entry per item, in the same order; fill it in.
- reference/: SPEC-906 v0.8 (reference/specs/) and reference set REF-001
  (reference/REF-001/), unchanged copies.

## Rules version

The coordinator tells you which version of the classification tests to
apply: SPEC-906 v0.7 or v0.8 (R-139 item 5). Write it in the "rules" field
at the top of the answer file and in every entry.

- Under v0.8, follow this sheet as written.
- Under v0.7, apply v0.7's R-137 and R-138 from the copy of SPEC-906 v0.7
  and the reference set for v0.7 that the coordinator gives you, not
  reference/: the quoted text of CT-5 and the CT-3 counting rules is the
  corpus side's job (as v0.7 R-139 item 1 provides); our side's job, CT-5A
  and the "ct5a" fields of the template are not used.
