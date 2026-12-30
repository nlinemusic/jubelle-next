# REF-001 / E24: Gregorian calendar arithmetic (leap years, day numbers, month lengths)

## Summary
In the Gregorian calendar a year is a leap year if it is divisible by 4, except that years divisible by 100 are not, except that years divisible by 400 are. Months have 31, 28 (29 in leap years), 31, 30, 31, 30, 31, 31, 30, 31, 30 and 31 days. Converting a date to a running day count (and back) is done either by summing whole years, leap days and month lengths, or by a closed formula that treats March as the first month of a "computational year" so that February's leap day falls at the end, splitting the count into 400-year eras of 146 097 days (Fliegel and Van Flandern 1968; Hinnant; Dershowitz and Reingold ch. 2).

## Defining operations and standard-fixed content
- **E24-D1 (X1/X3):** the leap-year rule with its divisors 4, 100 and 400; the month lengths; the 146 097-day 400-year cycle (entailed by the rule by arithmetic). ISO 8601-1:2019 (Gregorian calendar as reference); Dershowitz and Reingold ch. 2. Status: `citable` (REF-002).
- **E24-D2 (X2, closed form):** shifting the year so that it starts in March (January and February counted in the previous year), splitting the shifted year into a 400-year era (146 097 days) and a year-of-era, and computing the day-of-year from the shifted month by some linear formula with floor division. Fliegel and Van Flandern 1968; Hinnant. Only these steps are defining; the particular month formula and its coefficients, and the epoch offset, are optional (E24-O8, E24-O1), even when both sides match a published formula. Status: `citable` (REF-002).
- *(E24-D3 moved to E24-O9 by A-REFSET-002, REF-002: no free source opened states the summing form; see VERIFY-1.)*

## Optional choices (always counted)
- **E24-O1** Epoch (1970-01-01, 0001-01-01, 1900-01-01, Julian Day Number, Modified Julian Day) when the quoted text does not give one.
- **E24-O2** Month-length representation: table literal (its name and layout, 0- or 1-based, with or without a leading zero entry), cumulative-days table, formula, switch.
- **E24-O3** Handling of years before 1 or before 1582 (proleptic Gregorian or not), negative years and floor division for negatives.
- **E24-O4** Validation of out-of-range months and days and its error policy.
- **E24-O5** Names (`isLeap`, `daysInMonth`, `daysFromCivil`, `era`, `doe`, `yoe`, `doy`, `mp`) and integer types.
- **E24-O6** Expression forms of the leap test (nested ifs, single Boolean expression, bit tests for divisibility by 4) and the order of its three tests, where results are equal.
- **E24-O7** Helper boundaries (date struct, separate conversion functions, combined date-time).
- **E24-O8** The coefficients of the month-to-day-of-year formula (for example a 153/5 or a 367/12 form, a table, or a loop) and any offset constant tied to the epoch. A shared published formula with all its constants is evidence to be counted, not excused; if the operator believes it is forced, the doubt rule (CT-3 counting rules item 6) applies.
- **E24-O9** *(was E24-D3; moved by A-REFSET-002, REF-002)* Summing form: adding 365 per year plus the count of leap days before the year (y/4 − y/100 + y/400 for the previous year), plus cumulative month lengths, plus the day. Counted: no verified free source.

## Citations
- E. M. Reingold, N. Dershowitz, *Calendrical Calculations: The Ultimate Edition*, 4th ed., Cambridge University Press, 2018, ch. 2 "The Gregorian Calendar". [verify citation] paid-only (OD-930: not relied on)
- H. F. Fliegel, T. C. Van Flandern, "A machine algorithm for processing calendar dates", *Communications of the ACM* 11(10):657, 1968.
- H. Hinnant, "chrono-Compatible Low-Level Date Algorithms" (days_from_civil, civil_from_days, weekday_from_days), public web page. https://howardhinnant.github.io/date_algorithms.html [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E24-D1 (is_leap, month-length tables, 146 097-day era) and E24-D2 (days_from_civil) (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
- ISO 8601-1:2019, *Date and time — Representations for information interchange — Part 1: Basic rules* (Gregorian calendar as the calendar of reference). [verify citation] paid-only (OD-930: not relied on)
- G. Klyne, C. Newman, RFC 3339, *Date and Time on the Internet: Timestamps*, IETF, July 2002, Appendix C "Leap Years". https://www.rfc-editor.org/rfc/rfc3339 (A-REFSET-002: opened; gives the leap rule and, in §5.7, month lengths, but not the 400-year cycle; not relied on)
