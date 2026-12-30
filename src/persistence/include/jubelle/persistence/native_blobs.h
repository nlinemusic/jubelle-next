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
    std::map<Sha256, NativeBlob> parts_;
    std::uint64_t remaining_;
    std::size_t limit_;
};

} // namespace jubelle::persistence
