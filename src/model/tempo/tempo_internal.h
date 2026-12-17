// jubelle_model (T-M01-06e): internal declarations of the tempo and swing
// unit (src/model/tempo), used by the structure unit's checker. Internal
// header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/events.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <map>
#include <vector>

namespace jubelle::model::detail {

// A notated value of a tempo mark or an equation: a base value from the
// maxima to the 1024th note with 0 to 4 dots.
bool tempo_note_value_ok(NoteValue v) noexcept;

// The invariant checks of tempo marks, gradual tempo changes, recorded
// tempo, swing assignments and swing markings (SPEC-001-INV-009, INV-013,
// INV-039 to INV-041, R-097, R-101, R-104, R-105), given the bar maps and
// the content index of the structure checker.
core::Result<void> check_tempo(const Score& s, const std::map<Id, BarMap>& maps,
                               const ContentIndex& index, std::vector<Violation>& out);

// SPEC-001-INV-038: every flow has a tempo mark at its start.
core::Result<void> check_tempo_presence(const Score& s, std::vector<Violation>& out);

} // namespace jubelle::model::detail
