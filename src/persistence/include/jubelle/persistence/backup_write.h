#pragma once

#include "jubelle/persistence/native_archive.h"
#include "jubelle/platform/file.h"

namespace jubelle::persistence {

enum class BackupMismatch { damaged, wrong_document, wrong_version, wrong_role };
using BackupWriteError = std::variant<NativeVerificationError, BackupMismatch, platform::IoError>;

// R-64. Call on the IO worker when plan_backups requests a copy, with
// immutable bytes of the previous main file and the identity from planning.
// Caller selects the R-63 folder and local-time name. On already_exists,
// retry with a fresh nonce and unused numbered name. Other errors must be
// logged and reported once per session without blocking the main save.
// A late flush failure can leave a complete backup. Never remove it here.
core::Result<platform::FlushStrength, BackupWriteError> write_score_backup(
    const std::filesystem::path& destination, std::string_view previous,
    std::string_view document_id, const Sha256& expected_digest, std::uint32_t nonce,
    std::span<const std::string_view> known_features = {});

} // namespace jubelle::persistence
