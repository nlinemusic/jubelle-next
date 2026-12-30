# REF-001 / E28: Variable-length quantities (Standard MIDI File) and related varints

## Summary
A Standard MIDI File writes delta-times and some lengths as **variable-length quantities**: the number is split into 7-bit groups, written most significant group first, one group per byte, with the top bit set on every byte except the last. The format limits such numbers to 28 bits (at most four bytes, largest value 0x0FFFFFFF). Other formats use related but different schemes: LEB128 (DWARF) and Protocol Buffers varints write the least significant group first; these must not be confused with the MIDI form.

## Defining operations and standard-fixed content
- **E28-D1 (X1, when the quoted text requires SMF):** 7 value bits per byte, most significant group first, continuation flag in bit 7 set on all but the last byte, maximum four bytes / value 0x0FFFFFFF. SMF 1.0, conventions section on variable-length quantities. 
- **E28-D2 (X2):** encoding by repeatedly taking the low 7 bits and shifting right, collecting groups, then writing them in reverse with the flag set on all but the last (or by an equivalent buffer technique); decoding by `value = (value << 7) | (byte & 0x7F)` while the flag is set.
- **E28-D3 (X1, when the quoted text requires LEB128 or protobuf varints):** least-significant-group-first order and the respective signed-number rules (DWARF 5 §7.6; Protocol Buffers encoding guide).

## Optional choices (always counted)
- **E28-O1** Encoder technique: fill a temporary buffer backwards, pack groups into a 32-bit accumulator then emit (a commonly published trick), recursion; the temporary's size and name.
- **E28-O2** Decoder limits and error policy: maximum byte count enforced (4, or 5, or none), behaviour on a fifth continuation byte, on truncated input, on values above the limit; error codes, exceptions, return value conventions.
- **E28-O3** Interface: stream versus pointer/length versus iterator; returning bytes consumed; out parameters.
- **E28-O4** Names (`readVarLen`, `writeVLQ`, `deltaTime`, `buffer`, `value`).
- **E28-O5** Mask and flag written as hex constants versus named constants (the constant's name is counted; the value 0x7F/0x80 follows from D1).

## Citations
- MIDI Manufacturers Association and Association of Musical Electronics Industry, *Standard MIDI Files 1.0* (RP-001), in *The Complete MIDI 1.0 Detailed Specification*, document version 96.1, 1996; section "Conventions" (variable-length quantity). https://midi.org/standard-midi-files-specification (URL and section heading [verify citation]). The 28-bit limit and the four-byte form were confirmed in this session against a public course copy of the text: https://www.music.mcgill.ca/~ich/classes/mumt306/StandardMIDIfileformat.html
- DWARF Debugging Information Format Committee, *DWARF Debugging Information Format Version 5*, 2017, §7.6 "Variable Length Data". https://dwarfstd.org/dwarf5std.html [verify citation]
- Google, *Protocol Buffers: Encoding* (base 128 varints). https://protobuf.dev/programming-guides/encoding/ [verify citation]
