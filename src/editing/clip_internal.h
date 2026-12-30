// jubelle_editing: shared helpers of copy, cut and paste (SPEC-021 section
// 10), T-M02-06.
#pragma once

#include "jubelle/editing/clipboard.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/references.h"

#include "edit_internal.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace jubelle::editing::clip::detail {

using namespace edit::detail;
using model::AttachmentData;
using model::SpannerData;

// --- Categories (R-020) -----------------------------------------------------------------

// The category of an attachment (`system`: hosted by the flow); none for
// kinds a fragment never holds (capo changes: state-carrying, as R-080
// leaves them in place [confirm]).
std::optional<Category> category_of(const AttachmentData& a, bool system);
// The category of a spanner; none for structural and derived kinds (R-096:
// voltas, tempo changes, bar repeats, playback passages, cues, ossias).
std::optional<Category> category_of(const SpannerData& s);

// Removes from a subtree the objects for which `drop` holds (and what they
// own), and their IDs from their owners' child lists. The root is never
// removed.
template <class F>
void prune(Subtree& tree, F&& drop) {
    std::set<Id> gone;
    Subtree out;
    for (std::size_t i = 0; i < tree.size(); ++i) {
        const Object& o = tree[i];
        if (i > 0 && (gone.count(o.parent) || drop(o))) {
            gone.insert(o.id);
            continue;
        }
        out.push_back(o);
    }
    if (gone.empty()) return;
    for (Object& o : out)
        for (model::Slot slot : model::slots_of(o.kind())) {
            auto* list = model::children_of(o.data, slot);
            list->erase(std::remove_if(list->begin(), list->end(), [&](Id x) { return gone.count(x) != 0; }), list->end());
        }
    tree = std::move(out);
}

// The fragment's staff order (R-096): every staff of the score in player,
// instrument and staff order. [confirm] The active layout's staff order is
// the score's order here (layouts do not reorder staves in the model yet).
std::vector<Id> staff_order(const Score& s);

// The player and instrument of a staff.
Id instrument_of(const Score& s, Id staff);
Id player_of(const Score& s, Id staff);

// A flow time as a Position of the bar map (the last bar's end for the
// flow's end).
model::Anchor position_at(const model::BarMap& bm, Rational t);

// A single selection of one element.
Selection in_selection(Id id);

// Whether two attachments are "the same marking" (same kind and subkind).
bool same_marking(const model::AttachmentContent& a, const model::AttachmentContent& b);
// The exclusive groups of an articulation (R-094): bits; 0 for none.
unsigned exclusive_groups(const model::AttachmentContent& c);

} // namespace jubelle::editing::clip::detail
