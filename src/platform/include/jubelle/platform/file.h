// jubelle_platform: file interface, atomic replace and durable flushes
// (SPEC-010-R-43, R-117; SPEC-020-R-133; SPEC-002-R-06, R-63).
// Context: IO or W (bulk lane / journal lane). Calling from E is a contract
// violation in Debug and Test builds (SPEC-002-R-06) and returns
// IoErrc::contract_violation.
#pragma once

#include "jubelle/platform/io_result.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace jubelle::platform {

using Bytes = std::vector<std::byte>;

// How strong a flush was actually achieved (SPEC-010-R-117 "Both").
enum class FlushStrength : std::uint8_t {
    full,      // asked the device to empty its cache (macOS F_FULLFSYNC; Windows FlushFileBuffers; Linux fsync)
    fallback,  // the volume refused the strongest form; a weaker one was done
    none,      // nothing could be flushed: the volume does not support it
};

// Reads the whole file.
IoResult<Bytes> read_file(const std::filesystem::path& p);

// Creates or truncates `p`, writes `data`, and (if `flush`) flushes the file's
// data to the device before closing. Not atomic: use save_file_atomically for
// anything that replaces existing content.
IoResult<FlushStrength> write_file(const std::filesystem::path& p, std::span<const std::byte> data, bool flush);

// Flushes a folder's entries (R-117; SPEC-020-R-133).
// A failure other than "not supported" is an error; "not supported" returns
// FlushStrength::none.
IoResult<FlushStrength> flush_directory(const std::filesystem::path& dir);

// Flushes an existing file's content (opens it, flushes, closes).
IoResult<FlushStrength> flush_file(const std::filesystem::path& file);

// Name of the backup file for target `p` (R-43): ".~<8 hex digits>.<ext>.old"
// in the same folder. `random` is supplied by the caller (OS randomness is allowed
// for such identifiers, SPEC-002-R-121). A target without an extension gets
// ".~<hex>.old". Temporary names use ".tmp" the same way.
std::filesystem::path backup_name_for(const std::filesystem::path& p, std::uint32_t random);
std::filesystem::path temp_name_for(const std::filesystem::path& p, std::uint32_t random);

// Replaces `target` by `source` atomically, then makes the replace durable
// (R-43, R-117): `target` holds either the old or the new content afterwards,
// whatever the outcome. On success the folder (and, on Windows, the replaced
// file) have been flushed. `backup` is used on Windows (ReplaceFileW) and
// deleted by this call only when `delete_backup` is true; otherwise the caller
// deletes it after its own step 11. On POSIX no backup file is made.
struct ReplaceOptions {
    std::filesystem::path backup;   // same folder as target; see backup_name_for
    bool delete_backup = false;
};
IoResult<FlushStrength> replace_file_durable(const std::filesystem::path& source,
                                             const std::filesystem::path& target,
                                             const ReplaceOptions& options);

// Deletes a file (used for .old and .tmp leftovers); a missing file is success.
IoStatus remove_file(const std::filesystem::path& p);

// SPEC-010-R-41 file steps 6..10. Create exclusively and compare bytes.
// An occupied temporary name returns already_exists. Retry with a fresh
// nonce. Container/model checks and journal notifications are separate.
// writes `data` to a temporary file beside `target`, flushes it, replaces
// `target` durably. On any failure `target` is untouched or holds the new content,
// and the temporary file is removed when possible.
IoResult<FlushStrength> save_file_atomically(const std::filesystem::path& target,
                                             std::span<const std::byte> data,
                                             std::uint32_t random);

// SPEC-010-R-64, R-117. Publish verified bytes at a new name only.
// A late flush error can leave a complete file at target. Never delete
// target on failure. Report the weakest flush on success.
IoResult<FlushStrength> create_verified_file(const std::filesystem::path& target,
                                              std::span<const std::byte> data, std::uint32_t nonce);

// ---- test support -----------------------------------------------------------
// Points in the write path where a test may stop the process (crash simulation)
// or inject a failure (SPEC-010-R-43 fault injection).
enum class FaultPoint : std::uint8_t {
    temp_created,        // temporary file exists, empty
    temp_half_written,   // first half of the data written, not flushed
    temp_written,        // all data written, not flushed
    temp_flushed,        // data flushed
    before_replace,      // just before the replace call
    after_replace,       // replace done, not yet flushed
    after_file_flush,    // replaced file flushed (Windows; POSIX: no-op point)
    after_dir_flush,     // folder flushed: durable
};
// A hook runs at each point; it may terminate the process. It returns an error
// to make the step fail as if the OS call failed. Pass nullptr to remove it.
using FaultHook = IoStatus (*)(FaultPoint);
void set_fault_hook(FaultHook hook) noexcept;

// Count of contract violations seen (file call from E), for tests.
std::uint64_t contract_violation_count() noexcept;

} // namespace jubelle::platform
