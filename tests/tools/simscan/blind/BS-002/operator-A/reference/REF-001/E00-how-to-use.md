# REF-001 / E00: How to use this reference set

**Status:** REF-001, 27 Dec 2026. Applies with SPEC-906 v0.7 R-137 CT-3 counting rules X1 to X3 (approved, OD-927) and, once approved, v0.8's rule that X2 and X3 may cite only an entry of the reference set in force.

## What an entry gives
Each entry has four parts.
1. **Summary**: the method or convention in this set's own words. It is not a quotation of any source and is not itself an authority; the authority is the cited source.
2. **Defining operations (X2) / established convention (X3)**: the only features an operator may leave uncounted by citing the entry. Each item is numbered (for example `E03-D2`) so that an evidence record can cite it by entry, item and the source section given beside it.
3. **Optional choices (always counted)**: features that remain free when the method is used. Each is numbered (for example `E03-O4`). A shared optional choice is counted under CT-3 kinds (a) to (g) with reason `beyond-cited-presentation` (X2) or `no-cited-convention` (X3), unless the quoted text or a standard gives it (X1, with its own source).
4. **Citations**: author, title, edition, section; or standard number and section; with a public URL where one exists.

## Rules that apply to every entry
- **No entry excuses a whole routine.** An entry excludes only its numbered defining items. Everything else in the matched region is examined and counted as SPEC-906 R-137 requires.
- **The entry must fit the task.** If the quoted text does not name the method, the operator still records why this method is standard for this exact task (X2). An entry does not say that a method was the only reasonable choice.
- **Names are never excluded by an entry.** No entry of this set makes a function, type, member, constant or distinctive variable name a defining operation. Names are excluded only by X1 (a standard or the standard library requiring the exact name, for example `begin`/`end` for a range-for loop; see E29).
- **Values are excluded only where the entry says so and only with the source.** For example, the 64-character alphabet of RFC 4648 (E18) or the CRC parameters of a named catalogue variant (E21) are fixed by the standard **only when the quoted text or the format requires that variant**; a tolerance, cutoff, buffer size or limit is otherwise always counted.
- **An order is excluded only when the entry lists it.** Defining orders are those where one operation needs another's result. Conventional orders (X3) are listed explicitly; any other order is counted, even when a cited presentation shows it.
- **Appearance in a cited presentation is not enough.** Several entries list as optional a choice that the cited textbook happens to show (for example sentinels in a merge, 1-based heap indices, an inclusive upper bound). That the book shows it does not make it part of the method (SPEC-906 X2).
- **When unsure, the feature is counted** (`counted-in-doubt`, CT-3 counting rules item 6), and if the doubt could change the class the operator answers `unsure`.
- **Shared defects, redundant steps and unusual constructs** (CT-3 (g)) are never excluded by an entry; an exclusion that would suppress one needs independent review (CT-3 counting rules item 9 (c)).

## Citation status
Citations were written from the session's knowledge of the published sources; those checked against a publisher's or author's public table of contents during this session say so. Every other section or clause number is marked **[verify citation]**. Under SPEC-906 R-140 item 3 a citation can support an exclusion only if it can be checked in the copy of the source held with the set; the person assembling the calibration material should check each marked citation against that copy (and correct it in REF-002 if wrong) before the set is used. Sources that cost money (ISO standards, books) fall under C-906-26 and COM-050: whether they may be held in the VE is an owner decision `[owner]`.

## Clean-room note
All entries describe public, general computer-science methods (CLEANROOM.md §1 items 3, 4 and 6). No program's source code was read. Entries describe methods in their own words and copy no text from the cited sources.
