#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include <optional>

struct Block { std::string tag; std::vector<std::uint8_t> payload; std::size_t offset; };
struct ParseError { std::size_t offset; std::string reason; };
struct BlockResult { std::vector<Block> blocks; std::optional<ParseError> error; };

BlockResult readBlocks(const std::vector<std::uint8_t>& data) {
    constexpr std::uint8_t signature[] = {'P','G','B','1','\r','\n',0x1a,'\n'};
    auto fail = [](std::size_t at, std::string why) {
        return BlockResult{{}, ParseError{at, why}};
    };
    if (data.size() < 8) return fail(data.size(), "too short");
    for (std::size_t i = 0; i < 8; ++i)
        if (data[i] != signature[i]) return fail(i, "bad signature");
    BlockResult result;
    std::size_t pos = 8;
    while (pos < data.size()) {
        std::size_t start = pos;
        if (data.size()-pos < 8) return fail(start, "truncated header");
        for (int i = 0; i < 4; ++i) {
            if (data[pos+i] < 33 || data[pos+i] > 126)
                return fail(pos+i, "bad tag character");
        }
        std::string tag(data.begin()+pos, data.begin()+pos+4);
        pos += 4;
        std::uint32_t length = 0;
        for (int i = 0; i < 4; ++i) length = (length << 8) | data[pos++];
        if (length >= data.size()-pos) return fail(start, "block running past the end");
        std::uint8_t check = 0;
        for (std::size_t i = 0; i < length; ++i) check ^= data[pos+i];
        if (check != data[pos+length]) return fail(pos+length, "wrong check byte");
        if (tag == "STOP" && length) return fail(start, "non-empty STOP");
        result.blocks.push_back({tag, {data.begin()+pos, data.begin()+pos+length}, start});
        pos += std::size_t(length)+1;
        if (tag == "STOP") {
            if (pos != data.size()) return fail(pos, "data after STOP");
            return result;
        }
    }
    return fail(pos, "no STOP");
}
