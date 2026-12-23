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

Entries 14 onwards were added by session T-M01-04e (SPEC-906 v0.5 R-145 D2).
Same rules: behaviour only; one re-implementation per entry, in C++.

14. Split one line of a delimited record into fields, given the separator
    character and whether to trim unquoted fields. A field may be wrapped in
    double quotes (spaces and tabs before the opening quote are allowed);
    inside quotes the separator has no effect and two quotes in a row stand
    for one quote. After the closing quote only spaces or tabs may come
    before the next separator. An unterminated quote, or other text after a
    closing quote, is an error reporting the 0-based column. An empty line gives no
    fields; a separator at the very end gives a final empty field.
15. Wrap text into lines no longer than a given width (a width below 1 counts
    as 1). Existing line breaks are kept as paragraph breaks; within a
    paragraph, words are separated by any run of spaces or tabs and are
    packed greedily, one space between them. A word longer than the width is
    cut into width-sized pieces, each full piece on its own line; a shorter
    remainder starts a new line that later words may join. An empty paragraph
    gives one empty line.
16. Compare two strings for a "natural" display order, returning negative,
    zero or positive. Letters compare without regard to case. Runs of digits
    compare by their numeric value (of any length, without overflow). If the
    strings are otherwise equal, the first digit run whose written length
    differed (because of leading zeros) decides: the shorter run comes first;
    if still equal, plain byte order decides.
17. Decide whether a whole string matches a wildcard pattern: '*' matches any
    run of characters (also empty), '?' exactly one character, a bracket
    class "[...]" one character from a list of characters and ranges such as
    "a-z", with '!' right after the '[' negating it and a ']' directly after
    the opening (or after the '!') taken literally; a backslash makes the next
    pattern character literal. A '[' without a closing ']' is a literal '['.
18. Edit distance between two strings (insertions, deletions and
    substitutions, each costing one), with a limit: when the distance is
    larger than the limit, return the limit plus one, and stop early as soon
    as that is certain (for example when the lengths differ by more than the
    limit). A negative limit gives 0.
19. Escape a text field so it fits on one line: backslash becomes two
    backslashes; newline, tab and carriage return become backslash followed
    by n, t and r; any other byte below 32, and byte 127, becomes backslash,
    'x' and two upper-case hex digits. Everything else is unchanged.
20. Undo the escaping of entry 19, also accepting lower-case hex digits. A
    lone backslash at the end, an unknown escape letter, or an 'x' escape
    without two valid hex digits makes the whole input invalid (no result).
21. Write a whole number from 1 to 3999 as a Roman numeral in the usual
    subtractive form (4 is IV, 900 is CM), upper or lower case as requested;
    anything outside the range gives an empty string.
22. Read a Roman numeral in either case (mixed allowed) and return its value,
    accepting only the standard spelling that entry 21 would produce for that
    value (so "IIII" and "IC" are rejected); empty input, any other letter or
    more than 15 characters are rejected.
23. Make a letter label for the n-th rehearsal mark, counting from zero, from
    the 24 letters A to Z without I and O: A, B, ... Z, then AA, AB, ... ZZ,
    then AAA, and so on (every label of one length before any longer one). A
    negative index gives an empty label.
24. The reverse of entry 23: turn a label (either case, at most 6 letters)
    back into its index, or -1 if it is empty, too long, or contains a
    character that is not one of the 24 letters.
25. Read a list of numbers and ranges such as "1-4, 7, 9-" against an allowed
    range from lo to hi: items are separated by commas, spaces and tabs are
    ignored; "a-b" is inclusive, "a-" runs to hi and "-b" starts at lo. Return
    the sorted list of inclusive ranges with overlapping and adjacent ranges
    merged, or an error message for an empty item, a lone dash, a non-number,
    a reversed range or a value outside lo..hi. Empty input gives an empty
    list without error.
26. Write a collection of whole numbers (in any order, duplicates allowed)
    as a compact list: sorted, duplicates removed, runs of three or more
    consecutive numbers written "a-b", shorter runs written number by number,
    all separated by a comma and a space.
27. Find where two line segments in the plane meet, with a tolerance. The
    answer is: no contact; a single point; or, when the segments lie on one
    line and share a piece of it, the two ends of the shared piece (a shared
    piece of length within the tolerance counts as a single point). A segment
    whose two ends coincide is treated as a point.
28. Tell whether a point is inside, on the boundary of, or outside a polygon
    given by its corners in order (the last joins the first), using the
    even-odd rule and a tolerance for "on the boundary". With fewer than three
    corners, the point is on the boundary if it lies on one of the given
    edges, otherwise outside.
29. Compute the convex hull of a set of points: duplicates are removed; with
    fewer than three distinct points, return them as they are (sorted by y,
    then x); otherwise return the hull's corners counter-clockwise starting
    from the lowest point (the leftmost of the lowest), without points that
    lie on a straight stretch between two corners (so points all on one line
    give just the two end points).
30. For a polygon given by its corners, compute its signed area (positive
    when the corners go counter-clockwise) and its centre of area. If the
    area is (almost) zero, the centre is the average of the corners; an
    empty polygon gives area 0 at the origin.
31. Turn a cubic curve, given by its four control points, into a chain of
    straight pieces: start with the first point, and split the curve in half
    repeatedly until both inner control points of a piece are within a
    tolerance of the straight line between its ends, or the splitting is 16
    levels deep; then add the piece's end point. A tolerance that is not
    positive is replaced by 0.001.
32. Pack rectangles into a strip of fixed width, in shelves stacked
    downwards with a gap between shelves and between boxes on a shelf. Boxes
    are taken tallest first (ties: wider first, then original order); each
    goes on the first existing shelf that is tall enough and still has room,
    otherwise it starts a new shelf whose height is that box's height. A box
    wider than the strip is not placed. Return each box's position (or "not
    placed") in the original order, and the total height used.
33. Find the fraction closest to a real number whose denominator is not more
    than a given maximum (at least 1), using the continued-fraction expansion
    and its intermediate fractions; the sign follows the number and zero is
    0/1. A number that is not finite is rejected.
34. Evaluate an easing curve: a cubic curve from (0,0) to (1,1) with two
    control points whose x values must be within 0..1. Given x, return the
    curve's y at the point whose x equals the given x (to about 1e-7). x at
    or below 0 gives 0, at or above 1 gives 1.
35. Fit a straight line to (x, y) pairs by least squares and return slope,
    intercept and the coefficient of determination (r squared). Only as many
    pairs as the shorter list are used. Fewer than two pairs, or all x equal,
    is a failure. If all y are equal the fit is flat with r squared 1.
36. For a list of numbers and a window width, return the median of every full
    window of consecutive values, in order (for an even width, the mean of
    the two middle values). A width of zero, or fewer values than the width,
    gives an empty result.
37. Round a number to a multiple of a positive step using one of five rules:
    down, up, toward zero, nearest with halves away from zero, and nearest
    with halves to the even multiple. Ties and exact multiples are judged
    with a tolerance of about 1e-9 steps; a negative zero result is returned
    as plain zero. A step that is not positive is rejected.
38. Look up a value in a table of (x, y) points: linear interpolation between
    neighbouring points, and the end value beyond either end. An empty table,
    or x values that are not strictly increasing, are rejected.
39. A fixed-capacity first-in first-out ring of items. The capacity must be
    positive. When full, adding either fails or drops the oldest item, as
    chosen when the ring is created; the ring counts how many were dropped.
    Taking from an empty ring gives nothing. Items can be read by position,
    0 being the oldest; an invalid position is an error.
40. A set of whole numbers stored as half-open spans [lo, hi). Adding a span
    merges it with every span it overlaps or touches; removing a span cuts it
    out, splitting a span in two where needed. Empty or reversed spans are
    ignored. Queries: whether a number is in the set (fast, by bisection over
    the sorted spans), the total count of numbers, and the list of spans.
41. Disjoint groups over the numbers 0 to n-1, each starting alone. Joining
    two elements merges their groups (the root of the larger group stays the
    root; for equal sizes, the lower-numbered root) and reports whether
    anything changed. Finding an element's group root shortens the paths it
    walks. Also report a group's size and the number of groups.
42. A priority queue of numbered entries with the smallest priority first
    (equal priorities: the smaller number first). Setting the priority of a
    number that is already present changes it in place; otherwise adds it.
    Also: remove a given number, test whether it is present, and take the
    first entry (an error when empty).
43. A pool that gives each distinct string a number in order of first
    appearance, starting at 1, and returns the same number for the same
    string later. Looking up a string that was never added gives 0; asking
    for the string of an unknown number is an error.
44. Order a set of jobs, each with a unique number, a priority and a list of
    jobs it must follow. Every job comes after those it follows; among the
    jobs ready at the same moment, higher priority first, then the lower
    number. Repeated entries in a list count once. References to unknown
    numbers are ignored but reported (sorted, once each). Jobs that can never
    run because of a cycle (or because they follow such a job) are left out
    of the order and reported sorted. Duplicate job numbers are an error.
45. A rate limiter that holds up to a capacity of tokens, starting full, and
    refills continuously at a rate per second; times are given in
    microseconds and a time earlier than the last one counts as no time
    passing. Taking n tokens succeeds (and removes them) only if enough are
    available; taking zero or less always succeeds. Also say how many
    microseconds until n tokens would be available (rounded up): 0 if now,
    -1 if never (n above capacity, or a zero rate). A capacity that is not
    positive, or a negative rate, is rejected.
46. Plan work items on a single worker that never interrupts an item. Each
    item has a number, a release time (it cannot start before), a length and
    a due time. Starting at the earliest release time, whenever the worker is
    free it starts the released item with the earliest due time (ties: the
    earlier release, then the lower number); if none is released it waits
    for the next release. Report each item's start, finish and lateness
    (finish minus due, never below zero) in the order they run; a negative
    length counts as zero.
47. A timer wheel with a fixed number of slots (at least one). A timer added
    with a delay of d ticks fires on the (d+1)-th tick after now, however
    many times around the wheel that is. Advancing by some ticks returns the
    numbers of the timers that fire, in tick order and, within one tick, in
    the order they were added. Cancelling a number suppresses its next firing
    (adding the same number again clears a pending cancel). The current tick
    count can be read.
48. Encode bytes as base-64 text, with either the standard alphabet (+ and /)
    or the URL-safe one (- and _), with or without '=' padding, and
    optionally broken into lines of a given length by a single newline (no
    newline after the last line; length 0 means one line).
49. Decode base-64 text written in either alphabet (even mixed), ignoring
    spaces, tabs, carriage returns and newlines. Padding is optional; if
    present it must come last, be at most two characters and exactly
    complete the final group of four. A final group of a single character,
    any other character, or data after padding makes the input invalid.
50. Produce a hex listing of bytes, 16 per line, numbering from a given
    starting offset: the offset as 8 lower-case hex digits and two spaces;
    then each byte as two lower-case hex digits followed by a space, with
    one extra space after the eighth byte position; a short last line is
    padded with spaces so the next column lines up; then the bytes as text
    between '|' characters, printable ASCII (32 to 126) as itself and
    anything else as '.'; each line ends with a newline. No bytes, no lines.
51. Pack bytes with a run-length scheme: a control byte from 0 to 127 is
    followed by that many plus one literal bytes; a control byte from 128 to
    255 is followed by one byte to be repeated (control minus 128 plus 3)
    times. Runs of three or more equal bytes are packed as repeats (at most
    130 per control byte, longer runs continue with another control byte);
    everything else is written as literals, up to 128 per control byte.
52. Unpack the scheme of entry 51; input that ends in the middle of a
    literal group or right after a repeat control byte is invalid.
53. Compute a 16-bit cyclic redundancy check value over bytes: polynomial
    0x1021, initial value 0xFFFF, each byte processed most significant bit
    first, no reflection and no final inversion (the nine ASCII digits
    "123456789" give 0x29B1).
54. Read a tagged-block file: it begins with the eight bytes 'P', 'G', 'B',
    '1', carriage return, newline, 0x1A, newline; then blocks, each a 4-byte
    tag of printable non-space ASCII, a 4-byte big-endian payload length, the
    payload, and one check byte equal to the exclusive-or of all payload
    bytes (0 for an empty payload). The block tagged "STOP" must be empty and
    must end the file. Return the blocks (tag, payload, offset of the block
    start) or an error with its byte offset and reason: too short, bad
    signature, bad tag character, truncated header, block running past the
    end, wrong check byte, non-empty STOP, data after STOP, or no STOP.
55. Read a time-signature text, ignoring white space: "C" (either case) is
    common time, 4 over 4; "C|" is cut time, 2 over 2; otherwise
    "top/bottom" where the top is one or more parts joined by '+' (each a
    whole number from 1 to 99, at most two digits) and the bottom a power of
    two from 1 to 64. Return the parts, the bottom number and whether a
    symbol was used; anything else is rejected.
56. Split a length, counted in 128th notes (a whole note is 128), into
    written note values from a whole note down to a 128th, each plain,
    dotted or double-dotted (only where the dots come out to whole 128ths):
    repeatedly take the longest value that still fits (for equal lengths,
    the one with fewer dots). A length that is not positive gives nothing.
57. List the letters altered by a key signature given as a count of fifths
    from -7 to 7: for sharps, the first n letters of F C G D A E B; for
    flats, the first n of B E A D G C F. Zero, or a count out of range, gives
    an empty list.
58. Name a MIDI key number from 0 to 127 with its octave, middle C (60) being
    C4 and key 0 being C-1, spelling black keys as sharps or flats as asked
    (61 is C#4 or Db4). Out-of-range numbers give an empty name.
59. Read a note name back into a key number: a letter A to G in either case,
    then any number of accidentals ('#' up, 'b' down, 'x' two up), then an
    optional octave of one or two digits, possibly negative (default 4).
    Middle C is C4 = 60. Anything else, or a result outside 0 to 127, is
    rejected.
60. Give a playback loudness from 1 to 127 for a dynamic marking, given the
    loudness in force before it. A leading "subito " or "sub." (with any
    spaces after the dot) is ignored. The levels pppp, ppp, pp, p, mp, mf, f,
    ff, fff and ffff map to 12, 20, 33, 46, 60, 74, 88, 102, 114 and 124.
    The accents sf, sfz, fz and rf give the previous loudness plus 20, at
    most 127; fp gives the f level; any other text keeps the previous
    loudness. The previous loudness is first limited to 1..127.
61. Normalise a path: backslashes count as '/', repeated separators collapse,
    "." parts vanish and ".." removes the part before it. On an absolute path
    a ".." at the root is dropped; on a relative path ".." parts that cannot
    be removed are kept at the front. The result has no trailing '/' except
    for the root itself, and an empty relative result is ".".
62. Express a target path relative to a base directory: both are normalised
    as in entry 61; if one is absolute and the other not, return the
    normalised target. Otherwise strip their common leading parts and climb
    out of each remaining base part with "..". If the remaining base parts
    include a "..", the answer cannot be known and the normalised target is
    returned. The same location gives ".".
63. Find a free file name given a set of names already taken: the name itself
    if free; otherwise "stem (2).ext", "stem (3).ext" and so on, the first
    not taken. The extension starts at the last '.' of the final path part,
    unless that '.' is the part's first character (then there is no
    extension). A stem already ending in " (digits)" has that removed first.
64. Format a duration in milliseconds as minutes and seconds "m:ss", or from
    one hour up as "h:mm:ss", followed optionally by "." and three digits of
    milliseconds (without them, the fraction is simply dropped); a negative
    duration gets a leading '-' (the most negative 64-bit value must work).
65. Read a duration back into milliseconds: "s", "m:s" or "h:m:s", where the
    first field has one to twelve digits and every later field exactly two
    digits with a value below 60, optionally followed by '.' and one to
    three digits of fraction (".4" is 400 ms), optionally preceded by '-'.
    Anything else is rejected.
66. Count the days from 1 January 1970 to a given date of the Gregorian
    calendar extended backwards (negative before 1970; 1 March 2000 is
    11017), rejecting dates that do not exist (month outside 1..12, day
    outside the month, 29 February outside leap years).
67. Give the day of the week of a date as 0 for Monday to 6 for Sunday, or
    -1 if the date does not exist (same calendar rules as entry 66).
68. Read a timestamp "YYYY-MM-DD", optionally followed by 'T' or a space and
    "HH:MM" or "HH:MM:SS", optionally followed by 'Z' or an offset "+HH:MM"
    or "-HH:MM" (an offset is only accepted after a time or directly after
    the date); return the seconds since 1970-01-01 00:00 in UTC. Every field
    has exactly the digits shown; hours above 23, minutes or seconds above
    59, impossible dates and any extra text are rejected.
69. Append the UTF-8 encoding of a Unicode code point to a byte string (one
    to four bytes), refusing surrogate code points (0xD800 to 0xDFFF) and
    values above 0x10FFFF; report whether it was appended.
70. Measure a number written in strict decimal form at a position in a text:
    optional '-', then either a single 0 or digits not starting with 0, then
    optionally '.' and at least one digit, then optionally 'e' or 'E', an
    optional sign and at least one digit. Return how many characters form
    the number, or 0 if no valid number starts there (including a leading
    zero followed by more digits, a '.' without digits after it, or an
    exponent without digits).
71. Break a settings text into tokens, each with its line and column (both
    from 1, columns counted in bytes): the punctuation { } [ ] : , =;
    strings in double or single quotes (no raw newline inside) with escapes
    \n \t \r \b \f \0 \\ \/ \" \' and \uXXXX, where a high surrogate must be
    followed by a \u low surrogate and the pair forms one character, decoded
    to UTF-8; numbers in the form of entry 70, also giving their value, and
    not directly followed by a word character; words made of letters, digits,
    '_', '$' and '.', not starting with a digit or '.'. Spaces, tabs, line
    breaks, comments from '#' or "//" to the end of the line, and "/* ... */"
    comments are skipped. The list ends with an end token, or with an error
    token carrying a message at the first problem (unknown character,
    malformed number, bad escape, lone surrogate, unterminated string or
    comment).
