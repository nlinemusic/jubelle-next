// jubelle_model: deletion policies (SPEC-001 section 6.3) and copy semantics
// (section 6.4) for the organisation objects.
//
// These produce primitive sequences for a transaction: deleting an object
// together with the changes its referrers' on-delete policies require
// (SPEC-001-R-161: "applied in the same transaction ... as additional
// primitives, so undo restores everything"), and pasting a copied fragment
// with fresh IDs (SPEC-001-R-164, R-165, R-217).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"

#include <span>
#include <utility>
#include <vector>

namespace jubelle::model {

// The primitives that delete id and apply every on-delete policy of the
// references to it and to the objects it owns (ref_field_info):
// cascade -> Delete of the referrer; nullify -> Set removing the reference;
// forbid -> model.E-REFERENCED (nothing is planned). Applying the result to
// `score` with apply_all gives the document after the deletion.
[[nodiscard]] core::Result<std::vector<Primitive>> plan_delete(const Score& score, Id id) noexcept;

// A self-contained copy of one or more object subtrees (SPEC-001-R-164),
// keeping the source IDs, plus the values of the library objects (drum kits,
// tunings) that its `keep` references point to (SPEC-001-R-217).
struct Fragment {
    std::vector<Subtree> roots;
    std::vector<Subtree> library;
};

// Copies the subtrees rooted at `roots` (which must be live objects of one
// kind, none inside another). model.E-PRECONDITION otherwise.
[[nodiscard]] core::Result<Fragment> copy_fragment(const Score& score,
                                                   std::span<const Id> roots) noexcept;

// Where pasted roots go: inserted in order from `index` of the owner's slot.
struct PasteTarget {
    Id parent;
    Slot slot = Slot::score_players;
    std::size_t index = 0;
};

// Equivalent objects chosen by the paste command (SPEC-001-R-164 `rebind`):
// source ID -> destination ID.
using RebindMap = std::vector<std::pair<Id, Id>>;

struct PasteResult {
    Score score;                       // the document after the paste
    std::vector<Primitive> primitives; // what was applied, in order
    std::vector<Id> pasted_roots;      // the new IDs of the fragment's roots
};

// Pastes a fragment: every object gets a fresh ID (one AllocateIds), and
// references inside the fragment are remapped (SPEC-001-R-164). References
// leaving the fragment follow the field's copy policy:
// - keep (drum kit, tuning): kept if the ID resolves at the destination to a
//   live object of the declared kind whose value equals the carried value;
//   otherwise the carried library object is created at the destination by
//   value with new IDs, once per source object, and the reference rebound to
//   it (SPEC-001-R-165, R-217);
// - rebind: to rebind[source ID] if the map names a live destination object
//   of the declared kind (to paste within one document, the command maps
//   objects to themselves); otherwise dropped (the reference cleared or the
//   list entry removed; an instrument-change record whose player or
//   instrument is dropped is not pasted). [confirm] SPEC-001-R-164 leaves
//   "the equivalent object" to the paste command, and SPEC-001-R-217 forbids
//   deciding "same document" from IDs, so nothing is kept implicitly;
// - drop: cleared.
// No foreign ID is ever reused for a new object (SPEC-001-R-165).
[[nodiscard]] core::Result<PasteResult> paste_fragment(const Score& destination,
                                                       const Fragment& fragment,
                                                       const PasteTarget& target,
                                                       const RebindMap& rebind) noexcept;

} // namespace jubelle::model
