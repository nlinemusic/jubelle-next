#include "occurrences.h"
#include <algorithm>
#include <bit>

namespace jubelle::perform::clock {
namespace {
using Index = std::uint32_t;
// Zero is empty. High-bit references encode leaves (the visit itself).
constexpr Index leaf = Index{1} << 31;

Index size_of(std::span<const VisitNode> tree, Index ref) noexcept {
    if (!ref) return 0;
    return ref >= leaf ? 1 : tree[ref - 1].count;
}

Index compact(std::span<const VisitNode> tree, Index ref) noexcept {
    return !ref || ref >= leaf ? ref : tree[ref - 1].compact;
}

// Apply all changes at one written offset together. Keep the old root
// queryable by copying only branches with changed membership.
struct Builder {
    std::span<VisitNode> pool;
    Index used = 0;
    bool full = false;

    Index update(Index old, std::span<const VisitChange> edits, Index lo, Index hi) noexcept {
        if (edits.empty() || full) return old;
        if (hi - lo == 1) return edits.front().entering ? leaf | lo : 0;
        const Index mid = lo + (hi - lo) / 2;
        auto split = std::lower_bound(edits.begin(), edits.end(), mid,
            [](const VisitChange& e, Index key) { return e.visit < key; });
        const auto n = static_cast<std::size_t>(split - edits.begin());
        const Index a = update(old ? pool[old - 1].left : 0, edits.first(n), lo, mid);
        const Index b = update(old ? pool[old - 1].right : 0, edits.subspan(n), mid, hi);
        if (!a && !b) return 0;
        if (used == pool.size() || used == leaf - 1) {
            full = true;
            return 0;
        }
        const Index ref = ++used;
        // Skip one-child chains while listing results, even for sparse jumps.
        pool[ref - 1] = {a, b, size_of(pool, a) + size_of(pool, b),
                         a && b ? ref : compact(pool, a ? a : b)};
        return ref;
    }
};

void emit(std::span<const VisitNode> tree, Index ref, std::span<Index> out) noexcept {
    ref = compact(tree, ref);
    if (!ref) return;
    if (ref >= leaf) {
        out.front() = ref - leaf;
        return;
    }
    const auto& node = tree[ref - 1];
    const Index n = size_of(tree, node.left);
    emit(tree, node.left, out.first(n));
    emit(tree, node.right, out.subspan(n));
}
} // namespace

std::optional<std::size_t> Occurrences::node_bound(std::size_t visits) noexcept {
    if (visits < 2) return 0;
    if (visits >= leaf) return {};
    const auto depth = static_cast<std::size_t>(std::bit_width(visits - 1));
    if (visits > (leaf - 1) / (2 * depth)) return {};
    return visits * 2 * depth;
}

Failure Occurrences::build(std::span<const PlayedRange> ranges,
                           std::span<VisitChange> changes,
                           std::span<VisitNode> nodes) noexcept {
    anchors_ = {};
    tree_ = {};
    state_ = Failure::invalid;
    if (ranges.size() >= leaf || ranges.size() > changes.size() / 2)
        return state_ = Failure::overflow;
    changes = changes.first(2 * ranges.size());
    Index visit = 0;
    for (const auto& r : ranges) {
        if (!r.bar.is_valid() || r.from.sign() < 0 || r.from >= r.to) return state_;
        changes[2 * visit] = {r.bar, r.from, visit, true, 0};
        changes[2 * visit + 1] = {r.bar, r.to, visit, false, 0};
        ++visit;
    }
    std::sort(changes.begin(), changes.end(), [](const VisitChange& a, const VisitChange& b) {
        if (a.bar != b.bar) return a.bar < b.bar;
        if (a.offset != b.offset) return a.offset < b.offset;
        return a.visit < b.visit;
    });
    Builder builder{nodes};
    Index root = 0;
    std::size_t count = 0;
    auto pending = changes;
    while (!pending.empty()) {
        // A bar played once needs no tree nodes. Both endpoint records
        // already fit in the change buffer, even at the flow visit limit.
        if (!root && pending.size() >= 2 && pending[0].visit == pending[1].visit &&
            (pending.size() == 2 || pending[2].bar != pending[0].bar)) {
            auto start = pending[0];
            start.root = leaf | start.visit;
            changes[count++] = start;
            changes[count++] = pending[1];
            pending = pending.subspan(2);
            continue;
        }
        auto anchor = pending.front();
        std::size_t n = 1;
        while (n < pending.size() && pending[n].bar == anchor.bar &&
               pending[n].offset == anchor.offset) ++n;
        root = builder.update(root, pending.first(n), 0, visit);
        if (builder.full) return state_ = Failure::overflow;
        anchor.root = root;
        changes[count++] = anchor;
        pending = pending.subspan(n);
    }
    anchors_ = changes.first(count);
    tree_ = nodes.first(builder.used);
    return state_ = Failure::none;
}

VisitMatches Occurrences::find(core::Id bar, core::Rational offset,
                               std::span<Index> out) const noexcept {
    if (state_ != Failure::none) return {0, state_};
    if (!bar.is_valid() || offset.sign() < 0) return {0, Failure::invalid};
    const auto next = std::upper_bound(anchors_.begin(), anchors_.end(), offset,
        [bar](core::Rational t, const VisitChange& e) {
            return bar != e.bar ? bar < e.bar : t < e.offset;
        });
    if (next == anchors_.begin() || (next - 1)->bar != bar) return {0, Failure::none};
    const Index root = (next - 1)->root;
    const auto count = size_of(tree_, root);
    if (out.size() < count) return {count, Failure::overflow};
    emit(tree_, root, out);
    return {count, Failure::none};
}
} // namespace jubelle::perform::clock
