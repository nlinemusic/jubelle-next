#include <vector>
#include <algorithm>

struct Bar {
    bool empty;
    bool rehearsal, meterChange, keyChange, doubleBarAfter;
};
struct MultiRest { std::size_t first, count; };

std::vector<MultiRest> groupRests(const std::vector<Bar>& bars, std::size_t minimum) {
    std::vector<MultiRest> rests;
    std::size_t i = 0;
    while (i < bars.size()) {
        auto first = i++;
        if (!bars[first].empty)
            continue;
        while (i < bars.size() && !bars[i-1].doubleBarAfter) {
            auto bar = bars[i];
            if (!bar.empty || bar.rehearsal || bar.meterChange || bar.keyChange)
                break;
            ++i;
        }
        if (i - first >= std::max<std::size_t>(minimum, 2))
            rests.push_back({first, i - first});
    }
    return rests;
}
