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
IoResult<FlushStrength> write_temp_with_faults(const std::filesystem::path& temp, std::span<const std::byte> data);
} // namespace jubelle::platform::detail
