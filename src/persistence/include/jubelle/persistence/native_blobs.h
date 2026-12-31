// SPEC-010-R-08..12. Opaque values collected while encoding one snapshot.
#pragma once

#include "jubelle/persistence/native_manifest.h"

#include <map>

namespace jubelle::persistence {

struct NativeBlob {
    PartRecord record;
    std::vector<std::byte> bytes;
};

class NativeBlobs {
public:
    // Budgets are the share left for blobs after reserving other parts.
    explicit NativeBlobs(std::uint64_t byte_budget = max_content_bytes,
                         std::size_t part_budget = max_listed_parts);

    // Return the JSON blob member's value (without quotes). A duplicate
    // consumes no budget. Any required use makes the shared part required.
    ManifestResult<std::string> add(std::span<const std::byte> bytes, bool required);

    // Digest order equals filename order for the fixed blobs/<hex>.bin
    // pattern. Emit after assets and before extensions. References remain
    // stable across additions. Finish collecting before copying records.
    const std::map<Sha256, NativeBlob>& parts() const & noexcept { return parts_; }
    const std::map<Sha256, NativeBlob>& parts() const && = delete;

private:
    friend class NativeImages;
    ManifestResult<std::string> collect(std::span<const std::byte> bytes, bool required,
                                        std::string_view encoding);
    std::map<Sha256, NativeBlob> parts_;
    std::uint64_t remaining_;
    std::size_t limit_;
};

// [confirm] SPEC-010-R-103 uses MB. Use decimal units pending owner review.
inline constexpr std::uint64_t max_image_bytes = 25'000'000;
inline constexpr std::uint64_t max_asset_bytes = 250'000'000;

// One collection per snapshot. Supply previously validated PNG or JPEG
// bytes. The result is a digest reference. Emit parts before NativeBlobs.
class NativeImages {
public:
    explicit NativeImages(std::uint64_t byte_budget = max_asset_bytes,
                          std::size_t part_budget = max_listed_parts);
    ManifestResult<std::string> add(std::span<const std::byte> bytes, bool required);

    const auto& parts() const & noexcept { return images_.parts(); }
    const std::map<Sha256, NativeBlob>& parts() const && = delete;

private:
    NativeBlobs images_;
};

} // namespace jubelle::persistence
