// SPEC-010-R-63, R-67. Backup paths, names and advisory storage accounting.
#pragma once

#include "jubelle/core/result.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>

namespace jubelle::persistence {

enum class BackupOrganizationError {
    invalid_path, invalid_document, invalid_name, invalid_timestamp,
    unsupported_name, collision_exhausted, inaccessible_folder, out_of_memory,
    path_too_long
};

template<class T>
using BackupOrganizationResult = core::Result<T, BackupOrganizationError>;

struct BackupLocation {
    std::filesystem::path directory;
    std::string folder_name; // UTF-8 name of the folder containing the main score
    std::string extension;   // including the dot
    bool within_project = false;
};

// The caller has already classified the main score from library metadata.
// Paths are absolute and resolved by the platform's known-folder service.
// app_data_backups is the application's backup area, not the user's score folder.
// Its parent (application-data base) must already exist before creation.
// This operation does not create any directories.
BackupOrganizationResult<BackupLocation> locate_score_backups(
    const std::filesystem::path& score, bool project_main_score,
    const std::filesystem::path& app_data_backups, std::string_view document_id);

// Call on the I/O worker only when a backup is needed (R-84).
// Refuses a symlink or non-directory in place of the backup directory or its
// immediate parent. Creates only the backup area and UUID for external scores;
// never recreates vanished project/application-data ancestors.
BackupOrganizationResult<void> ensure_backup_directory(const BackupLocation& location);

// R-107/R-110 cross-platform name policy boundary. The application supplies
// its shared Unicode service when available: fit_derived normalizes, sanitizes
// and fits text at grapheme boundaries by UTF-16 units and NFD UTF-8 bytes;
// name_key returns NFC + Unicode default case folding. nfd_size measures
// the returned NFC prefix after canonical decomposition; required for
// a non-ASCII prefix so the composed name is independently bounded.
// Candidate-policy errors fail closed. Unrelated existing names that the
// policy cannot represent are skipped, with native candidate checks.
// The built-in ASCII policy is provisional: valid non-ASCII folder names
// use a safe digest-derived ASCII label [confirm] until the shared service
// can preserve their spelling. Its name_key still refuses non-ASCII.
using BackupFitName = BackupOrganizationResult<std::string> (*)(
    std::string_view, std::size_t max_utf16, std::size_t max_nfd_bytes);
using BackupNameKey = BackupOrganizationResult<std::string> (*)(std::string_view);
using BackupNfdSize = BackupOrganizationResult<std::size_t> (*)(std::string_view);
struct BackupNameRules {
    BackupFitName fit_derived;
    BackupNameKey name_key;
    BackupNfdSize nfd_size = nullptr; // optional for ASCII-only callers
};
BackupNameRules ascii_backup_name_rules() noexcept;

struct BackupNameRequest {
    // Local wall-clock seconds at backup creation; obtain this from the
    // platform time-zone service. Never use this name to order backups.
    std::chrono::local_seconds local_time;
    std::optional<std::string_view> pinned_reason;
    std::uint32_t first_number = 1; // advance after writer reports already_exists
};

struct BackupDestination {
    std::filesystem::path path;
    std::uint32_t number;
};

// No I/O. Format is folder YYYY-MM-DD HH-MM-SS (2) (reason).ext,
// omitting (2) for number 1 and omitting (reason) for unpinned backups.
BackupOrganizationResult<std::string> make_backup_filename(
    const BackupLocation& location, const BackupNameRequest& request,
    std::uint32_t number, BackupNameRules rules = ascii_backup_name_rules());

// I/O worker only. Inspect representable entry names and the native
// candidate, never overwrite. Unknown names are not touched. This is a
// snapshot, not a reservation: the existing exclusive backup writer must
// still retry a publish collision with a fresh nonce and next number.
// Windows long destinations are returned in extended-length path form.
BackupOrganizationResult<BackupDestination> choose_backup_destination(
    const BackupLocation& location, const BackupNameRequest& request,
    BackupNameRules rules = ascii_backup_name_rules());

// R-67: decimal GB [confirm], configurable by the caller.
inline constexpr std::uintmax_t default_backup_warning_bytes = 1'000'000'000;
struct BackupStorageNotice {
    std::uintmax_t size_bytes;
    std::uintmax_t threshold_bytes;
    // UI action: offer to reduce retention for THIS project, not globally.
    enum class Action { reduce_project_retention };
    Action action = Action::reduce_project_retention;
};

// Metadata only, recursive regular-file size (including unknown files).
// Does not follow symlinks, alter retention, or delete anything. A missing
// backup leaf counts as zero only if its parent is available; inaccessible/
// incomplete scans return an error.
BackupOrganizationResult<std::uintmax_t> measure_backup_storage(
    const std::filesystem::path& directory);

// One instance per application session, called on a serialized context.
// The project ID is the stable canonical project UUID, not the path or title.
// Once above threshold, warn only once in that session, even after rename.
class BackupStorageWarnings {
public:
    explicit BackupStorageWarnings(
        std::uintmax_t threshold_bytes = default_backup_warning_bytes) noexcept
        : threshold_bytes_(threshold_bytes) {}

    BackupOrganizationResult<std::optional<BackupStorageNotice>> observe(
        std::string_view project_id, std::uintmax_t size_bytes);
    // Pass a measurement directly to preserve errors and warning eligibility.
    BackupOrganizationResult<std::optional<BackupStorageNotice>> observe(
        std::string_view project_id, const BackupOrganizationResult<std::uintmax_t>& measurement);

private:
    std::uintmax_t threshold_bytes_;
    std::unordered_set<std::string> warned_;
};

} // namespace jubelle::persistence
