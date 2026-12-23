// Exact compaction (SPEC-020-R-24, SPEC-021-R-202) and single allocation
// (SPEC-021-R-200).
#include "jubelle/editing/compaction.h"

#include <limits>

namespace jubelle::editing {

using model::AllocateIdsPrimitive;
using model::CreatePrimitive;
using model::DeletePrimitive;
using model::Primitive;
using model::SetPrimitive;

std::vector<Primitive> compact(std::vector<Primitive> primitives) {
    std::vector<Primitive> out;
    out.reserve(primitives.size());
    for (auto& p : primitives) {
        if (auto* set = std::get_if<SetPrimitive>(&p)) {
            if (!out.empty()) {
                if (auto* last = std::get_if<SetPrimitive>(&out.back());
                    last && last->id == set->id && last->property == set->property &&
                    last->new_value == set->old_value) {
                    last->new_value = std::move(set->new_value);
                    if (last->old_value == last->new_value) out.pop_back();
                    continue;
                }
            }
            if (set->old_value == set->new_value) continue;
        } else if (auto* del = std::get_if<DeletePrimitive>(&p)) {
            if (!out.empty()) {
                if (auto* made = std::get_if<CreatePrimitive>(&out.back());
                    made && !made->subtree.empty() && made->subtree.front().id == del->id &&
                    made->parent == del->parent && made->slot == del->slot &&
                    made->index == del->index && made->subtree == del->subtree) {
                    out.pop_back();
                    continue;
                }
            }
        }
        out.push_back(std::move(p));
    }
    return out;
}

bool changes_document(const std::vector<Primitive>& primitives) noexcept {
    for (const auto& p : primitives)
        if (!std::holds_alternative<AllocateIdsPrimitive>(p)) return true;
    return false;
}

std::vector<Primitive> single_allocation(std::vector<Primitive> primitives) {
    std::uint64_t total = 0;
    std::size_t count = 0;
    for (const auto& p : primitives) {
        if (const auto* a = std::get_if<AllocateIdsPrimitive>(&p)) {
            ++count;
            // An overflowing sum is left as it is: the model then refuses the
            // allocations one by one with model.E-OVERFLOW.
            if (a->count > std::numeric_limits<std::uint64_t>::max() - total) return primitives;
            total += a->count;
        }
    }
    if (count == 0 || (count == 1 && std::holds_alternative<AllocateIdsPrimitive>(primitives.front())))
        return primitives;
    std::vector<Primitive> out;
    out.reserve(primitives.size() - count + 1);
    out.push_back(AllocateIdsPrimitive{total});
    for (auto& p : primitives)
        if (!std::holds_alternative<AllocateIdsPrimitive>(p)) out.push_back(std::move(p));
    return out;
}

} // namespace jubelle::editing
