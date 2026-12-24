#include <vector>
#include <algorithm>

struct NoteValue { int denominator, dots, ticks; };

std::vector<NoteValue> splitNoteLength(int length) {
    std::vector<NoteValue> candidates;
    for (int base = 128; base; base /= 2) {
        int denominator = 128/base;
        candidates.push_back({denominator, 0, base});
        if (base % 2 == 0) candidates.push_back({denominator, 1, base + base/2});
        if (base % 4 == 0) candidates.push_back({denominator, 2, base + base/2 + base/4});
    }
    std::sort(candidates.begin(), candidates.end(), [](NoteValue a, NoteValue b) {
        return a.ticks != b.ticks ? a.ticks > b.ticks : a.dots < b.dots;
    });
    std::vector<NoteValue> result;
    for (auto value : candidates) {
        while (length >= value.ticks) {
            result.push_back(value);
            length -= value.ticks;
        }
    }
    return result;
}
