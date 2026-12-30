// SPEC-010-R-08, R-13, R-14, R-37, R-58, R-59.
#include "jubelle/persistence/native_archive.h"

#include <map>
#include <new>
#include <utility>

namespace jubelle::persistence {
namespace {
using Failure = core::Unexpected<NativeVerificationError>;

core::Result<NativeManifest, NativeVerificationError>
read_manifest(const NativeZipReader& reader, ManifestReadLimits limits) {
    auto json = reader.inflated(reader.index().manifest_index, limits.input_bytes);
    if (!json) return Failure(json.error());
    auto parsed = parse_manifest(json.value(), limits);
    if (!parsed) return Failure(parsed.error());
    return std::move(parsed.value());
}

// The uncompressed buffer lives for this check only.
core::Result<void, NativeVerificationError>
check_entry(const NativeZipReader& reader, std::size_t index, const PartRecord& part,
            std::size_t budget) {
    const auto check = [&](std::string_view data) -> core::Result<void, NativeVerificationError> {
        auto result = verify_part_bytes(part, std::as_bytes(std::span(data)));
        if (!result) return Failure(result.error());
        return {};
    };
    if (reader.index().entries[index].local.method == 0) {
        auto data = reader.stored(index);
        if (!data) return Failure(data.error());
        return check(data.value());
    }
    auto data = reader.inflated(index, budget);
    if (!data) return Failure(data.error());
    return check(data.value());
}
} // namespace

core::Result<ArchiveVerification, NativeVerificationError> verify_native_archive(
    std::string_view bytes, FormatVersion supported,
    std::span<const std::string_view> known_features, ArchiveVerifyLimits limits) try {
    auto opened = NativeZipReader::open(bytes);
    if (!opened) return Failure(opened.error());
    const auto& reader = opened.value();
    const auto& entries = reader.index().entries;
    std::map<std::string_view, std::size_t> by_name;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& header = entries[i].local;
        if (header.size > limits.part_bytes || header.size > limits.total_bytes)
            return Failure(ArchiveError::limit_exceeded);
        limits.total_bytes -= header.size;
        by_name.emplace(header.name, i);
    }
    // Preflight established exact mimetype bytes and a unique name.
    auto mime = reader.stored(by_name.at("mimetype"));
    if (!mime) return Failure(mime.error());
    auto parsed = read_manifest(reader, limits.manifest);
    if (!parsed) return Failure(parsed.error());
    const auto compatibility =
        classify_manifest_compatibility(parsed.value(), supported, known_features);
    if (compatibility.access == ManifestAccess::refuse)
        return Failure(ManifestError::incompatible_manifest);
    if (auto status = validate_manifest(parsed.value()); !status)
        return Failure(status.error());

    ArchiveVerification report{std::move(parsed.value()), compatibility, {}};
    for (std::size_t i = 0; i < report.manifest.parts.size(); ++i) {
        const auto& part = report.manifest.parts[i];
        const auto found = by_name.find(part.name);
        if (found == by_name.end()) {
            report.damage.push_back({i, ManifestError::missing_listed_part});
            continue;
        }
        auto status = check_entry(reader, found->second, part, limits.part_bytes);
        if (!status) {
            // R-08 output overrun cannot be downgraded to recoverable damage.
            const auto* error = std::get_if<ArchiveError>(&status.error());
            if (error && *error != ArchiveError::crc_mismatch) return Failure(*error);
            report.damage.push_back({i, status.error()});
        }
    }
    return report;
} catch (const std::bad_alloc&) {
    return Failure(ArchiveError::out_of_memory);
}

} // namespace jubelle::persistence
