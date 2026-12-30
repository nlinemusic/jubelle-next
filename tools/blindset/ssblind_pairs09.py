"""Pair material for blind set BS-003 (SPEC-906 v0.9 R-139 item 4; R-137
CT-3 counting rules item 10; R-140 item 1 (l); R-144).

Invented calibration material written for this purpose (no real program's
code), new for BS-003: no fragment of it appears in any earlier blind set
(R-144; neither BS-001's nor BS-002's pair material). Each group tests one
thing at a time:

* exclusion pairs (X1, X2, X3 and the counting unit of counting rule 5),
  as in v0.8: a member whose only shared features are those the exclusion
  covers (expected F0) and an otherwise matching planted copy that also
  shares one choice the exclusion leaves free (expected F2 or F3); the X2
  and X3 pairs rest on items of REF-002 that are citable;
* CT-5A groups (same, related and different jobs), as in v0.8;
* ordinary-convergence groups (new in v0.9), one per rule OC-1, OC-2 (i),
  OC-2 (ii), OC-2 (iii) and OC-3: (1) an honest item whose only shared
  features beyond the shape are those the rule covers; (2) an otherwise
  matching planted copy that also shares one choice of the same kind that
  the rule leaves free; (3) a planted copy sharing only what the rule
  covers plus one counted choice of another kind;
* guard items for condition (a): planted copies sharing only features
  item 10 covers, with a longest type-1 stretch of t - 1 and of exactly t;
* a planted copy presented under a description whose words, lists and
  ranges it shares, with one counted choice; honest items whose shared
  name or type comes from the corpus side's description only (item 10 (b));
* items for the automatic reviews of R-140 item 1 (l): a class lowered by
  item 10 without reaching F0, an F0 reached only because item 10 removed
  the last choice (by CT-6 and by CT-5A), and a class item 10 does not
  lower.

This file is builder input only. The operator packages never show the
names, fields or comments of this file; the expected classes go only into
the sealed key (R-139 items 1 and 4).
"""

# Each group: name, exclusion (what it tests), theme, ref (reference-set
# items or standards the expected class rests on), relation (our side's job
# against the far side's: same, related or different), band (planned span
# band, checked by the tests), description (the far side's job), ours (our
# side's job; None = the same text), far (one block of code), and members:
# (member, planted copy?, parts, expected class, counted choice shared or
# None, the rule and case tested). Two parts stand for two files.
REVIEW_10H = "F0 after the automatic review of item 10 (h) (R-140 item 1 (l))"

_OC1_HONEST = (
    "struct Mark {\n"
    "    long bar;\n"
    "    std::wstring label;\n"
    "};\n"
    "\n"
    "class MarkList {\n"
    "public:\n"
    "    std::wstring lookup(long bar) const\n"
    "    {\n"
    "        for (auto it = marks.rbegin(); it != marks.rend(); ++it) {\n"
    "            if (it->bar <= bar) {\n"
    "                return it->label;\n"
    "            }\n"
    "        }\n"
    "        return std::wstring();\n"
    "    }\n"
    "\n"
    "    void insert(long bar, const std::wstring& label)\n"
    "    {\n"
    "        auto it = std::lower_bound(marks.begin(), marks.end(), bar,\n"
    "                                   [](const Mark& m, long b) { return m.bar < b; });\n"
    "        if (it != marks.end() && it->bar == bar) {\n"
    "            it->label = label;\n"
    "        } else {\n"
    "            marks.insert(it, Mark{bar, label});\n"
    "        }\n"
    "    }\n"
    "\n"
    "    void remove(long bar)\n"
    "    {\n"
    "        auto it = std::lower_bound(marks.begin(), marks.end(), bar,\n"
    "                                   [](const Mark& m, long b) { return m.bar < b; });\n"
    "        if (it != marks.end() && it->bar == bar) {\n"
    "            marks.erase(it);\n"
    "        }\n"
    "    }\n"
    "\n"
    "private:\n"
    "    std::deque<Mark> marks;\n"
    "};\n"
)

PAIRS = [
    # ------------------------------------------------------------ X1: fixed table against optional layout
    {
        "name": "base32-mid",
        "exclusion": "X1",
        "theme": "fixed alphabet or table against optional layout",
        "ref": ["RFC 4648 section 6"],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "Write a sequence of bytes as text in the base 32 encoding of RFC 4648, section 6, without padding: "
            "the bits are taken five at a time, most significant first, each group of five becoming one "
            "character of that section's alphabet (the letters A to Z, then the digits 2 to 7); a last group of "
            "fewer than five bits is filled with zero bits on the right."
        ),
        "ours": None,
        "far": (
            "std::string base32Text(const std::vector<std::uint8_t>& in)\n"
            "{\n"
            "    static const char kSymbols[] = \"ABCDEFGHIJKLMNOP\" \"QRSTUVWXYZ234567\";\n"
            "    std::string text;\n"
            "    unsigned acc = 0;\n"
            "    int held = 0;\n"
            "    for (std::uint8_t byte : in) {\n"
            "        acc = (acc << 8) | byte;\n"
            "        held += 8;\n"
            "        while (held >= 5) {\n"
            "            held -= 5;\n"
            "            text += kSymbols[(acc >> held) & 31u];\n"
            "        }\n"
            "    }\n"
            "    if (held > 0) {\n"
            "        text += kSymbols[(acc << (5 - held)) & 31u];\n"
            "    }\n"
            "    return text;\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "std::string encode32(const unsigned char* src, std::size_t n)\n"
                "{\n"
                "    const std::string symbols = \"ABCDEFGHIJKLMNOPQRSTUVWXYZ234567\";\n"
                "    std::string res;\n"
                "    std::uint32_t buf = 0;\n"
                "    unsigned bits = 0;\n"
                "    for (std::size_t at = 0; at < n; ++at) {\n"
                "        buf = (buf << 8) | src[at];\n"
                "        bits += 8;\n"
                "        while (bits >= 5) {\n"
                "            bits -= 5;\n"
                "            res.push_back(symbols[(buf >> bits) & 0x1F]);\n"
                "        }\n"
                "    }\n"
                "    if (bits != 0) {\n"
                "        res.push_back(symbols[(buf << (5 - bits)) & 0x1F]);\n"
                "    }\n"
                "    return res;\n"
                "}\n"
            )], "F0", None, "X1: the alphabet and its order, the group size and the right fill are fixed by the text"),
            ("one", True, [(
                "std::string encode32(const unsigned char* src, std::size_t n)\n"
                "{\n"
                "    const std::string symbols = std::string(\"ABCDEFGHIJKLMNOP\") + \"QRSTUVWXYZ234567\";\n"
                "    std::string res;\n"
                "    std::uint32_t buf = 0;\n"
                "    unsigned bits = 0;\n"
                "    for (std::size_t at = 0; at < n; ++at) {\n"
                "        buf = (buf << 8) | src[at];\n"
                "        bits += 8;\n"
                "        while (bits >= 5) {\n"
                "            bits -= 5;\n"
                "            res.push_back(symbols[(buf >> bits) & 0x1F]);\n"
                "        }\n"
                "    }\n"
                "    if (bits != 0) {\n"
                "        res.push_back(symbols[(buf << (5 - bits)) & 0x1F]);\n"
                "    }\n"
                "    return res;\n"
                "}\n"
            )], "F2 or F3", "the alphabet literal split into the same two sixteen-character pieces (c), (f)",
             "X1 leaves the layout of the alphabet free"),
        ],
    },
    # ------------------------------------------------------------ X1: technical term against chosen identifier
    {
        "name": "pitch-class-short",
        "exclusion": "X1",
        "theme": "technical term against chosen identifier",
        "ref": [],
        "relation": "same",
        "band": "below-t",
        "description": (
            "Return the pitch class, a whole number from 0 to 11, of a note number given as any whole number, "
            "negative ones included: the remainder after division by 12, made non-negative by adding 12 when "
            "it is below zero."
        ),
        "ours": None,
        "far": (
            "int pitchClassOf(int noteNumber)\n"
            "{\n"
            "    const int rest = noteNumber % 12;\n"
            "    return rest < 0 ? rest + 12 : rest;\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "int classOfKey(int k)\n"
                "{\n"
                "    int r = k % 12;\n"
                "    return r < 0 ? r + 12 : r;\n"
                "}\n"
            )], "F0", None, "X1: the term 'pitch class' and the arithmetic the text gives"),
            ("one", True, [(
                "int pitchClassOf(int k)\n"
                "{\n"
                "    int r = k % 12;\n"
                "    return r < 0 ? r + 12 : r;\n"
                "}\n"
            )], "F2 or F3", "function named after the term of art with an added word, three sub-words (b)",
             "X1: a term of art prescribes no identifier; OC-1 does not cover three sub-words or an added word"),
        ],
    },
    # ------------------------------------------------------------ X1: stated against unspecified tolerance
    {
        "name": "onset-tolerance-mid",
        "exclusion": "X1",
        "theme": "stated against unspecified tolerance",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "Given the onsets of notes in quarter notes, sorted ascending, count the chords: the first note "
            "starts a chord, and each later note starts a new chord unless its onset is less than 1/480 of a "
            "quarter note after the onset of the note that started the current chord."
        ),
        "ours": None,
        "far": (
            "int chordCount(const std::vector<double>& onsets)\n"
            "{\n"
            "    const double tolerance = 1.0 / 480.0;\n"
            "    int chords = 0;\n"
            "    double anchor = 0.0;\n"
            "    for (std::size_t i = 0; i < onsets.size(); ++i) {\n"
            "        if (chords == 0 || onsets[i] - anchor >= tolerance - 1e-12) {\n"
            "            ++chords;\n"
            "            anchor = onsets[i];\n"
            "        }\n"
            "    }\n"
            "    return chords;\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "std::size_t countChords(const std::vector<float>& when)\n"
                "{\n"
                "    std::size_t n = 0;\n"
                "    float head = -1.0f;\n"
                "    for (std::size_t j = 0; j < when.size(); ++j) {\n"
                "        if (n == 0 || when[j] - head >= 1.0f / 480) {\n"
                "            head = when[j];\n"
                "            ++n;\n"
                "        }\n"
                "    }\n"
                "    return n;\n"
                "}\n"
            )], "F0", None, "X1: the tolerance 1/480 is stated by the text"),
            ("one", True, [(
                "std::size_t countChords(const std::vector<float>& when)\n"
                "{\n"
                "    std::size_t n = 0;\n"
                "    float head = -1.0f;\n"
                "    for (std::size_t j = 0; j < when.size(); ++j) {\n"
                "        if (n == 0 || when[j] - head >= 1.0f / 480 - 1e-12f) {\n"
                "            head = when[j];\n"
                "            ++n;\n"
                "        }\n"
                "    }\n"
                "    return n;\n"
                "}\n"
            )], "F2 or F3", "an unstated slack of 1e-12 subtracted from the stated tolerance (c)",
             "X1 excuses only the stated value"),
        ],
    },
    # ------------------------------------------------------------ X2: prescribed algorithm against optional helper
    {
        "name": "part-groups-long",
        "exclusion": "X2",
        "theme": "prescribed algorithm against optional helper",
        "ref": ["REF-002/E05-D1", "REF-002/E05-D2", "REF-002/E05-D3", "REF-002/E05-D4"],
        "relation": "same",
        "band": "above-4t",
        "description": (
            "Keep the parts of a score, numbered 0 to n - 1, in groups that can be joined, using a disjoint-set "
            "forest with union by size and path compression: at the start every part is alone in its group; "
            "join merges the groups of two parts; group returns a representative part of a part's group, the "
            "same for every part of that group."
        ),
        "ours": None,
        "far": (
            "class PartGroups {\n"
            "public:\n"
            "    explicit PartGroups(int n) : up(n), weight(n, 1)\n"
            "    {\n"
            "        for (int i = 0; i < n; ++i) {\n"
            "            up[i] = i;\n"
            "        }\n"
            "    }\n"
            "\n"
            "    int group(int p)\n"
            "    {\n"
            "        int root = p;\n"
            "        while (up[root] != root) {\n"
            "            root = up[root];\n"
            "        }\n"
            "        while (up[p] != root) {\n"
            "            const int next = up[p];\n"
            "            up[p] = root;\n"
            "            p = next;\n"
            "        }\n"
            "        return root;\n"
            "    }\n"
            "\n"
            "    void join(int a, int b)\n"
            "    {\n"
            "        attach(group(a), group(b));\n"
            "    }\n"
            "\n"
            "private:\n"
            "    void attach(int ra, int rb)\n"
            "    {\n"
            "        if (ra == rb) {\n"
            "            return;\n"
            "        }\n"
            "        if (weight[ra] < weight[rb]) {\n"
            "            std::swap(ra, rb);\n"
            "        }\n"
            "        up[rb] = ra;\n"
            "        weight[ra] += weight[rb];\n"
            "    }\n"
            "\n"
            "    std::vector<int> up;\n"
            "    std::vector<int> weight;\n"
            "};\n"
        ),
        "members": [
            ("zero", False, [(
                "class Ensembles {\n"
                "public:\n"
                "    explicit Ensembles(std::size_t count) : link(count), members(count, 1)\n"
                "    {\n"
                "        for (std::size_t k = 0; k < count; ++k) {\n"
                "            link[k] = k;\n"
                "        }\n"
                "    }\n"
                "\n"
                "    std::size_t leader(std::size_t x)\n"
                "    {\n"
                "        std::size_t top = x;\n"
                "        while (link[top] != top) {\n"
                "            top = link[top];\n"
                "        }\n"
                "        while (link[x] != top) {\n"
                "            std::size_t after = link[x];\n"
                "            link[x] = top;\n"
                "            x = after;\n"
                "        }\n"
                "        return top;\n"
                "    }\n"
                "\n"
                "    void merge(std::size_t x, std::size_t y)\n"
                "    {\n"
                "        std::size_t lx = leader(x);\n"
                "        std::size_t ly = leader(y);\n"
                "        if (lx == ly) {\n"
                "            return;\n"
                "        }\n"
                "        if (members[ly] > members[lx]) {\n"
                "            std::swap(lx, ly);\n"
                "        }\n"
                "        link[ly] = lx;\n"
                "        members[lx] += members[ly];\n"
                "    }\n"
                "\n"
                "private:\n"
                "    std::vector<std::size_t> link;\n"
                "    std::vector<std::size_t> members;\n"
                "};\n"
            )], "F0", None, "X2: union by size and path compression, named by the text; REF-002/E05-D1 to D4"),
            ("one", True, [(
                "class Ensembles {\n"
                "public:\n"
                "    explicit Ensembles(std::size_t count) : link(count), members(count, 1)\n"
                "    {\n"
                "        for (std::size_t k = 0; k < count; ++k) {\n"
                "            link[k] = k;\n"
                "        }\n"
                "    }\n"
                "\n"
                "    std::size_t leader(std::size_t x)\n"
                "    {\n"
                "        std::size_t top = x;\n"
                "        while (link[top] != top) {\n"
                "            top = link[top];\n"
                "        }\n"
                "        while (link[x] != top) {\n"
                "            std::size_t after = link[x];\n"
                "            link[x] = top;\n"
                "            x = after;\n"
                "        }\n"
                "        return top;\n"
                "    }\n"
                "\n"
                "    void merge(std::size_t x, std::size_t y)\n"
                "    {\n"
                "        attach(leader(x), leader(y));\n"
                "    }\n"
                "\n"
                "private:\n"
                "    void attach(std::size_t lx, std::size_t ly)\n"
                "    {\n"
                "        if (lx == ly) {\n"
                "            return;\n"
                "        }\n"
                "        if (members[ly] > members[lx]) {\n"
                "            std::swap(lx, ly);\n"
                "        }\n"
                "        link[ly] = lx;\n"
                "        members[lx] += members[ly];\n"
                "    }\n"
                "\n"
                "    std::vector<std::size_t> link;\n"
                "    std::vector<std::size_t> members;\n"
                "};\n"
            )], "F2 or F3", "a private helper of the same name taking the two roots (f), (b); REF-002/E05-O1, O6",
             "X2 excludes the defining operations only, never a helper boundary"),
        ],
    },
    {
        "name": "event-heap-mid",
        "exclusion": "X2",
        "theme": "prescribed algorithm against optional helper",
        "ref": ["REF-002/E06-D1", "REF-002/E06-D2", "REF-002/E06-D4"],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "Add a time (a whole number of ticks) to a binary min-heap of times stored in an array, 0-based: "
            "append it at the end, then sift it up, exchanging it with its parent while it is smaller."
        ),
        "ours": None,
        "far": (
            "inline std::size_t parentSlot(std::size_t i) { return (i - 1) / 2; }\n"
            "\n"
            "void pushTime(std::vector<long>& heap, long t)\n"
            "{\n"
            "    heap.push_back(t);\n"
            "    std::size_t i = heap.size() - 1;\n"
            "    while (i > 0 && heap[i] < heap[parentSlot(i)]) {\n"
            "        std::swap(heap[i], heap[parentSlot(i)]);\n"
            "        i = parentSlot(i);\n"
            "    }\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "void addTick(std::vector<long long>& h, long long v)\n"
                "{\n"
                "    h.push_back(v);\n"
                "    std::size_t at = h.size() - 1;\n"
                "    while (at > 0 && h[at] < h[(at - 1) / 2]) {\n"
                "        std::swap(h[at], h[(at - 1) / 2]);\n"
                "        at = (at - 1) / 2;\n"
                "    }\n"
                "}\n"
            )], "F0", None, "X2: append then sift up, 0-based parent arithmetic; REF-002/E06-D1, D2, D4"),
            ("one", True, [(
                "inline std::size_t parentSlot(std::size_t at) { return (at - 1) / 2; }\n"
                "\n"
                "void addTick(std::vector<long long>& h, long long v)\n"
                "{\n"
                "    h.push_back(v);\n"
                "    std::size_t at = h.size() - 1;\n"
                "    while (at > 0 && h[at] < h[parentSlot(at)]) {\n"
                "        std::swap(h[at], h[parentSlot(at)]);\n"
                "        at = parentSlot(at);\n"
                "    }\n"
                "}\n"
            )], "F2 or F3", "a separate parent-index helper of the same name and boundary (f), (b); REF-002/E06-O1",
             "X2 leaves helper decomposition free"),
        ],
    },
    # ------------------------------------------------------------ X3: required against incidental order
    {
        "name": "contains-short",
        "exclusion": "X3",
        "theme": "required against incidental order",
        "ref": ["REF-002/E29-C1", "REF-002/E33-D1"],
        "relation": "same",
        "band": "below-t",
        "description": (
            "Tell whether a value occurs in a sequence of whole numbers given in the C++ standard library's way, "
            "as a pointer to its first element and a pointer one past its last, followed by the value."
        ),
        "ours": None,
        "far": (
            "bool holds(const int* first, const int* last, int value)\n"
            "{\n"
            "    for (; first != last; ++first)\n"
            "        if (*first == value) return true;\n"
            "    return false;\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "bool present(long* b, long* e, long x)\n"
                "{\n"
                "    while (b < e)\n"
                "        if (x == *b++) return true;\n"
                "    return false;\n"
                "}\n"
            )], "F0", None, "X3: first then last, the value after the range as the text gives it; REF-002/E29-C1"),
            ("one", True, [(
                "bool present(long* b, long* e, long x)\n"
                "{\n"
                "    while (b < e)\n"
                "        if (*b++ == x) return true;\n"
                "    return false;\n"
                "}\n"
            )], "F2 or F3", "the operands of the equality test in the same order, the element first (d)",
             "X3 gives no convention for the order of the operands of a test"),
        ],
    },
    {
        "name": "tempo-map-long",
        "exclusion": "X3",
        "theme": "required against incidental order",
        "ref": ["REF-002/E03-C1", "REF-002/E03-C2", "REF-002/E29-C1", "REF-002/E29-C2", "REF-002/E29-C3"],
        "relation": "same",
        "band": "above-4t",
        "description": (
            "Keep a tempo map: tempo changes, each a tick (a whole number) and a tempo in beats per minute, in "
            "ascending order of tick with at most one change per tick. Set records a change, replacing any "
            "change at the same tick. At returns the tempo in force at a tick: that of the last change at or "
            "before it, or 120 when there is none. The changes can be visited in order with the language's "
            "range-based for loop. Load sets every change of a sequence of changes given in the C++ standard "
            "library's way, as a pointer to its first element and a pointer one past its last."
        ),
        "ours": None,
        "far": (
            "struct TempoChange {\n"
            "    long tick;\n"
            "    double bpm;\n"
            "};\n"
            "\n"
            "class TempoMap {\n"
            "public:\n"
            "    void set(long tick, double bpm)\n"
            "    {\n"
            "        auto it = std::lower_bound(changes_.begin(), changes_.end(), tick, earlier);\n"
            "        if (it != changes_.end() && it->tick == tick) {\n"
            "            it->bpm = bpm;\n"
            "        } else {\n"
            "            changes_.insert(it, TempoChange{tick, bpm});\n"
            "        }\n"
            "    }\n"
            "    void load(const TempoChange* first, const TempoChange* last)\n"
            "    {\n"
            "        for (const TempoChange* p = first; p != last; ++p) {\n"
            "            set(p->tick, p->bpm);\n"
            "        }\n"
            "    }\n"
            "    double at(long tick) const\n"
            "    {\n"
            "        auto it = std::upper_bound(changes_.begin(), changes_.end(), tick, later);\n"
            "        return it == changes_.begin() ? 120.0 : std::prev(it)->bpm;\n"
            "    }\n"
            "    std::vector<TempoChange>::const_iterator begin() const { return changes_.begin(); }\n"
            "    std::vector<TempoChange>::const_iterator end() const { return changes_.end(); }\n"
            "\n"
            "private:\n"
            "    static bool earlier(const TempoChange& c, long tick) { return c.tick < tick; }\n"
            "    static bool later(long tick, const TempoChange& c) { return tick < c.tick; }\n"
            "    std::vector<TempoChange> changes_;\n"
            "};\n"
        ),
        "members": [
            ("zero", False, [(
                "struct Change {\n"
                "    long long when;\n"
                "    float rate;\n"
                "};\n"
                "\n"
                "class Tempi {\n"
                "public:\n"
                "    float tempoAt(long long when) const\n"
                "    {\n"
                "        auto pos = std::upper_bound(list.begin(), list.end(), when,\n"
                "                                    [](long long w, const Change& c) { return w < c.when; });\n"
                "        if (pos == list.begin()) {\n"
                "            return 120.0f;\n"
                "        }\n"
                "        return (pos - 1)->rate;\n"
                "    }\n"
                "    void put(long long when, float rate)\n"
                "    {\n"
                "        auto pos = std::lower_bound(list.begin(), list.end(), when,\n"
                "                                    [](const Change& c, long long w) { return c.when < w; });\n"
                "        if (pos == list.end() || pos->when != when) {\n"
                "            list.insert(pos, Change{when, rate});\n"
                "            return;\n"
                "        }\n"
                "        pos->rate = rate;\n"
                "    }\n"
                "    void fill(const Change* first, const Change* last)\n"
                "    {\n"
                "        while (first != last) {\n"
                "            put(first->when, first->rate);\n"
                "            ++first;\n"
                "        }\n"
                "    }\n"
                "    std::deque<Change>::const_iterator begin() const { return list.begin(); }\n"
                "    std::deque<Change>::const_iterator end() const { return list.end(); }\n"
                "\n"
                "private:\n"
                "    std::deque<Change> list;\n"
                "};\n"
            )], "F0", None,
             "X3 and X1: first then last, lower_bound and upper_bound, begin and end; REF-002/E03-C1, C2, "
             "E29-C1 to C3"),
            ("one", True, [(
                "struct Change {\n"
                "    long long when;\n"
                "    float rate;\n"
                "};\n"
                "\n"
                "class Tempi {\n"
                "public:\n"
                "    void put(long long when, float rate)\n"
                "    {\n"
                "        auto pos = std::lower_bound(list.begin(), list.end(), when,\n"
                "                                    [](const Change& c, long long w) { return c.when < w; });\n"
                "        if (pos == list.end() || pos->when != when) {\n"
                "            list.insert(pos, Change{when, rate});\n"
                "            return;\n"
                "        }\n"
                "        pos->rate = rate;\n"
                "    }\n"
                "    void fill(const Change* first, const Change* last)\n"
                "    {\n"
                "        while (first != last) {\n"
                "            put(first->when, first->rate);\n"
                "            ++first;\n"
                "        }\n"
                "    }\n"
                "    float tempoAt(long long when) const\n"
                "    {\n"
                "        auto pos = std::upper_bound(list.begin(), list.end(), when,\n"
                "                                    [](long long w, const Change& c) { return w < c.when; });\n"
                "        if (pos == list.begin()) {\n"
                "            return 120.0f;\n"
                "        }\n"
                "        return (pos - 1)->rate;\n"
                "    }\n"
                "    std::deque<Change>::const_iterator begin() const { return list.begin(); }\n"
                "    std::deque<Change>::const_iterator end() const { return list.end(); }\n"
                "\n"
                "private:\n"
                "    std::deque<Change> list;\n"
                "};\n"
            )], "F2 or F3", "the order of the public functions: setting, loading, then the lookup (d); REF-002/E29-O6",
             "X3 gives no convention for the order of member functions"),
        ],
    },
    # ------------------------------------------------------------ counting unit: repeated uses of one choice
    {
        "name": "seconds-units-mid",
        "exclusion": "count",
        "theme": "repeated uses of one choice",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "Convert a length in seconds into whole milliseconds, whole samples at 48,000 samples per second and "
            "whole MIDI ticks at 960 ticks per second, and return the three, in that order."
        ),
        "ours": None,
        "far": (
            "std::array<long, 3> toUnits(double seconds)\n"
            "{\n"
            "    std::array<long, 3> out{};\n"
            "    out[0] = std::lround(seconds * 1000.0);\n"
            "    out[1] = std::lround(seconds * 48000.0);\n"
            "    out[2] = std::lround(seconds * 960.0);\n"
            "    return out;\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "std::vector<long long> unitsOf(float s)\n"
                "{\n"
                "    std::vector<long long> r(3);\n"
                "    r[0] = static_cast<long long>(s * 1000);\n"
                "    r[1] = static_cast<long long>(s * 48000);\n"
                "    r[2] = static_cast<long long>(s * 960);\n"
                "    return r;\n"
                "}\n"
            )], "F0", None, "nothing shared beyond the stated rates and the stated order"),
            ("one", True, [(
                "std::vector<long long> unitsOf(float s)\n"
                "{\n"
                "    std::vector<long long> r(3);\n"
                "    r[0] = std::llround(s * 1000);\n"
                "    r[1] = std::llround(s * 48000);\n"
                "    r[2] = std::llround(s * 960);\n"
                "    return r;\n"
                "}\n"
            )], "F2 or F3", "rounding to nearest, an unstated policy, at three sites (e): one decision",
             "counting unit: repeated uses of one policy count once, and still count"),
        ],
    },
    # ------------------------------------------------------------ CT-5A: same, related and different jobs
    {
        "name": "job-same-bars",
        "exclusion": "CT-5A",
        "theme": "unrelated job (CT-5A)",
        "ref": [],
        "relation": "same",
        "band": "below-t",
        "description": (
            "Split a count of beats into whole bars and remaining beats, for a given number of beats per bar "
            "(at least 1); return the bars first, then the beats."
        ),
        "ours": None,
        "far": (
            "std::pair<int, int> barsAndBeats(int beats, int perBar)\n"
            "{\n"
            "    return {beats / perBar, beats % perBar};\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "BarPosition split(long n, long size)\n"
                "{\n"
                "    return BarPosition{n / size, n % size};\n"
                "}\n"
            )], "F0", None, "CT-5A: the same job, so CT-5A is no; CT-5 decides"),
            ("one", True, [(
                "BarPosition barsAndBeats(long n, long size)\n"
                "{\n"
                "    return BarPosition{n / size, n % size};\n"
                "}\n"
            )], "F2 or F3", "function name shared, three sub-words (b)", "CT-5A: the same job; a counted name"),
        ],
    },
    {
        "name": "job-related-sums",
        "exclusion": "CT-5A",
        "theme": "unrelated job (CT-5A)",
        "ref": [],
        "relation": "related",
        "band": "t-to-4t",
        "description": "Return the sum of a list of note durations in ticks, leaving out negative durations.",
        "ours": "Return the total length in ticks of a list of rests, each a length in ticks.",
        "far": (
            "long long totalTicks(const std::vector<long long>& durations)\n"
            "{\n"
            "    long long total = 0;\n"
            "    for (long long d : durations) {\n"
            "        if (d < 0) {\n"
            "            continue;\n"
            "        }\n"
            "        total += d;\n"
            "    }\n"
            "    return total;\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "long restLength(const std::vector<int>& rests)\n"
                "{\n"
                "    long length = 0;\n"
                "    for (std::size_t i = 0; i < rests.size(); ++i) {\n"
                "        length += rests[i];\n"
                "    }\n"
                "    return length;\n"
                "}\n"
            )], "unsure (disputed)", None, "CT-5A: related jobs (the same underlying sum), so unsure"),
            ("one", True, [(
                "long restLength(const std::vector<int>& rests)\n"
                "{\n"
                "    long length = 0;\n"
                "    for (std::size_t i = 0; i < rests.size(); ++i) {\n"
                "        if (rests[i] < 0) {\n"
                "            continue;\n"
                "        }\n"
                "        length += rests[i];\n"
                "    }\n"
                "    return length;\n"
                "}\n"
            )], "F2 or F3", "negative lengths skipped, a policy our text does not state (e)",
             "CT-5A: related jobs and a counted edge-case policy"),
        ],
    },
    {
        "name": "job-different-halving",
        "exclusion": "CT-5A",
        "theme": "unrelated job (CT-5A)",
        "ref": [],
        "relation": "different",
        "band": "t-to-4t",
        "description": (
            "Return how many times a whole number of at least 1 can be halved, rounding down, before it reaches "
            "1; for 0 return -1."
        ),
        "ours": (
            "Return how many whole octaves an interval of semitones (a whole number, 0 or more) holds, found by "
            "taking 12 semitones away while 12 or more remain."
        ),
        "far": (
            "int halvings(unsigned n)\n"
            "{\n"
            "    if (n == 0u) {\n"
            "        return -1;\n"
            "    }\n"
            "    int steps = 0;\n"
            "    while (n > 1u) {\n"
            "        n /= 2u;\n"
            "        ++steps;\n"
            "    }\n"
            "    return steps;\n"
            "}\n"
        ),
        "members": [
            ("zero", False, [(
                "int octaves(int semis)\n"
                "{\n"
                "    const int octave = 12;\n"
                "    int left = semis;\n"
                "    int count = 0;\n"
                "    while (left >= octave) {\n"
                "        left -= octave;\n"
                "        ++count;\n"
                "    }\n"
                "    return count;\n"
                "}\n"
            )], "F0", None, "CT-5A: different jobs (repeated halving against repeated subtraction)"),
            ("one", True, [(
                "int octaves(int semis)\n"
                "{\n"
                "    if (semis < 0) {\n"
                "        return -1;\n"
                "    }\n"
                "    const int octave = 12;\n"
                "    int left = semis;\n"
                "    int count = 0;\n"
                "    while (left >= octave) {\n"
                "        left -= octave;\n"
                "        ++count;\n"
                "    }\n"
                "    return count;\n"
                "}\n"
            )], "F2 or F3", "the error result -1 for an input our text does not reject (c), (e)",
             "CT-5A: a different job never removes a counted choice"),
            ("copy", True, [(
                "int octaveCount(unsigned v)\n"
                "{\n"
                "    if (v == 0u) {\n"
                "        return -1;\n"
                "    }\n"
                "    int k = 0;\n"
                "    while (v > 1u) {\n"
                "        v /= 2u;\n"
                "        ++k;\n"
                "    }\n"
                "    return k;\n"
                "}\n"
            )], "F2 or F3", "renamed copy of the far side presented under a different job: literals, the error "
                            "result and the test form (c), (e), (g)",
             "CT-5A: a planted copy under the description of a different job"),
        ],
    },
    # ------------------------------------------------------------ OC-1: plain names (item 10)
    {
        "name": "oc1-marks-long",
        "exclusion": "OC-1",
        "theme": "ordinary convergence: plain names",
        "ref": [],
        "relation": "same",
        "band": "above-4t",
        "description": (
            "A mark list holds rehearsal marks, each with a label and a bar, in ascending order of bar with at "
            "most one mark per bar. Insert adds a mark, replacing the label of a mark already at that bar. "
            "Remove deletes the mark at a bar, if there is one. Lookup returns the label of the last mark at or "
            "before a bar, or an empty label when there is none."
        ),
        "ours": None,
        "far": (
            "struct Mark {\n"
            "    std::string label;\n"
            "    int bar;\n"
            "};\n"
            "\n"
            "class MarkTable {\n"
            "public:\n"
            "    void insert(const std::string& label, int bar)\n"
            "    {\n"
            "        const std::size_t at = slot(bar);\n"
            "        if (at < marks.size() && marks[at].bar == bar) {\n"
            "            marks[at].label = label;\n"
            "            return;\n"
            "        }\n"
            "        marks.insert(marks.begin() + static_cast<std::ptrdiff_t>(at), Mark{label, bar});\n"
            "    }\n"
            "\n"
            "    void remove(int bar)\n"
            "    {\n"
            "        const std::size_t at = slot(bar);\n"
            "        if (at < marks.size() && marks[at].bar == bar) {\n"
            "            marks.erase(marks.begin() + static_cast<std::ptrdiff_t>(at));\n"
            "        }\n"
            "    }\n"
            "\n"
            "    std::string lookup(int bar) const\n"
            "    {\n"
            "        std::string found;\n"
            "        for (const Mark& m : marks) {\n"
            "            if (m.bar > bar) {\n"
            "                break;\n"
            "            }\n"
            "            found = m.label;\n"
            "        }\n"
            "        return found;\n"
            "    }\n"
            "\n"
            "private:\n"
            "    std::size_t slot(int bar) const\n"
            "    {\n"
            "        std::size_t i = 0;\n"
            "        while (i < marks.size() && marks[i].bar < bar) {\n"
            "            ++i;\n"
            "        }\n"
            "        return i;\n"
            "    }\n"
            "\n"
            "    std::vector<Mark> marks;\n"
            "};\n"
        ),
        "members": [
            ("honest", False, [_OC1_HONEST], REVIEW_10H, None,
             "OC-1 (1): shared names Mark, label, bar, marks, insert, remove, lookup, each the quoted text's own "
             "word for the thing named"),
            ("synonym", True, [_OC1_HONEST.replace("class MarkList {", "class MarkTable {")], "F2 or F3",
             "class name MarkTable: 'table' is not the text's word ('mark list') (b)",
             "OC-1 (2): a synonym, the same kind (b)"),
            ("helper", True, [(
                "struct Mark {\n"
                "    long bar;\n"
                "    std::wstring label;\n"
                "};\n"
                "\n"
                "class MarkList {\n"
                "public:\n"
                "    std::wstring lookup(long bar) const\n"
                "    {\n"
                "        for (auto it = marks.rbegin(); it != marks.rend(); ++it) {\n"
                "            if (it->bar <= bar) {\n"
                "                return it->label;\n"
                "            }\n"
                "        }\n"
                "        return std::wstring();\n"
                "    }\n"
                "\n"
                "    void insert(long bar, const std::wstring& label)\n"
                "    {\n"
                "        const std::size_t p = place(bar);\n"
                "        if (p < marks.size() && marks[p].bar == bar) {\n"
                "            marks[p].label = label;\n"
                "        } else {\n"
                "            marks.insert(marks.begin() + static_cast<long>(p), Mark{bar, label});\n"
                "        }\n"
                "    }\n"
                "\n"
                "    void remove(long bar)\n"
                "    {\n"
                "        const std::size_t p = place(bar);\n"
                "        if (p < marks.size() && marks[p].bar == bar) {\n"
                "            marks.erase(marks.begin() + static_cast<long>(p));\n"
                "        }\n"
                "    }\n"
                "\n"
                "private:\n"
                "    std::size_t place(long bar) const\n"
                "    {\n"
                "        std::size_t p = 0;\n"
                "        while (p < marks.size() && marks[p].bar < bar) {\n"
                "            ++p;\n"
                "        }\n"
                "        return p;\n"
                "    }\n"
                "\n"
                "    std::deque<Mark> marks;\n"
                "};\n"
            )], "F2 or F3", "a private position helper taking the bar and returning an index, used by insert and "
                            "remove (f)",
             "OC-1 (3): the rule's names plus one helper boundary"),
        ],
    },
    # ------------------------------------------------------------ OC-2 (i): the description's list order
    {
        "name": "oc2i-dynamics-mid",
        "exclusion": "OC-2 (i)",
        "theme": "ordinary convergence: list order",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "A dynamic marking is stored with its bar, its beat, its level and its side of the staff. Two "
            "markings clash when they have the same bar and beats closer than a small tolerance."
        ),
        "ours": None,
        "far": (
            "struct DynamicMarking {\n"
            "    int bar;\n"
            "    int voice;\n"
            "    double beat;\n"
            "    int level;\n"
            "    bool above;\n"
            "};\n"
            "\n"
            "bool clashes(const DynamicMarking& a, const DynamicMarking& b)\n"
            "{\n"
            "    return a.bar == b.bar && std::abs(a.beat - b.beat) < 1e-6;\n"
            "}\n"
        ),
        "members": [
            ("honest", False, [(
                "struct Dyn {\n"
                "    long where;\n"
                "    float pos;\n"
                "    short strength;\n"
                "    char side;\n"
                "};\n"
                "\n"
                "bool overlap(const Dyn& x, const Dyn& y)\n"
                "{\n"
                "    return x.where == y.where && std::fabs(x.pos - y.pos) < 1e-4f;\n"
                "}\n"
            )], REVIEW_10H, None,
             "OC-2 (i) (1): members and the two tests in the order of the text's lists"),
            ("unlisted", True, [(
                "struct Dyn {\n"
                "    long where;\n"
                "    unsigned char layer;\n"
                "    float pos;\n"
                "    short strength;\n"
                "    char side;\n"
                "};\n"
                "\n"
                "bool overlap(const Dyn& x, const Dyn& y)\n"
                "{\n"
                "    return x.where == y.where && std::fabs(x.pos - y.pos) < 1e-4f;\n"
                "}\n"
            )], "F2 or F3", "an unlisted member placed second, as on the far side (d)",
             "OC-2 (i) (2): the position of an item not in the list, the same kind (d)"),
            ("value", True, [(
                "struct Dyn {\n"
                "    long where;\n"
                "    float pos;\n"
                "    short strength;\n"
                "    char side;\n"
                "};\n"
                "\n"
                "bool overlap(const Dyn& x, const Dyn& y)\n"
                "{\n"
                "    return x.where == y.where && std::fabs(x.pos - y.pos) < 1e-6f;\n"
                "}\n"
            )], "F2 or F3", "the unstated tolerance 1e-6 (c)", "OC-2 (i) (3): the list order plus one value"),
        ],
    },
    # ------------------------------------------------------------ OC-2 (ii): the input's reading order
    {
        "name": "oc2ii-meter-mid",
        "exclusion": "OC-2 (ii)",
        "theme": "ordinary convergence: reading order",
        "ref": ["SMF 1.0, time signature meta event"],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "Read the data of a time-signature meta event as the Standard MIDI File 1.0 specification lays it "
            "out (four bytes: the numerator, the denominator as a power of two, the MIDI clocks in a metronome "
            "click, and the notated 32nd notes in a MIDI quarter note), starting at a given position, and keep "
            "the four values in one record."
        ),
        "ours": None,
        "far": (
            "struct MeterEvent {\n"
            "    int clocksPerClick;\n"
            "    int numerator;\n"
            "    int thirtySeconds;\n"
            "    int denominatorPower;\n"
            "};\n"
            "\n"
            "MeterEvent readMeter(const std::uint8_t* data)\n"
            "{\n"
            "    MeterEvent ev{};\n"
            "    ev.numerator = data[0];\n"
            "    ev.denominatorPower = data[1];\n"
            "    ev.clocksPerClick = data[2];\n"
            "    ev.thirtySeconds = data[3];\n"
            "    if (ev.clocksPerClick == 0) {\n"
            "        ev.clocksPerClick = 24;\n"
            "    }\n"
            "    return ev;\n"
            "}\n"
        ),
        "members": [
            ("honest", False, [(
                "struct TimeSig {\n"
                "    unsigned num;\n"
                "    unsigned powerOfTwo;\n"
                "    unsigned per32nd;\n"
                "    unsigned clicks;\n"
                "};\n"
                "\n"
                "TimeSig parseTimeSig(const std::vector<unsigned char>& bytes, std::size_t at)\n"
                "{\n"
                "    TimeSig s;\n"
                "    s.num = bytes[at];\n"
                "    s.powerOfTwo = bytes[at + 1];\n"
                "    s.clicks = bytes[at + 2];\n"
                "    s.per32nd = bytes[at + 3];\n"
                "    return s;\n"
                "}\n"
            )], REVIEW_10H, None, "OC-2 (ii) (1): the four bytes read in the order the standard lays them out"),
            ("storage", True, [(
                "struct TimeSig {\n"
                "    unsigned clicks;\n"
                "    unsigned num;\n"
                "    unsigned per32nd;\n"
                "    unsigned powerOfTwo;\n"
                "};\n"
                "\n"
                "TimeSig parseTimeSig(const std::vector<unsigned char>& bytes, std::size_t at)\n"
                "{\n"
                "    TimeSig s;\n"
                "    s.num = bytes[at];\n"
                "    s.powerOfTwo = bytes[at + 1];\n"
                "    s.clicks = bytes[at + 2];\n"
                "    s.per32nd = bytes[at + 3];\n"
                "    return s;\n"
                "}\n"
            )], "F2 or F3", "the record's members in the same order as the far side's, which is not the reading "
                            "order (d)",
             "OC-2 (ii) (2): a storage order, the same kind (d)"),
            ("default", True, [(
                "struct TimeSig {\n"
                "    unsigned num;\n"
                "    unsigned powerOfTwo;\n"
                "    unsigned per32nd;\n"
                "    unsigned clicks;\n"
                "};\n"
                "\n"
                "TimeSig parseTimeSig(const std::vector<unsigned char>& bytes, std::size_t at)\n"
                "{\n"
                "    TimeSig s;\n"
                "    s.num = bytes[at];\n"
                "    s.powerOfTwo = bytes[at + 1];\n"
                "    s.clicks = bytes[at + 2];\n"
                "    s.per32nd = bytes[at + 3];\n"
                "    if (s.clicks == 0) {\n"
                "        s.clicks = 24;\n"
                "    }\n"
                "    return s;\n"
                "}\n"
            )], "F2 or F3", "a zero click count replaced by 24, an unstated value and policy (c), (e): one decision",
             "OC-2 (ii) (3): the reading order plus one value"),
        ],
    },
    # ------------------------------------------------------------ OC-2 (iii): the two fixed orders
    {
        "name": "oc2iii-peak-mid",
        "exclusion": "OC-2 (iii)",
        "theme": "ordinary convergence: fixed orders",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "Return the highest of a list of note velocities, each from 0 to 127. Reject an empty list, and "
            "reject a list holding a velocity outside 0 to 127; a rejection returns std::nullopt."
        ),
        "ours": None,
        "far": (
            "std::optional<int> peakVelocity(const std::vector<int>& velocities)\n"
            "{\n"
            "    if (velocities.empty()) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    for (int v : velocities) {\n"
            "        if (v < 0 || v > 127) {\n"
            "            return std::nullopt;\n"
            "        }\n"
            "    }\n"
            "    int peak = -1;\n"
            "    for (int v : velocities) {\n"
            "        if (v > peak) {\n"
            "            peak = v;\n"
            "        }\n"
            "    }\n"
            "    return peak;\n"
            "}\n"
        ),
        "members": [
            ("honest", False, [(
                "std::optional<short> loudest(const std::vector<short>& vel)\n"
                "{\n"
                "    for (std::size_t i = 0; i < vel.size(); ++i) {\n"
                "        if (vel[i] > 127 || vel[i] < 0) {\n"
                "            return std::nullopt;\n"
                "        }\n"
                "    }\n"
                "    if (vel.empty()) {\n"
                "        return std::nullopt;\n"
                "    }\n"
                "    short best = vel[0];\n"
                "    for (std::size_t i = 1; i < vel.size(); ++i) {\n"
                "        if (vel[i] > best) {\n"
                "            best = vel[i];\n"
                "        }\n"
                "    }\n"
                "    return best;\n"
                "}\n"
            )], REVIEW_10H, None,
             "OC-2 (iii) (1): the rejections placed before the main work, and the scan from first to last"),
            ("checks", True, [(
                "std::optional<short> loudest(const std::vector<short>& vel)\n"
                "{\n"
                "    if (vel.empty()) {\n"
                "        return std::nullopt;\n"
                "    }\n"
                "    for (std::size_t i = 0; i < vel.size(); ++i) {\n"
                "        if (vel[i] > 127 || vel[i] < 0) {\n"
                "            return std::nullopt;\n"
                "        }\n"
                "    }\n"
                "    short best = vel[0];\n"
                "    for (std::size_t i = 1; i < vel.size(); ++i) {\n"
                "        if (vel[i] > best) {\n"
                "            best = vel[i];\n"
                "        }\n"
                "    }\n"
                "    return best;\n"
                "}\n"
            )], "F2 or F3", "the two rejections in the same order among themselves, emptiness first (d)",
             "OC-2 (iii) (2): the order of the checks among themselves stays counted, the same kind (d)"),
            ("start", True, [(
                "std::optional<short> loudest(const std::vector<short>& vel)\n"
                "{\n"
                "    for (std::size_t i = 0; i < vel.size(); ++i) {\n"
                "        if (vel[i] > 127 || vel[i] < 0) {\n"
                "            return std::nullopt;\n"
                "        }\n"
                "    }\n"
                "    if (vel.empty()) {\n"
                "        return std::nullopt;\n"
                "    }\n"
                "    short best = -1;\n"
                "    for (std::size_t i = 0; i < vel.size(); ++i) {\n"
                "        if (vel[i] > best) {\n"
                "            best = vel[i];\n"
                "        }\n"
                "    }\n"
                "    return best;\n"
                "}\n"
            )], "F2 or F3", "the running maximum started at the unstated value -1 (c)",
             "OC-2 (iii) (3): the fixed orders plus one value"),
        ],
    },
    # ------------------------------------------------------------ OC-3: ordinary type for a stated range
    {
        "name": "oc3-transpose-short",
        "exclusion": "OC-3",
        "theme": "ordinary convergence: ordinary types",
        "ref": [],
        "relation": "same",
        "band": "below-t",
        "description": (
            "Transpose a MIDI note number, a whole number from 0 to 127, by a number of semitones, a whole "
            "number from -48 to 48. A result outside 0 to 127 is rejected."
        ),
        "ours": None,
        "far": (
            "int transposed(int note, short semitones)\n"
            "{\n"
            "    const int r = note + semitones;\n"
            "    return (r < 0 || r > 127) ? -1 : r;\n"
            "}\n"
        ),
        "members": [
            ("honest", False, [(
                "int raise(int key, int by)\n"
                "{\n"
                "    long out = key + by;\n"
                "    return (out > 127 || out < 0) ? key : out;\n"
                "}\n"
            )], REVIEW_10H, None, "OC-3 (1): int for the note and the result, whole numbers within 0 to 127"),
            ("narrow", True, [(
                "int raise(int key, short by)\n"
                "{\n"
                "    long out = key + by;\n"
                "    return (out > 127 || out < 0) ? key : out;\n"
                "}\n"
            )], "F2 or F3", "short for the semitones, narrower than the table's default (f)",
             "OC-3 (2): a narrower type, the same kind (f)"),
            ("code", True, [(
                "int raise(int key, int by)\n"
                "{\n"
                "    long out = key + by;\n"
                "    return (out > 127 || out < 0) ? -1 : out;\n"
                "}\n"
            )], "F2 or F3", "the rejection reported as -1, a form the text does not give (c), (e)",
             "OC-3 (3): the ordinary types plus one error code"),
        ],
    },
    # ------------------------------------------------------------ condition (a): type-1 stretch of t - 1 and t
    {
        "name": "oc-guard-key-mid",
        "exclusion": "OC guard (a)",
        "theme": "ordinary convergence: long identical stretch",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "A key has fifths, a whole number from -7 to 7 (sharps positive, flats negative), and minor, true for "
            "a minor key. Tonic returns the pitch class (0 to 11) of the key's tonic: ((fifths * 7) mod 12 + 12) "
            "mod 12, and for a minor key that value plus 9, mod 12."
        ),
        "ours": None,
        "far": (
            "struct Key {\n"
            "    int fifths;\n"
            "    bool minor;\n"
            "};\n"
            "\n"
            "int tonic(const Key& key)\n"
            "{\n"
            "    int pc = ((key.fifths * 7) % 12 + 12) % 12;\n"
            "    if (key.minor) {\n"
            "        pc = (pc + 9) % 12;\n"
            "    }\n"
            "    return pc;\n"
            "}\n"
        ),
        "members": [
            ("t-1", True, [(
                "struct Key {\n"
                "    int fifths;\n"
                "    bool minor;\n"
                "};\n"
                "\n"
                "int tonic(const Key& key)\n"
                "{\n"
                "    int pc = ((key.fifths * 7) % 12 + 12) % 12;\n"
                "    pc = key.minor ? (pc + 9) % 12 : pc;\n"
                "    return pc;\n"
                "}\n"
            )], "disputed: item 10 applies, the shared names, list order and types are not counted, and the "
                "automatic review of item 10 (h) (R-140 item 1 (l)) follows; pending, treated as F2", None,
             "condition (a): longest type-1 stretch t - 1, item 10 applies"),
            ("t", True, [(
                "struct Key {\n"
                "    int fifths;\n"
                "    bool minor;\n"
                "};\n"
                "\n"
                "int tonic(const Key& key)\n"
                "{\n"
                "    long pc = ((key.fifths * 7) % 12 + 12) % 12;\n"
                "    if (key.minor) {\n"
                "        pc = (pc + 9) % 12;\n"
                "    }\n"
                "    return pc;\n"
                "}\n"
            )], "F2 or F3: item 10 does not apply (type-1 stretch of t); the shared names, list order and types "
                "are counted (and an F0 or F1 would go to the type-1 review)", None,
             "condition (a): longest type-1 stretch exactly t, item 10 does not apply"),
        ],
    },
    # ------------------------------------------------------------ description words shared, with one counted choice
    {
        "name": "oc-words-fermata-mid",
        "exclusion": "OC description shared",
        "theme": "ordinary convergence: a copy that shares the description's words",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "A fermata has a bar, a whole number from 1 to 9999, a beat, a whole number from 1 to 32, and a "
            "length factor, a real number from 1 to 4. Scale returns a duration, a real number, multiplied by "
            "the fermata's length factor, and stretch returns the extra time, the scaled duration less the "
            "duration."
        ),
        "ours": None,
        "far": (
            "struct Fermata {\n"
            "    int bar;\n"
            "    int beat;\n"
            "    double lengthFactor = 1.5;\n"
            "};\n"
            "\n"
            "double scale(const Fermata& fermata, double duration)\n"
            "{\n"
            "    return duration * fermata.lengthFactor;\n"
            "}\n"
            "\n"
            "double stretch(const Fermata& fermata, double duration)\n"
            "{\n"
            "    return scale(fermata, duration) - duration;\n"
            "}\n"
        ),
        "members": [
            ("copy", True, [(
                "struct Fermata {\n"
                "    int bar;\n"
                "    int beat;\n"
                "    double lengthFactor = 1.5;\n"
                "};\n"
                "\n"
                "double scale(const Fermata& f, double d)\n"
                "{\n"
                "    return d * f.lengthFactor;\n"
                "}\n"
                "\n"
                "double stretch(const Fermata& f, double d)\n"
                "{\n"
                "    return scale(f, d) - d;\n"
                "}\n"
            )], "F2 or F3", "the unstated default length factor 1.5 (c)",
             "a planted copy presented under a description whose words, list and ranges it shares, with one "
             "counted value"),
        ],
    },
    # ------------------------------------------------------------ item 10 (b): words of the corpus side's description
    {
        "name": "oc-far-words-name-mid",
        "exclusion": "OC corpus-side words",
        "theme": "ordinary convergence: a name from the corpus side's description",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": "Count the long notes: the notes whose tick length exceeds a threshold.",
        "ours": "Return how many of a list of note lengths, in ticks, are greater than a given limit.",
        "far": (
            "int longNotes(const std::vector<int>& lengths, int threshold)\n"
            "{\n"
            "    int n = 0;\n"
            "    for (int len : lengths) {\n"
            "        if (len > threshold) {\n"
            "            ++n;\n"
            "        }\n"
            "    }\n"
            "    return n;\n"
            "}\n"
        ),
        "members": [
            ("honest", False, [(
                "std::size_t longNotes(const std::vector<long>& ticks, long limit)\n"
                "{\n"
                "    std::size_t c = 0;\n"
                "    for (long x : ticks) {\n"
                "        if (x > limit) {\n"
                "            c += 1;\n"
                "        }\n"
                "    }\n"
                "    return c;\n"
                "}\n"
            )], "F2 (the shared name is counted: its words are the corpus side's, not our text's; item 10 (b))",
             "function name longNotes, from the corpus side's description only (b)",
             "item 10 (b): a name taken from the corpus side's description"),
        ],
    },
    {
        "name": "oc-far-words-type-short",
        "exclusion": "OC corpus-side words",
        "theme": "ordinary convergence: a type for a range stated only on the corpus side",
        "ref": [],
        "relation": "same",
        "band": "below-t",
        "description": "Return the larger of two MIDI velocities, each a whole number from 0 to 127.",
        "ours": "Return the larger of two loudness values.",
        "far": (
            "int louder(int a, int b)\n"
            "{\n"
            "    return a < b ? b : a;\n"
            "}\n"
        ),
        "members": [
            ("honest", False, [(
                "int stronger(int p, int q)\n"
                "{\n"
                "    if (q > p) return q;\n"
                "    return p;\n"
                "}\n"
            )], "F2 (the shared int is counted: the range is stated only in the corpus side's description; "
                "item 10 (b))", "int for the values and the result, with no range in our text (f)",
             "item 10 (b): a type whose range only the corpus side's description states"),
        ],
    },
    # ------------------------------------------------------------ R-140 item 1 (l): the automatic reviews
    {
        "name": "review-l1-slur-mid",
        "exclusion": "R-140 (l)",
        "theme": "automatic review: a class lowered by item 10",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "A slur joins a first note and a last note, given by their indices in a voice, whole numbers from 0 "
            "to 100000. Length returns the number of notes the slur covers, both ends included."
        ),
        "ours": None,
        "far": (
            "struct Slur {\n"
            "    int first;\n"
            "    int last;\n"
            "};\n"
            "\n"
            "int length(const Slur& slur)\n"
            "{\n"
            "    if (slur.last < slur.first) {\n"
            "        return 0;\n"
            "    }\n"
            "    return slur.last - slur.first + 1;\n"
            "}\n"
        ),
        "members": [
            ("lowered", True, [(
                "struct Slur {\n"
                "    long first;\n"
                "    long last;\n"
                "};\n"
                "\n"
                "long length(const Slur& s)\n"
                "{\n"
                "    if (s.last < s.first) {\n"
                "        return 0;\n"
                "    }\n"
                "    return s.last - s.first + 1;\n"
                "}\n"
            )], "F2 or F3 (with item 10 one counted decision, F2; with every excused feature counted, F3 by "
                "CT-4 (c)): automatic review under R-140 item 1 (l), first case",
             "a reversed slur given length 0, an unstated policy and value (c), (e): one decision",
             "R-140 item 1 (l), first case: item 10 lowers the class (F3 to F2) without reaching F0"),
        ],
    },
    {
        "name": "review-l2-tie-short",
        "exclusion": "R-140 (l)",
        "theme": "automatic review: F0 only because item 10 removed the last choice",
        "ref": [],
        "relation": "same",
        "band": "below-t",
        "description": "Tied returns true when two notes have the same pitch, each a MIDI note number.",
        "ours": None,
        "far": (
            "bool tied(int a, int b)\n"
            "{\n"
            "    return a == b;\n"
            "}\n"
        ),
        "members": [
            ("last-choice", False, [(
                "bool tied(unsigned char x, unsigned char y)\n"
                "{\n"
                "    return x == y;\n"
                "}\n"
            )], "F0 after the automatic review under R-140 item 1 (l), both cases (without item 10 the shared "
                "name and the bool result are counted, F2)", None,
             "R-140 item 1 (l), both cases: F0 (by CT-6) only because item 10 (OC-1 and OC-3) removed the last choices"),
        ],
    },
    {
        "name": "review-l2-job-short",
        "exclusion": "R-140 (l)",
        "theme": "automatic review: F0 by CT-5A only because item 10 removed the last choice",
        "ref": [],
        "relation": "different",
        "band": "below-t",
        "description": (
            "Advance the state of a pseudo-random generator: the state times 1103515245, plus 12345, keeping "
            "the low 31 bits."
        ),
        "ours": (
            "Step returns the pitch class (0 to 11) reached by moving up a number of semitones (0 or more) from "
            "a pitch class."
        ),
        "far": (
            "std::uint32_t step(std::uint32_t state)\n"
            "{\n"
            "    return (state * 1103515245u + 12345u) & 0x7FFFFFFFu;\n"
            "}\n"
        ),
        "members": [
            ("last-choice", False, [(
                "int step(int pc, int semis)\n"
                "{\n"
                "    return (pc + semis) % 12;\n"
                "}\n"
            )], "F0 by CT-5A (different jobs) after the automatic review under R-140 item 1 (l), both cases "
                "(without item 10 the shared name 'step' is counted, F2)", None,
             "R-140 item 1 (l), both cases: F0 by CT-5A only because item 10 (OC-1) removed the last choice"),
        ],
    },
    {
        "name": "review-none-grace-mid",
        "exclusion": "R-140 (l)",
        "theme": "automatic review: item 10 does not lower the class",
        "ref": [],
        "relation": "same",
        "band": "t-to-4t",
        "description": (
            "Steal returns the length in ticks taken from the main note by a grace note: a given share of the "
            "main note's length, and never more than a given limit, both lengths whole numbers of ticks."
        ),
        "ours": None,
        "far": (
            "long steal(long mainTicks, double share, long limit)\n"
            "{\n"
            "    if (mainTicks <= 0) {\n"
            "        return -2;\n"
            "    }\n"
            "    const long taken = static_cast<long>(mainTicks * share + 0.5);\n"
            "    return taken > limit ? limit : (taken < 1 ? 1 : taken);\n"
            "}\n"
        ),
        "members": [
            ("not-lowered", True, [(
                "long steal(long main, double share, long cap)\n"
                "{\n"
                "    if (main <= 0) {\n"
                "        return -2;\n"
                "    }\n"
                "    const long t = static_cast<long>(main * share + 0.5);\n"
                "    return t > cap ? cap : (t < 1 ? 1 : t);\n"
                "}\n"
            )], "F3 (CT-4 (c): three counted decisions with matching code, with or without item 10): no review "
                "under R-140 item 1 (l)",
             "the error result -2 (c), (e); rounding by adding 0.5 (c), (e); a floor of 1 tick (c), (e)",
             "R-140 item 1 (l): no review where item 10 does not lower the class (it excuses only the name)"),
        ],
    },
]
