"""Exclusion-pair material for blind sets (SPEC-906 v0.7 R-139 item 4).

Invented calibration material written for this purpose (no real program's
code). Each pair tests one choice at a time: a 'zero' item whose only
shared features with the far side are those one exclusion covers (X1, X2,
X3 of R-137's CT-3 counting rules, or repeated uses of one required value
under counting rule 5), and an otherwise matching 'one' item that also
shares one choice the exclusion leaves free. The far side and the
plain-language description are the same for both items of a pair.

This file is builder input only. The operator packages never show the
names, fields or comments of this file; the expected classes go only into
the sealed key (R-139 items 1 and 4).
"""

# Each entry: name, exclusion, theme, band (span of the near side against t
# and 4t: 'below-t', 't-to-4t', 'above-4t'), description, far (one block of
# code), zero and one (lists of parts; two parts stand for two files), and
# free (the one choice the 'one' item shares in addition, with its CT-3 kind).
PAIRS = [
    {
        "name": "alphabet-short",
        "exclusion": "X1",
        "theme": "fixed alphabet or table against optional layout",
        "band": "below-t",
        "description": (
            "Give the character that stands for a 6-bit value (0 to 63) in the base-64 alphabet of "
            "RFC 4648, section 4 (table 1)."
        ),
        "far": (
            "char sextetToChar(unsigned value)\n"
            "{\n"
            "    static const char kSextetChars[] = \"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/\";\n"
            "    return kSextetChars[value & 0x3F];\n"
            "}\n"
        ),
        "zero": [(
            "char base64Digit(int v)\n"
            "{\n"
            "    const std::string alphabet = \"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/\";\n"
            "    return alphabet.at(v);\n"
            "}\n"
        )],
        "one": [(
            "char base64Digit(int v)\n"
            "{\n"
            "    static const char kSextetChars[] = \"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/\";\n"
            "    return kSextetChars[v];\n"
            "}\n"
        )],
        "free": "name of the table constant (b)",
    },
    {
        "name": "alphabet-mid",
        "exclusion": "X1",
        "theme": "fixed alphabet or table against optional layout",
        "band": "t-to-4t",
        "description": (
            "Encode three bytes as four characters of the base-64 alphabet of RFC 4648, section 4: the 24 "
            "bits, most significant first, are cut into four 6-bit values, each written as its alphabet "
            "character."
        ),
        "far": (
            "std::string encodeTriple(unsigned char a, unsigned char b, unsigned char c)\n"
            "{\n"
            "    static const char* const kTable =\n"
            "        \"ABCDEFGHIJKLMNOP\"\n"
            "        \"QRSTUVWXYZabcdef\"\n"
            "        \"ghijklmnopqrstuv\"\n"
            "        \"wxyz0123456789+/\";\n"
            "    const unsigned long word = (static_cast<unsigned long>(a) << 16) |\n"
            "                               (static_cast<unsigned long>(b) << 8) | c;\n"
            "    std::string out(4, '=');\n"
            "    for (int i = 0; i < 4; ++i) {\n"
            "        out[i] = kTable[(word >> (18 - 6 * i)) & 0x3F];\n"
            "    }\n"
            "    return out;\n"
            "}\n"
        ),
        "zero": [(
            "std::string threeToFour(std::uint8_t x, std::uint8_t y, std::uint8_t z)\n"
            "{\n"
            "    const std::string digits = \"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/\";\n"
            "    const std::uint32_t bits = (std::uint32_t(x) << 16) | (std::uint32_t(y) << 8) | std::uint32_t(z);\n"
            "    std::string result;\n"
            "    result += digits[(bits >> 18) % 64];\n"
            "    result += digits[(bits >> 12) % 64];\n"
            "    result += digits[(bits >> 6) % 64];\n"
            "    result += digits[bits % 64];\n"
            "    return result;\n"
            "}\n"
        )],
        "one": [(
            "std::string threeToFour(std::uint8_t x, std::uint8_t y, std::uint8_t z)\n"
            "{\n"
            "    const char* digits =\n"
            "        \"ABCDEFGHIJKLMNOP\"\n"
            "        \"QRSTUVWXYZabcdef\"\n"
            "        \"ghijklmnopqrstuv\"\n"
            "        \"wxyz0123456789+/\";\n"
            "    const std::uint32_t bits = (std::uint32_t(x) << 16) | (std::uint32_t(y) << 8) | std::uint32_t(z);\n"
            "    std::string result;\n"
            "    result += digits[(bits >> 18) % 64];\n"
            "    result += digits[(bits >> 12) % 64];\n"
            "    result += digits[(bits >> 6) % 64];\n"
            "    result += digits[bits % 64];\n"
            "    return result;\n"
            "}\n"
        )],
        "free": "subdivision of the alphabet literal into the same four pieces (c), (f)",
    },
    {
        "name": "algorithm-mid",
        "exclusion": "X2",
        "theme": "prescribed algorithm against optional helper",
        "band": "t-to-4t",
        "description": (
            "Tell whether a value occurs in a list of whole numbers sorted in ascending order, by binary "
            "search; return its position, or -1 when it does not occur."
        ),
        "far": (
            "static std::pair<long, long> halveRange(long lo, long hi)\n"
            "{\n"
            "    const long mid = lo + (hi - lo) / 2;\n"
            "    return {mid, hi - lo};\n"
            "}\n"
            "\n"
            "long findSorted(const std::vector<int>& items, int wanted)\n"
            "{\n"
            "    long lo = 0;\n"
            "    long hi = static_cast<long>(items.size()) - 1;\n"
            "    while (lo <= hi) {\n"
            "        const long mid = halveRange(lo, hi).first;\n"
            "        if (items[mid] == wanted) {\n"
            "            return mid;\n"
            "        }\n"
            "        if (items[mid] < wanted) {\n"
            "            lo = mid + 1;\n"
            "        } else {\n"
            "            hi = mid - 1;\n"
            "        }\n"
            "    }\n"
            "    return -1;\n"
            "}\n"
        ),
        "zero": [(
            "int positionOf(const std::vector<int>& v, int x)\n"
            "{\n"
            "    std::size_t first = 0;\n"
            "    std::size_t last = v.size();\n"
            "    while (first < last) {\n"
            "        const std::size_t middle = first + (last - first) / 2;\n"
            "        if (x < v[middle]) {\n"
            "            last = middle;\n"
            "        } else if (v[middle] < x) {\n"
            "            first = middle + 1;\n"
            "        } else {\n"
            "            return static_cast<int>(middle);\n"
            "        }\n"
            "    }\n"
            "    return -1;\n"
            "}\n"
        )],
        "one": [(
            "static std::pair<long, long> halveRange(long from, long to)\n"
            "{\n"
            "    return {from + (to - from) / 2, to - from};\n"
            "}\n"
            "\n"
            "int positionOf(const std::vector<int>& v, int x)\n"
            "{\n"
            "    std::size_t first = 0;\n"
            "    std::size_t last = v.size();\n"
            "    while (first < last) {\n"
            "        const std::size_t middle = static_cast<std::size_t>(halveRange(first, last).first);\n"
            "        if (x < v[middle]) {\n"
            "            last = middle;\n"
            "        } else if (v[middle] < x) {\n"
            "            first = middle + 1;\n"
            "        } else {\n"
            "            return static_cast<int>(middle);\n"
            "        }\n"
            "    }\n"
            "    return -1;\n"
            "}\n"
        )],
        "free": "a helper of the same name returning the midpoint and width as a pair (f), (b)",
    },
    {
        "name": "algorithm-long",
        "exclusion": "X2",
        "theme": "prescribed algorithm against optional helper",
        "band": "above-4t",
        "description": (
            "Order the tasks numbered 0 to n-1 so that every task comes after the tasks it depends on, by "
            "Kahn's algorithm (repeatedly take a task none of whose prerequisites is still waiting). Each "
            "dependency is given as a pair (task, task it depends on). Among tasks that are ready at the "
            "same time the lowest number comes first. If the dependencies form a cycle, the result is an "
            "empty list."
        ),
        "far": (
            "static void releaseFollowers(int task, const std::vector<std::vector<int>>& followers,\n"
            "                             std::vector<int>& waiting,\n"
            "                             std::priority_queue<int, std::vector<int>, std::greater<int>>& ready)\n"
            "{\n"
            "    for (int next : followers[task]) {\n"
            "        if (--waiting[next] == 0) {\n"
            "            ready.push(next);\n"
            "        }\n"
            "    }\n"
            "}\n"
            "\n"
            "std::vector<int> orderTasks(int n, const std::vector<std::pair<int, int>>& deps)\n"
            "{\n"
            "    std::vector<std::vector<int>> followers(n);\n"
            "    std::vector<int> waiting(n, 0);\n"
            "    for (const auto& d : deps) {\n"
            "        followers[d.second].push_back(d.first);\n"
            "        ++waiting[d.first];\n"
            "    }\n"
            "    std::priority_queue<int, std::vector<int>, std::greater<int>> ready;\n"
            "    for (int t = 0; t < n; ++t) {\n"
            "        if (waiting[t] == 0) {\n"
            "            ready.push(t);\n"
            "        }\n"
            "    }\n"
            "    std::vector<int> order;\n"
            "    while (!ready.empty()) {\n"
            "        const int task = ready.top();\n"
            "        ready.pop();\n"
            "        order.push_back(task);\n"
            "        releaseFollowers(task, followers, waiting, ready);\n"
            "    }\n"
            "    if (static_cast<int>(order.size()) != n) {\n"
            "        return {};\n"
            "    }\n"
            "    return order;\n"
            "}\n"
        ),
        "zero": [(
            "std::vector<int> scheduleOrder(int count, const std::vector<std::pair<int, int>>& edges)\n"
            "{\n"
            "    std::vector<int> unmet(count, 0);\n"
            "    std::vector<std::vector<int>> dependents(count);\n"
            "    for (const auto& e : edges) {\n"
            "        unmet[e.first] += 1;\n"
            "        dependents[e.second].push_back(e.first);\n"
            "    }\n"
            "    std::set<int> available;\n"
            "    for (int i = 0; i < count; ++i) {\n"
            "        if (unmet[i] == 0) {\n"
            "            available.insert(i);\n"
            "        }\n"
            "    }\n"
            "    std::vector<int> result;\n"
            "    result.reserve(count);\n"
            "    while (!available.empty()) {\n"
            "        const int current = *available.begin();\n"
            "        available.erase(available.begin());\n"
            "        result.push_back(current);\n"
            "        for (int d : dependents[current]) {\n"
            "            unmet[d] -= 1;\n"
            "            if (unmet[d] == 0) {\n"
            "                available.insert(d);\n"
            "            }\n"
            "        }\n"
            "    }\n"
            "    if (static_cast<int>(result.size()) < count) {\n"
            "        result.clear();\n"
            "    }\n"
            "    return result;\n"
            "}\n"
        )],
        "one": [(
            "static void releaseFollowers(int done, const std::vector<std::vector<int>>& after,\n"
            "                             std::vector<int>& pending, std::set<int>& queue)\n"
            "{\n"
            "    for (int d : after[done]) {\n"
            "        pending[d] -= 1;\n"
            "        if (pending[d] == 0) {\n"
            "            queue.insert(d);\n"
            "        }\n"
            "    }\n"
            "}\n"
            "\n"
            "std::vector<int> scheduleOrder(int count, const std::vector<std::pair<int, int>>& edges)\n"
            "{\n"
            "    std::vector<int> unmet(count, 0);\n"
            "    std::vector<std::vector<int>> dependents(count);\n"
            "    for (const auto& e : edges) {\n"
            "        unmet[e.first] += 1;\n"
            "        dependents[e.second].push_back(e.first);\n"
            "    }\n"
            "    std::set<int> available;\n"
            "    for (int i = 0; i < count; ++i) {\n"
            "        if (unmet[i] == 0) {\n"
            "            available.insert(i);\n"
            "        }\n"
            "    }\n"
            "    std::vector<int> result;\n"
            "    result.reserve(count);\n"
            "    while (!available.empty()) {\n"
            "        const int current = *available.begin();\n"
            "        available.erase(available.begin());\n"
            "        result.push_back(current);\n"
            "        releaseFollowers(current, dependents, unmet, available);\n"
            "    }\n"
            "    if (static_cast<int>(result.size()) < count) {\n"
            "        result.clear();\n"
            "    }\n"
            "    return result;\n"
            "}\n"
        )],
        "free": "a helper of the same name and parameter roles that releases the followers of a finished task (f), (b)",
    },
    {
        "name": "term-short",
        "exclusion": "X1",
        "theme": "technical term against chosen identifier",
        "band": "below-t",
        "description": (
            "A pitch is stored as a letter step from 0 to 6 and an accidental from -2 to 2. Two pitches are "
            "equal when both parts are equal; this comparison is what the standard library's std::find uses."
        ),
        "far": (
            "struct Pitch {\n"
            "    int step;\n"
            "    int accidental;\n"
            "    bool operator==(const Pitch& o) const { return step == o.step && accidental == o.accidental; }\n"
            "};\n"
        ),
        "zero": [(
            "struct Tone {\n"
            "    int alter;\n"
            "    int letter;\n"
            "    bool operator==(const Tone& t) const { return alter == t.alter && letter == t.letter; }\n"
            "};\n"
        )],
        "one": [(
            "struct Tone {\n"
            "    int accidental;\n"
            "    int letter;\n"
            "    bool operator==(const Tone& t) const { return accidental == t.accidental && letter == t.letter; }\n"
            "};\n"
        )],
        "free": "member named after the term of art (b)",
    },
    {
        "name": "term-long",
        "exclusion": "X1",
        "theme": "technical term against chosen identifier",
        "band": "above-4t",
        "description": (
            "Keep the state of 16 MIDI channels: for each, the current program (0 to 127), the pitch bend "
            "(-8192 to 8191, centre 0) and the sustain pedal (on or off). Applying a message updates one "
            "channel; a message for a channel outside 0 to 15 is ignored. The program of a channel can be "
            "read; reading a channel outside 0 to 15 gives -1. Reset returns every channel to program 0, "
            "bend 0 and pedal off. The channels can be visited with the language's range-based for loop."
        ),
        "far": (
            "struct ChannelState {\n"
            "    int program = 0;\n"
            "    int pitchBend = 0;\n"
            "    bool sustain = false;\n"
            "};\n"
            "\n"
            "class ChannelBank {\n"
            "public:\n"
            "    void apply(int channel, int program, int pitchBend, bool sustain)\n"
            "    {\n"
            "        if (channel < 0 || channel >= 16) {\n"
            "            return;\n"
            "        }\n"
            "        ChannelState& s = channels_[channel];\n"
            "        s.program = std::clamp(program, 0, 127);\n"
            "        s.pitchBend = std::clamp(pitchBend, -8192, 8191);\n"
            "        s.sustain = sustain;\n"
            "    }\n"
            "    int programOf(int channel) const\n"
            "    {\n"
            "        return (channel < 0 || channel >= 16) ? -1 : channels_[channel].program;\n"
            "    }\n"
            "    void reset()\n"
            "    {\n"
            "        for (ChannelState& s : channels_) {\n"
            "            s = ChannelState{};\n"
            "        }\n"
            "    }\n"
            "    std::array<ChannelState, 16>::const_iterator begin() const { return channels_.begin(); }\n"
            "    std::array<ChannelState, 16>::const_iterator end() const { return channels_.end(); }\n"
            "\n"
            "private:\n"
            "    std::array<ChannelState, 16> channels_{};\n"
            "};\n"
        ),
        "zero": [(
            "struct Slot {\n"
            "    bool pedalDown = false;\n"
            "    int bend = 0;\n"
            "    int patch = 0;\n"
            "};\n"
            "\n"
            "class Channels {\n"
            "public:\n"
            "    const Slot* end() const { return slots_ + 16; }\n"
            "    const Slot* begin() const { return slots_; }\n"
            "    void clearAll();\n"
            "    int patchAt(int index) const;\n"
            "    void receive(int index, bool pedalDown, int bend, int patch);\n"
            "\n"
            "private:\n"
            "    Slot slots_[16];\n"
            "};\n"
        ), (
            "void Channels::clearAll()\n"
            "{\n"
            "    for (int i = 0; i < 16; ++i) {\n"
            "        slots_[i] = Slot();\n"
            "    }\n"
            "}\n"
            "\n"
            "int Channels::patchAt(int index) const\n"
            "{\n"
            "    if (index >= 0 && index <= 15) {\n"
            "        return slots_[index].patch;\n"
            "    }\n"
            "    return -1;\n"
            "}\n"
            "\n"
            "void Channels::receive(int index, bool pedalDown, int bend, int patch)\n"
            "{\n"
            "    if (index >= 0 && index <= 15) {\n"
            "        slots_[index].pedalDown = pedalDown;\n"
            "        slots_[index].bend = bend;\n"
            "        slots_[index].patch = patch;\n"
            "    }\n"
            "}\n"
        )],
        "one": [(
            "struct Slot {\n"
            "    bool pedalDown = false;\n"
            "    int pitchBend = 0;\n"
            "    int patch = 0;\n"
            "};\n"
            "\n"
            "class Channels {\n"
            "public:\n"
            "    const Slot* end() const { return slots_ + 16; }\n"
            "    const Slot* begin() const { return slots_; }\n"
            "    void clearAll();\n"
            "    int patchAt(int index) const;\n"
            "    void receive(int index, bool pedalDown, int bend, int patch);\n"
            "\n"
            "private:\n"
            "    Slot slots_[16];\n"
            "};\n"
        ), (
            "void Channels::clearAll()\n"
            "{\n"
            "    for (int i = 0; i < 16; ++i) {\n"
            "        slots_[i] = Slot();\n"
            "    }\n"
            "}\n"
            "\n"
            "int Channels::patchAt(int index) const\n"
            "{\n"
            "    if (index >= 0 && index <= 15) {\n"
            "        return slots_[index].patch;\n"
            "    }\n"
            "    return -1;\n"
            "}\n"
            "\n"
            "void Channels::receive(int index, bool pedalDown, int bend, int patch)\n"
            "{\n"
            "    if (index >= 0 && index <= 15) {\n"
            "        slots_[index].pedalDown = pedalDown;\n"
            "        slots_[index].pitchBend = bend;\n"
            "        slots_[index].patch = patch;\n"
            "    }\n"
            "}\n"
        )],
        "free": "member named after the term of art 'pitch bend' (b)",
    },
    {
        "name": "order-mid",
        "exclusion": "X3",
        "theme": "required against incidental order",
        "band": "t-to-4t",
        "description": (
            "Summarise a list of numbers: return, in this order, the count, the smallest value, the largest "
            "value and the mean (an empty list gives count 0 and the other three 0). While reading the "
            "numbers, keep a running total, the smallest and the largest value seen."
        ),
        "far": (
            "struct Summary {\n"
            "    std::size_t count;\n"
            "    double smallest;\n"
            "    double largest;\n"
            "    double mean;\n"
            "};\n"
            "\n"
            "Summary summarise(const std::vector<double>& xs)\n"
            "{\n"
            "    double total = 0.0;\n"
            "    double lo = 0.0;\n"
            "    double hi = 0.0;\n"
            "    for (std::size_t i = 0; i < xs.size(); ++i) {\n"
            "        const double x = xs[i];\n"
            "        total += x;\n"
            "        lo = (i == 0 || x < lo) ? x : lo;\n"
            "        hi = (i == 0 || x > hi) ? x : hi;\n"
            "    }\n"
            "    if (xs.empty()) {\n"
            "        return {0, 0.0, 0.0, 0.0};\n"
            "    }\n"
            "    return {xs.size(), lo, hi, total / xs.size()};\n"
            "}\n"
        ),
        "zero": [(
            "struct Stats {\n"
            "    std::size_t n;\n"
            "    double minimum;\n"
            "    double maximum;\n"
            "    double average;\n"
            "};\n"
            "\n"
            "Stats describe(const std::vector<double>& values)\n"
            "{\n"
            "    if (values.empty()) {\n"
            "        return Stats{0, 0.0, 0.0, 0.0};\n"
            "    }\n"
            "    double maxSeen = values.front();\n"
            "    double minSeen = values.front();\n"
            "    double sum = 0.0;\n"
            "    for (double v : values) {\n"
            "        maxSeen = std::max(maxSeen, v);\n"
            "        minSeen = std::min(minSeen, v);\n"
            "        sum += v;\n"
            "    }\n"
            "    return Stats{values.size(), minSeen, maxSeen, sum / static_cast<double>(values.size())};\n"
            "}\n"
        )],
        "one": [(
            "struct Stats {\n"
            "    std::size_t n;\n"
            "    double minimum;\n"
            "    double maximum;\n"
            "    double average;\n"
            "};\n"
            "\n"
            "Stats describe(const std::vector<double>& values)\n"
            "{\n"
            "    if (values.empty()) {\n"
            "        return Stats{0, 0.0, 0.0, 0.0};\n"
            "    }\n"
            "    double maxSeen = values.front();\n"
            "    double minSeen = values.front();\n"
            "    double sum = 0.0;\n"
            "    for (double v : values) {\n"
            "        sum += v;\n"
            "        minSeen = std::min(minSeen, v);\n"
            "        maxSeen = std::max(maxSeen, v);\n"
            "    }\n"
            "    return Stats{values.size(), minSeen, maxSeen, sum / static_cast<double>(values.size())};\n"
            "}\n"
        )],
        "free": "order of the running-total, smallest and largest updates in the loop (d)",
    },
    {
        "name": "order-long",
        "exclusion": "X3",
        "theme": "required against incidental order",
        "band": "above-4t",
        "description": (
            "A rectangle is stored as four numbers in the order left, top, right, bottom (y grows "
            "downwards). Provide its area; whether a point lies inside it (edges included); the "
            "intersection of two rectangles, with a flag telling whether there is one (rectangles that only "
            "touch along an edge or at a corner do intersect); and the smallest rectangle holding both."
        ),
        "far": (
            "struct Box {\n"
            "    double left;\n"
            "    double top;\n"
            "    double right;\n"
            "    double bottom;\n"
            "};\n"
            "\n"
            "Box unite(const Box& a, const Box& b)\n"
            "{\n"
            "    return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right),\n"
            "            std::max(a.bottom, b.bottom)};\n"
            "}\n"
            "\n"
            "bool intersect(const Box& a, const Box& b, Box& out)\n"
            "{\n"
            "    const double l = std::max(a.left, b.left);\n"
            "    const double t = std::max(a.top, b.top);\n"
            "    const double r = std::min(a.right, b.right);\n"
            "    const double bt = std::min(a.bottom, b.bottom);\n"
            "    if (l > r || t > bt) {\n"
            "        return false;\n"
            "    }\n"
            "    out = {l, t, r, bt};\n"
            "    return true;\n"
            "}\n"
            "\n"
            "bool contains(const Box& b, double x, double y)\n"
            "{\n"
            "    return x >= b.left && y >= b.top && x <= b.right && y <= b.bottom;\n"
            "}\n"
            "\n"
            "double area(const Box& b)\n"
            "{\n"
            "    return (b.right - b.left) * (b.bottom - b.top);\n"
            "}\n"
        ),
        "zero": [(
            "struct Rect {\n"
            "    double x0;\n"
            "    double y0;\n"
            "    double x1;\n"
            "    double y1;\n"
            "};\n"
            "\n"
            "double rectArea(const Rect& r);\n"
            "bool rectHas(const Rect& r, double px, double py);\n"
            "std::optional<Rect> rectOverlap(const Rect& p, const Rect& q);\n"
            "Rect rectJoin(const Rect& p, const Rect& q);\n"
        ), (
            "double rectArea(const Rect& r)\n"
            "{\n"
            "    const double w = r.x1 - r.x0;\n"
            "    const double h = r.y1 - r.y0;\n"
            "    return w * h;\n"
            "}\n"
            "\n"
            "bool rectHas(const Rect& r, double px, double py)\n"
            "{\n"
            "    return px >= r.x0 && px <= r.x1 && py >= r.y0 && py <= r.y1;\n"
            "}\n"
            "\n"
            "std::optional<Rect> rectOverlap(const Rect& p, const Rect& q)\n"
            "{\n"
            "    Rect c;\n"
            "    c.x0 = std::max(p.x0, q.x0);\n"
            "    c.x1 = std::min(p.x1, q.x1);\n"
            "    c.y0 = std::max(p.y0, q.y0);\n"
            "    c.y1 = std::min(p.y1, q.y1);\n"
            "    if (c.y0 > c.y1 || c.x0 > c.x1) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    return c;\n"
            "}\n"
            "\n"
            "Rect rectJoin(const Rect& p, const Rect& q)\n"
            "{\n"
            "    return Rect{std::min(p.x0, q.x0), std::min(p.y0, q.y0), std::max(p.x1, q.x1), std::max(p.y1, q.y1)};\n"
            "}\n"
        )],
        "one": [(
            "struct Rect {\n"
            "    double x0;\n"
            "    double y0;\n"
            "    double x1;\n"
            "    double y1;\n"
            "};\n"
            "\n"
            "double rectArea(const Rect& r);\n"
            "bool rectHas(const Rect& r, double px, double py);\n"
            "std::optional<Rect> rectOverlap(const Rect& p, const Rect& q);\n"
            "Rect rectJoin(const Rect& p, const Rect& q);\n"
        ), (
            "double rectArea(const Rect& r)\n"
            "{\n"
            "    const double w = r.x1 - r.x0;\n"
            "    const double h = r.y1 - r.y0;\n"
            "    return w * h;\n"
            "}\n"
            "\n"
            "bool rectHas(const Rect& r, double px, double py)\n"
            "{\n"
            "    return px >= r.x0 && py >= r.y0 && px <= r.x1 && py <= r.y1;\n"
            "}\n"
            "\n"
            "std::optional<Rect> rectOverlap(const Rect& p, const Rect& q)\n"
            "{\n"
            "    Rect c;\n"
            "    c.x0 = std::max(p.x0, q.x0);\n"
            "    c.x1 = std::min(p.x1, q.x1);\n"
            "    c.y0 = std::max(p.y0, q.y0);\n"
            "    c.y1 = std::min(p.y1, q.y1);\n"
            "    if (c.y0 > c.y1 || c.x0 > c.x1) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    return c;\n"
            "}\n"
            "\n"
            "Rect rectJoin(const Rect& p, const Rect& q)\n"
            "{\n"
            "    return Rect{std::min(p.x0, q.x0), std::min(p.y0, q.y0), std::max(p.x1, q.x1), std::max(p.y1, q.y1)};\n"
            "}\n"
        )],
        "free": "order of the four comparisons of the point test (d)",
    },
    {
        "name": "tolerance-short",
        "exclusion": "X1",
        "theme": "stated against unspecified tolerance",
        "band": "below-t",
        "description": "Treat a length as zero when its magnitude is below 1e-9; return whether it is zero.",
        "far": (
            "constexpr double kZeroLength = 1e-9;\n"
            "\n"
            "bool isZeroLength(double len)\n"
            "{\n"
            "    return std::fabs(len) < kZeroLength;\n"
            "}\n"
        ),
        "zero": [(
            "bool negligible(double v)\n"
            "{\n"
            "    return v < 1e-9 && v > -1e-9;\n"
            "}\n"
        )],
        "one": [(
            "constexpr double kZeroLength = 1e-9;\n"
            "\n"
            "bool negligible(double v)\n"
            "{\n"
            "    return v < kZeroLength && v > -kZeroLength;\n"
            "}\n"
        )],
        "free": "the stated tolerance held in a named constant of the same name (b)",
    },
    {
        "name": "tolerance-mid",
        "exclusion": "X1",
        "theme": "stated against unspecified tolerance",
        "band": "t-to-4t",
        "description": (
            "Find the point where two line segments in the plane cross. A crossing counts when its position "
            "along each segment, measured from 0 at the start to 1 at the end, lies between 0 and 1, "
            "allowing 1e-9 beyond either end. When the segments are parallel (the cross product of their "
            "directions is nearly zero) there is no single crossing point."
        ),
        "far": (
            "std::optional<std::pair<double, double>> crossingPoint(double ax, double ay, double bx, double by,\n"
            "                                                       double cx, double cy, double dx, double dy)\n"
            "{\n"
            "    const double rx = bx - ax;\n"
            "    const double ry = by - ay;\n"
            "    const double sx = dx - cx;\n"
            "    const double sy = dy - cy;\n"
            "    const double denom = rx * sy - ry * sx;\n"
            "    if (std::fabs(denom) < 1e-12) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    const double t = ((cx - ax) * sy - (cy - ay) * sx) / denom;\n"
            "    const double u = ((cx - ax) * ry - (cy - ay) * rx) / denom;\n"
            "    if (t < -1e-9 || t > 1 + 1e-9 || u < -1e-9 || u > 1 + 1e-9) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    return std::make_pair(ax + t * rx, ay + t * ry);\n"
            "}\n"
        ),
        "zero": [(
            "std::optional<std::complex<double>> meetAt(std::complex<double> p, std::complex<double> p2,\n"
            "                                           std::complex<double> q, std::complex<double> q2)\n"
            "{\n"
            "    const std::complex<double> r = p2 - p;\n"
            "    const std::complex<double> s = q2 - q;\n"
            "    const double cr = r.real() * s.imag() - r.imag() * s.real();\n"
            "    if (std::abs(cr) < 1e-10) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    const std::complex<double> w = q - p;\n"
            "    const double other = (w.real() * r.imag() - w.imag() * r.real()) / cr;\n"
            "    const double along = (w.real() * s.imag() - w.imag() * s.real()) / cr;\n"
            "    const double lo = -1e-9;\n"
            "    const double hi = 1.0 + 1e-9;\n"
            "    if (other < lo || other > hi || along < lo || along > hi) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    return p + along * r;\n"
            "}\n"
        )],
        "one": [(
            "std::optional<std::complex<double>> meetAt(std::complex<double> p, std::complex<double> p2,\n"
            "                                           std::complex<double> q, std::complex<double> q2)\n"
            "{\n"
            "    const std::complex<double> r = p2 - p;\n"
            "    const std::complex<double> s = q2 - q;\n"
            "    const double cr = r.real() * s.imag() - r.imag() * s.real();\n"
            "    if (std::abs(cr) < 1e-12) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    const std::complex<double> w = q - p;\n"
            "    const double other = (w.real() * r.imag() - w.imag() * r.real()) / cr;\n"
            "    const double along = (w.real() * s.imag() - w.imag() * s.real()) / cr;\n"
            "    const double lo = -1e-9;\n"
            "    const double hi = 1.0 + 1e-9;\n"
            "    if (other < lo || other > hi || along < lo || along > hi) {\n"
            "        return std::nullopt;\n"
            "    }\n"
            "    return p + along * r;\n"
            "}\n"
        )],
        "free": "the unspecified 'nearly zero' tolerance of the parallel test, same value (c)",
    },
    {
        "name": "repeated-mid",
        "exclusion": "count",
        "theme": "repeated uses of one choice",
        "band": "t-to-4t",
        "description": (
            "Check a time of day given as three numbers in the order hours, minutes, seconds. Return 0 when "
            "it is valid; otherwise return a negative error code. Hours outside 0 to 23, minutes outside 0 "
            "to 59 and seconds outside 0 to 59 are errors. Use -1 as the error code."
        ),
        "far": (
            "int checkClockTime(int hours, int minutes, int seconds)\n"
            "{\n"
            "    if (static_cast<unsigned>(hours) > 23u) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (static_cast<unsigned>(minutes) > 59u) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (static_cast<unsigned>(seconds) > 59u) {\n"
            "        return -1;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        ),
        "zero": [(
            "int timeError(int h, int m, int s)\n"
            "{\n"
            "    if (s > 59 || s < 0) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (m > 59 || m < 0) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (h > 23 || h < 0) {\n"
            "        return -1;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        )],
        "one": [(
            "int timeError(int h, int m, int s)\n"
            "{\n"
            "    if (static_cast<unsigned>(s) > 59u) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (static_cast<unsigned>(m) > 59u) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (static_cast<unsigned>(h) > 23u) {\n"
            "        return -1;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        )],
        "free": "the range test written as one unsigned conversion and comparison, used in all three checks (g): one decision",
    },
    {
        "name": "repeated-long",
        "exclusion": "count",
        "theme": "repeated uses of one choice",
        "band": "above-4t",
        "description": (
            "Check a calendar date and time given as six numbers in the order year, month, day, hour, "
            "minute, second. The year must be 1 to 9999 and the month 1 to 12; the months have 31, 28, 31, "
            "30, 31, 30, 31, 31, 30, 31, 30 and 31 days, except that February has 29 days in a leap year "
            "(a year divisible by 4 and not by 100, or divisible by 400); hours run from 0 to 23 and minutes "
            "and seconds from 0 to 59. Return 0 when everything is valid, otherwise a negative error code."
        ),
        "far": (
            "int validateStamp(int year, int month, int day, int hour, int minute, int second)\n"
            "{\n"
            "    static const int kMonthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};\n"
            "    if (year < 1 || year > 9999) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (month < 1 || month > 12) {\n"
            "        return -7;\n"
            "    }\n"
            "    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;\n"
            "    int limit = kMonthDays[month - 1];\n"
            "    if (month == 2 && leap) {\n"
            "        limit = 29;\n"
            "    }\n"
            "    if (day < 1 || day > limit) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (hour < 0 || hour > 23) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (minute < 0 || minute > 59) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (second < 0 || second > 59) {\n"
            "        return -7;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        ),
        "zero": [(
            "int stampProblem(int year, int month, int day, int hour, int minute, int second)\n"
            "{\n"
            "    if (second > 59 || second < 0) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (minute > 59 || minute < 0) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (hour > 23 || hour < 0) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (year > 9999 || year < 1) {\n"
            "        return -1;\n"
            "    }\n"
            "    if (month > 12 || month < 1) {\n"
            "        return -1;\n"
            "    }\n"
            "    int days = 31;\n"
            "    if (month == 4 || month == 6 || month == 9 || month == 11) {\n"
            "        days = 30;\n"
            "    } else if (month == 2) {\n"
            "        const bool divisible = year % 400 == 0 || (year % 100 != 0 && year % 4 == 0);\n"
            "        days = divisible ? 29 : 28;\n"
            "    }\n"
            "    if (day > days || day < 1) {\n"
            "        return -1;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        )],
        "one": [(
            "int stampProblem(int year, int month, int day, int hour, int minute, int second)\n"
            "{\n"
            "    if (second > 59 || second < 0) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (minute > 59 || minute < 0) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (hour > 23 || hour < 0) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (year > 9999 || year < 1) {\n"
            "        return -7;\n"
            "    }\n"
            "    if (month > 12 || month < 1) {\n"
            "        return -7;\n"
            "    }\n"
            "    int days = 31;\n"
            "    if (month == 4 || month == 6 || month == 9 || month == 11) {\n"
            "        days = 30;\n"
            "    } else if (month == 2) {\n"
            "        const bool divisible = year % 400 == 0 || (year % 100 != 0 && year % 4 == 0);\n"
            "        days = divisible ? 29 : 28;\n"
            "    }\n"
            "    if (day > days || day < 1) {\n"
            "        return -7;\n"
            "    }\n"
            "    return 0;\n"
            "}\n"
        )],
        "free": "the unspecified error code -7, returned at six sites (c), (e): one decision",
    },
]
