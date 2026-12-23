// Description 54: read a tagged-block file with a signature and check bytes.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reimpl_s3 {

struct TaggedBlock {
    std::string tag;
    std::vector<std::uint8_t> payload;
    std::size_t offset = 0;
};

struct BlockFile {
    bool ok = false;
    std::vector<TaggedBlock> blocks;
    std::size_t error_offset = 0;
    std::string error;
};

namespace {

const std::uint8_t kSignature[8] = {'P', 'G', 'B', '1', '\r', '\n', 0x1A, '\n'};

BlockFile failure(std::size_t offset, const char* reason) {
    BlockFile f;
    f.error_offset = offset;
    f.error = reason;
    return f;
}

}  // namespace

BlockFile read_block_file(const std::vector<std::uint8_t>& file) {
    if (file.size() < 8) return failure(0, "too short");
    for (std::size_t i = 0; i < 8; ++i) {
        if (file[i] != kSignature[i]) return failure(i, "bad signature");
    }

    BlockFile result;
    std::size_t pos = 8;
    while (pos < file.size()) {
        const std::size_t start = pos;
        if (file.size() - pos < 8) return failure(start, "truncated header");
        TaggedBlock block;
        block.offset = start;
        for (std::size_t k = 0; k < 4; ++k) {
            const std::uint8_t c = file[pos + k];
            if (c <= 32 || c >= 127) return failure(pos + k, "bad tag character");
            block.tag += static_cast<char>(c);
        }
        const std::uint32_t length = (std::uint32_t{file[pos + 4]} << 24) |
                                     (std::uint32_t{file[pos + 5]} << 16) |
                                     (std::uint32_t{file[pos + 6]} << 8) | file[pos + 7];
        pos += 8;
        if (file.size() - pos < std::size_t{length} + 1) {
            return failure(start, "block runs past the end");
        }
        std::uint8_t check = 0;
        block.payload.assign(file.begin() + static_cast<std::ptrdiff_t>(pos),
                             file.begin() + static_cast<std::ptrdiff_t>(pos + length));
        for (std::uint8_t b : block.payload) check ^= b;
        pos += length;
        if (file[pos] != check) return failure(pos, "wrong check byte");
        ++pos;

        if (block.tag == "STOP") {
            if (length != 0) return failure(start, "non-empty STOP");
            if (pos != file.size()) return failure(pos, "data after STOP");
            result.blocks.push_back(std::move(block));
            result.ok = true;
            return result;
        }
        result.blocks.push_back(std::move(block));
    }
    return failure(file.size(), "no STOP");
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    using Bytes = std::vector<std::uint8_t>;
    Bytes good(kSignature, kSignature + 8);
    const Bytes data_block = {'D', 'A', 'T', 'A', 0, 0, 0, 2, 0x0F, 0xF0, 0xFF};
    const Bytes stop = {'S', 'T', 'O', 'P', 0, 0, 0, 0, 0};
    good.insert(good.end(), data_block.begin(), data_block.end());
    good.insert(good.end(), stop.begin(), stop.end());
    auto r = read_block_file(good);
    CHECK(r.ok && r.blocks.size() == 2 && r.blocks[0].tag == "DATA" && r.blocks[1].offset == 19);

    CHECK(read_block_file({1, 2}).error == "too short");
    Bytes bad_sig = good;
    bad_sig[3] = '2';
    CHECK(read_block_file(bad_sig).error == "bad signature");
    Bytes bad_check = good;
    bad_check[18] = 0;
    auto bc = read_block_file(bad_check);
    CHECK(bc.error == "wrong check byte" && bc.error_offset == 18);
    Bytes trailing = good;
    trailing.push_back(0);
    CHECK(read_block_file(trailing).error == "data after STOP");
    Bytes no_stop(good.begin(), good.begin() + 19);
    CHECK(read_block_file(no_stop).error == "no STOP");
    Bytes short_header(good.begin(), good.begin() + 22);
    CHECK(read_block_file(short_header).error == "truncated header");
    Bytes bad_tag = good;
    bad_tag[9] = ' ';
    CHECK(read_block_file(bad_tag).error == "bad tag character");
    Bytes past_end(good.begin(), good.begin() + 18);
    CHECK(read_block_file(past_end).error == "block runs past the end");
    return CHECK_RESULT();
}
#endif
