#include "zip_crc_internal.h"
// SPEC-010-R-06..09, R-58. Read raw native ASCII ZIP directory metadata.
#include "jubelle/persistence/native_archive.h"
#include "deflate_internal.h"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>
#include <new>

namespace jubelle::persistence {
namespace {
constexpr std::uint32_t local_signature = 0x04034b50;
constexpr std::uint32_t central_signature = 0x02014b50;
constexpr std::uint32_t end_signature = 0x06054b50;
constexpr std::uint32_t end64_signature = 0x06064b50;
constexpr std::uint32_t locator_signature = 0x07064b50;
constexpr std::uint64_t max16 = 0xffff;
constexpr std::uint64_t max32 = 0xffffffff;
using Error = ArchiveError;

bool fits(std::string_view bytes, std::uint64_t offset, std::uint64_t length) noexcept {
    return offset <= bytes.size() && length <= bytes.size() - offset;
}

// Callers first establish bounds for the complete fixed record.
std::uint64_t number(std::string_view bytes, std::size_t at, unsigned width) noexcept {
    std::uint64_t result = 0;
    for (unsigned i = 0; i < width; ++i) {
        result |= std::uint64_t{static_cast<unsigned char>(bytes[at + i])} << (8U * i);
    }
    return result;
}

std::uint16_t word(std::string_view bytes, std::size_t at) noexcept {
    return static_cast<std::uint16_t>(number(bytes, at, 2));
}

std::uint32_t dword(std::string_view bytes, std::size_t at) noexcept {
    return static_cast<std::uint32_t>(number(bytes, at, 4));
}

// Resolve ZIP64 fields in their standard order, only for sentinels in
// the fixed header. Other well-formed extra fields are ignored (R-07).
bool resolve_extra(std::string_view extra, std::uint64_t& size,
                   std::uint64_t& packed, std::uint64_t* offset) noexcept {
    const bool need_size = size == max32;
    const bool need_packed = packed == max32;
    const bool need_offset = offset && *offset == max32;
    const auto required = 8U * (static_cast<unsigned>(need_size) +
                                static_cast<unsigned>(need_packed) +
                                static_cast<unsigned>(need_offset));
    bool seen = false;
    while (!extra.empty()) {
        if (extra.size() < 4) return false;
        const auto id = word(extra, 0);
        const auto length = word(extra, 2);
        extra.remove_prefix(4);
        if (length > extra.size()) return false;
        if (id == 1) {
            if (seen || required == 0 || length != required) return false;
            seen = true;
            std::size_t pos = 0;
            if (need_size) {
                size = number(extra, pos, 8);
                pos += 8;
                if (size < max32) return false;
            }
            if (need_packed) {
                packed = number(extra, pos, 8);
                pos += 8;
                if (packed < max32) return false;
            }
            if (need_offset) {
                *offset = number(extra, pos, 8);
                if (*offset < max32) return false;
            }
        }
        extra.remove_prefix(length);
    }
    return seen == (required != 0);
}

struct DirectoryBounds {
    std::uint64_t offset;
    std::uint64_t size;
    std::uint64_t count;
};

core::Result<DirectoryBounds, Error> locate_directory(std::string_view bytes) {
    const auto bad = core::Unexpected<Error>(Error::invalid_directory);
    if (bytes.size() < 22) return bad;
    // The archive comment is at most 65535 bytes. Search only this tail;
    // do not accept an apparent end record whose comment does not end at EOF.
    const auto first = bytes.size() > 22 + max16
        ? bytes.size() - static_cast<std::size_t>(22 + max16) : 0;
    std::size_t end = bytes.size() - 22;
    bool found = false;
    for (auto p = end;; --p) {
        if (dword(bytes, p) == end_signature &&
            word(bytes, p + 20) == bytes.size() - p - 22) {
            if (found) return bad; // ambiguous end records: fail closed
            found = true;
            end = p;
        }
        if (p == first) break;
    }
    if (!found || word(bytes, end + 4) || word(bytes, end + 6) ||
        word(bytes, end + 8) != word(bytes, end + 10)) return bad;
    DirectoryBounds bounds{dword(bytes, end + 16), dword(bytes, end + 12),
                           word(bytes, end + 10)};
    std::uint64_t directory_end = end;
    // A locator is meaningful only when at least one legacy field is
    // saturated. An exact-limit 32-bit archive may omit ZIP64.
    const bool saturated = bounds.offset == max32 || bounds.size == max32 ||
                           bounds.count == max16;
    if (saturated && end >= 20 && dword(bytes, end - 20) == locator_signature) {
        const auto locator = end - 20;
        const auto z = number(bytes, locator + 8, 8);
        if (dword(bytes, locator + 4) || dword(bytes, locator + 16) != 1 ||
            !fits(bytes, z, 56) || z > locator || locator - z != 56) return bad;
        const auto at = static_cast<std::size_t>(z);
        if (dword(bytes, at) != end64_signature || number(bytes, at + 4, 8) != 44 ||
            dword(bytes, at + 16) || dword(bytes, at + 20) ||
            number(bytes, at + 24, 8) != number(bytes, at + 32, 8)) return bad;
        const DirectoryBounds large{number(bytes, at + 48, 8), number(bytes, at + 40, 8),
                                    number(bytes, at + 32, 8)};
        // An unsaturated legacy field must agree. No unnecessary ZIP64.
        if (bounds.offset != std::min(large.offset, max32) ||
            bounds.size != std::min(large.size, max32) ||
            bounds.count != std::min(large.count, max16) ||
            !(large.offset > max32 || large.size > max32 || large.count > max16)) return bad;
        bounds = large;
        directory_end = z;
    }
    if (bounds.offset > directory_end || bounds.size != directory_end - bounds.offset ||
        bounds.count > bounds.size / 46) return bad;
    if (bounds.count > max_listed_parts + 2)
        return core::Unexpected<Error>(Error::limit_exceeded);
    return bounds;
}

ArchiveHeader header(std::string_view bytes, std::size_t p, std::string_view name) noexcept {
    // Both headers share these fields in the same order; p points to
    // their respective version-needed field.
    return {name, dword(bytes, p + 14), dword(bytes, p + 18),
            dword(bytes, p + 10), word(bytes, p + 4), word(bytes, p + 2),
            word(bytes, p + 8), word(bytes, p + 6), word(bytes, p)};
}
} // namespace

core::Result<NativeZipIndex, ArchiveError> index_native_zip(std::string_view bytes) try {
    const auto fail = [](Error e) { return core::Unexpected<Error>(e); };
    // R-06: recognise content, not file extension.
    if (!fits(bytes, 0, 38 + native_mime_type.size()) ||
        dword(bytes, 0) != local_signature ||
        bytes.substr(30, 8) != "mimetype" ||
        bytes.substr(38, native_mime_type.size()) != native_mime_type)
        return fail(Error::invalid_mimetype);
    auto located = locate_directory(bytes);
    if (!located) return fail(located.error());
    const auto bounds = located.value();
    auto directory = bytes.substr(static_cast<std::size_t>(bounds.offset),
                                  static_cast<std::size_t>(bounds.size));
    NativeZipIndex result;
    result.entries.reserve(static_cast<std::size_t>(bounds.count));
    for (std::uint64_t i = 0; i < bounds.count; ++i) {
        if (directory.size() < 46 || dword(directory, 0) != central_signature)
            return fail(Error::invalid_directory);
        const auto name_length = word(directory, 28);
        const auto extra_length = word(directory, 30);
        const auto comments = word(directory, 32);
        const std::size_t record = 46U + name_length + extra_length + comments;
        if (record > directory.size()) return fail(Error::invalid_directory);
        if (word(directory, 34) != 0) return fail(Error::invalid_directory);
        auto central = header(directory, 6, directory.substr(46, name_length));
        std::uint64_t offset = dword(directory, 42);
        if (!resolve_extra(directory.substr(46U + name_length, extra_length),
                           central.size, central.compressed_size, &offset))
            return fail(Error::invalid_directory);
        if (offset > bounds.offset || bounds.offset - offset < 30)
            return fail(Error::invalid_extent);
        const auto p = static_cast<std::size_t>(offset);
        if (dword(bytes, p) != local_signature) return fail(Error::invalid_extent);
        const auto local_name = word(bytes, p + 26);
        const auto local_extra = word(bytes, p + 28);
        const std::uint64_t local_header = 30U + local_name + local_extra;
        if (local_header > bounds.offset - offset) return fail(Error::invalid_extent);
        auto local = header(bytes, p + 4, bytes.substr(p + 30, local_name));
        if (!resolve_extra(bytes.substr(p + 30U + local_name, local_extra),
                           local.size, local.compressed_size, nullptr))
            return fail(Error::invalid_extent);
        result.entries.push_back({local, central, offset, local_extra, extra_length,
                                  dword(directory, 38), comments});
        directory.remove_prefix(record);
    }
    if (!directory.empty()) return fail(Error::invalid_directory);
    auto checked = preflight_native_archive({result.entries, bounds.offset, bounds.count,
                                             false, bytes.substr(38, native_mime_type.size()), true});
    if (!checked) return fail(checked.error());
    result.manifest_index = checked.value();
    return result;
} catch (const std::bad_alloc&) {
    return core::Unexpected<ArchiveError>(ArchiveError::out_of_memory);
}

namespace {
// ZIP uses reflected IEEE CRC-32, distinct from journal CRC-32C.
constexpr auto crc_table = [] {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        auto value = i;
        for (unsigned bit = 0; bit < 8; ++bit)
            value = (value >> 1) ^ ((value & 1U) ? 0xedb88320U : 0U);
        table[i] = value;
    }
    return table;
}();

} // namespace
std::uint32_t detail::zip_crc(std::string_view data) noexcept {
    std::uint32_t crc = 0xffffffffU;
    for (char byte : data)
        crc = (crc >> 8) ^ crc_table[(crc ^ static_cast<unsigned char>(byte)) & 255U];
    return ~crc;
}

NativeZipReader::NativeZipReader(std::string_view bytes, NativeZipIndex&& index) noexcept
    : bytes_(bytes), index_(std::move(index)) {}

core::Result<NativeZipReader, ArchiveError> NativeZipReader::open(std::string_view bytes) {
    auto checked = index_native_zip(bytes);
    if (!checked) return core::Unexpected<Error>(checked.error());
    return NativeZipReader(bytes, std::move(checked.value()));
}

core::Result<std::string_view, ArchiveError>
NativeZipReader::stored(std::size_t entry) const noexcept {
    if (entry >= index_.entries.size())
        return core::Unexpected<Error>(Error::invalid_index);
    const auto& record = index_.entries[entry];
    const auto& h = record.local;
    if (h.method != 0) return core::Unexpected<Error>(Error::unsupported_entry);

    // Preflight proved the entire local record fits, including name and
    // extra bytes, and that stored sizes match within the native limits.
    const auto start = static_cast<std::size_t>(record.local_offset) +
                       30U + h.name.size() + record.local_extra_bytes;
    const auto data = bytes_.substr(start, static_cast<std::size_t>(h.size));
    if (detail::zip_crc(data) != h.crc32) return core::Unexpected<Error>(Error::crc_mismatch);
    return data;
}

core::Result<std::string, ArchiveError>
NativeZipReader::inflated(std::size_t entry, std::size_t output_budget) const try {
    if (entry >= index_.entries.size())
        return core::Unexpected<Error>(Error::invalid_index);
    const auto& record = index_.entries[entry];
    const auto& h = record.local;
    if (h.method != 8) return core::Unexpected<Error>(Error::unsupported_entry);
    if (h.size > output_budget) return core::Unexpected<Error>(Error::limit_exceeded);

    const auto start = static_cast<std::size_t>(record.local_offset) +
                       30U + h.name.size() + record.local_extra_bytes;
    const auto data = bytes_.substr(start, static_cast<std::size_t>(h.compressed_size));
    const auto size = static_cast<std::size_t>(h.size);
    std::string output;
    if (size > output.max_size()) return core::Unexpected<Error>(Error::limit_exceeded);
    output.reserve(size);
    if (!detail::deflate::decode(data, output, size))
        return core::Unexpected<Error>(Error::invalid_deflate);
    if (detail::zip_crc(output) != h.crc32) return core::Unexpected<Error>(Error::crc_mismatch);
    return output;
} catch (const std::bad_alloc&) {
    return core::Unexpected<Error>(Error::out_of_memory);
}

} // namespace jubelle::persistence
