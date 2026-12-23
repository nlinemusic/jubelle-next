// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Byte-level codecs: base-64 text, a hex listing, a run-length packer, a
// 16-bit check value and the tagged-block container of the pseudo-gamma
// file formats.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace pgam {

using Bytes = std::vector<std::uint8_t>;

static const char kStdAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char kUrlAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

// Base-64 text of a byte string, with the standard or the URL-safe
// alphabet, padded with '=' or not; optional line breaks ("\n") after every
// 'lineLen' characters (0 for none; no break after the last line).
std::string toBase64(const Bytes& in, bool urlSafe, bool pad, std::size_t lineLen)
{
    const char* abc = urlSafe ? kUrlAlphabet : kStdAlphabet;
    std::string raw;
    std::size_t i = 0;
    while (i + 3 <= in.size()) {
        std::uint32_t v = (in[i] << 16) | (in[i + 1] << 8) | in[i + 2];
        raw.push_back(abc[(v >> 18) & 63]);
        raw.push_back(abc[(v >> 12) & 63]);
        raw.push_back(abc[(v >> 6) & 63]);
        raw.push_back(abc[v & 63]);
        i += 3;
    }
    std::size_t rest = in.size() - i;
    if (rest == 1) {
        std::uint32_t v = in[i] << 16;
        raw.push_back(abc[(v >> 18) & 63]);
        raw.push_back(abc[(v >> 12) & 63]);
        if (pad) {
            raw += "==";
        }
    } else if (rest == 2) {
        std::uint32_t v = (in[i] << 16) | (in[i + 1] << 8);
        raw.push_back(abc[(v >> 18) & 63]);
        raw.push_back(abc[(v >> 12) & 63]);
        raw.push_back(abc[(v >> 6) & 63]);
        if (pad) {
            raw.push_back('=');
        }
    }
    if (lineLen == 0) {
        return raw;
    }
    std::string out;
    for (std::size_t k = 0; k < raw.size(); k += lineLen) {
        if (k != 0) {
            out.push_back('\n');
        }
        out += raw.substr(k, lineLen);
    }
    return out;
}

// Reads base-64 in either alphabet (mixed is accepted), skipping spaces,
// tabs, CR and LF. Padding is optional but, when present, must complete the
// final group and be last. A final group of one character is an error.
std::optional<Bytes> fromBase64(const std::string& text)
{
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+' || c == '-') return 62;
        if (c == '/' || c == '_') return 63;
        return -1;
    };
    std::vector<int> sext;
    std::size_t padCount = 0;
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (c == '=') {
            ++padCount;
            continue;
        }
        if (padCount > 0) {
            return std::nullopt; // data after padding
        }
        int v = val(c);
        if (v < 0) {
            return std::nullopt;
        }
        sext.push_back(v);
    }
    std::size_t tail = sext.size() % 4;
    if (tail == 1) {
        return std::nullopt;
    }
    if (padCount > 0 && (padCount > 2 || (tail + padCount) % 4 != 0)) {
        return std::nullopt;
    }
    Bytes out;
    std::size_t i = 0;
    for (; i + 4 <= sext.size(); i += 4) {
        std::uint32_t v = (sext[i] << 18) | (sext[i + 1] << 12) | (sext[i + 2] << 6) | sext[i + 3];
        out.push_back(static_cast<std::uint8_t>(v >> 16));
        out.push_back(static_cast<std::uint8_t>(v >> 8));
        out.push_back(static_cast<std::uint8_t>(v));
    }
    if (tail == 2) {
        std::uint32_t v = (sext[i] << 18) | (sext[i + 1] << 12);
        out.push_back(static_cast<std::uint8_t>(v >> 16));
    } else if (tail == 3) {
        std::uint32_t v = (sext[i] << 18) | (sext[i + 1] << 12) | (sext[i + 2] << 6);
        out.push_back(static_cast<std::uint8_t>(v >> 16));
        out.push_back(static_cast<std::uint8_t>(v >> 8));
    }
    return out;
}

// Hex listing: one line per 16 bytes: an 8-digit hex offset, two spaces, the
// bytes as lower-case hex pairs separated by spaces with an extra space after
// the eighth, padded so the text column lines up, then "|text|" with
// printable ASCII shown and everything else as '.'.
std::string hexListing(const Bytes& data, std::uint32_t baseOffset)
{
    std::string out;
    char buf[16];
    for (std::size_t row = 0; row < data.size(); row += 16) {
        std::snprintf(buf, sizeof buf, "%08x  ", static_cast<unsigned>(baseOffset + row));
        out += buf;
        std::string text;
        for (std::size_t k = 0; k < 16; ++k) {
            if (row + k < data.size()) {
                std::uint8_t b = data[row + k];
                std::snprintf(buf, sizeof buf, "%02x ", b);
                out += buf;
                text.push_back(b >= 0x20 && b < 0x7f ? static_cast<char>(b) : '.');
            } else {
                out += "   ";
            }
            if (k == 7) {
                out.push_back(' ');
            }
        }
        out += "|" + text + "|\n";
    }
    return out;
}

// Run-length packing. A control byte below 0x80 is followed by (control+1)
// literal bytes; a control byte of 0x80 or more is followed by one byte that
// is repeated (control - 0x80 + 3) times. Repeats of three or more are
// packed (up to 130 per control byte); literals are grouped up to 128.
Bytes packRuns(const Bytes& in)
{
    Bytes out;
    std::size_t i = 0;
    Bytes lit;
    auto flushLit = [&]() {
        std::size_t k = 0;
        while (k < lit.size()) {
            std::size_t n = std::min<std::size_t>(128, lit.size() - k);
            out.push_back(static_cast<std::uint8_t>(n - 1));
            out.insert(out.end(), lit.begin() + static_cast<long>(k), lit.begin() + static_cast<long>(k + n));
            k += n;
        }
        lit.clear();
    };
    while (i < in.size()) {
        std::size_t run = 1;
        while (i + run < in.size() && in[i + run] == in[i] && run < 130) {
            ++run;
        }
        if (run >= 3) {
            flushLit();
            out.push_back(static_cast<std::uint8_t>(0x80 + run - 3));
            out.push_back(in[i]);
            i += run;
        } else {
            lit.push_back(in[i]);
            ++i;
        }
    }
    flushLit();
    return out;
}

std::optional<Bytes> unpackRuns(const Bytes& in)
{
    Bytes out;
    std::size_t i = 0;
    while (i < in.size()) {
        std::uint8_t c = in[i++];
        if (c < 0x80) {
            std::size_t n = static_cast<std::size_t>(c) + 1;
            if (i + n > in.size()) {
                return std::nullopt;
            }
            out.insert(out.end(), in.begin() + static_cast<long>(i), in.begin() + static_cast<long>(i + n));
            i += n;
        } else {
            if (i >= in.size()) {
                return std::nullopt;
            }
            std::size_t n = static_cast<std::size_t>(c - 0x80) + 3;
            out.insert(out.end(), n, in[i++]);
        }
    }
    return out;
}

// 16-bit cyclic check value: polynomial 0x1021, start value 0xFFFF, bits
// taken most significant first, no final inversion.
std::uint16_t check16(const Bytes& data)
{
    std::uint16_t crc = 0xFFFF;
    for (std::uint8_t b : data) {
        crc ^= static_cast<std::uint16_t>(b) << 8;
        for (int k = 0; k < 8; ++k) {
            if (crc & 0x8000) {
                crc = static_cast<std::uint16_t>((crc << 1) ^ 0x1021);
            } else {
                crc = static_cast<std::uint16_t>(crc << 1);
            }
        }
    }
    return crc;
}

struct Block {
    std::string tag;     // four printable ASCII characters
    Bytes payload;
    std::size_t offset;  // where the block header starts
};

struct BlockReadResult {
    std::vector<Block> blocks;
    bool ok = true;
    std::size_t errorOffset = 0;
    std::string error;
};

// Reads the pseudo-gamma tagged-block container: an 8-byte signature
// "PGB1\r\n\x1a\n", then blocks of: 4-byte tag, 4-byte big-endian payload
// length, payload, and one check byte equal to the XOR of all payload bytes.
// Reading stops after a block tagged "STOP" (which must be empty); data
// after it, or the end of input without it, is an error.
BlockReadResult readBlocks(const Bytes& file)
{
    BlockReadResult res;
    static const std::uint8_t sig[8] = {'P', 'G', 'B', '1', '\r', '\n', 0x1a, '\n'};
    auto fail = [&res](std::size_t at, const char* why) {
        res.ok = false;
        res.errorOffset = at;
        res.error = why;
        return res;
    };
    if (file.size() < 8) {
        return fail(0, "too short");
    }
    for (int k = 0; k < 8; ++k) {
        if (file[k] != sig[k]) {
            return fail(static_cast<std::size_t>(k), "bad signature");
        }
    }
    std::size_t pos = 8;
    while (true) {
        if (pos == file.size()) {
            return fail(pos, "missing STOP block");
        }
        if (pos + 8 > file.size()) {
            return fail(pos, "truncated block header");
        }
        Block b;
        b.offset = pos;
        for (int k = 0; k < 4; ++k) {
            std::uint8_t c = file[pos + k];
            if (c < 0x21 || c > 0x7e) {
                return fail(pos + k, "bad tag character");
            }
            b.tag.push_back(static_cast<char>(c));
        }
        std::uint32_t len = (static_cast<std::uint32_t>(file[pos + 4]) << 24) |
                            (static_cast<std::uint32_t>(file[pos + 5]) << 16) |
                            (static_cast<std::uint32_t>(file[pos + 6]) << 8) |
                            static_cast<std::uint32_t>(file[pos + 7]);
        pos += 8;
        if (len > file.size() - pos || file.size() - pos - len < 1) {
            return fail(b.offset, "block runs past end");
        }
        std::uint8_t x = 0;
        for (std::uint32_t k = 0; k < len; ++k) {
            x ^= file[pos + k];
        }
        b.payload.assign(file.begin() + static_cast<long>(pos), file.begin() + static_cast<long>(pos + len));
        pos += len;
        if (file[pos] != x) {
            return fail(pos, "check byte mismatch");
        }
        ++pos;
        bool stop = b.tag == "STOP";
        if (stop && len != 0) {
            return fail(b.offset, "STOP block not empty");
        }
        res.blocks.push_back(std::move(b));
        if (stop) {
            if (pos != file.size()) {
                return fail(pos, "data after STOP");
            }
            return res;
        }
    }
}

} // namespace pgam
