// jubelle_model (T-M01-06c): the ReplaceItems primitive (SPEC-001-R-168,
// R-169, R-209).
#include "replace_items_internal.h"

#include "../organisation/score_internal.h"

#include <algorithm>
#include <map>
#include <set>

namespace jubelle::model::detail {

using core::Result;

namespace {

Result<void> pre(core::StaticText what, Id at) {
    return core::fail(precondition_at(what, at));
}

// Checks that `forest` is a well-formed list of item subtrees for `voice`:
// each root sits in the voice's item slot; every other object is listed
// exactly once by an owner earlier in its subtree; every listed child is a
// member; the values of each object are valid. Collects the member IDs.
Result<void> check_forest(Id voice, const std::vector<Subtree>& forest,
                          std::map<Id, const Object*>& members) {
    for (const Subtree& sub : forest) {
        if (sub.empty()) {
            return pre("replace_items: empty item subtree", voice);
        }
        const Object& root = sub.front();
        if (root.parent != voice || root.slot != Slot::voice_items ||
            !slot_accepts(Slot::voice_items, root.kind())) {
            return pre("replace_items: item root does not fit the voice", root.id);
        }
        std::map<Id, std::size_t> local;
        for (std::size_t k = 0; k < sub.size(); ++k) {
            const Object& o = sub[k];
            if (!o.id.is_valid()) {
                return pre("replace_items: ID 0", voice);
            }
            if (!members.emplace(o.id, &o).second || !local.emplace(o.id, k).second) {
                return pre("replace_items: ID repeated", o.id);
            }
            JM_TRY(check_object_values(o.data));
        }
        std::size_t listed = 0;
        for (std::size_t i = 0; i < sub.size(); ++i) {
            const Object& o = sub[i];
            for (Slot slot : slots_of(o.kind())) {
                for (Id child : *children_of(o.data, slot)) {
                    auto it = local.find(child);
                    if (it == local.end() || sub[it->second].parent != o.id ||
                        sub[it->second].slot != slot ||
                        !slot_accepts(slot, sub[it->second].kind())) {
                        return pre("replace_items: child list does not match subtree", o.id);
                    }
                    ++listed;
                }
            }
            if (i > 0) {
                auto it = local.find(o.parent);
                if (it == local.end() || it->second >= i) {
                    return pre("replace_items: owner not earlier in subtree", o.id);
                }
                const std::vector<Id>* list = children_of(sub[it->second].data, o.slot);
                if (list == nullptr || std::count(list->begin(), list->end(), o.id) != 1) {
                    return pre("replace_items: object not listed once by owner", o.id);
                }
            }
        }
        if (listed + 1 != sub.size()) {
            return pre("replace_items: child lists do not cover the subtree", root.id);
        }
    }
    return {};
}

} // namespace

Result<Score> apply_replace_items(const Score& score, const ReplaceItemsPrimitive& p) {
    const Object* voice = score.find(p.voice);
    if (voice == nullptr || voice->kind() != ObjectKind::voice) {
        return core::fail(precondition_at("replace_items: not a live voice", p.voice));
    }
    // The old value: the voice's current item subtrees, exactly.
    const std::vector<Id>& items = *children_of(voice->data, Slot::voice_items);
    if (items.size() != p.old_items.size()) {
        return core::fail(precondition_at("replace_items: old items differ", p.voice));
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        Subtree current;
        JM_ASSIGN(current, subtree_of(score, items[i]));
        if (current != p.old_items[i]) {
            return core::fail(precondition_at("replace_items: old items differ", p.voice));
        }
    }
    std::map<Id, const Object*> old_members;
    for (const Subtree& sub : p.old_items) {
        for (const Object& o : sub) {
            old_members.emplace(o.id, &o);
        }
    }
    std::map<Id, const Object*> new_members;
    JM_TRY(check_forest(p.voice, p.new_items, new_members));
    for (const auto& [id, o] : new_members) {
        auto old = old_members.find(id);
        if (old != old_members.end()) {
            // The same object (SPEC-001-R-209 (a)): it keeps its kind.
            if (old->second->kind() != o->kind()) {
                return core::fail(precondition_at("replace_items: kind of a kept ID changed", id));
            }
            continue;
        }
        // A creation (R-209 (c)): allocated and not live elsewhere; an object
        // live elsewhere would move into the voice (R-209 (d)).
        if (id.value() >= score.allocator().next_value()) {
            return core::fail(precondition_at("replace_items: ID not allocated", id));
        }
        if (score.find(id) != nullptr) {
            return core::fail(precondition_at("replace_items: ID live outside the voice", id));
        }
    }
    Score s = score;
    for (const auto& [id, o] : old_members) {
        JM_TRY(ScoreAccess::erase(s, id));
    }
    for (const Subtree& sub : p.new_items) {
        for (const Object& o : sub) {
            JM_TRY(ScoreAccess::put(s, o));
        }
    }
    Object v = *voice;
    std::vector<Id>& list = *children_of(v.data, Slot::voice_items);
    list.clear();
    for (const Subtree& sub : p.new_items) {
        list.push_back(sub.front().id);
    }
    JM_TRY(ScoreAccess::put(s, v));
    return s;
}

} // namespace jubelle::model::detail
