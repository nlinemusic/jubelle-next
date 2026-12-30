# REF-001 / E26: Parsing ISO 8601 / RFC 3339 dates and times

## Summary
ISO 8601 writes dates largest unit first: year, month and day (for example 2026-12-27 in extended form, 20261227 in basic form), with times as hour, minute and second after a `T`, optional decimal fractions, and an optional zone designator `Z` or ±hh:mm. RFC 3339 is a strict internet profile of it, defined by a grammar. A parser reads fixed-width digit fields in that order, checks separators, and validates ranges.

## Defining operations and standard-fixed content
- **E26-D1 (X1):** the field order (year, month, day, hour, minute, second), field widths, separators (`-`, `:`, `T`, `Z`, `+`, `-`), decimal fraction placement and the zone-offset form, exactly as the standard or profile named by the quoted text gives them (RFC 3339 §5.6 grammar; ISO 8601-1:2019). The field ranges of RFC 3339 §5.7 (month 01–12, day by month and leap year, hour 00–23, minute 00–59, second 00–60 for leap seconds) are X1 under RFC 3339. *(Narrowed by R-REFSET-001 under OD-930: ISO 8601-1:2019 is paid, so the X1 allowance covers only what RFC 3339 §5.6–5.7 fixes, or what the quoted text itself states; any other ISO 8601 form or rule is E26-O1.)* Status: `citable` (REF-002).
- *(E26-D2 moved to E26-O8 by A-REFSET-002, REF-002: RFC 3339 gives the grammar, not a reading procedure; see VERIFY-1.)*

## Optional choices (always counted)
- **E26-O1** Which subset of ISO 8601 is accepted (basic and extended forms, week dates, ordinal dates, reduced precision, lower-case `t`/`z`, space instead of `T` as RFC 3339 §5.6 note allows) when the quoted text does not say.
- **E26-O2** Fraction handling: number of digits kept, rounding or truncation, storage unit.
- **E26-O3** Leap-second handling (accept 60, reject, clamp); `-00:00` handling.
- **E26-O4** Parsing technique: hand-written cursor, `sscanf`/`std::from_chars`, regular expression, state machine; helper boundaries (`readDigits(n)`, `expect(ch)`).
- **E26-O5** Error policy and reporting (position of failure, codes, messages, exceptions, optional).
- **E26-O6** Result type and its member names and member order, including the order of members holding year, month, day, hour, minute and second. *(Narrowed by R-REFSET-001: the earlier X3 allowance for that order is removed. The standard fixes the order of fields in the text representation; SPEC-906 X3 says an order in which a standard lists items does not establish a convention for storing them.)*
- **E26-O7** Function and variable names; whitespace tolerance.
- **E26-O8** *(was E26-D2; moved by A-REFSET-002, REF-002)* Sequential reading of digit fields and separators in the standard's order, converting each field to a number, then range validation. Counted: no verified free source states a procedure.

## Citations
- G. Klyne, C. Newman, RFC 3339, *Date and Time on the Internet: Timestamps*, IETF, July 2002, §5.6 "Internet Date/Time Format", §5.7 "Restrictions", §5.8 "Examples". https://www.rfc-editor.org/rfc/rfc3339 [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) §5.6–5.7 for E26-D1 (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
- ISO 8601-1:2019, *Date and time — Representations for information interchange — Part 1: Basic rules*, clause 5 (date and time representations). Not freely available (C-906-26). [verify citation] paid-only (OD-930: not relied on)
