// jubelle_model (organisation): write access to a Score under construction.
// Internal header, not installed. Only the primitives, the loader path and
// the test hooks use it, always on a fresh copy, never on a published value.
#pragma once

#include "errors.h"
#include "jubelle/model/score.h"

#define JM_TRY(expr)                                                                               \
    do {                                                                                           \
        auto jm_try_result_ = (expr);                                                              \
        if (!jm_try_result_) {                                                                     \
            return ::jubelle::core::fail(std::move(jm_try_result_).error());                       \
        }                                                                                          \
    } while (false)

#define JM_CONCAT_INNER(a, b) a##b
#define JM_CONCAT(a, b) JM_CONCAT_INNER(a, b)
#define JM_ASSIGN_IMPL(tmp, lhs, expr)                                                             \
    auto tmp = (expr);                                                                             \
    if (!tmp) {                                                                                    \
        return ::jubelle::core::fail(std::move(tmp).error());                                      \
    }                                                                                              \
    lhs = std::move(tmp).value()
#define JM_ASSIGN(lhs, expr) JM_ASSIGN_IMPL(JM_CONCAT(jm_assign_, __LINE__), lhs, expr)

namespace jubelle::model::detail {

struct ScoreAccess {
    using Root = Score::Root;
    using ReferrerSet = Score::ReferrerSet;
    using ReverseIndex = Score::ReverseIndex;

    static Score blank() noexcept { return Score(); }
    static const Root& root(const Score& s) noexcept { return *s.root_; }
    static void set_root(Score& s, std::shared_ptr<const Root> root) noexcept {
        s.root_ = std::move(root);
    }
    static core::IdAllocator& allocator(Score& s) noexcept { return s.allocator_; }
    static const ReverseIndex& reverse(const Score& s) noexcept { return s.reverse_; }
    // T-M01-12: the object table (shared object nodes).
    static const core::PersistentMap<Id, StoredObject>& objects(const Score& s) noexcept {
        return s.objects_;
    }
    static void set_reverse(Score& s, ReverseIndex index) noexcept {
        s.reverse_ = std::move(index);
    }

    // Inserts or replaces an object, keeping the reverse index current.
    static core::Result<void> put(Score& s, const Object& object) noexcept;
    // Removes an object (not its children), keeping the reverse index current.
    static core::Result<void> erase(Score& s, Id id) noexcept;

    // The reverse index recomputed from the object table.
    static core::Result<ReverseIndex> recompute_reverse(const Score& s) noexcept;
    static core::Result<void> add_referrer(ReverseIndex& index, Id target, Id referrer,
                                           std::uint32_t count) noexcept;
};

} // namespace jubelle::model::detail
