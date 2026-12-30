# REF-001 / E28: Variable-length quantities (Standard MIDI File) and related varints

## Summary
A Standard MIDI File writes delta-times and some lengths as **variable-length quantities**: the number is split into 7-bit groups, written most significant group first, one group per byte, with the top bit set on every byte except the last. The format limits such numbers to 28 bits (at most four bytes, largest value 0x0FFFFFFF). Other formats use related but different schemes: LEB128 (DWARF) and Protocol Buffers varints write the least significant group first; these must not be confused with the MIDI form.

## Defining operations and standard-fixed content
- **E28-D1 (X1, when the quoted text requires SMF):** 7 value bits per byte, most significant group first, continuation flag in bit 7 set on all but the last byte, the maximum length is E28-O6 *(narrowed by A-REFSET-002, REF-002)*. SMF 1.0, conventions section on variable-length quantities.  Status: `citable` (REF-002).
- **E28-D2 (X2):** encoding by repeatedly taking the low 7 bits and shifting right, collecting groups, then writing them in reverse with the flag set on all but the last (or by an equivalent buffer technique). The decoding loop is E28-O7 *(narrowed by A-REFSET-002, REF-002)*. Status: `citable` (REF-002).
- **E28-D3 (X1, when the quoted text requires protobuf varints):** least-significant-group-first order and the protobuf signed-number rules (two's complement for int32/int64, ZigZag for sint32/sint64) (Protocol Buffers encoding guide). LEB128's order and signed rules are E28-O8 *(narrowed by A-REFSET-002, REF-002)*. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E28-O1** Encoder technique: fill a temporary buffer backwards, pack groups into a 32-bit accumulator then emit (a commonly published trick), recursion; the temporary's size and name.
- **E28-O2** Decoder limits and error policy: maximum byte count enforced (4, or 5, or none), behaviour on a fifth continuation byte, on truncated input, on values above the limit; error codes, exceptions, return value conventions.
- **E28-O3** Interface: stream versus pointer/length versus iterator; returning bytes consumed; out parameters.
- **E28-O4** Names (`readVarLen`, `writeVLQ`, `deltaTime`, `buffer`, `value`).
- **E28-O5** Mask and flag written as hex constants versus named constants (the constant's name is counted; the value 0x7F/0x80 follows from D1).
- **E28-O6** *(was part of E28-D1; moved by A-REFSET-002, REF-002)* The maximum of four bytes / value 0x0FFFFFFF. The SMF specification is behind a members' download, and the free source opened does not state the limit.
- **E28-O7** *(was part of E28-D2; moved by A-REFSET-002, REF-002)* Decoding by `value = (value << 7) | (byte & 0x7F)` while the flag is set: no free source opened states it.
- **E28-O8** *(was part of E28-D3; moved by A-REFSET-002, REF-002)* LEB128 (DWARF) order and signed rules. An item may rest on one citation that supports all of it; the protobuf guide was verified and the DWARF standard was not opened, so the LEB128 arm is counted in this version.

## Citations
- MIDI Manufacturers Association and Association of Musical Electronics Industry, *Standard MIDI Files 1.0* (RP-001), in *The Complete MIDI 1.0 Detailed Specification*, document version 96.1, 1996; section "Conventions" (variable-length quantity). https://midi.org/standard-midi-files-specification (URL and section heading [verify citation]; A-REFSET-002: the page offers the PDF only through a members' download, so it was not opened and is not a free public copy). The 28-bit limit and the four-byte form were confirmed in this session against a public course copy of the text: https://www.music.mcgill.ca/~ich/classes/mumt306/StandardMIDIfileformat.html
- DWARF Debugging Information Format Committee, *DWARF Debugging Information Format Version 5*, 2017, §7.6 "Variable Length Data". https://dwarfstd.org/dwarf5std.html [verify citation] (A-REFSET-002: not opened)
- Google, *Protocol Buffers: Encoding* (base 128 varints). https://protobuf.dev/programming-guides/encoding/ [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) "Base 128 Varints" and "More Integer Types" › "Signed Integers" for the narrowed E28-D3 (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
- *(added by A-REFSET-002, REF-002)* Wikipedia, "Variable-length quantity", public web page, copy as served 29 Dec 2026 (stored copy of 21 Dec 2026), https://en.wikipedia.org/wiki/Variable-length_quantity , general description (MSB continuation flag, seven value bits, most significant group first, as in MIDI) and the worked example for 137 (groups taken from the low end, written with the lowest last). [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for the narrowed E28-D1 and E28-D2 (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
