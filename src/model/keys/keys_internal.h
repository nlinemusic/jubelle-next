// jubelle_model (T-M01-06e): internal declarations of the key signature
// unit (src/model/keys), used by the structure unit's checker. Internal
// header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/events.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <map>
#include <vector>

namespace jubelle::model::detail {

// The invariant checks of global and local key changes (SPEC-001-INV-009,
// INV-013, R-109, R-110, R-111), given the bar maps and the content index of
// the structure checker.
core::Result<void> check_keys(const Score& s, const std::map<Id, BarMap>& maps,
                              const ContentIndex& index, std::vector<Violation>& out);

// SPEC-001-INV-011 (key part): the first bar of every flow has a global key.
core::Result<void> check_key_presence(const Score& s, std::vector<Violation>& out);

} // namespace jubelle::model::detail
