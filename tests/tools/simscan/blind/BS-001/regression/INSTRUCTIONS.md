# Classification package RS-001

This package holds 80 items for classification under the rules version named below. Work from this
package, the SPEC-906 version named below and the reference set given to you (R-140 item 3) only.
Do not open the project repository, any other package or any other
material, and do not communicate with any other operator about these items
until every answer has been handed in.

## What each item is

Each file under items/ is one candidate: a region of our code (one part, or
two parts in two different files of ours) and the corpus-side function or
block it matched, with the matched lines marked *. The lane, the span and
the longest type-1 stretch were measured by the tooling (R-137 Rules); do
not judge them again. Each item carries the plain-language description of
the corpus-side function: at this calibration it is the quoted text that
CT-5 and the CT-3 counting rules use (R-137), quoted verbatim.

## What to do

1. Classify every item by the tests of R-137, in the order CT-1 to CT-7,
   applying the CT-3 counting rules (X1 to X3, items 1 to 9) and the Rules
   paragraph (CT-4 before CT-5 and CT-6; the type-1 review; `unsure`).
2. Record, for every item, the evidence that R-138 requires (in the answer
   file, one entry per item, the fields of the template), including every
   counted decision with its kinds, occurrences, our lines and its reason
   from the list of counting rule 7, every excluded feature with its
   exclusion and source in the reference set (edition, section,
   proposition), the unique decision total and the counts by kind, and,
   for CT-5, the mapping to the quoted words and the alternatives
   considered.
3. Where the rules make a classification disputed (an `unsure` answer, a
   type-1 stretch of at least t with F0 or F1, an exclusion of the kind of
   counting rule 9), record the class you would propose and mark the entry
   `disputed`; do not resolve it yourself (R-140).
4. Work through the items in the order of the file names. Hand in the
   completed answer file to the coordinator; keep no other copy.

Items are independent: classify each on its own evidence. Two items may
show the same corpus-side function; that says nothing about either.

## Files

- items/NNN.md: the items, in the order you should take them.
- ANSWERS-TEMPLATE.json: one entry per item, in the same order; fill it in.

## Rules version

The coordinator tells you which version of the classification tests to
apply: SPEC-906 v0.5, v0.6 or v0.7 (R-139 item 5). Apply that version's
R-137 and R-138 throughout, and write it in the "rules" field at the top of
the answer file and in every entry. Where these instructions name a rule
that the version you apply does not have (for example the counting rules
X1 to X3 before v0.6), leave that step out.
