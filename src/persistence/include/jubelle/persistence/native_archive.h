// SPEC-010-R-06..09, R-58. Structural gate for supplied native metadata.
#pragma once

#include "jubelle/persistence/native_manifest.h"

namespace jubelle::persistence {

// Common fields after ZIP64 resolution. Extra fields may differ.
struct ArchiveHeader {
    std::string_view name;
    std::uint64_t compressed_size;
    std::uint64_t size;
    std::uint32_t crc32;
    std::uint16_t method;
    std::uint16_t flags;
    std::uint16_t dos_date;
    std::uint16_t dos_time;
    std::uint16_t version_needed;
    bool operator==(const ArchiveHeader&) const = default;
};

struct ArchiveEntry {
    ArchiveHeader local;
    ArchiveHeader central;
    std::uint64_t local_offset;
    std::uint16_t local_extra_bytes;
    std::uint16_t central_extra_bytes;
    std::uint32_t external_attributes;
    std::uint16_t comment_bytes;
};

struct NativeDirectory {
    std::span<const ArchiveEntry> entries; // complete, any central order
    std::uint64_t directory_offset;
    std::uint64_t declared_count;
    bool multi_disk; // includes any nonzero entry disk
    std::string_view mime_bytes; // actual stored bytes at offset 38
};

enum class ArchiveError {
    invalid_directory, unsupported_entry, inconsistent_headers, invalid_name,
    duplicate_name, invalid_extent, limit_exceeded, invalid_mimetype,
    invalid_manifest_entry, out_of_memory
};

// For the native ASCII profile only. Caller parses and bounds the directory,
// checks ZIP64 eligibility and raw records, and ignores archive comments.
// Success yields the manifest index. Still enforce output limits during
// inflation and verify CRC and part integrity before using decoded data.
core::Result<std::size_t, ArchiveError> preflight_native_archive(NativeDirectory directory);

} // namespace jubelle::persistence
