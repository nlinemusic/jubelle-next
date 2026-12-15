// jubelle_model (T-M01-06c): the invariant checkers of the time and content
// objects, for the registration list (registry.cpp). Internal header.
#pragma once

#include "jubelle/model/validate.h"

#include <span>

namespace jubelle::model::detail {

// SPEC-001-R-012, R-018, R-045 and SPEC-001-INV-006 to INV-028 as they
// concern bars, meters, positions, cells, voices, events and notes.
std::span<const InvariantChecker> time_and_content_checkers() noexcept;

} // namespace jubelle::model::detail
