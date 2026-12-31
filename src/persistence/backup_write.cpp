// SPEC-010-R-63..65, R-117. Preserve the entire previous archive, including
// metadata outside the content digest, without re-encoding any parts.
#include "jubelle/persistence/backup_write.h"

#include <new>

namespace jubelle::persistence {

core::Result<platform::FlushStrength, BackupWriteError> write_score_backup(
    const std::filesystem::path& destination, std::string_view previous,
    std::string_view document_id, const Sha256& expected_digest, std::uint32_t nonce,
    std::span<const std::string_view> known_features) try {
    using Failure = core::Unexpected<BackupWriteError>;
    auto report = verify_native_archive(previous, {}, known_features);
    if (!report) return Failure(report.error());
    if (!report->damage.empty()) return Failure(BackupMismatch::damaged);
    if (report->manifest.role != NativeRole::score) return Failure(BackupMismatch::wrong_role);
    if (report->manifest.document_id != document_id) return Failure(BackupMismatch::wrong_document);
    if (report->manifest.content_digest != expected_digest) return Failure(BackupMismatch::wrong_version);

    auto result = platform::create_verified_file(destination, std::as_bytes(std::span(previous)), nonce);
    if (!result) return Failure(result.error());
    return result.value();
} catch (const std::bad_alloc&) {
    return core::Unexpected<BackupWriteError>(NativeVerificationError{ArchiveError::out_of_memory});
}
} // namespace jubelle::persistence
