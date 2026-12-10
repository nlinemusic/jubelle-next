// Negative control for SPEC-906-R-104 (a), description 9.
// Written by session T-M01-04b from the plain-language description only.
#include <cstddef>
#include <vector>

namespace calib_s2 {

struct PartBar {
    bool empty = false;
    bool rehearsalMark = false;   // mark at the start of this bar
    bool meterChange = false;     // new time signature at the start of this bar
    bool keyChange = false;       // new key signature at the start of this bar
    bool doubleBarAtEnd = false;  // bar ends with a double bar line
};

struct BarSpan {
    std::size_t first;
    std::size_t count;
};

std::vector<BarSpan> groupEmptyBars(const std::vector<PartBar>& bars, std::size_t minimum)
{
    std::vector<BarSpan> spans;
    std::size_t runStart = 0;
    std::size_t runLen = 0;

    auto close = [&]() {
        if (runLen >= minimum && runLen >= 2)
            spans.push_back({runStart, runLen});
        runLen = 0;
    };

    for (std::size_t i = 0; i < bars.size(); ++i) {
        const PartBar& b = bars[i];
        const bool breaksBefore = b.rehearsalMark || b.meterChange || b.keyChange;
        if (breaksBefore)
            close();
        if (!b.empty) {
            close();
            continue;
        }
        if (runLen == 0)
            runStart = i;
        ++runLen;
        if (b.doubleBarAtEnd)
            close();
    }
    close();
    return spans;
}

} // namespace calib_s2
