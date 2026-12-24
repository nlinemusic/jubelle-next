// Shared manifest encoding validation; internal to jubelle_persistence.
#pragma once

#include "jubelle/persistence/native_manifest.h"

namespace jubelle::persistence::detail {

bool valid_utf8(std::string_view text) noexcept;
ManifestResult<void> validate_manifest_metadata(const NativeManifest& manifest);

} // namespace jubelle::persistence::detail
