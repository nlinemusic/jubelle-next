# REF-001 / E23: Roman numerals

## Summary
In the usual modern form, a whole number from 1 to 3999 is written with the letters I, V, X, L, C, D and M (1, 5, 10, 50, 100, 500, 1000), using subtractive pairs IV, IX, XL, XC, CD and CM for 4, 9, 40, 90, 400 and 900, and no letter repeated more than three times in a row. Conversion to Roman takes, greedily from the largest, as many of each value (including the six subtractive pairs) as fit. Conversion from Roman adds each letter's value, subtracting it instead when a larger value follows.

## Defining operations and established convention
- **E23-D1 (X1, standard):** the seven letters and their values as the Unicode Standard's Number Forms characters and their numeric values give them (Unicode §22.3; the character database). *(Narrowed by R-REFSET-001 under OD-930: the six subtractive pairs and the three-repeat limit were cited only to the Chicago Manual of Style, which is paid; they are now E23-O8.)* Status: `citable` (REF-002).
- *(E23-D2 moved to E23-O9 by R-REFSET-001 under OD-930: no free public source for the greedy conversion was checked; its cited sources are paid.)*
- *(E23-D3 moved to E23-O7 by R-REFSET-001.)*

## Optional choices (always counted)
- **E23-O1** Table layout: two parallel arrays, an array of pairs, per-digit tables (units, tens, hundreds, thousands strings), a switch; the table's name; whether subtractive pairs are in the table or computed.
- **E23-O2** Upper versus lower case output; use of Unicode Roman numeral characters (U+2160 block).
- **E23-O3** Error policy for zero, negatives, values above the limit, invalid letters, non-canonical input (IIII, IC, VX); accepting or rejecting non-canonical forms when parsing.
- **E23-O4** Parsing method (right-to-left accumulate, lookahead, pair-table match) beyond D2; validation by re-encoding and comparing.
- **E23-O5** Names (`toRoman`, `romanNumeral`, `kValues`, `kSymbols`), return type, helper boundaries.
- **E23-O6** Extensions (vinculum for thousands, apostrophus) and their representation.
- **E23-O7** *(was E23-D3; moved by R-REFSET-001)* The accepted range and its limit value (for example 3999). No cited free source states the limit as a value, and the conventional source is paid-only; the limit is excluded only under X1 when the quoted text gives it (SPEC-906's own example), and the code or mechanism used on rejection is always counted.
- **E23-O8** *(was part of E23-D1)* The six subtractive pairs and the limit of three repeats (the modern standard form); excluded only under X1 when the quoted text states them.
- **E23-O9** *(was E23-D2)* to Roman: a greedy pass over the values from largest to smallest, appending the symbol while the remaining number is at least the value (which values are tabulated, for example whether the six subtractive pairs are table entries, is E23-O1 *(narrowed by R-REFSET-001)*). From Roman: a pass comparing each letter's value with the next letter's.

## Citations
- *The Chicago Manual of Style*, 17th ed., University of Chicago Press, 2017, §9.66 (Roman numerals; table of Roman and Arabic numerals). [verify citation] paid-only (OD-930: not relied on)
- The Unicode Consortium, *The Unicode Standard, Version 15.1.0*, 2023, ch. 22 "Symbols", §22.3 "Number Forms" (Roman numerals U+2160–U+2188). https://www.unicode.org/versions/Unicode15.1.0/ [verify citation] (A-REFSET-002: the chapter PDF could not be opened, the site refuses automated fetching)
- *(added by A-REFSET-002, REF-002)* The Unicode Character Database 15.1.0, UnicodeData.txt, https://www.unicode.org/Public/15.1.0/ucd/UnicodeData.txt , entries U+2160, U+2164, U+2169, U+216C–U+216F (numeric values 1, 5, 10, 50, 100, 500, 1000; compatibility decompositions to I, V, X, L, C, D, M). [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E23-D1 (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
- D. E. Knuth, *The Art of Computer Programming*, vol. 2, 3rd ed., 1997, §4.1 (positional number systems; history, contrasting non-positional Roman numerals). [verify citation] paid-only (OD-930: not relied on)
