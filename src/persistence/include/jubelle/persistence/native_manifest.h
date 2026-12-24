// Native format metadata foundation (SPEC-010-R-12, R-14, R-58).
// No ZIP reader/writer or model JSON reader.
#pragma once

#include "jubelle/core/result.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jubelle::persistence {

inline constexpr std::string_view native_mime_type = "application/vnd.jubelle.score+zip";
inline constexpr std::string_view manifest_name = "META/manifest.json";
inline constexpr std::string_view thumbnail_name = "META/thumbnail.png";

// The native limits in R-08 are provisional. These checks cover listed
// content only; the eventual ZIP reader must enforce them before inflation,
// over ALL entries (including foreign entries and the manifest itself).
inline constexpr std::uint64_t max_part_bytes = std::uint64_t{1} << 30;
inline constexpr std::uint64_t max_content_bytes = std::uint64_t{4} << 30;
inline constexpr std::size_t max_listed_parts = 200000 - 2; // mimetype + manifest

using Sha256 = std::array<std::byte, 32>;

// FIPS 180-4, uncompressed bytes. Unlike core's stable hash, this is an
// integrity digest. Input length must be less than 2^61 bytes.
Sha256 sha256(std::span<const std::byte> bytes) noexcept;
std::string sha256_hex(const Sha256& digest);

struct FormatVersion {
    std::uint32_t major = 1;
    std::uint32_t minor = 0;
};

enum class NativeRole { score, template_score, checkpoint, fragment };

struct Feature {
    std::string name;
    FormatVersion since;
};
struct Features {
    std::vector<Feature> compatible;
    std::vector<Feature> incompatible;
    std::vector<Feature> read_only;
    std::vector<Feature> unverified;
};

struct WriterStamp {
    // "app" is a fixed format value, not system-specific metadata.
    std::string app_version;
    FormatVersion format_version;
    std::string saved_at; // RFC 3339 UTC (Z)
};

struct PartRecord {
    std::string name;
    // Strings, not closed enums: R-38 permits unknown kinds/encodings to
    // be preserved. The caller must classify feature compatibility.
    std::string kind;
    std::string encoding;
    bool required = false;
    std::uint64_t size = 0;
    Sha256 digest{};
};

struct NativeManifest {
    FormatVersion format_version;
    NativeRole role = NativeRole::score;
    std::string document_id; // canonical lower-case UUID
    Features features;
    WriterStamp writer;
    Sha256 content_digest{};
    std::vector<PartRecord> parts;
};

// Local statuses, not the future persistence error registry/UI messages.
enum class ManifestError {
    invalid_role,
    invalid_version,
    invalid_document_id,
    invalid_writer_stamp,
    invalid_feature,
    invalid_part_name,
    duplicate_part_name,
    invalid_part_metadata,
    missing_required_part,
    part_limit_exceeded,
    size_mismatch,
    part_digest_mismatch,
    content_digest_mismatch,
    out_of_memory,
    invalid_json,
    duplicate_member,
    unknown_member,
    missing_member,
    invalid_integer,
    invalid_format,
    invalid_digest,
    manifest_limit_exceeded,
    incompatible_manifest,
    missing_listed_part
};

template <class T>
using ManifestResult = core::Result<T, ManifestError>;

// Writer-side name subset: ASCII, relative, safe segments as in R-08/R-108.
// No Unicode NFC/case-folding is needed for ASCII; a general ZIP reader must
// still implement the full reader profile and name-key checks.
bool is_native_part_name(std::string_view name) noexcept;

// Derive a manifest record from exact uncompressed bytes.
ManifestResult<PartRecord> make_part_record(std::string name, std::string kind,
                                           std::string encoding, bool required,
                                           std::span<const std::byte> bytes);

// Checks size and SHA-256 of a listed part against its uncompressed bytes.
// A reader must also check archive structure, CRC, presence and other rules.
ManifestResult<void> verify_part_bytes(const PartRecord& part,
                                       std::span<const std::byte> bytes) noexcept;

// R-14: validates listed metadata; hashes name<TAB>digest<LF> in byte-name
// order excluding the thumbnail. Order of input records has no effect.
ManifestResult<Sha256> compute_content_digest(std::span<const PartRecord> parts);

// Checks the typed manifest metadata and its content digest, not the model,
// version compatibility, unknown-data roundtrip, or archive validity.
ManifestResult<void> validate_manifest(const NativeManifest& manifest);

// Canonical JSON for this typed manifest only: sorted object keys, valid
// UTF-8, canonical escapes, no whitespace except one trailing newline.
// Sorts parts and feature lists by name (no normative order for these
// lists); never mutates the supplied manifest. Does not parse untrusted JSON.
ManifestResult<std::string> serialize_manifest(const NativeManifest& manifest);

// Reader limits cannot override R-08's native part byte/count limits.
// [confirm] SPEC-010-R-08/R-12: manifest-specific decoded field and total
// feature-record limits are not specified. Defaults are conservative (the
// ZIP name-length ceiling, and native entry count respectively); callers
// may tighten them. Re-evaluate with the format-1/RD-3 benchmark gate.
inline constexpr std::size_t max_manifest_field_bytes = 65535;
inline constexpr std::size_t max_manifest_feature_records = 200000;

struct ManifestReadLimits {
    std::size_t input_bytes = static_cast<std::size_t>(max_part_bytes);
    std::size_t field_bytes = max_manifest_field_bytes;
    std::size_t feature_records = max_manifest_feature_records;
    std::size_t part_records = max_listed_parts;
};

// Read ONE manifest JSON value from already acquired, uncompressed bytes.
// Accepts JSON member order/whitespace/escape variants, both integer forms
// of R-18, decoded Unicode scalar strings; rejects duplicates and missing
// required members, malformed JSON, invalid UTF-8, invalid typed metadata
// and limit violations. Fixed schema nesting; no generic JSON DOM.
// [confirm] R-32/R-38: unknown manifest members have no defined preservation
// slot; refuse them rather than silently lose data on a subsequent save.
// Unknown listed part kinds and feature names remain typed as strings.
// Does not verify digest equality or any part bytes; the caller first checks
// compatibility (R-37), then validate_manifest and verify_part_bytes (R-58).
ManifestResult<NativeManifest> parse_manifest(std::string_view json,
                                              ManifestReadLimits limits = {});

enum class ManifestAccess { read_write, read_write_with_notice, read_only, refuse };
struct ManifestCompatibility {
    ManifestAccess access;
    bool needs_migration;
};

// R-32, R-36, R-37: pure decision over successfully parsed metadata. The
// caller provides its supported version and feature names (not file input).
// R-39's unverified list remains available for later full-model validation.
ManifestCompatibility classify_manifest_compatibility(
    const NativeManifest& manifest, FormatVersion supported = {},
    std::span<const std::string_view> known_features = {}) noexcept;

struct NativePartView {
    std::string_view name;
    std::span<const std::byte> bytes;
};

struct PartDamage {
    std::size_t manifest_index; // index into NativeManifest::parts, not archive order
    ManifestError reason;
};

struct PartVerification {
    ManifestCompatibility compatibility;
    std::vector<PartDamage> damage;
};

// SPEC-010-R-58: supply a parsed manifest and uncompressed payloads (omit
// mimetype and manifest). Archive checks including full Unicode name keys,
// CRC and aggregate limits remain the container reader's responsibility.
// This helper accepts the native ASCII subset only. R-13 foreign entries
// are ignored after structural checks. A successful result means the check
// completed: inspect ALL damage before decoding, including missing optional
// parts. The caller uses indexed names/required flags for R-59 recovery.
ManifestResult<PartVerification> verify_manifest_parts(
    const NativeManifest& manifest, std::span<const NativePartView> supplied,
    FormatVersion supported = {}, std::span<const std::string_view> known_features = {});

} // namespace jubelle::persistence
