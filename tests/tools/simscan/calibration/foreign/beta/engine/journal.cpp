// Pseudo-foreign calibration code (invented for the scanner's self-test).
// An append-only journal of edits with checksummed records, used to recover
// unsaved work after a crash.

#include "beta/journal.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace beta {

namespace {

constexpr std::uint32_t kMagic = 0x4A524E4Cu;
constexpr std::uint16_t kVersion = 2;

std::array<std::uint32_t, 256> makeCrcTable()
{
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
        t[i] = c;
    }
    return t;
}

void putU32(std::vector<std::uint8_t>& out, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
    }
}

std::uint32_t getU32(const std::uint8_t* p)
{
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8)
        | (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

} // namespace

std::uint32_t crc32(const std::uint8_t* data, std::size_t size, std::uint32_t crc)
{
    static const std::array<std::uint32_t, 256> table = makeCrcTable();
    crc = ~crc;
    for (std::size_t i = 0; i < size; ++i) {
        crc = table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    }
    return ~crc;
}

std::vector<std::uint8_t> encodeRecord(const JournalRecord& r)
{
    // Layout: length (4), kind (4), sequence (4), payload, crc of the three
    // header fields and the payload (4). Little-endian throughout.
    std::vector<std::uint8_t> out;
    putU32(out, static_cast<std::uint32_t>(r.payload.size()));
    putU32(out, static_cast<std::uint32_t>(r.kind));
    putU32(out, r.sequence);
    out.insert(out.end(), r.payload.begin(), r.payload.end());
    putU32(out, crc32(out.data(), out.size(), 0));
    return out;
}

JournalWriter::JournalWriter(const std::string& path) : path_(path)
{
    file_ = std::fopen(path.c_str(), "ab");
    if (!file_) {
        throw std::runtime_error("cannot open the journal for appending");
    }
    if (std::ftell(file_) == 0) {
        std::vector<std::uint8_t> header;
        putU32(header, kMagic);
        header.push_back(static_cast<std::uint8_t>(kVersion & 0xFF));
        header.push_back(static_cast<std::uint8_t>(kVersion >> 8));
        header.push_back(0);
        header.push_back(0);
        writeAll(header);
    }
}

JournalWriter::~JournalWriter()
{
    if (file_) {
        std::fclose(file_);
    }
}

void JournalWriter::writeAll(const std::vector<std::uint8_t>& bytes)
{
    if (std::fwrite(bytes.data(), 1, bytes.size(), file_) != bytes.size()) {
        throw std::runtime_error("journal write failed");
    }
}

std::uint32_t JournalWriter::append(RecordKind kind, const std::vector<std::uint8_t>& payload)
{
    JournalRecord r{kind, ++sequence_, payload};
    writeAll(encodeRecord(r));
    ++sinceFlush_;
    if (sinceFlush_ >= flushEvery_ || kind == RecordKind::Checkpoint) {
        flush();
    }
    return r.sequence;
}

void JournalWriter::flush()
{
    std::fflush(file_);
    sinceFlush_ = 0;
}

ReplayResult replayJournal(const std::vector<std::uint8_t>& bytes)
{
    ReplayResult result;
    if (bytes.size() < 8 || getU32(bytes.data()) != kMagic) {
        result.status = ReplayStatus::NotAJournal;
        return result;
    }
    std::uint16_t version = static_cast<std::uint16_t>(bytes[4] | (bytes[5] << 8));
    if (version > kVersion) {
        result.status = ReplayStatus::NewerVersion;
        return result;
    }
    std::size_t pos = 8;
    std::uint32_t expected = 1;
    while (pos + 16 <= bytes.size()) {
        std::uint32_t len = getU32(bytes.data() + pos);
        if (pos + 16 + len > bytes.size()) {
            // A record cut short by a crash: everything before it is good.
            result.status = ReplayStatus::TruncatedTail;
            result.validBytes = pos;
            return result;
        }
        std::uint32_t stored = getU32(bytes.data() + pos + 12 + len);
        std::uint32_t actual = crc32(bytes.data() + pos, 12 + len, 0);
        if (stored != actual) {
            result.status = ReplayStatus::ChecksumMismatch;
            result.validBytes = pos;
            return result;
        }
        JournalRecord r;
        r.kind = static_cast<RecordKind>(getU32(bytes.data() + pos + 4));
        r.sequence = getU32(bytes.data() + pos + 8);
        if (r.sequence != expected) {
            result.status = ReplayStatus::SequenceGap;
            result.validBytes = pos;
            return result;
        }
        ++expected;
        r.payload.assign(bytes.begin() + static_cast<std::ptrdiff_t>(pos + 12),
                         bytes.begin() + static_cast<std::ptrdiff_t>(pos + 12 + len));
        if (r.kind == RecordKind::Checkpoint) {
            result.records.clear();
            result.lastCheckpoint = r.sequence;
        }
        result.records.push_back(std::move(r));
        pos += 16 + len;
    }
    result.validBytes = pos;
    result.status = pos == bytes.size() ? ReplayStatus::Complete : ReplayStatus::TruncatedTail;
    return result;
}

std::string describeStatus(ReplayStatus s)
{
    switch (s) {
    case ReplayStatus::Complete: return "complete";
    case ReplayStatus::TruncatedTail: return "recovered up to an incomplete final record";
    case ReplayStatus::ChecksumMismatch: return "recovered up to a damaged record";
    case ReplayStatus::SequenceGap: return "recovered up to a missing record";
    case ReplayStatus::NotAJournal: return "not a journal file";
    case ReplayStatus::NewerVersion: return "written by a newer version";
    }
    return "unknown";
}

} // namespace beta
