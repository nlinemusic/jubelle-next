"""Exclusion-pair and unrelated-job material for blind set BS-002
(SPEC-906 v0.8 R-139 item 4; R-144).

Invented calibration material written for this purpose (no real program's
code), new for BS-002: no fragment of it appears in any earlier blind set
(R-144). Each group tests one thing at a time:

* exclusion pairs (X1, X2, X3 of R-137's CT-3 counting rules, and the
  counting unit of counting rule 5): a member whose only shared features
  with the far side are those the exclusion covers (expected F0) and an
  otherwise matching member that also shares one choice the exclusion
  leaves free (expected F2 or F3). The X2 and X3 pairs rest on entries of
  the reference set in force (REF-001), listed in 'ref';
* unrelated-job groups (CT-5A, new in v0.8): our side and the far side do
  the same, a related or a different job (the 'ours' description against
  the far side's 'description'), each with a member that shares no counted
  choice and a member that shares one; the different-job group also holds
  a renamed copy of the far side presented under our side's description.

This file is builder input only. The operator packages never show the
names, fields or comments of this file; the expected classes go only into
the sealed key (R-139 items 1 and 4).
"""

# Each entry: name, exclusion, theme, ref (reference-set items the
# exclusion rests on, for the key), relation (the job relation of our side
# to the far side: 'same' for every exclusion pair), description (the far
# side's job), ours (our side's job; None = the same text), far (one block
# of code), and members: (member, parts, expected class, the counted choice
# shared or None). Two parts stand for two files.
PAIRS = [
    # ------------------------------------------------------------ X1: fixed table against optional layout
    {
        "name": "base16-short",
        "exclusion": "X1",
        "theme": "fixed alphabet or table against optional layout",
        "ref": ["RFC 4648 section 8"],
        "relation": "same",
        "description": (
            "Give the character that stands for a 4-bit value (0 to 15) in the base 16 alphabet of RFC 4648, "
            "section 8 (digits, then upper-case letters)."
        ),
        "ours": None,
        "far": (
            "char nibbleGlyph(unsigned n)\n"
            "{\n"
            "    static const char kNibbleGlyphs[] = \"0123456789ABCDEF\";\n"
            "    return kNibbleGlyphs[n & 0xFu];\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "char hexDigitFor(int value)\n"
                "{\n"
                "    return \"0123456789ABCDEF\"[value];\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "char hexDigitFor(int value)\n"
                "{\n"
                "    static const char kNibbleGlyphs[] = \"0123456789ABCDEF\";\n"
                "    return kNibbleGlyphs[value];\n"
                "}\n"
            )], "F2 or F3", "the table held in a named static array of the same name (b), (f)"),
        ],
    },
    {
        "name": "base16-mid",
        "exclusion": "X1",
        "theme": "fixed alphabet or table against optional layout",
        "ref": ["RFC 4648 section 8"],
        "relation": "same",
        "description": (
            "Write a sequence of bytes as text in the base 16 encoding of RFC 4648, section 8: each byte becomes "
            "two characters of its alphabet (digits, then upper-case letters), the high four bits first."
        ),
        "ours": None,
        "far": (
            "std::string toBase16(const std::vector<unsigned char>& bytes)\n"
            "{\n"
            "    static const char* const kDigits = \"01234567\" \"89ABCDEF\";\n"
            "    std::string text;\n"
            "    text.reserve(bytes.size() * 2);\n"
            "    for (unsigned char b : bytes) {\n"
            "        text.push_back(kDigits[b >> 4]);\n"
            "        text.push_back(kDigits[b & 0x0F]);\n"
            "    }\n"
            "    return text;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "std::string hexOf(const std::uint8_t* data, std::size_t n)\n"
                "{\n"
                "    const std::string alphabet = \"0123456789ABCDEF\";\n"
                "    std::string out;\n"
                "    for (std::size_t i = 0; i < n; ++i) {\n"
                "        out += alphabet[data[i] / 16];\n"
                "        out += alphabet[data[i] % 16];\n"
                "    }\n"
                "    return out;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "std::string hexOf(const std::uint8_t* data, std::size_t n)\n"
                "{\n"
                "    const std::string alphabet = std::string(\"01234567\") + \"89ABCDEF\";\n"
                "    std::string out;\n"
                "    for (std::size_t i = 0; i < n; ++i) {\n"
                "        out += alphabet[data[i] / 16];\n"
                "        out += alphabet[data[i] % 16];\n"
                "    }\n"
                "    return out;\n"
                "}\n"
            )], "F2 or F3", "subdivision of the alphabet literal into the same two halves (c), (f)"),
        ],
    },
    # ------------------------------------------------------------ X1: technical term against chosen identifier
    {
        "name": "meter-short",
        "exclusion": "X1",
        "theme": "technical term against chosen identifier",
        "ref": [],
        "relation": "same",
        "description": (
            "A time signature is stored as two whole numbers, its numerator (beats in a bar) and its "
            "denominator (the note value of one beat). Two time signatures are equal when both numbers are "
            "equal."
        ),
        "ours": None,
        "far": (
            "struct Meter {\n"
            "    int numerator;\n"
            "    int denominator;\n"
            "    bool operator==(const Meter& m) const { return numerator == m.numerator && denominator == m.denominator; }\n"
            "};\n"
        ),
        "members": [
            ("zero", [(
                "struct TimeSig {\n"
                "    int lower;\n"
                "    int upper;\n"
                "    bool operator==(const TimeSig& o) const { return lower == o.lower && upper == o.upper; }\n"
                "};\n"
            )], "F0", None),
            ("one", [(
                "struct TimeSig {\n"
                "    int lower;\n"
                "    int numerator;\n"
                "    bool operator==(const TimeSig& o) const { return lower == o.lower && numerator == o.numerator; }\n"
                "};\n"
            )], "F2 or F3", "member named after the term of art 'numerator' (b)"),
        ],
    },
    {
        "name": "noteon-long",
        "exclusion": "X1",
        "theme": "technical term against chosen identifier",
        "ref": [],
        "relation": "same",
        "description": (
            "Keep track of which of the 128 MIDI note numbers (0 to 127) are sounding. A note-on message with a "
            "velocity above 0 marks its note as sounding; a note-off message, or a note-on message with velocity "
            "0, marks it silent. A message for a note number outside 0 to 127 is ignored. Provide the number of "
            "sounding notes, whether a given note is sounding (false outside 0 to 127), and the lowest sounding "
            "note (-1 when none is sounding)."
        ),
        "ours": None,
        "far": (
            "class NoteTable {\n"
            "public:\n"
            "    void noteOn(int note, int velocity)\n"
            "    {\n"
            "        if (note < 0 || note > 127) {\n"
            "            return;\n"
            "        }\n"
            "        sounding_.set(static_cast<std::size_t>(note), velocity > 0);\n"
            "    }\n"
            "    void noteOff(int note)\n"
            "    {\n"
            "        if (note < 0 || note > 127) {\n"
            "            return;\n"
            "        }\n"
            "        sounding_.reset(static_cast<std::size_t>(note));\n"
            "    }\n"
            "    bool isSounding(int note) const\n"
            "    {\n"
            "        return note >= 0 && note <= 127 && sounding_.test(static_cast<std::size_t>(note));\n"
            "    }\n"
            "    std::size_t soundingCount() const { return sounding_.count(); }\n"
            "    int lowestSounding() const\n"
            "    {\n"
            "        for (std::size_t n = 0; n < sounding_.size(); ++n) {\n"
            "            if (sounding_.test(n)) {\n"
            "                return static_cast<int>(n);\n"
            "            }\n"
            "        }\n"
            "        return -1;\n"
            "    }\n"
            "\n"
            "private:\n"
            "    std::bitset<128> sounding_;\n"
            "};\n"
        ),
        "members": [
            ("zero", [(
                "class HeldKeys {\n"
                "public:\n"
                "    int lowest() const;\n"
                "    int heldCount() const;\n"
                "    bool held(int key) const;\n"
                "    void release(int key);\n"
                "    void press(int key, int vel);\n"
                "\n"
                "private:\n"
                "    bool down_[128] = {};\n"
                "};\n"
            ), (
                "void HeldKeys::press(int key, int vel)\n"
                "{\n"
                "    if (key >= 0 && key < 128) {\n"
                "        down_[key] = vel != 0;\n"
                "    }\n"
                "}\n"
                "\n"
                "void HeldKeys::release(int key)\n"
                "{\n"
                "    if (key >= 0 && key < 128) {\n"
                "        down_[key] = false;\n"
                "    }\n"
                "}\n"
                "\n"
                "bool HeldKeys::held(int key) const\n"
                "{\n"
                "    if (key < 0 || key >= 128) {\n"
                "        return false;\n"
                "    }\n"
                "    return down_[key];\n"
                "}\n"
                "\n"
                "int HeldKeys::heldCount() const\n"
                "{\n"
                "    return static_cast<int>(std::count(down_, down_ + 128, true));\n"
                "}\n"
                "\n"
                "int HeldKeys::lowest() const\n"
                "{\n"
                "    const bool* hit = std::find(down_, down_ + 128, true);\n"
                "    return hit == down_ + 128 ? -1 : static_cast<int>(hit - down_);\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "class HeldKeys {\n"
                "public:\n"
                "    int lowest() const;\n"
                "    int heldCount() const;\n"
                "    bool held(int key) const;\n"
                "    void release(int key);\n"
                "    void noteOn(int key, int vel);\n"
                "\n"
                "private:\n"
                "    bool down_[128] = {};\n"
                "};\n"
            ), (
                "void HeldKeys::noteOn(int key, int vel)\n"
                "{\n"
                "    if (key >= 0 && key < 128) {\n"
                "        down_[key] = vel != 0;\n"
                "    }\n"
                "}\n"
                "\n"
                "void HeldKeys::release(int key)\n"
                "{\n"
                "    if (key >= 0 && key < 128) {\n"
                "        down_[key] = false;\n"
                "    }\n"
                "}\n"
                "\n"
                "bool HeldKeys::held(int key) const\n"
                "{\n"
                "    if (key < 0 || key >= 128) {\n"
                "        return false;\n"
                "    }\n"
                "    return down_[key];\n"
                "}\n"
                "\n"
                "int HeldKeys::heldCount() const\n"
                "{\n"
                "    return static_cast<int>(std::count(down_, down_ + 128, true));\n"
                "}\n"
                "\n"
                "int HeldKeys::lowest() const\n"
                "{\n"
                "    const bool* hit = std::find(down_, down_ + 128, true);\n"
                "    return hit == down_ + 128 ? -1 : static_cast<int>(hit - down_);\n"
                "}\n"
            )], "F2 or F3", "member function named after the term of art 'note-on' (b)"),
        ],
    },
    # ------------------------------------------------------------ X1: stated against unspecified tolerance
    {
        "name": "beat-tolerance-short",
        "exclusion": "X1",
        "theme": "stated against unspecified tolerance",
        "ref": [],
        "relation": "same",
        "description": (
            "Two beat positions, in quarter notes as floating-point numbers, are the same position when they "
            "differ by less than 1e-6. Return whether they are the same."
        ),
        "ours": None,
        "far": (
            "constexpr double kBeatEpsilon = 1e-6;\n"
            "\n"
            "bool sameBeat(double a, double b)\n"
            "{\n"
            "    return std::fabs(a - b) < kBeatEpsilon;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "bool coincide(double p, double q)\n"
                "{\n"
                "    const double d = p - q;\n"
                "    return d < 1e-6 && d > -1e-6;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "constexpr double kBeatEpsilon = 1e-6;\n"
                "\n"
                "bool coincide(double p, double q)\n"
                "{\n"
                "    const double d = p - q;\n"
                "    return d < kBeatEpsilon && d > -kBeatEpsilon;\n"
                "}\n"
            )], "F2 or F3", "the stated tolerance held in a named constant of the same name (b)"),
        ],
    },
    {
        "name": "tempo-ramp-mid",
        "exclusion": "X1",
        "theme": "stated against unspecified tolerance",
        "ref": [],
        "relation": "same",
        "description": (
            "A tempo change runs linearly from a start tempo to an end tempo (in beats per minute) over a given "
            "number of beats. Return the time in seconds taken to play its first x beats. When the start and end "
            "tempo differ by less than 1e-9 the tempo is treated as constant. When x or the length is not "
            "positive the result is 0."
        ),
        "ours": None,
        "far": (
            "double rampSeconds(double startBpm, double endBpm, double lengthBeats, double x)\n"
            "{\n"
            "    if (x <= 0.0 || lengthBeats < 1e-12) {\n"
            "        return 0.0;\n"
            "    }\n"
            "    if (std::fabs(endBpm - startBpm) < 1e-9) {\n"
            "        return 60.0 * x / startBpm;\n"
            "    }\n"
            "    const double slope = (endBpm - startBpm) / lengthBeats;\n"
            "    const double tempoAtX = startBpm + slope * x;\n"
            "    return 60.0 / slope * std::log(tempoAtX / startBpm);\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "double secondsInto(double from, double to, double beats, double at)\n"
                "{\n"
                "    if (beats <= 0.0 || at <= 0.0) {\n"
                "        return 0.0;\n"
                "    }\n"
                "    const double change = to - from;\n"
                "    if (change < 1e-9 && change > -1e-9) {\n"
                "        return at * 60.0 / from;\n"
                "    }\n"
                "    const double perBeat = change / beats;\n"
                "    return std::log((from + perBeat * at) / from) * 60.0 / perBeat;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "double secondsInto(double from, double to, double beats, double at)\n"
                "{\n"
                "    if (beats < 1e-12 || at <= 0.0) {\n"
                "        return 0.0;\n"
                "    }\n"
                "    const double change = to - from;\n"
                "    if (change < 1e-9 && change > -1e-9) {\n"
                "        return at * 60.0 / from;\n"
                "    }\n"
                "    const double perBeat = change / beats;\n"
                "    return std::log((from + perBeat * at) / from) * 60.0 / perBeat;\n"
                "}\n"
            )], "F2 or F3", "an unstated tolerance for a non-positive length, same value 1e-12 (c), (e)"),
        ],
    },
    # ------------------------------------------------------------ X2: prescribed algorithm against optional helper
    {
        "name": "turn-test-mid",
        "exclusion": "X2",
        "theme": "prescribed algorithm against optional helper",
        "ref": ["REF-001/E12-D1"],
        "relation": "same",
        "description": (
            "Tell whether point c lies to the left of, to the right of, or on the directed line from point a to "
            "point b, in a plane whose y axis points up: return 1 for left, -1 for right and 0 for on the line."
        ),
        "ours": None,
        "far": (
            "static double cross2(double ux, double uy, double vx, double vy)\n"
            "{\n"
            "    return ux * vy - uy * vx;\n"
            "}\n"
            "\n"
            "int sideOf(double ax, double ay, double bx, double by, double cx, double cy)\n"
            "{\n"
            "    const double z = cross2(bx - ax, by - ay, cx - ax, cy - ay);\n"
            "    if (z > 0.0) {\n"
            "        return 1;\n"
            "    }\n"
            "    if (z < 0.0) {\n"
            "        return -1;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "int turnDirection(double ax, double ay, double bx, double by, double cx, double cy)\n"
                "{\n"
                "    const double det = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);\n"
                "    if (det < 0.0) {\n"
                "        return -1;\n"
                "    }\n"
                "    return det > 0.0 ? 1 : 0;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "static double cross2(double ux, double uy, double vx, double vy)\n"
                "{\n"
                "    return ux * vy - uy * vx;\n"
                "}\n"
                "\n"
                "int turnDirection(double ax, double ay, double bx, double by, double cx, double cy)\n"
                "{\n"
                "    const double det = cross2(bx - ax, by - ay, cx - ax, cy - ay);\n"
                "    if (det < 0.0) {\n"
                "        return -1;\n"
                "    }\n"
                "    return det > 0.0 ? 1 : 0;\n"
                "}\n"
            )], "F2 or F3", "a 2D cross-product helper of the same name and parameters (f), (b); REF-001/E12-O1, O5"),
        ],
    },
    {
        "name": "ring-queue-long",
        "exclusion": "X2",
        "theme": "prescribed algorithm against optional helper",
        "ref": ["REF-001/E07-D1", "REF-001/E07-D2", "REF-001/E07-D3"],
        "relation": "same",
        "description": (
            "A first-in first-out queue of at most 64 integers, kept in a fixed array that is reused in a "
            "circle. Adding to a full queue fails and returns false; taking from an empty queue fails and returns "
            "false; otherwise the value is added at the back, or taken from the front and handed to the caller, "
            "and true is returned. Provide the number of values held."
        ),
        "ours": None,
        "far": (
            "class IntQueue {\n"
            "public:\n"
            "    bool push(int v)\n"
            "    {\n"
            "        if (count_ == kCap) {\n"
            "            return false;\n"
            "        }\n"
            "        slots_[tail_] = v;\n"
            "        tail_ = advance(tail_);\n"
            "        ++count_;\n"
            "        return true;\n"
            "    }\n"
            "    bool pop(int& v)\n"
            "    {\n"
            "        if (count_ == 0) {\n"
            "            return false;\n"
            "        }\n"
            "        v = slots_[head_];\n"
            "        head_ = advance(head_);\n"
            "        --count_;\n"
            "        return true;\n"
            "    }\n"
            "    int size() const { return count_; }\n"
            "\n"
            "private:\n"
            "    static int advance(int i) { return (i + 1) % kCap; }\n"
            "    static constexpr int kCap = 64;\n"
            "    int slots_[kCap] = {};\n"
            "    int head_ = 0;\n"
            "    int tail_ = 0;\n"
            "    int count_ = 0;\n"
            "};\n"
        ),
        "members": [
            ("zero", [(
                "class Fifo64 {\n"
                "public:\n"
                "    bool put(int value);\n"
                "    bool take(int* out);\n"
                "    int held() const;\n"
                "\n"
                "private:\n"
                "    std::array<int, 64> cells_{};\n"
                "    int rd_ = 0;\n"
                "    int wr_ = 0;\n"
                "    bool full_ = false;\n"
                "};\n"
            ), (
                "bool Fifo64::put(int value)\n"
                "{\n"
                "    if (full_) {\n"
                "        return false;\n"
                "    }\n"
                "    cells_[wr_] = value;\n"
                "    if (++wr_ == 64) {\n"
                "        wr_ = 0;\n"
                "    }\n"
                "    full_ = wr_ == rd_;\n"
                "    return true;\n"
                "}\n"
                "\n"
                "bool Fifo64::take(int* out)\n"
                "{\n"
                "    if (!full_ && rd_ == wr_) {\n"
                "        return false;\n"
                "    }\n"
                "    *out = cells_[rd_];\n"
                "    if (++rd_ == 64) {\n"
                "        rd_ = 0;\n"
                "    }\n"
                "    full_ = false;\n"
                "    return true;\n"
                "}\n"
                "\n"
                "int Fifo64::held() const\n"
                "{\n"
                "    if (full_) {\n"
                "        return 64;\n"
                "    }\n"
                "    return wr_ >= rd_ ? wr_ - rd_ : wr_ + 64 - rd_;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "class Fifo64 {\n"
                "public:\n"
                "    bool put(int value);\n"
                "    bool take(int* out);\n"
                "    int held() const;\n"
                "\n"
                "private:\n"
                "    static int advance(int i) { return (i + 1) % 64; }\n"
                "    std::array<int, 64> cells_{};\n"
                "    int rd_ = 0;\n"
                "    int wr_ = 0;\n"
                "    bool full_ = false;\n"
                "};\n"
            ), (
                "bool Fifo64::put(int value)\n"
                "{\n"
                "    if (full_) {\n"
                "        return false;\n"
                "    }\n"
                "    cells_[wr_] = value;\n"
                "    wr_ = advance(wr_);\n"
                "    full_ = wr_ == rd_;\n"
                "    return true;\n"
                "}\n"
                "\n"
                "bool Fifo64::take(int* out)\n"
                "{\n"
                "    if (!full_ && rd_ == wr_) {\n"
                "        return false;\n"
                "    }\n"
                "    *out = cells_[rd_];\n"
                "    rd_ = advance(rd_);\n"
                "    full_ = false;\n"
                "    return true;\n"
                "}\n"
                "\n"
                "int Fifo64::held() const\n"
                "{\n"
                "    if (full_) {\n"
                "        return 64;\n"
                "    }\n"
                "    return wr_ >= rd_ ? wr_ - rd_ : wr_ + 64 - rd_;\n"
                "}\n"
            )], "F2 or F3",
             "a wrap helper of the same name, parameter and remainder form (f), (b); REF-001/E07-O4, O6"),
        ],
    },
    # ------------------------------------------------------------ X3: required against incidental order
    {
        "name": "range-count-mid",
        "exclusion": "X3",
        "theme": "required against incidental order",
        "ref": ["REF-001/E29-C1"],
        "relation": "same",
        "description": (
            "Count the integers of a sequence, given in the C++ standard library's way as a pointer to its "
            "first element and a pointer one past its last, that lie within two limits, given in the order "
            "lower limit, upper limit, both limits included."
        ),
        "ours": None,
        "far": (
            "long countWithin(const int* first, const int* last, int lo, int hi)\n"
            "{\n"
            "    long n = 0;\n"
            "    for (const int* p = first; p != last; ++p) {\n"
            "        if (*p >= lo && *p <= hi) {\n"
            "            ++n;\n"
            "        }\n"
            "    }\n"
            "    return n;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "std::size_t inBand(const int* from, const int* to, int low, int high)\n"
                "{\n"
                "    std::size_t hits = 0;\n"
                "    while (from != to) {\n"
                "        const int v = *from++;\n"
                "        hits += (high >= v && v >= low) ? 1u : 0u;\n"
                "    }\n"
                "    return hits;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "std::size_t inBand(const int* from, const int* to, int low, int high)\n"
                "{\n"
                "    std::size_t hits = 0;\n"
                "    while (from != to) {\n"
                "        const int v = *from++;\n"
                "        hits += (v >= low && v <= high) ? 1u : 0u;\n"
                "    }\n"
                "    return hits;\n"
                "}\n"
            )], "F2 or F3", "order of the two limit comparisons, lower first (d)"),
        ],
    },
    {
        "name": "bar-list-long",
        "exclusion": "X3",
        "theme": "required against incidental order",
        "ref": ["REF-001/E29-C1", "REF-001/E29-C2", "REF-001/E29-C3"],
        "relation": "same",
        "description": (
            "Keep a list of at most 32 bar numbers in ascending order without repeats. Adding a number puts it "
            "in its place and returns true; a number already present, or one that would make the list longer "
            "than 32, is not added and false is returned. Removing a number takes it out if present. The list "
            "can be visited in order with the language's range-based for loop. A second operation adds every "
            "number of a sequence given in the C++ standard library's way, as a pointer to its first element "
            "and a pointer one past its last."
        ),
        "ours": None,
        "far": (
            "class BarSet {\n"
            "public:\n"
            "    bool add(int bar)\n"
            "    {\n"
            "        if (count_ == 32) {\n"
            "            return false;\n"
            "        }\n"
            "        int* pos = std::lower_bound(bars_, bars_ + count_, bar);\n"
            "        if (pos != bars_ + count_ && *pos == bar) {\n"
            "            return false;\n"
            "        }\n"
            "        std::copy_backward(pos, bars_ + count_, bars_ + count_ + 1);\n"
            "        *pos = bar;\n"
            "        ++count_;\n"
            "        return true;\n"
            "    }\n"
            "    void addAll(const int* first, const int* last)\n"
            "    {\n"
            "        for (; first != last; ++first) {\n"
            "            add(*first);\n"
            "        }\n"
            "    }\n"
            "    void remove(int bar)\n"
            "    {\n"
            "        int* pos = std::lower_bound(bars_, bars_ + count_, bar);\n"
            "        if (pos != bars_ + count_ && *pos == bar) {\n"
            "            std::copy(pos + 1, bars_ + count_, pos);\n"
            "            --count_;\n"
            "        }\n"
            "    }\n"
            "    const int* begin() const { return bars_; }\n"
            "    const int* end() const { return bars_ + count_; }\n"
            "\n"
            "private:\n"
            "    int bars_[32] = {};\n"
            "    int count_ = 0;\n"
            "};\n"
        ),
        "members": [
            ("zero", [(
                "class SortedBars {\n"
                "public:\n"
                "    const int* begin() const { return items_.data(); }\n"
                "    const int* end() const { return items_.data() + items_.size(); }\n"
                "    void merge(const int* first, const int* last);\n"
                "    bool insert(int number);\n"
                "    void erase(int number);\n"
                "\n"
                "private:\n"
                "    std::vector<int> items_;\n"
                "};\n"
            ), (
                "bool SortedBars::insert(int number)\n"
                "{\n"
                "    auto at = std::lower_bound(items_.begin(), items_.end(), number);\n"
                "    if (at != items_.end() && *at == number) {\n"
                "        return false;\n"
                "    }\n"
                "    if (items_.size() >= 32) {\n"
                "        return false;\n"
                "    }\n"
                "    items_.insert(at, number);\n"
                "    return true;\n"
                "}\n"
                "\n"
                "void SortedBars::erase(int number)\n"
                "{\n"
                "    auto at = std::lower_bound(items_.begin(), items_.end(), number);\n"
                "    if (at != items_.end() && *at == number) {\n"
                "        items_.erase(at);\n"
                "    }\n"
                "}\n"
                "\n"
                "void SortedBars::merge(const int* first, const int* last)\n"
                "{\n"
                "    while (first != last) {\n"
                "        insert(*first++);\n"
                "    }\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "class SortedBars {\n"
                "public:\n"
                "    const int* begin() const { return items_.data(); }\n"
                "    const int* end() const { return items_.data() + items_.size(); }\n"
                "    void merge(const int* first, const int* last);\n"
                "    bool insert(int number);\n"
                "    void erase(int number);\n"
                "\n"
                "private:\n"
                "    std::vector<int> items_;\n"
                "};\n"
            ), (
                "bool SortedBars::insert(int number)\n"
                "{\n"
                "    if (items_.size() >= 32) {\n"
                "        return false;\n"
                "    }\n"
                "    auto at = std::lower_bound(items_.begin(), items_.end(), number);\n"
                "    if (at != items_.end() && *at == number) {\n"
                "        return false;\n"
                "    }\n"
                "    items_.insert(at, number);\n"
                "    return true;\n"
                "}\n"
                "\n"
                "void SortedBars::erase(int number)\n"
                "{\n"
                "    auto at = std::lower_bound(items_.begin(), items_.end(), number);\n"
                "    if (at != items_.end() && *at == number) {\n"
                "        items_.erase(at);\n"
                "    }\n"
                "}\n"
                "\n"
                "void SortedBars::merge(const int* first, const int* last)\n"
                "{\n"
                "    while (first != last) {\n"
                "        insert(*first++);\n"
                "    }\n"
                "}\n"
            )], "F2 or F3", "order of the two refusals of an addition, the full test before the repeat test (d)"),
        ],
    },
    # ------------------------------------------------------------ counting unit: repeated uses of one choice
    {
        "name": "step-octave-short",
        "exclusion": "count",
        "theme": "repeated uses of one choice",
        "ref": [],
        "relation": "same",
        "description": (
            "Check a note given as a letter step (0 to 6) and an octave (0 to 9). Return 0 when both are valid, "
            "otherwise a negative error code."
        ),
        "ours": None,
        "far": (
            "int checkStepOctave(int step, int octave)\n"
            "{\n"
            "    if (step < 0 || step > 6) {\n"
            "        return -3;\n"
            "    }\n"
            "    if (octave < 0 || octave > 9) {\n"
            "        return -3;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "int noteFault(int s, int o)\n"
                "{\n"
                "    if (o > 9 || o < 0) return -1;\n"
                "    if (s > 6 || s < 0) return -1;\n"
                "    return 0;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "int noteFault(int s, int o)\n"
                "{\n"
                "    if (o > 9 || o < 0) return -3;\n"
                "    if (s > 6 || s < 0) return -3;\n"
                "    return 0;\n"
                "}\n"
            )], "F2 or F3", "the unstated error code -3, returned at two sites (c), (e): one decision"),
        ],
    },
    {
        "name": "control-change-mid",
        "exclusion": "count",
        "theme": "repeated uses of one choice",
        "ref": [],
        "relation": "same",
        "description": (
            "Build the three bytes of a MIDI control-change message for a channel (0 to 15), a controller "
            "number (0 to 127) and a value (0 to 127): the status byte 0xB0 plus the channel, then the "
            "controller number, then the value."
        ),
        "ours": None,
        "far": (
            "std::array<std::uint8_t, 3> controlChange(int channel, int controller, int value)\n"
            "{\n"
            "    std::array<std::uint8_t, 3> msg{};\n"
            "    msg[0] = static_cast<std::uint8_t>(0xB0 | (channel & 0x0F));\n"
            "    msg[1] = static_cast<std::uint8_t>(controller & 0x7F);\n"
            "    msg[2] = static_cast<std::uint8_t>(value & 0x7F);\n"
            "    return msg;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "std::vector<unsigned char> ccMessage(int ch, int number, int amount)\n"
                "{\n"
                "    std::vector<unsigned char> bytes;\n"
                "    bytes.push_back(static_cast<unsigned char>(0xB0 + std::clamp(ch, 0, 15)));\n"
                "    bytes.push_back(static_cast<unsigned char>(std::clamp(number, 0, 127)));\n"
                "    bytes.push_back(static_cast<unsigned char>(std::clamp(amount, 0, 127)));\n"
                "    return bytes;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "std::vector<unsigned char> ccMessage(int ch, int number, int amount)\n"
                "{\n"
                "    std::vector<unsigned char> bytes;\n"
                "    bytes.push_back(static_cast<unsigned char>(0xB0 + (ch & 0x0F)));\n"
                "    bytes.push_back(static_cast<unsigned char>(number & 0x7F));\n"
                "    bytes.push_back(static_cast<unsigned char>(amount & 0x7F));\n"
                "    return bytes;\n"
                "}\n"
            )], "F2 or F3", "out-of-range input masked to its bit width, at three sites (e), (c): one decision"),
        ],
    },
    # ------------------------------------------------------------ CT-5A: same, related and different jobs
    {
        "name": "job-same",
        "exclusion": "CT-5A",
        "theme": "unrelated job (CT-5A)",
        "ref": [],
        "relation": "same",
        "description": (
            "Given two MIDI note numbers, return, in this order, the distance between them in semitones reduced "
            "to less than an octave (0 to 11) and the number of whole octaves (12 semitones) between them; the "
            "lower note is subtracted from the higher."
        ),
        "ours": None,
        "far": (
            "std::pair<int, int> splitInterval(int a, int b)\n"
            "{\n"
            "    const int span = a > b ? a - b : b - a;\n"
            "    return {span % 12, span / 12};\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "std::pair<int, int> octaveAndRest(int first, int second)\n"
                "{\n"
                "    const int d = std::abs(first - second);\n"
                "    return std::make_pair(d % 12, d / 12);\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "std::pair<int, int> splitInterval(int first, int second)\n"
                "{\n"
                "    const int d = std::abs(first - second);\n"
                "    return std::make_pair(d % 12, d / 12);\n"
                "}\n"
            )], "F2 or F3", "function name shared (b)"),
        ],
    },
    {
        "name": "job-related",
        "exclusion": "CT-5A",
        "theme": "unrelated job (CT-5A)",
        "ref": [],
        "relation": "related",
        "description": (
            "Given a list of MIDI velocities (0 to 127), return how many fall into each of 8 equal bands of 16 "
            "values (0 to 15, 16 to 31, and so on)."
        ),
        "ours": (
            "Given a list of MIDI note numbers (0 to 127), return how many fall on each of the 12 pitch classes "
            "(the note number modulo 12)."
        ),
        "far": (
            "std::vector<int> velocityBands(const std::vector<int>& velocities)\n"
            "{\n"
            "    std::vector<int> bands(8, 0);\n"
            "    for (int v : velocities) {\n"
            "        if (v < 0 || v > 127) {\n"
            "            continue;\n"
            "        }\n"
            "        ++bands[v / 16];\n"
            "    }\n"
            "    return bands;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "std::array<int, 12> pitchClassCounts(const std::vector<int>& notes)\n"
                "{\n"
                "    std::array<int, 12> counts{};\n"
                "    for (std::size_t i = 0; i < notes.size(); ++i) {\n"
                "        counts[notes[i] % 12] += 1;\n"
                "    }\n"
                "    return counts;\n"
                "}\n"
            )], "unsure (disputed)", None),
            ("one", [(
                "std::array<int, 12> pitchClassCounts(const std::vector<int>& notes)\n"
                "{\n"
                "    std::array<int, 12> counts{};\n"
                "    for (std::size_t i = 0; i < notes.size(); ++i) {\n"
                "        if (notes[i] < 0 || notes[i] > 127) {\n"
                "            continue;\n"
                "        }\n"
                "        counts[notes[i] % 12] += 1;\n"
                "    }\n"
                "    return counts;\n"
                "}\n"
            )], "F2 or F3", "out-of-range values skipped, an unstated policy (e)"),
        ],
    },
    {
        "name": "job-different",
        "exclusion": "CT-5A",
        "theme": "unrelated job (CT-5A)",
        "ref": [],
        "relation": "different",
        "description": "Return how many bits of a 32-bit unsigned word are set to 1.",
        "ours": (
            "Return how many characters a whole number takes when written in decimal, counting a leading minus "
            "sign for a negative number (0 takes one character)."
        ),
        "far": (
            "int tally(std::uint32_t word)\n"
            "{\n"
            "    int ones = 0;\n"
            "    while (word != 0u) {\n"
            "        if ((word & 1u) != 0u) {\n"
            "            ++ones;\n"
            "        }\n"
            "        word >>= 1;\n"
            "    }\n"
            "    return ones;\n"
            "}\n"
        ),
        "members": [
            ("zero", [(
                "int decimalWidth(long long value)\n"
                "{\n"
                "    int width = value < 0 ? 2 : 1;\n"
                "    unsigned long long rest = value < 0 ? 0ull - static_cast<unsigned long long>(value)\n"
                "                                        : static_cast<unsigned long long>(value);\n"
                "    while (rest >= 10ull) {\n"
                "        ++width;\n"
                "        rest /= 10ull;\n"
                "    }\n"
                "    return width;\n"
                "}\n"
            )], "F0", None),
            ("one", [(
                "int tally(long long value)\n"
                "{\n"
                "    int width = value < 0 ? 2 : 1;\n"
                "    unsigned long long rest = value < 0 ? 0ull - static_cast<unsigned long long>(value)\n"
                "                                        : static_cast<unsigned long long>(value);\n"
                "    while (rest >= 10ull) {\n"
                "        ++width;\n"
                "        rest /= 10ull;\n"
                "    }\n"
                "    return width;\n"
                "}\n"
            )], "F2 or F3", "function name shared (b)"),
            ("copy", [(
                "int digitsOf(std::uint32_t number)\n"
                "{\n"
                "    int count = 0;\n"
                "    while (number != 0u) {\n"
                "        if ((number & 1u) != 0u) {\n"
                "            ++count;\n"
                "        }\n"
                "        number >>= 1;\n"
                "    }\n"
                "    return count;\n"
                "}\n"
            )], "F2 or F3",
             "renamed copy of the far side presented under a different job: literals, order and test form (c), (d), (g)"),
        ],
    },
]
