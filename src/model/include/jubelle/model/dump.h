// jubelle_model: the canonical, deterministic text dump of a score
// (SPEC-001-R-208), independent of the file format, for tests and
// diagnostics. Two scores are canonically equal exactly when their dumps are
// equal (with the same choices about the allocator and save stamps).
//
// The dump contains user text (titles, names); it is for tests and developer
// diagnostics only and must never be logged in distributed builds
// (SPEC-002-R-102).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"

#include <string>

namespace jubelle::model {

[[nodiscard]] core::Result<std::string>
canonical_dump(const Score& score, CompareAllocator allocator = CompareAllocator::yes,
               CompareSaveStamps stamps = CompareSaveStamps::yes) noexcept;

} // namespace jubelle::model
