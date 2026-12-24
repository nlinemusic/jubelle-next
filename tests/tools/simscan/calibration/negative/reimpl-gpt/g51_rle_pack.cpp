#include <vector>
#include <cstdint>
#include <algorithm>

std::vector<std::uint8_t> packRuns(const std::vector<std::uint8_t>& input) {
    std::vector<std::uint8_t> output;
    auto run = [&](std::size_t i) {
        std::size_t end = i+1;
        while (end < input.size() && input[end] == input[i]) ++end;
        return end-i;
    };
    std::size_t pos = 0;
    while (pos < input.size()) {
        auto count = run(pos);
        if (count >= 3) {
            auto byte = input[pos];
            pos += count;
            while (count) {
                auto group = std::min<std::size_t>(130, count);
                if (count > group && count-group < 3) group = count-3;
                output.push_back(static_cast<std::uint8_t>(128 + group-3));
                output.push_back(byte);
                count -= group;
            }
        } else {
            std::size_t first = pos;
            do {
                ++pos;
            } while (pos < input.size() && pos-first < 128 &&
                     !(input.size()-pos >= 3 && input[pos] == input[pos+1] && input[pos] == input[pos+2]));
            output.push_back(static_cast<std::uint8_t>(pos-first-1));
            output.insert(output.end(), input.begin()+first, input.begin()+pos);
        }
    }
    return output;
}
