// jubelle_editing: the selection values stored with history steps
// (SPEC-020-R-04 item 4, SPEC-021-R-013).
//
// [confirm] SPEC-020-R-04 item 4 asks for SPEC-023-R-129's canonical serial
// form. SPEC-023 is not part of this task; the step keeps the selection as a
// typed value holding only IDs, positions and staff lists (no score text,
// SPEC-023-R-131), which the SPEC-023 task can serialise and compact
// (SPEC-023-R-130) without changing the history.
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/rational.h"
#include "jubelle/model/score.h"

#include <vector>

namespace jubelle::editing {

using core::Id;

struct RangeEnd {
    Id bar;
    core::Rational offset;
    friend bool operator==(const RangeEnd&, const RangeEnd&) = default;
};

enum class SelectionKind : std::uint8_t { none, single, list, range };

struct Selection {
    SelectionKind kind = SelectionKind::none;
    std::vector<Id> ids;   // single (one) and list
    Id flow;               // range
    RangeEnd start, end;   // range
    std::vector<Id> staves; // range
    friend bool operator==(const Selection&, const Selection&) = default;
};

// The stored selection as it can be restored in `score` (SPEC-021-R-013,
// "provided its IDs exist"; SPEC-021-INV-10): IDs that are not live are
// dropped; a list with none left, or a range whose flow, bars or staves are
// not all live, becomes none (SPEC-023-R-129: never blocks undo).
// [confirm] SPEC-021-R-013 does not say whether a partly missing list is
// dropped as a whole or filtered; it is filtered here.
Selection restorable(const Selection& selection, const model::Score& score);

} // namespace jubelle::editing
