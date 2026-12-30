// SPEC-010-R-63, R-64, R-66, R-68. Planning only, no filesystem access.
#pragma once

#include "jubelle/persistence/native_manifest.h"

#include <chrono>
#include <optional>

namespace jubelle::persistence {

struct BackupRecord {
    std::string_view document_id;
    std::string_view saved_at; // UTC writer stamp inside the file
    Sha256 digest;
    std::chrono::local_days local_day; // writer instant in the user's zone
    bool matches_backup_name = false;
    bool verified = false; // complete, intact backup
    bool pinned = true; // unknown pin status is protected
};

struct BackupPolicy {
    unsigned recent = 10;
    unsigned days = 14;
    bool keep_all = false;
};

struct BackupPlan {
    bool copy_previous = false; // before replacing the main file
    std::vector<std::size_t> rotate; // snapshot indices, oldest first
};

enum class BackupError { invalid_document, invalid_policy, out_of_memory };

// Supply one row per directory entry and a complete recovery reference set.
// If recovery information is unavailable, use keep_all. The caller must
// recompute after copying and only rotate after a successful save, with
// identity, pin and recovery checks repeated before removing any file.
core::Result<BackupPlan, BackupError> plan_backups(
    std::string_view document_id, std::span<const BackupRecord> records,
    std::chrono::local_days today, std::span<const Sha256> recovery,
    std::optional<Sha256> previous, BackupPolicy policy = {});

} // namespace jubelle::persistence
