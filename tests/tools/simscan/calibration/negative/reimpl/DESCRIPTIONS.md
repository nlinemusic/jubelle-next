# Plain-language descriptions for the independent re-implementations

Negative controls of SPEC-906-R-104 (a). Each entry describes, in words only,
what one function of the pseudo-foreign code does. A re-implementer works
from these descriptions alone, never from the pseudo-foreign code.

1. Reduce a fraction given as two whole numbers: make the bottom number
   positive, divide both by their greatest common divisor, and turn zero
   into 0/1. Reject a zero bottom number.
2. Encode a non-negative number of at most 28 bits as a MIDI variable-length
   quantity (groups of 7 bits, most significant first, continuation bit set
   on all but the last byte) and append it to a byte buffer.
3. Decode such a quantity from a byte buffer at a position, advancing the
   position; fail on truncation or on more than four bytes.
4. A cache with a total cost budget that forgets the least recently used
   entries first; reading an entry makes it the most recently used.
5. Integer division and remainder that round towards negative infinity.
6. Split a lyric line into syllables: hyphens join syllables of a word,
   underscores extend the previous syllable, spaces separate words.
7. Decode one UTF-8 character from a byte string, returning the replacement
   character for malformed input and always making progress.
8. Find the force that stretches a row of springs (each with a rest length,
   a minimum length and a stiffness) to a target total width, by bisection.
9. Turn runs of empty bars of a part into multi-bar rests of at least a
   minimum length, stopping at rehearsal marks, meter or key changes and
   double bar lines.
10. Keep a skyline (the highest point of everything placed so far, along x)
    and add a rectangle to it.
11. Choose a beam slope from the first and last note heads: flat when the ends
    are level or the inner notes bulge past the line, otherwise limited to a
    maximum (halved for short beams).
12. Make a file name for a part from the score title and the instrument name,
    keeping letters and digits and joining the rest with single hyphens.
13. Transpose a spelled pitch (letter step, alteration, octave) by an interval
    given as a number of letter steps and a quality offset.
