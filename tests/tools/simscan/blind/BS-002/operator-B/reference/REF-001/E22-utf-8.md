# REF-001 / E22: UTF-8 encoding and decoding (RFC 3629, Unicode)

## Summary
UTF-8 writes each Unicode scalar value (U+0000 to U+10FFFF, excluding the surrogates U+D800 to U+DFFF) as one to four bytes. The number of bytes depends on the value's range (up to U+007F one byte, up to U+07FF two, up to U+FFFF three, otherwise four). The first byte carries a length prefix of high bits followed by the value's most significant bits; each continuation byte has the bit pattern 10 followed by six value bits. A decoder must reject overlong forms, surrogate values, values above U+10FFFF and malformed sequences.

## Defining operations and standard-fixed content
- **E22-D1 (X1):** the value ranges and their byte counts, the lead-byte prefixes (0xxxxxxx, 110xxxxx, 1110xxxx, 11110xxx), the continuation pattern 10xxxxxx, the most-significant-first placement of value bits, and the prohibition of surrogates, overlongs and values above 0x10FFFF (RFC 3629 §3 and §4; Unicode §3.9 D92, Tables 3-6 and 3-7). The numeric boundaries 0x7F, 0x7FF, 0xFFFF, 0x10FFFF, 0xD800–0xDFFF and the prefix masks follow from these and are X1 when the quoted text requires UTF-8.
- **E22-D2 (X2):** encoding by range test then shift-and-mask into the lead and continuation bytes; decoding by classifying the lead byte, checking and accumulating continuation bytes six bits at a time, then validating the result.

## Optional choices (always counted)
- **E22-O1** Error policy on malformed input: replace with U+FFFD (and how many replacements per bad sequence; the Unicode "maximal subpart" practice of §3.9 is X1 only when the quoted text asks for it), stop with an error, skip, throw; the error codes or messages.
- **E22-O2** Error policy on encoding invalid values (surrogates, out of range).
- **E22-O3** Validation method: range checks after decoding, the second-byte range table of Unicode Table 3-7, a DFA, a lookup table for lead-byte lengths (its name, layout and values beyond those D1 fixes).
- **E22-O4** Interface: pointer and length, iterators, `std::string_view`, out parameter for consumed length, returning a pair or struct; streaming state.
- **E22-O5** Handling of a byte-order mark; treatment of U+0000; CESU-8 or modified UTF-8 tolerance.
- **E22-O6** Names (`encodeUtf8`, `decode`, `cp`, `lead`, `cont`, `kReplacement`), and helper boundaries (`isContinuation`, `sequenceLength`).
- **E22-O7** Expression forms: masks written as hex versus binary literals versus shifts, order of range tests (ascending or descending).

## Citations
- F. Yergeau, RFC 3629, *UTF-8, a transformation format of ISO 10646*, IETF, November 2003 (STD 63): §3 "UTF-8 definition", §4 "Syntax of UTF-8 Byte Sequences", §10 "Security Considerations". https://www.rfc-editor.org/rfc/rfc3629
- The Unicode Consortium, *The Unicode Standard, Version 15.1.0*, 2023, ch. 3 "Conformance", §3.9 "Unicode Encoding Forms" (D92 UTF-8; Table 3-6 UTF-8 bit distribution; Table 3-7 well-formed UTF-8 byte sequences; U+FFFD substitution of maximal subparts). https://www.unicode.org/versions/Unicode15.1.0/ [verify citation]
