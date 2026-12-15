// jubelle_model (T-M01-06c): the ReplaceItems primitive's application, called
// from apply_primitive (organisation/primitive.cpp). Internal header.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/primitive.h"

namespace jubelle::model::detail {

// Applies ReplaceItems (SPEC-001-R-168, R-169, R-209); see primitive.h.
core::Result<Score> apply_replace_items(const Score& score, const ReplaceItemsPrimitive& p);

} // namespace jubelle::model::detail
