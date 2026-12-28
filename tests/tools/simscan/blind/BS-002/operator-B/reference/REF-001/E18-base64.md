# REF-001 / E18: Base 64 encoding and decoding (RFC 4648)

## Summary
Base 64 turns each group of three bytes into four characters, each standing for 6 bits taken most significant first, using a 64-character alphabet that the standard fixes. When the input length is not a multiple of three, the last group is padded with zero bits and the output with `=` so that it is a multiple of four characters (padding may be omitted where a specification referring to RFC 4648 says so). The URL- and filename-safe variant replaces two characters of the alphabet. Decoding reverses the mapping.

## Defining operations and standard-fixed content
- **E18-D1 (X1, standard):** the alphabet and its order (RFC 4648 §4, Table 1); the URL-safe alphabet (§5, Table 2); the padding character `=` and the padding rules (§3.2, §4); most-significant-bit-first bit order within the 24-bit group (§4). These are X1 only when the quoted text or the format requires base 64 per RFC 4648 (or that variant).
- **E18-D2 (X2):** grouping input into 24-bit units, splitting each into four 6-bit indices into the alphabet, and handling a final group of one or two bytes by producing two or three characters plus padding. Decoding: mapping each character back to its 6-bit value and reassembling bytes.

## Optional choices (always counted)
- **E18-O1** Representation of the alphabet: one string literal, an array of characters, split literals, a computed mapping; the **name** of the table; its subdivision; any terminator or sentinel (RFC 4648 leaves all of these free; see SPEC-906's own X1 example).
- **E18-O2** Decoding table: a 256-entry reverse table and its marker value for invalid characters (−1, 0xFF, 64, 0x80), computed or literal; or a search in the alphabet.
- **E18-O3** Handling of non-alphabet characters, whitespace and line breaks in input (rejected, skipped; RFC 4648 §3.3 says implementations must reject them unless a referring specification says otherwise — following that is X1, choosing the error mechanism is counted).
- **E18-O4** Handling of missing or excess padding, non-zero pad bits (§3.5 "canonical encoding" — rejecting them is X1 only when the quoted text asks for canonical decoding).
- **E18-O5** Line wrapping (for example 76 characters as MIME uses) — only X1 when the quoted text names MIME (RFC 2045 §6.8).
- **E18-O6** Loop structure: main loop over full groups then a tail, or a single loop with a bit accumulator; the shift and mask expressions' arrangement.
- **E18-O7** Output allocation (precomputed length formula form, `reserve`, append), return type, error reporting.
- **E18-O8** Names of functions and variables (`encode`, `b64encode`, `toBase64`, `acc`, `bits`).

## Citations
- S. Josefsson, RFC 4648, *The Base16, Base32, and Base64 Data Encodings*, IETF, October 2006: §3.2 (padding), §3.3 (non-alphabet characters), §3.5 (canonical encoding), §4 (base 64), §5 (base 64 URL and filename safe), §10 (test vectors). https://www.rfc-editor.org/rfc/rfc4648
- N. Freed, N. Borenstein, RFC 2045, *MIME Part One*, IETF, November 1996, §6.8 (Base64 Content-Transfer-Encoding; line length). https://www.rfc-editor.org/rfc/rfc2045
