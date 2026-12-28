# REF-001 / E19: Hexadecimal (base 16) encoding and parsing

## Summary
Each byte is written as two hexadecimal digits, high four bits first, using the digits 0–9 and letters A–F (or a–f). Parsing a hexadecimal number accumulates digits most significant first, multiplying the running value by 16 (shifting left by four) and adding each digit's value.

## Defining operations and standard-fixed content
- **E19-D1 (X1, standard):** RFC 4648 §8 fixes the base 16 alphabet (upper-case letters) and the high-nibble-first order, when the quoted text requires base 16 per RFC 4648. C and C++ formatting with `%02x`/`%02X` or `std::hex`, and parsing with `strtol`/`std::from_chars` base 16, are X1 (language standard library).
- **E19-D2 (X2):** splitting a byte into its two four-bit halves by shift and mask; mapping a digit to its value by range (0–9, A–F, a–f); accumulation by ×16 (or `<< 4`) plus digit. Knuth vol. 2 §4.4 (radix conversion).

## Optional choices (always counted)
- **E19-O1** Upper or lower case when the quoted text does not say (RFC 4648 §8 uses upper case; the quoted text must ask for RFC 4648 base 16 for this to be X1).
- **E19-O2** Digit table literal versus arithmetic (`'0' + v`, `'A' + v - 10`); name of the table.
- **E19-O3** Parsing: acceptance of a `0x` prefix, of mixed case, of whitespace; overflow checks and their limit; odd-length input; invalid-digit marker value and error mechanism.
- **E19-O4** Separators between bytes, grouping, line length.
- **E19-O5** Names, helper boundaries (`nibble`, `hexDigit`, `fromHex`), return type.

## Citations
- S. Josefsson, RFC 4648, IETF, 2006, §8 (base 16 encoding). https://www.rfc-editor.org/rfc/rfc4648
- D. E. Knuth, *The Art of Computer Programming*, vol. 2, *Seminumerical Algorithms*, 3rd ed., Addison-Wesley, 1997, §4.4 (radix conversion). [verify citation] paid-only (OD-930: not relied on)
- ISO/IEC 14882:2020, [charconv] (`std::from_chars`, `std::to_chars`). https://eel.is/c++draft/charconv
