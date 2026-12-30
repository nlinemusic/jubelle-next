// Synthetic raw ZIP structures; no library or external archives required.
#include "jubelle/persistence/native_archive.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace jubelle::persistence;
namespace {
#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); std::abort(); \
} } while (false)

void append(std::string& bytes, std::uint64_t value, unsigned width) {
    for (unsigned i = 0; i < width; ++i)
        bytes.push_back(static_cast<char>((value >> (8U * i)) & 255U));
}

void set(std::string& bytes, std::size_t pos, std::uint64_t value, unsigned width) {
    for (unsigned i = 0; i < width; ++i)
        bytes.at(pos + i) = static_cast<char>((value >> (8U * i)) & 255U);
}

struct Fixture {
    std::string bytes;
    std::vector<std::size_t> local;
    std::vector<std::size_t> central;
    std::size_t directory;
    std::size_t end;
};

Fixture fixture(std::size_t foreign = 1, bool reverse = true, std::string_view comment = {},
                std::string_view extra = {}, std::string_view payload = "A") {
    struct Part { std::string name; std::string_view data; std::uint16_t method; };
    std::vector<Part> parts;
    parts.push_back({"mimetype", native_mime_type, 0});
    for (std::size_t i = 0; i < foreign; ++i)
        parts.push_back({"foreign/" + std::to_string(i), payload, 0});
    parts.push_back({std::string(manifest_name), "Z", 8});
    Fixture f{};
    auto& b = f.bytes;
    const auto common = [&](const Part& p) {
        append(b, 20, 2); append(b, 0x800, 2); append(b, p.method, 2);
        append(b, 0, 2); append(b, 33, 2); append(b, 0x12345678, 4);
        append(b, p.data.size(), 4); append(b, p.data.size(), 4);
    };
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const auto& p = parts[i];
        auto field = i == 0 ? std::string_view{} : extra;
        f.local.push_back(b.size());
        append(b, 0x04034b50, 4); common(p);
        append(b, p.name.size(), 2); append(b, field.size(), 2);
        b += p.name; b += field; b += p.data;
    }
    f.directory = b.size();
    f.central.resize(parts.size());
    for (std::size_t n = 0; n < parts.size(); ++n) {
        const auto i = reverse ? parts.size() - n - 1 : n;
        const auto& p = parts[i];
        auto field = i == 0 ? std::string_view{} : extra;
        f.central[i] = b.size();
        append(b, 0x02014b50, 4); append(b, 20, 2); common(p);
        append(b, p.name.size(), 2); append(b, field.size(), 2);
        append(b, 0, 2); append(b, 0, 2); append(b, 0, 2);
        append(b, 0, 4); append(b, f.local[i], 4);
        b += p.name; b += field;
    }
    const auto directory_size = b.size() - f.directory;
    if (parts.size() > 65535) {
        const auto zip64 = b.size();
        append(b, 0x06064b50, 4); append(b, 44, 8);
        append(b, 45, 2); append(b, 45, 2);
        append(b, 0, 4); append(b, 0, 4);
        append(b, parts.size(), 8); append(b, parts.size(), 8);
        append(b, directory_size, 8); append(b, f.directory, 8);
        append(b, 0x07064b50, 4); append(b, 0, 4);
        append(b, zip64, 8); append(b, 1, 4);
    }
    f.end = b.size();
    append(b, 0x06054b50, 4); append(b, 0, 2); append(b, 0, 2);
    append(b, std::min<std::size_t>(parts.size(), 65535), 2);
    append(b, std::min<std::size_t>(parts.size(), 65535), 2);
    append(b, directory_size, 4); append(b, f.directory, 4);
    append(b, comment.size(), 2); b += comment;
    return f;
}

void invalid(Fixture f, std::size_t pos, std::uint64_t value, unsigned width) {
    set(f.bytes, pos, value, width);
    CHECK(!index_native_zip(f.bytes));
}

// SPEC-010-R-07, SPEC-010-R-08, SPEC-010-R-58. Hand-packed RFC 1951
// blocks embedded as a method-8 foreign part in an otherwise indexed ZIP.
void deflate_cases() {
    using namespace std::string_view_literals;
    const auto read = [](std::string_view stream, unsigned size, unsigned crc,
                         unsigned budget = 4) {
        auto f = fixture(1, true, {}, "\x34\x12\0\0"sv, stream);
        set(f.bytes, f.local[1] + 8, 8, 2);
        set(f.bytes, f.central[1] + 10, 8, 2);
        set(f.bytes, f.local[1] + 14, crc, 4);
        set(f.bytes, f.central[1] + 16, crc, 4);
        set(f.bytes, f.local[1] + 22, size, 4);
        set(f.bytes, f.central[1] + 24, size, 4);
        auto reader = NativeZipReader::open(f.bytes);
        CHECK(reader);
        CHECK(reader.value().inflated(3, budget).error() == ArchiveError::invalid_index);
        CHECK(reader.value().inflated(2, budget).error() == ArchiveError::unsupported_entry);
        return reader.value().inflated(1, budget);
    };
    constexpr auto a = 0xd3d99e8bU;
    constexpr auto four = 0x9b0d08f1U;
    constexpr auto fixed = "\x73\x04\x02\x00"sv; // A, match length 3 distance 1
    constexpr auto stored_block = "\x01\x01\x00\xfe\xff" "A"sv;
    // Length alphabet {18:1, 0:2, 1:2}; literals A and EOB; no distance.
    constexpr auto dynamic = "\x05\xc0\x81\x08\0\0\0\0\x20\xb6\xfd\xa5\x4e"sv;
    CHECK(read("\x03\x00"sv, 0, 0, 0).value().empty());
    CHECK(read(fixed, 4, four).value() == "AAAA");
    CHECK(read(stored_block, 1, a).value() == "A");
    CHECK(read(dynamic, 1, a).value() == "A");
    CHECK(read("\x00\x01\x00\xfe\xff" "A\x03\x02\x00"sv, 4, four).value() == "AAAA");
    // Stored 32 KiB followed by a fixed block with maximum distance and length.
    std::string far("\x00\x00\x80\xff\x7f"sv);
    far.append(32768, 'A');
    far += "\x1b\xbd\xff\x1f\x00"sv;
    CHECK(read(far, 33026, 0x492be464, 33026).value() == std::string(33026, 'A'));
    CHECK(read(far, 33025, 0, 33025).error() == ArchiveError::invalid_deflate);
    CHECK(read(fixed, 4, four, 3).error() == ArchiveError::limit_exceeded);
    CHECK(read(fixed, 4, 0).error() == ArchiveError::crc_mismatch);
    CHECK(read(fixed, 3, four).error() == ArchiveError::invalid_deflate);
    CHECK(read(fixed, 5, four, 5).error() == ArchiveError::invalid_deflate);
    CHECK(read(stored_block, 0, 0).error() == ArchiveError::invalid_deflate);
    CHECK(read(dynamic, 0, 0).error() == ArchiveError::invalid_deflate);
    for (auto stream : {fixed, dynamic, stored_block}) {
        const bool match = stream == fixed;
        for (std::size_t n = 1; n < stream.size(); ++n)
            CHECK(read(stream.substr(0, n), match ? 4U : 1U, match ? four : a).error()
                  == ArchiveError::invalid_deflate);
        CHECK(read(std::string(stream) + '\0', match ? 4U : 1U, match ? four : a).error()
              == ArchiveError::invalid_deflate);
    }
    for (auto bad : {"\x07"sv, "\x01\x01\x00\xff\xff" "A"sv, // type, LEN
                     "\x03\x02\x00"sv, "\x1b\x03"sv, "\x73\x04\x3e"sv, // distance, reserved symbols
                     "\x05\0\x04\x00"sv, // incomplete length alphabet
                     "\x05\0\0\0"sv, "\x05\0\x92\x04"sv, // empty/oversubscribed alphabet
                     "\x05\xc0\x81\x08\0\0\0\0\x20\x7f\x7f"sv}) // repeat overflow
        CHECK(read(bad, 4, four).error() == ArchiveError::invalid_deflate);
}

void basic() {
    // SPEC-010-R-06/07/09/58: physical order and central order differ;
    // other valid extra fields and an archive comment are ignored.
    const auto f = fixture(1, true, "archive comment", std::string_view("\x34\x12\x01\x00x", 5));
    auto index = index_native_zip(f.bytes);
    CHECK(index && index.value().entries.size() == 3);
    CHECK(index.value().manifest_index == 0);
    CHECK(index.value().entries[2].local.name == "mimetype");
    CHECK(index.value().entries[1].local_extra_bytes == 5);
    // All proper prefixes of an archive without a comment fail.
    const auto plain = fixture();
    for (std::size_t n = 0; n < plain.bytes.size(); ++n)
        CHECK(!index_native_zip(std::string_view(plain.bytes).substr(0, n)));
    invalid(f, 0, 0, 4);
    invalid(f, 38, 'X', 1);
    invalid(f, f.end + 4, 1, 2);
    invalid(f, f.end + 8, 2, 2);
    invalid(f, f.end + 12, 0xffffffff, 4);
    invalid(f, f.end + 16, 0xffffffff, 4);
    invalid(f, f.end + 20, 0, 2);
    invalid(f, f.central[1], 0, 4);
    invalid(f, f.central[1] + 28, 65535, 2);
    invalid(f, f.central[1] + 30, 65535, 2);
    invalid(f, f.central[1] + 34, 1, 2);
    invalid(f, f.central[1] + 42, 0xffffffff, 4);
    invalid(f, f.local[1], 0, 4);
    invalid(f, f.local[1] + 14, 0, 4);
    invalid(f, f.local[1] + 26, 65535, 2);
    invalid(f, f.local[1] + 28, 65535, 2);
    invalid(f, f.central[1] + 46 + 9 + 2, 65535, 2);
    invalid(f, f.local[1] + 30 + 9 + 2, 65535, 2);
    // Extra field length must be well formed, including ignored extras.
    CHECK(!index_native_zip(fixture(1, false, {}, "x").bytes));
    // Duplicate EOCD-looking record that independently claims EOF.
    auto ambiguous = fixture(1, false, std::string(22, 'x'));
    set(ambiguous.bytes, ambiguous.end + 22, 0x06054b50, 4);
    set(ambiguous.bytes, ambiguous.end + 42, 0, 2);
    CHECK(!index_native_zip(ambiguous.bytes));
}

void extent() {
    // SPEC-010-R-08: mismatched fields, overlapping offsets, hidden bytes.
    auto f = fixture();
    invalid(f, f.central[1] + 42, f.local[0], 4);
    invalid(f, f.central[1] + 42, f.directory, 4);
    set(f.bytes, f.local[1] + 18, 2, 4);
    set(f.bytes, f.local[1] + 22, 2, 4);
    set(f.bytes, f.central[1] + 20, 2, 4);
    set(f.bytes, f.central[1] + 24, 2, 4);
    CHECK(!index_native_zip(f.bytes));
    f = fixture();
    // Shrink a stored part identically in both headers, leaving one byte
    // unindexed between local records.
    set(f.bytes, f.local[1] + 18, 0, 4);
    set(f.bytes, f.local[1] + 22, 0, 4);
    set(f.bytes, f.central[1] + 20, 0, 4);
    set(f.bytes, f.central[1] + 24, 0, 4);
    CHECK(!index_native_zip(f.bytes));
    // Every single-byte mutation and truncation is safe to parse. Some
    // mutations are valid (CRC/data is deliberately not checked yet).
    f = fixture();
    for (std::size_t i = 0; i < f.bytes.size(); ++i) {
        const auto original = f.bytes[i];
        f.bytes[i] = static_cast<char>(static_cast<unsigned char>(original) ^ 0xffU);
        auto indexed = index_native_zip(f.bytes);
        if (indexed) CHECK(indexed.value().manifest_index < indexed.value().entries.size());
        f.bytes[i] = original;
    }
}

void stored() {
    // SPEC-010-R-07, SPEC-010-R-08, SPEC-010-R-58. Independent ZIP CRC
    // values from Python binascii.crc32. Test zero length and signed char.
    struct Sample { std::string_view data; std::uint32_t crc; };
    constexpr Sample samples[] = {
        {"", 0}, {"123456789", 0xcbf43926U}, {{"\0\x80\xffZ", 4}, 0xd8eb8104U}
    };
    for (const auto& sample : samples) {
        auto f = fixture(1, true, "comment", {"\x34\x12\x01\x00x", 5}, sample.data);
        const auto set_crc = [&](std::size_t i, std::uint32_t crc) {
            set(f.bytes, f.local[i] + 14, crc, 4);
            set(f.bytes, f.central[i] + 16, crc, 4);
        };
        set_crc(0, 0x2f275736U);
        set_crc(1, sample.crc);
        {
            auto opened = NativeZipReader::open(f.bytes);
            CHECK(opened);
            const auto& reader = opened.value();
            CHECK(reader.stored(2).value() == native_mime_type);
            const auto data = reader.stored(1);
            CHECK(data && data.value() == sample.data);
            CHECK(data.value().data() == f.bytes.data() + f.local[2] - sample.data.size());
            CHECK(reader.stored(reader.index().manifest_index).error() ==
                  ArchiveError::unsupported_entry);
            CHECK(reader.stored(3).error() == ArchiveError::invalid_index);
            CHECK(reader.stored(static_cast<std::size_t>(-1)).error() == ArchiveError::invalid_index);
            auto damaged = f.bytes;
            if (!sample.data.empty()) {
                damaged[f.local[2] - 1] ^= 1;
                auto other = NativeZipReader::open(damaged);
                CHECK(other && other.value().stored(1).error() == ArchiveError::crc_mismatch);
                CHECK(reader.stored(1).value() == sample.data);
            }
        }
        set_crc(1, sample.crc ^ 1U);
        CHECK(NativeZipReader::open(f.bytes).value().stored(1).error() == ArchiveError::crc_mismatch);
        set(f.bytes, f.local[1] + 14, sample.crc, 4);
        CHECK(NativeZipReader::open(f.bytes).error() == ArchiveError::inconsistent_headers);
        f.bytes.pop_back();
        CHECK(!NativeZipReader::open(f.bytes));
    }
}

void zip64_count() {
    // SPEC-010-R-07/08: count crosses the ordinary ZIP count limit.
    const auto exact = fixture(65533, false);
    CHECK(index_native_zip(exact.bytes));
    const auto f = fixture(65534, false);
    auto index = index_native_zip(f.bytes);
    CHECK(index && index.value().entries.size() == 65536);
    CHECK(index.value().manifest_index == 65535);
    invalid(f, f.end - 20, 0, 4);
    invalid(f, f.end - 12, 0xffffffffffffffffULL, 8);
    invalid(f, f.end - 76 + 4, 45, 8);
    invalid(f, f.end - 76 + 24, 65535, 8);
    invalid(f, f.end - 76 + 32, 200001, 8);
    const auto too_many = fixture(199999, false);
    const auto rejected = index_native_zip(too_many.bytes);
    CHECK(!rejected && rejected.error() == ArchiveError::limit_exceeded);
}
} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    const std::string_view selected = argv[1];
    if (selected == "basic") basic();
    else if (selected == "deflate") deflate_cases();
    else if (selected == "extent") extent();
    else if (selected == "stored") stored();
    else if (selected == "zip64") zip64_count();
    else CHECK(false);
}
