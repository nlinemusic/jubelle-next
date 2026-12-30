// Private to jubelle_platform.
#pragma once
#include "jubelle/platform/file.h"

namespace jubelle::platform::detail {
IoStatus fault(FaultPoint p);
bool on_forbidden_context() noexcept;
// SPEC-010-R-45, R-109, section 5.15: a name (path component) longer than the
// file system allows is path_too_long, found before any OS call: 255 UTF-16
// code units on Windows (NTFS), 255 UTF-8 bytes on macOS (and Linux).
IoStatus check_name_lengths(const std::filesystem::path& p);
// Creates `temp`, writes data in two halves with fault points, flushes it
// (fault points temp_created, temp_half_written, temp_written, temp_flushed).
// When supplied, exclusive_created starts false and becomes true only
// after an exclusive open. The caller owns cleanup only in that case.
IoResult<FlushStrength> write_temp_with_faults(const std::filesystem::path& temp, std::span<const std::byte> data,
                                               bool* exclusive_created = nullptr);
IoStatus publish_new(const std::filesystem::path& temp, const std::filesystem::path& target);
} // namespace jubelle::platform::detail
