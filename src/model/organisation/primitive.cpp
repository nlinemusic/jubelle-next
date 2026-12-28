// jubelle_model: primitive mutations with exact inverses (SPEC-001-R-168,
// R-169) for the organisation objects.
#include "jubelle/model/primitive.h"

#include "score_internal.h"
#include "../events/replace_items_internal.h"

#include <algorithm>
#include <map>

namespace jubelle::model {

using core::Result;
using detail::ScoreAccess;

namespace {

Result<void> pre(core::StaticText what, Id at = Id()) {
    return core::fail(detail::precondition_at(what, at));
}

// True if `owner` (Id() = the Score) exists and owns `slot`.
bool owner_has_slot(const Score& s, Id owner, Slot slot) {
    if (!owner.is_valid()) {
        return slot_is_root(slot);
    }
    if (slot_is_root(slot)) {
        return false;
    }
    ObjectRef o = s.find(owner);
    return o != nullptr && o->kind() == slot_owner_kind(slot);
}

// Replaces the child list owner.slot by f(list).
template <class F>
Result<void> modify_list(Score& s, Id owner, Slot slot, F&& f) {
    if (!owner.is_valid()) {
        auto root = std::make_shared<ScoreAccess::Root>(ScoreAccess::root(s));
        f(root->children[root_slot_index(slot)]); // T-M01-06e: root slot index
        ScoreAccess::set_root(s, std::move(root));
        return {};
    }
    ObjectRef o = s.find(owner);
    if (o == nullptr) {
        return pre("modify_list owner", owner);
    }
    Object copy = o->to_object();
    std::vector<Id>* list = children_of(copy.data, slot);
    if (list == nullptr) {
        return pre("modify_list slot", owner);
    }
    f(*list);
    return ScoreAccess::put(s, copy);
}

std::optional<std::size_t> index_in(std::span<const Id> list, Id id) {
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i] == id) {
            return i;
        }
    }
    return std::nullopt;
}

Result<Subtree> collect_subtree(const Score& s, Id id) {
    Subtree out;
    std::vector<Id> stack{id};
    while (!stack.empty()) {
        const Id next = stack.back();
        stack.pop_back();
        ObjectRef o = s.find(next);
        if (o == nullptr) {
            return core::fail(detail::precondition_at("subtree_of", next));
        }
        out.push_back(o->to_object());
        // Push children in reverse so that pre-order visits them in order.
        const auto slots = slots_of(o->kind());
        for (auto slot = slots.rbegin(); slot != slots.rend(); ++slot) {
            const std::vector<Id>* list = children_of(o->data, *slot);
            for (auto c = list->rbegin(); c != list->rend(); ++c) {
                stack.push_back(*c);
            }
        }
    }
    return out;
}

// Checks that a subtree is well formed and insertable (SPEC-001-R-169).
Result<void> check_subtree(const Score& s, const Subtree& subtree, Id parent, Slot slot) {
    if (subtree.empty()) {
        return pre("create: empty subtree");
    }
    const Object& root = subtree.front();
    if (root.parent != parent || root.slot != slot || !slot_accepts(slot, root.kind())) {
        return pre("create: root does not fit the slot", root.id);
    }
    std::map<Id, std::size_t> members; // ID -> index in the subtree
    for (std::size_t k = 0; k < subtree.size(); ++k) {
        const Object& o = subtree[k];
        if (!o.id.is_valid() || o.id.value() >= s.allocator().next_value()) {
            return pre("create: ID not allocated", o.id);
        }
        if (s.find(o.id) != nullptr) {
            return pre("create: ID is live", o.id);
        }
        if (!members.emplace(o.id, k).second) {
            return pre("create: ID repeated in subtree", o.id);
        }
        JM_TRY(check_object_values(o.data));
    }
    // Every non-root object is listed exactly once by its owner, which comes
    // earlier in the subtree; every listed child is a member.
    std::size_t listed = 0;
    for (std::size_t i = 0; i < subtree.size(); ++i) {
        const Object& o = subtree[i];
        for (Slot child_slot : slots_of(o.kind())) {
            for (Id child : *children_of(o.data, child_slot)) {
                auto it = members.find(child);
                if (it == members.end() || subtree[it->second].parent != o.id ||
                    subtree[it->second].slot != child_slot ||
                    !slot_accepts(child_slot, subtree[it->second].kind())) {
                    return pre("create: child list does not match subtree", o.id);
                }
                ++listed;
            }
        }
        if (i > 0) {
            auto it = members.find(o.parent);
            if (it == members.end() || it->second >= i) {
                return pre("create: owner not earlier in subtree", o.id);
            }
            const std::vector<Id>* list = children_of(subtree[it->second].data, o.slot);
            if (list == nullptr || std::count(list->begin(), list->end(), o.id) != 1) {
                return pre("create: object not listed once by owner", o.id);
            }
        }
    }
    if (listed != subtree.size() - 1) {
        return pre("create: child lists do not cover the subtree", root.id);
    }
    return {};
}

Result<Score> apply_create(const Score& score, const CreatePrimitive& p) {
    if (!owner_has_slot(score, p.parent, p.slot)) {
        return core::fail(detail::precondition_at("create: no such owner slot", p.parent));
    }
    if (p.index > score.children(p.parent, p.slot).size()) {
        return core::fail(detail::precondition_at("create: index", p.parent));
    }
    JM_TRY(check_subtree(score, p.subtree, p.parent, p.slot));
    Score s = score;
    for (const Object& o : p.subtree) {
        JM_TRY(ScoreAccess::put(s, o));
    }
    const Id root = p.subtree.front().id;
    JM_TRY(modify_list(s, p.parent, p.slot, [&](std::vector<Id>& list) {
        list.insert(list.begin() + static_cast<std::ptrdiff_t>(p.index), root);
    }));
    return s;
}

Result<Score> apply_delete(const Score& score, const DeletePrimitive& p) {
    ObjectRef o = score.find(p.id);
    if (o == nullptr) {
        return core::fail(detail::precondition_at("delete: not live", p.id));
    }
    if (o->parent != p.parent || o->slot != p.slot) {
        return core::fail(detail::precondition_at("delete: owner differs", p.id));
    }
    const auto index = index_in(score.children(p.parent, p.slot), p.id);
    if (!index || *index != p.index) {
        return core::fail(detail::precondition_at("delete: index differs", p.id));
    }
    Subtree current;
    JM_ASSIGN(current, collect_subtree(score, p.id));
    if (current != p.subtree) {
        return core::fail(detail::precondition_at("delete: subtree differs", p.id));
    }
    Score s = score;
    for (const Object& x : current) {
        JM_TRY(ScoreAccess::erase(s, x.id));
    }
    JM_TRY(modify_list(s, p.parent, p.slot, [&](std::vector<Id>& list) {
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(p.index));
    }));
    return s;
}

Result<Score> apply_set(const Score& score, const SetPrimitive& p) {
    if (static_cast<std::size_t>(p.property) >= jubelle_property_count) { // T-M01-06g
        return core::fail(detail::precondition_at("set: property", p.id));
    }
    const PropertyInfo& info = property_info(p.property);
    if (info.on_root == p.id.is_valid()) {
        return core::fail(detail::precondition_at("set: property not of this object", p.id));
    }
    if (p.new_value.index() != info.type || p.old_value.index() != info.type) {
        return core::fail(detail::precondition_at("set: value type", p.id));
    }
    PropertyValue current = false;
    JM_ASSIGN(current, get_property(score, p.id, p.property));
    if (!(current == p.old_value)) {
        return core::fail(detail::precondition_at("set: old value differs", p.id));
    }
    Score s = score;
    if (info.on_root) {
        auto root = std::make_shared<ScoreAccess::Root>(ScoreAccess::root(score));
        if (!write_root_property(root->metadata, root->project, p.property, p.new_value)) {
            return core::fail(detail::precondition("set: root property"));
        }
        JM_TRY(check_metadata_values(root->metadata, root->project));
        ScoreAccess::set_root(s, std::move(root));
        return s;
    }
    Object copy = score.find(p.id)->to_object();
    if (!write_property(copy.data, p.property, p.new_value)) {
        return core::fail(detail::precondition_at("set: property not of this kind", p.id));
    }
    JM_TRY(check_object_values(copy.data));
    JM_TRY(ScoreAccess::put(s, copy));
    return s;
}

Result<Score> apply_move(const Score& score, const MovePrimitive& p) {
    ObjectRef o = score.find(p.id);
    if (o == nullptr) {
        return core::fail(detail::precondition_at("move: not live", p.id));
    }
    if (o->parent != p.old_parent || o->slot != p.old_slot) {
        return core::fail(detail::precondition_at("move: owner differs", p.id));
    }
    const auto index = index_in(score.children(p.old_parent, p.old_slot), p.id);
    if (!index || *index != p.old_index) {
        return core::fail(detail::precondition_at("move: index differs", p.id));
    }
    if (!owner_has_slot(score, p.new_parent, p.new_slot) ||
        !slot_accepts(p.new_slot, o->kind())) {
        return core::fail(detail::precondition_at("move: no such owner slot", p.new_parent));
    }
    // The new owner must not lie inside the moved subtree.
    for (Id up = p.new_parent; up.is_valid();) {
        if (up == p.id) {
            return core::fail(detail::precondition_at("move: into own subtree", p.id));
        }
        ObjectRef u = score.find(up);
        up = u ? u->parent : Id();
    }
    const bool same_list = p.old_parent == p.new_parent && p.old_slot == p.new_slot;
    const std::size_t new_size =
        score.children(p.new_parent, p.new_slot).size() - (same_list ? 1u : 0u);
    if (p.new_index > new_size) {
        return core::fail(detail::precondition_at("move: index", p.id));
    }
    Score s = score;
    JM_TRY(modify_list(s, p.old_parent, p.old_slot, [&](std::vector<Id>& list) {
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(p.old_index));
    }));
    JM_TRY(modify_list(s, p.new_parent, p.new_slot, [&](std::vector<Id>& list) {
        list.insert(list.begin() + static_cast<std::ptrdiff_t>(p.new_index), p.id);
    }));
    Object moved = s.find(p.id)->to_object();
    moved.parent = p.new_parent;
    moved.slot = p.new_slot;
    JM_TRY(ScoreAccess::put(s, moved));
    return s;
}

Result<Score> apply_allocate(const Score& score, const AllocateIdsPrimitive& p) {
    if (p.count == 0) {
        return core::fail(detail::precondition("allocate_ids: count 0"));
    }
    Score s = score;
    JM_TRY(ScoreAccess::allocator(s).allocate_block(p.count));
    return s;
}

} // namespace

Result<Score> apply_primitive(const Score& score, const Primitive& primitive) noexcept {
    return detail::guarded<Result<Score>>("apply", [&]() -> Result<Score> {
        return visit_data(
            [&](const auto& p) -> Result<Score> {
                using T = std::remove_cvref_t<decltype(p)>;
                if constexpr (std::is_same_v<T, CreatePrimitive>) {
                    return apply_create(score, p);
                } else if constexpr (std::is_same_v<T, DeletePrimitive>) {
                    return apply_delete(score, p);
                } else if constexpr (std::is_same_v<T, SetPrimitive>) {
                    return apply_set(score, p);
                } else if constexpr (std::is_same_v<T, MovePrimitive>) {
                    return apply_move(score, p);
                } else if constexpr (std::is_same_v<T, ReplaceItemsPrimitive>) {
                    return detail::apply_replace_items(score, p);
                } else {
                    return apply_allocate(score, p);
                }
            },
            primitive);
    });
}

Result<Score> apply_all(const Score& score, const std::vector<Primitive>& primitives) noexcept {
    Score s = score;
    for (const Primitive& p : primitives) {
        JM_ASSIGN(s, apply_primitive(s, p));
    }
    return s;
}

Result<std::optional<Primitive>> inverse(const Primitive& primitive) noexcept {
    return detail::guarded<Result<std::optional<Primitive>>>(
        "inverse", [&]() -> Result<std::optional<Primitive>> {
            return visit_data(
                [](const auto& p) -> std::optional<Primitive> {
                    using T = std::remove_cvref_t<decltype(p)>;
                    if constexpr (std::is_same_v<T, CreatePrimitive>) {
                        return Primitive(DeletePrimitive{p.subtree.empty() ? Id() : p.subtree[0].id,
                                                         p.parent, p.slot, p.index, p.subtree});
                    } else if constexpr (std::is_same_v<T, DeletePrimitive>) {
                        return Primitive(CreatePrimitive{p.parent, p.slot, p.index, p.subtree});
                    } else if constexpr (std::is_same_v<T, SetPrimitive>) {
                        return Primitive(SetPrimitive{p.id, p.property, p.new_value, p.old_value});
                    } else if constexpr (std::is_same_v<T, MovePrimitive>) {
                        return Primitive(MovePrimitive{p.id, p.new_parent, p.new_slot, p.new_index,
                                                       p.old_parent, p.old_slot, p.old_index});
                    } else if constexpr (std::is_same_v<T, ReplaceItemsPrimitive>) {
                        return Primitive(ReplaceItemsPrimitive{p.voice, p.new_items, p.old_items});
                    } else {
                        return std::nullopt;
                    }
                },
                primitive);
        });
}

Result<ReplaceItemsPrimitive> make_replace_items(const Score& score, Id voice,
                                                std::vector<Subtree> new_items) noexcept {
    return detail::guarded<Result<ReplaceItemsPrimitive>>(
        "make_replace_items", [&]() -> Result<ReplaceItemsPrimitive> {
            ObjectRef o = score.find(voice);
            if (o == nullptr || o->kind() != ObjectKind::voice) {
                return core::fail(detail::precondition_at("make_replace_items", voice));
            }
            ReplaceItemsPrimitive p{voice, {}, std::move(new_items)};
            for (Id item : *children_of(o->data, Slot::voice_items)) {
                Subtree sub;
                JM_ASSIGN(sub, collect_subtree(score, item));
                p.old_items.push_back(std::move(sub));
            }
            return p;
        });
}

Result<Subtree> subtree_of(const Score& score, Id id) noexcept {
    return detail::guarded<Result<Subtree>>("subtree_of",
                                            [&]() { return collect_subtree(score, id); });
}

Result<DeletePrimitive> make_delete(const Score& score, Id id) noexcept {
    return detail::guarded<Result<DeletePrimitive>>(
        "make_delete", [&]() -> Result<DeletePrimitive> {
            ObjectRef o = score.find(id);
            if (o == nullptr) {
                return core::fail(detail::precondition_at("make_delete", id));
            }
            const auto index = index_in(score.children(o->parent, o->slot), id);
            if (!index) {
                return core::fail(detail::precondition_at("make_delete: not listed", id));
            }
            DeletePrimitive p{id, o->parent, o->slot, *index, {}};
            JM_ASSIGN(p.subtree, collect_subtree(score, id));
            return p;
        });
}

Result<SetPrimitive> make_set(const Score& score, Id id, Property property,
                              PropertyValue new_value) noexcept {
    return detail::guarded<Result<SetPrimitive>>("make_set", [&]() -> Result<SetPrimitive> {
        SetPrimitive p{id, property, false, std::move(new_value)};
        JM_ASSIGN(p.old_value, get_property(score, id, property));
        return p;
    });
}

Result<MovePrimitive> make_move(const Score& score, Id id, Id new_parent, Slot new_slot,
                                std::size_t new_index) noexcept {
    ObjectRef o = score.find(id);
    if (o == nullptr) {
        return core::fail(detail::precondition_at("make_move", id));
    }
    const auto index = index_in(score.children(o->parent, o->slot), id);
    if (!index) {
        return core::fail(detail::precondition_at("make_move: not listed", id));
    }
    return MovePrimitive{id, o->parent, o->slot, *index, new_parent, new_slot, new_index};
}

Result<Allocated> allocate_ids(const Score& score, std::uint64_t count) noexcept {
    const Id first = Id::from_value(score.allocator().next_value());
    auto s = apply_primitive(score, AllocateIdsPrimitive{count});
    if (!s) {
        return core::fail(std::move(s).error());
    }
    return Allocated{std::move(s).value(), first};
}

} // namespace jubelle::model
