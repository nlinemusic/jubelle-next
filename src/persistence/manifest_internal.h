// Shared manifest encoding validation; internal to jubelle_persistence.
#pragma once

#include "jubelle/persistence/native_manifest.h"

namespace jubelle::persistence::detail {

bool valid_backup_identity(std::string_view id) noexcept;
bool valid_writer_stamp(std::string_view stamp) noexcept;
bool ascii_name_less(std::string_view a, std::string_view b) noexcept;
bool valid_utf8(std::string_view text) noexcept;
ManifestResult<void> validate_manifest_metadata(const NativeManifest& manifest);

} // namespace jubelle::persistence::detail
