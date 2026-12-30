// SPEC-010-R-08..12. Binary data never enters the JSON encoder.
#include "jubelle/persistence/native_blobs.h"

#include "image_internal.h"

#include <algorithm>
#include <new>
#include <stdexcept>
#include <utility>

namespace jubelle::persistence {

NativeBlobs::NativeBlobs(std::uint64_t byte_budget, std::size_t part_budget)
    : remaining_(std::min(byte_budget, max_content_bytes)),
      limit_(std::min(part_budget, max_listed_parts)) {}

ManifestResult<std::string> NativeBlobs::add(std::span<const std::byte> bytes, bool required) {
    return collect(bytes, required, "binary");
}

NativeImages::NativeImages(std::uint64_t byte_budget, std::size_t part_budget)
    : images_(std::min(byte_budget, max_asset_bytes), part_budget) {}

ManifestResult<std::string> NativeImages::add(std::span<const std::byte> bytes, bool required) {
    if (bytes.size() > max_image_bytes) return core::Unexpected(ManifestError::part_limit_exceeded);
    const auto format = detail::image_format(bytes);
    if (format.empty()) return core::Unexpected(ManifestError::invalid_part_metadata);
    return images_.collect(bytes, required, format);
}

ManifestResult<std::string> NativeBlobs::collect(std::span<const std::byte> bytes, bool required,
                                                 std::string_view encoding) try {
    using Failure = core::Unexpected<ManifestError>;
    if (bytes.size() > max_part_bytes) return Failure(ManifestError::part_limit_exceeded);

    const auto digest = sha256(bytes);
    const auto existing = parts_.find(digest);
    const auto hex = sha256_hex(digest);
    // Allocate the return value before changing either metadata or budgets.
    auto reference = "sha256:" + hex;
    if (existing != parts_.end()) {
        auto& blob = existing->second;
        if (!std::ranges::equal(bytes, blob.bytes)) return Failure(ManifestError::part_digest_mismatch);
        blob.record.required = blob.record.required || required;
        return reference;
    }

    if (parts_.size() >= limit_ || bytes.size() > remaining_)
        return Failure(ManifestError::part_limit_exceeded);

    NativeBlob blob;
    if (encoding == "binary") {
        blob.record = {"blobs/" + hex + ".bin", "blob", "binary", required, bytes.size(), digest};
    } else {
        const auto suffix = encoding == "png" ? ".png" : ".jpg";
        blob.record = {"assets/" + hex + suffix, "asset", std::string(encoding), required, bytes.size(), digest};
    }
    if (!bytes.empty()) blob.bytes.assign(bytes.begin(), bytes.end());
    parts_.emplace(digest, std::move(blob));
    remaining_ -= bytes.size();
    return reference;
} catch (const std::bad_alloc&) {
    return core::Unexpected(ManifestError::out_of_memory);
} catch (const std::length_error&) {
    return core::Unexpected(ManifestError::part_limit_exceeded);
}

} // namespace jubelle::persistence
