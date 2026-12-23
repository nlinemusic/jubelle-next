// jubelle_editing: exact compaction of primitive lists (SPEC-020-R-24,
// SPEC-021-R-202) and the single allocation of SPEC-021-R-200.
#pragma once

#include "jubelle/model/primitive.h"

#include <vector>

namespace jubelle::editing {

// Applies only rules that leave the resulting document exactly the same
// (SPEC-020-R-24, SPEC-020-R-08):
// - Set(id, p, a, b) directly followed by Set(id, p, b, c) becomes
//   Set(id, p, a, c);
// - a Set whose old and new values are equal is dropped (it changes
//   nothing). [confirm] SPEC-020-R-24 lists two rules; this third one is
//   needed for SPEC-020-R-25 ("typing and deleting back to the original").
// - Create(parent, slot, i, S) directly followed by the Delete of that same
//   subtree at that same place cancels out. [confirm] SPEC-020-R-24 says "a
//   Create followed by Delete of the same subtree inside the step"; only the
//   directly adjacent case is provably exact without knowing what the
//   primitives in between read, so only that case is compacted.
// AllocateIds primitives are kept (the counter is never rolled back).
std::vector<model::Primitive> compact(std::vector<model::Primitive> primitives);

// True if the list changes the document (anything other than AllocateIds).
bool changes_document(const std::vector<model::Primitive>& primitives) noexcept;

// SPEC-021-R-200: every AllocateIds of the list folded into one at the
// start, with the summed count. Exact: only AllocateIds advances the
// counter, so consecutive allocations give the same IDs as one.
std::vector<model::Primitive> single_allocation(std::vector<model::Primitive> primitives);

} // namespace jubelle::editing
