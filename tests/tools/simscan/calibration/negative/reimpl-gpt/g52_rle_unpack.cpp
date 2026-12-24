#include <vector>
#include <cstdint>
#include <optional>

std::optional<std::vector<std::uint8_t>> unpackRuns(const std::vector<std::uint8_t>& input) {
    std::vector<std::uint8_t> bytes;
    for (std::size_t pos = 0; pos < input.size();) {
        unsigned control = input[pos++];
        if (control >= 128) {
            if (pos == input.size()) return std::nullopt;
            bytes.insert(bytes.end(), control-128+3, input[pos++]);
        } else {
            unsigned count = control+1;
            if (input.size()-pos < count) return std::nullopt;
            bytes.insert(bytes.end(), input.begin()+pos, input.begin()+pos+count);
            pos += count;
        }
    }
    return bytes;
}
