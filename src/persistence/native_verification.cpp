// SPEC-010-R-08, R-13, R-14, R-37, R-58, R-59.
#include "jubelle/persistence/native_archive.h"

#include <algorithm>
#include <new>
#include <stdexcept>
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

// Capture only after both container and manifest checks succeed.
core::Result<void, NativeVerificationError>
check_entry(const NativeZipReader& reader, std::size_t index, const PartRecord& part,
            std::size_t budget, std::optional<std::string>* capture) {
    const auto check = [&](std::string_view data) -> core::Result<void, NativeVerificationError> {
        auto result = verify_part_bytes(part, std::as_bytes(std::span(data)));
        if (!result) return Failure(result.error());
        return {};
    };
    if (reader.index().entries[index].local.method == 0) {
        auto data = reader.stored(index);
        if (!data) return Failure(data.error());
        auto status = check(data.value());
        if (status && capture) capture->emplace(data.value());
        return status;
    }
    auto data = reader.inflated(index, budget);
    if (!data) return Failure(data.error());
    auto status = check(data.value());
    if (status && capture) capture->emplace(std::move(data.value()));
    return status;
}

core::Result<ArchiveVerification, NativeVerificationError> inspect_archive(
    std::string_view bytes, FormatVersion supported,
    std::span<const std::string_view> known_features, ArchiveVerifyLimits limits,
    std::vector<std::optional<std::string>>* payloads) try {
    auto opened = NativeZipReader::open(bytes);
    if (!opened) return Failure(opened.error());
    const auto& reader = opened.value();
    const auto& entries = reader.index().entries;
    // One contiguous index rather than a separate tree node per ZIP entry.
    std::vector<std::size_t> by_name;
    by_name.reserve(entries.size());
    std::size_t mime_index = entries.size();
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& header = entries[i].local;
        if (header.size > limits.part_bytes || header.size > limits.total_bytes)
            return Failure(ArchiveError::limit_exceeded);
        limits.total_bytes -= header.size;
        if (header.name == "mimetype") mime_index = i;
        else if (i != reader.index().manifest_index) by_name.push_back(i);
    }
    // Preflight established exact mimetype bytes and a unique name.
    auto mime = reader.stored(mime_index);
    if (!mime) return Failure(mime.error());
    auto parsed = read_manifest(reader, limits.manifest);
    if (!parsed) return Failure(parsed.error());
    const auto compatibility =
        classify_manifest_compatibility(parsed.value(), supported, known_features);
    if (compatibility.access == ManifestAccess::refuse)
        return Failure(ManifestError::incompatible_manifest);
    if (auto status = validate_manifest(parsed.value()); !status)
        return Failure(status.error());

    std::sort(by_name.begin(), by_name.end(), [&](auto a, auto b) {
        return entries[a].local.name < entries[b].local.name;
    });
    std::vector<bool> listed;
    if (limits.include_foreign_names) listed.resize(entries.size());
    ArchiveVerification report{std::move(parsed.value()), compatibility, {}};
    if (payloads) {
        if (report.manifest.role == NativeRole::fragment) return Failure(ManifestError::invalid_role);
        payloads->resize(report.manifest.parts.size());
    }
    for (std::size_t i = 0; i < report.manifest.parts.size(); ++i) {
        const auto& part = report.manifest.parts[i];
        const auto found = std::lower_bound(by_name.begin(), by_name.end(), part.name,
            [&](std::size_t entry, std::string_view name) { return entries[entry].local.name < name; });
        if (found == by_name.end() || entries[*found].local.name != part.name) {
            report.damage.push_back({i, ManifestError::missing_listed_part});
            continue;
        }
        if (limits.include_foreign_names) listed[*found] = true;
        auto status = check_entry(reader, *found, part, limits.part_bytes,
                                  payloads ? &(*payloads)[i] : nullptr);
        if (!status) {
            // R-08 output overrun cannot be downgraded to recoverable damage.
            const auto* error = std::get_if<ArchiveError>(&status.error());
            if (error && *error != ArchiveError::crc_mismatch) return Failure(*error);
            report.damage.push_back({i, status.error()});
        }
    }
    if (limits.include_foreign_names) {
        for (auto i : by_name)
            if (!listed[i]) report.foreign_names.emplace_back(entries[i].local.name);
    }
    return report;
} catch (const std::length_error&) {
    return Failure(ArchiveError::limit_exceeded);
} catch (const std::bad_alloc&) {
    return Failure(ArchiveError::out_of_memory);
}

PartIntegrity classify_damage(const ArchiveVerification& report) noexcept {
    auto result = PartIntegrity::intact;
    for (const auto& issue : report.damage) {
        const auto& part = report.manifest.parts[issue.manifest_index];
        if (part.name == "score/score.json") return PartIntegrity::root_damage;
        if (part.required) result = PartIntegrity::required_damage;
        else if (result == PartIntegrity::intact) result = PartIntegrity::optional_damage;
    }
    return result;
}
} // namespace

core::Result<ArchiveVerification, NativeVerificationError> verify_native_archive(
    std::string_view bytes, FormatVersion supported,
    std::span<const std::string_view> known_features, ArchiveVerifyLimits limits) {
    return inspect_archive(bytes, supported, known_features, limits, nullptr);
}

core::Result<NativePayloads, NativeVerificationError> load_native_payloads(
    std::string_view bytes, FormatVersion supported,
    std::span<const std::string_view> known_features, ArchiveVerifyLimits limits) {
    std::vector<std::optional<std::string>> parts;
    auto report = inspect_archive(bytes, supported, known_features, limits, &parts);
    if (!report) return Failure(report.error());
    const auto integrity = classify_damage(*report);
    return NativePayloads{std::move(*report), integrity, std::move(parts)};
}

} // namespace jubelle::persistence
