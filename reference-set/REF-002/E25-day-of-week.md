# REF-001 / E25: Day of the week

## Summary
The weekday of a Gregorian date is a day count modulo 7, offset so that a known date has its known weekday. Common methods: take a running day number (E24) modulo 7; Zeller's congruence, which treats January and February as months 13 and 14 of the previous year and combines the day, a month term, the year within the century and the century; and table-based variants with a per-month offset table.

## Defining operations (X2) and conventions (X3)
- **E25-D1 (X2):** reduction of Zeller's combination of day, month term, year and century terms modulo 7, with the January/February shift to the previous year. Zeller 1887; RFC 3339 Appendix B. Reducing a running day count modulo 7 is E25-O7 *(narrowed by A-REFSET-002, REF-002)*. Status: `citable` (REF-002).
- **E25-D2 (X1):** the C library's `tm_wday` uses Sunday = 0 (ISO/IEC 9899 [time]; free public draft N2310); using `tm_wday` with that numbering is X1. *(Narrowed by R-REFSET-001 under OD-930: ISO weekday numbering, Monday = 1 to Sunday = 7, was cited only to ISO 8601-1:2019, which is paid; it is now E25-O6.)* Status: `citable` (REF-002).

## Optional choices (always counted)
- **E25-O1** Method choice when the quoted text does not name one.
- **E25-O2** Numbering (Sunday = 0, Monday = 0, Monday = 1, Saturday = 0 as Zeller's original) and names of weekdays or enumerators.
- **E25-O3** Per-month offset table (its values follow from the method, but its name, layout, and whether it is a table or a formula are counted).
- **E25-O4** Handling of negative remainders, of dates before 1582, of invalid dates.
- **E25-O5** Function names and interface (`dayOfWeek`, `weekday`, `zeller`), integer types.
- **E25-O6** *(was part of E25-D2)* ISO weekday numbering, Monday = 1 to Sunday = 7; excluded only under X1 when the quoted text states the numbering.
- **E25-O7** *(was part of E25-D1; moved by A-REFSET-002, REF-002)* Reducing a running day count modulo 7 to get the weekday. The one free source cited (RFC 3339 Appendix B) gives only the Zeller-style form, and an item may rest only on one citation that supports all of it, so this form is counted.

## Citations
- C. Zeller, "Kalender-Formeln", *Acta Mathematica* 9:131–136, 1887. [verify citation]
- G. Klyne, C. Newman, RFC 3339, IETF, 2002, Appendix B "Day of the Week". https://www.rfc-editor.org/rfc/rfc3339 [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for the narrowed E25-D1 (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
- E. M. Reingold, N. Dershowitz, *Calendrical Calculations: The Ultimate Edition*, 4th ed., Cambridge University Press, 2018, ch. 1 (day of the week from the fixed day number). [verify citation] paid-only (OD-930: not relied on)
- ISO 8601-1:2019 (calendar week and day-of-week numbering). [verify citation] paid-only (OD-930: not relied on)
- ISO/IEC 9899:2018, *Programming languages — C*, §7.27 (date and time, `struct tm`). [verify citation]
- *(added by R-REFSET-001)* For ISO/IEC 9899 [time], the free public draft WG14 N2310 (C17), §7.27 (`struct tm`, `tm_wday` with Sunday = 0), https://www.open-std.org/jtc1/sc22/wg14/www/docs/n2310.pdf (dated 6 Nov 2018) [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E25-D2 (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
