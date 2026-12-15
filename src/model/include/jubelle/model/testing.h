// jubelle_model: test hooks. Not for product code: they build states that
// the primitives cannot produce, so that the validator's checks of derived
// data can be tested (SPEC-001-R-205).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"

namespace jubelle::model::testing {

// A copy of score whose derived reverse-reference index has one extra entry
// (target <- referrer) that the object table does not justify, so that
// SPEC-001-INV-004 fails.
[[nodiscard]] core::Result<Score> with_extra_referrer(const Score& score, Id target,
                                                      Id referrer) noexcept;

} // namespace jubelle::model::testing
