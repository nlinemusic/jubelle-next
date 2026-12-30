# Classification package RS-003

This package holds 406 items for classification under the rules version named below. Work from this
package only: its items, and the reference material in reference/
(SPEC-906 v0.9 and the whole of reference set REF-002, R-140 item 3). Do not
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
  use (counting rule 10 included), and our side's description for CT-5A
  (R-137, R-139 item 1);
- the corpus side's job: the description of the corpus-side function, the
  corpus side's description for CT-5A.

The two descriptions may be the same text or different texts; that says
nothing about an item. Where a record needs a description ID (CT-5, CT-5A,
counting rule 10), use the item's ID.

## The reference set

reference/REF-002/ is the reference set in force (R-140 item 3). Read
reference/REF-002/E00-how-to-use.md, INDEX.md, VERSION, CHECK.md, VERIFY-1.md
and VERIFY-2.md first. An X1, X2 or X3 exclusion may cite a reference-set
item (by entry and item, for example REF-002/E03-D1, with the source and
section it names) only when the item is **citable**: its own line states
`citable`, and the exclusion rests on a citation of it marked `[verified]`.
A citation marked `title-only`, `unverified`, `paid-only`, `[verified-1]`,
`[verify-failed-2]` or `[verify citation]`, or carrying no mark, supports
nothing, and an item marked `not citable`, and every optional (On) item,
supports no exclusion: the feature is counted. An X2 or X3 exclusion may
otherwise cite only a source admitted under R-76 (b) or (e), and only
within the item's defining operations or convention. Any other citation is
void and the feature is counted. Record the reference-set version (REF-002)
in every entry.

## What to do

1. Classify every item by the tests of R-137 of SPEC-906 v0.9, in the order
   CT-1 to CT-7 (CT-4 before CT-5, CT-5A and CT-6), applying the CT-3
   counting rules (X1 to X3; items 1 to 10, with the ordinary-convergence
   rules OC-1 to OC-3 of item 10 and its conditions (a) to (h)) and the
   Rules paragraph (the type-1 review; `unsure`).
2. Record, for every item, the evidence that R-138 requires (in the answer
   file, one entry per item, the fields of the template), including every
   counted decision with its kinds, occurrences, our lines and its reason;
   every excluded feature with its exclusion and its REF-002 item or other
   admitted source; every feature not counted under item 10 with its rule
   and case, the quoted words or stated range and the item's ID; the
   unique decision total, the counts by kind, the number of features not
   counted under item 10, and the class the item would have with every
   such feature counted; for CT-5, the mapping to the quoted words and the
   alternatives considered; for CT-5A, both quoted descriptions, the
   inputs, result and rule of each with the quoted words, and the job
   relation found (same, related or different) with the case that decided
   it.
3. Where the rules make a classification disputed (an `unsure` answer, for
   example where CT-5A finds the jobs related; a type-1 stretch of at least
   t with F0 or F1; an exclusion of the kind of counting rule 9; and the
   automatic reviews of R-140 item 1 (l): a class that item 10 lowers, and
   an F0 reached only because item 10 removed the last otherwise countable
   choice), record the class you would propose, mark the entry `disputed`
   and name the reviews in "dispute_grounds"; do not resolve it yourself
   (R-140).
4. Work through the items in the order of the file names. Hand in the
   completed answer file to the coordinator; keep no other copy.

Items are independent: classify each on its own evidence. Two items may
show the same corpus-side function; that says nothing about either.

## Files

- items/NNN.md: the items, in the order you should take them.
- ANSWERS-TEMPLATE.json: one entry per item, in the same order; fill it in.
- reference/: SPEC-906 v0.9 (reference/specs/) and reference set REF-002
  (reference/REF-002/), unchanged copies.

## Rules version

The coordinator tells you which version of the classification tests to
apply: SPEC-906 v0.8 or v0.9 (R-139 item 5). Write it in the "rules" field
at the top of the answer file and in every entry, and the reference set you
used in "reference_set_version".

- Under v0.9, follow this sheet as written, with REF-002.
- Under v0.8, apply v0.8's R-137 and R-138 from the copy of SPEC-906 v0.8
  that the coordinator gives you, with reference set REF-001
  (reference/REF-001/, an unchanged copy) instead of REF-002, and v0.8's
  reading of its marks: an item supports an exclusion only through a
  citation of it with neither a `[verify citation]` mark nor `paid-only`.
  Counting rule 10 and the "item10" fields of the template are not used.
