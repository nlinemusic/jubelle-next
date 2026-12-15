// Private to jubelle_platform.
#pragma once
#include "jubelle/platform/file.h"

namespace jubelle::platform::detail {
IoStatus fault(FaultPoint p);
bool on_forbidden_context() noexcept;
// Creates `temp`, writes data in two halves with fault points, flushes it
// (fault points temp_created, temp_half_written, temp_written, temp_flushed).
IoResult<FlushStrength> write_temp_with_faults(const std::filesystem::path& temp, std::span<const std::byte> data);
} // namespace jubelle::platform::detail
