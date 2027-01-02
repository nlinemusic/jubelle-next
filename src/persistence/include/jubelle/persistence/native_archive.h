// SPEC-010-R-06..09, R-58. Structural gate for supplied native metadata.
#pragma once

#include "jubelle/persistence/native_manifest.h"

#include <optional>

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
    bool require_contiguous = false; // raw native reader: reject unindexed bytes
};

enum class ArchiveError {
    invalid_directory, unsupported_entry, inconsistent_headers, invalid_name,
    duplicate_name, invalid_extent, limit_exceeded, invalid_mimetype,
    invalid_manifest_entry, out_of_memory, invalid_index, crc_mismatch, invalid_deflate
};

// For the native ASCII profile only. Caller parses and bounds the directory,
// checks ZIP64 eligibility and raw records, and ignores archive comments.
// Success yields the manifest index. Still enforce output limits during
// inflation and verify CRC and part integrity before using decoded data.
core::Result<std::size_t, ArchiveError> preflight_native_archive(NativeDirectory directory);

// Structural index of the native archive; entry names borrow the immutable
// input bytes. Keep that input alive until the index is no longer needed.
// No decompression, CRC or manifest verification has happened yet.
struct NativeZipIndex {
    std::vector<ArchiveEntry> entries;
    std::size_t manifest_index = 0;
};

// Parse raw local/central records, EOCD, ZIP64 and extra-field bounds before
// invoking the native ASCII preflight. No filesystem access, no allocation
// proportional to declared inflated sizes, no foreign-profile support.
core::Result<NativeZipIndex, ArchiveError> index_native_zip(std::string_view bytes);

// SPEC-010-R-07/08/58. Borrows a single immutable archive for the
// lifetime of the reader and all returned views. Central-directory indices
// are specific to this reader. CRC is independent of manifest SHA-256 checks.
class NativeZipReader {
public:
    NativeZipReader(NativeZipReader&&) noexcept = default;
    NativeZipReader& operator=(NativeZipReader&&) noexcept = default;
    static core::Result<NativeZipReader, ArchiveError> open(std::string_view bytes);

    const NativeZipIndex& index() const noexcept { return index_; }

    // Zero-copy access to method 0 only. No bytes returned on checksum failure.
    core::Result<std::string_view, ArchiveError> stored(std::size_t entry) const noexcept;

    // Method 8 only. The output byte budget is checked before allocation.
    // Returns owned bytes after exact size, stream and CRC checks.
    core::Result<std::string, ArchiveError> inflated(std::size_t entry,
                                                    std::size_t output_budget) const;

private:
    NativeZipReader(std::string_view bytes, NativeZipIndex&& index) noexcept;
    std::string_view bytes_;
    NativeZipIndex index_;
};

using NativeVerificationError = std::variant<ArchiveError, ManifestError>;

struct ArchivePartDamage {
    std::size_t manifest_index;
    NativeVerificationError reason;
};

struct ArchiveVerification {
    NativeManifest manifest;
    ManifestCompatibility compatibility;
    std::vector<ArchivePartDamage> damage;
    // SPEC-010-R-13. Only when explicitly requested. Own the names,
    // never the unlisted bytes, even if the source archive goes away.
    std::vector<std::string> foreign_names{};
};

struct ArchiveVerifyLimits {
    ManifestReadLimits manifest;
    std::uint64_t total_bytes = max_content_bytes; // all entries, even foreign
    std::size_t part_bytes = static_cast<std::size_t>(max_part_bytes);
    bool include_foreign_names{};
};

// SPEC-010-R-58 through integrity checks only. Result owns all metadata.
// Inspect damage before decoding: missing, CRC, size and SHA failures are
// indexed by manifest part. Malformed DEFLATE (including output overrun)
// rejects the archive. Foreign payloads are never opened (R-13).
core::Result<ArchiveVerification, NativeVerificationError> verify_native_archive(
    std::string_view bytes, FormatVersion supported = {},
    std::span<const std::string_view> known_features = {}, ArchiveVerifyLimits limits = {});

// R-59 preliminary D0..D3 for listed parts only. Decoding and validation
// can still reveal damage. Compatibility restrictions apply independently.
enum class PartIntegrity { intact, optional_damage, required_damage, root_damage };

struct NativePayloads {
    ArchiveVerification report;
    PartIntegrity integrity = PartIntegrity::intact;
    // Manifest order, not ZIP order. Disengaged means damaged or missing.
    // An engaged empty string is a valid zero-length payload.
    std::vector<std::optional<std::string>> parts;
};

// R-58 score packages only. Own all verified bytes within the existing
// all-entry and per-part budgets. No decoder runs during verification.
// Use verify_native_archive instead when payloads need not be retained.
core::Result<NativePayloads, NativeVerificationError> load_native_payloads(
    std::string_view bytes, FormatVersion supported = {},
    std::span<const std::string_view> known_features = {}, ArchiveVerifyLimits limits = {});

// Supply a complete manifest and matching bytes in physical R-10 order.
// Caller owns model order, JSON canonicalization and thumbnail provenance.
// Current native ASCII, classic ZIP only. No fragments or extension passthrough.
// output_budget caps final archive bytes including directory and framing.
core::Result<std::string, NativeVerificationError> write_native_archive(
    const NativeManifest& manifest, std::span<const NativePartView> parts,
    std::size_t output_budget);

} // namespace jubelle::persistence
