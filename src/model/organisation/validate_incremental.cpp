// jubelle_model (T-M02-04): the incremental validator (SPEC-001-R-170,
// R-180; SPEC-002-R-91, R-94).
//
// A transaction starts from a committed revision, which satisfies every
// invariant (each revision passed a validator, SPEC-001-R-170). So after the
// transaction only the invariants whose inputs the change set reaches can
// fail. The scoped checks below find those inputs from the primitives (the
// objects touched, their owners, their referrers through the reverse index,
// the cells around them and the bar maps of their flows) and re-run, over
// them only, the same check code as the full validator (the per-object,
// per-cell, per-spanner and per-key-change bodies of the checkers). When the
// change reaches objects the scoped checks do not cover, or when they find
// anything at all, the full validator decides and its result is returned:
// the errors a transaction reports are always the full validator's.
//
// Covered by the scoped checks ("music edits"): voices, events, tuplets,
// two-note tremolos, grace groups and notes in staff-timeline cells; their
// note- and event-hosted attachments; staff- and system-position
// attachments; spanners of the marking kinds (slur to slash region, except
// ossias); cells, timelines and flows when only their voice, attachment or
// spanner lists change; the Score root when only its metadata changes;
// (T-M01-12) timeline cells created by the transaction, with their
// timeline's cell list gaining only them (the cell structure of that
// timeline, R-045, INV-007, INV-008, is re-checked); (T-M01-15) timeline
// cells deleted by the transaction, their timeline's list losing only them:
// the staff-bar of a deleted cell is re-checked as a changed cell without
// content (its neighbours, the cell left at that bar if any, its positional
// dependents, and the grace positions it held).
// Everything else (players, instruments, staves, bars, meters, keys, tempo,
// structure, layouts, Jubelle records, ossias, ...) goes to the full
// validator. [confirm] SPEC-001-R-180: structural edits are validated in full
// (an over-approximation of the touched region).
#include "jubelle/model/validate.h"

#include "incremental_internal.h"
#include "score_internal.h"
#include "../spanners/markings_internal.h"
#include "../structure/structure_internal.h"
#include "jubelle/model/attachments.h"
#include "jubelle/model/spanners.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <type_traits>

namespace jubelle::model {

using core::Result;
using core::StaticText;
using detail::ContentScope;
using detail::GraceRange;
using detail::IndexCell;
using detail::ScoreAccess;

namespace {

constexpr StaticText INV001 = "SPEC-001-INV-001";
constexpr StaticText INV002 = "SPEC-001-INV-002";
constexpr StaticText INV003 = "SPEC-001-INV-003";
constexpr StaticText INV004 = "SPEC-001-INV-004";

// The deepest owner chain a valid document has is far below this (Score,
// flow, timeline, cell, voice, nested tuplets up to the content walk's
// limit of 64, event, grace group, event, note, attachment).
constexpr int max_depth = 80;

bool content_kind(ObjectKind k) noexcept {
    switch (k) {
    case ObjectKind::voice:
    case ObjectKind::event:
    case ObjectKind::tuplet:
    case ObjectKind::tremolo:
    case ObjectKind::grace_group:
    case ObjectKind::note:
        return true;
    default:
        return false;
    }
}

bool cell_hosted_attachment(const ObjectRef& o) noexcept {
    return o.kind() == ObjectKind::attachment &&
           (o.slot == Slot::note_attachments || o.slot == Slot::event_attachments);
}

// A spanner kind the scoped checks cover: the marking spanners (whose checks
// are per spanner) other than ossias, which own cells.
bool covered_spanner(const ObjectRef& o) noexcept {
    const auto* d = data_if<SpannerData>(o.data);
    if (d == nullptr) {
        return false;
    }
    const SpannerKind k = kind_of(d->content);
    return k < SpannerKind::volta && k != SpannerKind::ossia;
}

std::vector<std::pair<Id, std::uint32_t>> counted(const DataRef& data) {
    std::vector<OutgoingRef> refs = references_of(data);
    std::sort(refs.begin(), refs.end(),
              [](const OutgoingRef& a, const OutgoingRef& b) { return a.target < b.target; });
    std::vector<std::pair<Id, std::uint32_t>> out;
    for (const OutgoingRef& r : refs) {
        if (!out.empty() && out.back().first == r.target) {
            ++out.back().second;
        } else {
            out.emplace_back(r.target, 1u);
        }
    }
    return out;
}

// Two versions of one object equal except for the given child lists.
bool equal_except(const ObjectRef& a, const ObjectRef& b, std::initializer_list<Slot> slots) {
    if (a.parent != b.parent || a.slot != b.slot || a.kind() != b.kind()) {
        return false;
    }
    Object x = b.to_object();
    for (Slot slot : slots) {
        const std::vector<Id>* from = children_of(a.data, slot);
        std::vector<Id>* to = children_of(x.data, slot);
        if (from == nullptr || to == nullptr) {
            return false;
        }
        *to = *from;
    }
    return x == a;
}

// The objects a list of primitives touches (as the transaction's change
// summary collects them): created and deleted subtrees and their owners,
// set objects, moved objects with both owners, replaced voices with their
// old and new items.
std::set<Id> touched_by(std::span<const Primitive> primitives) {
    std::set<Id> ids;
    auto subtree = [&](const Subtree& objects) {
        for (const Object& o : objects) {
            ids.insert(o.id);
            ids.insert(o.parent);
        }
    };
    for (const Primitive& primitive : primitives) {
        visit_data(
            [&](const auto& p) {
                using P = std::remove_cvref_t<decltype(p)>;
                if constexpr (std::is_same_v<P, CreatePrimitive> ||
                              std::is_same_v<P, DeletePrimitive>) {
                    ids.insert(p.parent);
                    subtree(p.subtree);
                } else if constexpr (std::is_same_v<P, SetPrimitive>) {
                    ids.insert(p.id);
                } else if constexpr (std::is_same_v<P, MovePrimitive>) {
                    ids.insert(p.id);
                    ids.insert(p.old_parent);
                    ids.insert(p.new_parent);
                } else if constexpr (std::is_same_v<P, ReplaceItemsPrimitive>) {
                    ids.insert(p.voice);
                    for (const auto& sub : p.old_items) subtree(sub);
                    for (const auto& sub : p.new_items) subtree(sub);
                }
            },
            primitive);
    }
    return ids;
}

// What a flow holds that the scoped checks look up by bar: its staves'
// timelines, its mid-bar global key changes and instrument changes (by bar
// index) and its instrument changes by player (in list order). None of
// these objects is one a scoped transaction may touch.
struct FlowFacts {
    std::map<Id, Id> timeline_of_staff;
    std::vector<std::pair<std::size_t, Id>> mid_bar_keys;
    std::vector<std::pair<std::size_t, Id>> mid_bar_changes;
    std::map<Id, std::vector<Id>> changes_of_player;
};

} // namespace

namespace detail {
struct IncrementalCacheState {
    std::map<Id, BarMap> maps;
    std::map<Id, std::map<std::size_t, Id>> timeline_cells; // timeline -> bar index -> cell (or none)
    std::map<Id, FlowFacts> flows;
    std::map<Id, std::vector<std::pair<std::size_t, Id>>> local_keys; // timeline -> mid-bar local keys
    // staff -> its time-anchored trill lines and bar repeats; dropped for a
    // staff when a transaction touches a trill line on it (classify).
    std::map<Id, std::vector<Id>> staff_spanners;
    static IncrementalCacheState* of(IncrementalCache* c) {
        if (c == nullptr) {
            return nullptr;
        }
        if (!c->state_) {
            c->state_ = std::make_unique<IncrementalCacheState>();
        }
        return c->state_.get();
    }
};
} // namespace detail

namespace {

struct Scoped {
    Scoped(const Score& b, const Score& a, detail::IncrementalCacheState* c)
        : before(b), after(a), maps(c ? c->maps : own.maps),
          timeline_cells(c ? c->timeline_cells : own.timeline_cells), flows(c ? c->flows : own.flows),
          local_keys(c ? c->local_keys : own.local_keys),
          staff_spanners(c ? c->staff_spanners : own.staff_spanners) {}
    const Score& before;
    const Score& after;
    std::vector<Violation> out;
    bool full = false; // the change reaches what the scoped checks do not cover
    bool complete = false; // every scoped check ran (any early return means: full)

    std::set<Id> touched;
    std::set<Id> changed_cells;    // timeline cells whose content may have changed
    std::set<Id> related_cells;    // further cells whose places the checks look up
    std::set<Id> attachments;      // re-checked attachments
    std::set<Id> spanners;         // re-checked spanners
    std::set<Id> bar_repeats;      // re-checked bar repeats (INV-051)
    std::set<Id> key_changes;      // re-checked key positions (R-109, R-110)
    std::set<Id> referrers;        // objects whose references are re-checked (INV-003)
    std::set<Id> structure_ids;    // objects whose ownership is re-checked (INV-002)
    ContentScope content;
    // The bar maps of flows, and timeline -> bar index -> cell, built on
    // demand from `after` (only once step 1 has admitted the change, so
    // they hold for `before` too), kept in the cache when there is one.
    detail::IncrementalCacheState own;
    std::map<Id, BarMap>& maps;
    std::map<Id, std::map<std::size_t, Id>>& timeline_cells;
    std::map<Id, FlowFacts>& flows;
    std::map<Id, std::vector<std::pair<std::size_t, Id>>>& local_keys;
    std::map<Id, std::vector<Id>>& staff_spanners;
    std::map<Id, IndexCell> cell_place; // cell -> (flow, staff, cell)
    // T-M01-12: timelines whose cell lists gain created cells, and their
    // run-local bar index -> cell lookups.
    std::set<Id> volatile_timelines;
    std::map<Id, std::map<std::size_t, Id>> volatile_cells;
    std::set<Id> inside_set;            // the objects of the dependent cells
    // T-M01-15: timeline cells of `before` that the transaction deleted, and
    // their places (in `before`; their timelines and bar maps are `after`'s).
    struct DeletedCell {
        Id cell, flow, staff, timeline;
        std::size_t bar = 0;
    };
    std::set<Id> deleted_cells;
    std::vector<DeletedCell> deleted;

    void report(StaticText inv, Id at, StaticText what) { out.push_back({inv, at, what}); }

    template <class T>
    static const T* data_of(const Score& s, Id id) {
        ObjectRef o = s.find(id);
        return o ? o->get_if<T>() : nullptr;
    }

    const BarMap* map_of(Id flow) {
        auto it = maps.find(flow);
        if (it != maps.end()) {
            return &it->second;
        }
        auto m = BarMap::build(after, flow);
        if (!m) {
            full = true; // reported by the time checks
            return nullptr;
        }
        return &maps.emplace(flow, std::move(m).value()).first->second;
    }

    // The timeline cell holding `id` in `s` (walking up the owners), or none
    // (then `full` is set when the object is not in a timeline cell).
    Id cell_of(const Score& s, Id id) {
        ObjectRef o = s.find(id);
        for (int depth = 0; o != nullptr && depth < max_depth; ++depth) {
            if (o->kind() == ObjectKind::cell) {
                ObjectRef tl = s.find(o->parent);
                if (tl == nullptr || tl->kind() != ObjectKind::staff_timeline) {
                    full = true; // an ossia cell, or damaged
                    return Id();
                }
                return o->id;
            }
            if (!o->parent.is_valid()) {
                break;
            }
            o = s.find(o->parent);
        }
        full = true;
        return Id();
    }

    // Records a cell of `after` (with its flow and staff).
    bool place_cell(Id cell) {
        if (cell_place.count(cell) != 0) {
            return true;
        }
        ObjectRef co = after.find(cell);
        ObjectRef tl = co ? after.find(co->parent) : nullptr;
        const auto* td = tl ? tl->get_if<StaffTimelineData>() : nullptr;
        if (co == nullptr || co->kind() != ObjectKind::cell || td == nullptr ||
            co->slot != Slot::timeline_cells) {
            full = true;
            return false;
        }
        cell_place.emplace(cell, IndexCell{tl->parent, td->staff, cell});
        return map_of(tl->parent) != nullptr;
    }

    // The cell of `timeline` at bar index `index`, or none: through the
    // reverse index of the bar (cells name their bar).
    Id cell_at(Id timeline, std::size_t index) {
        // T-M01-12: a timeline that gains cells in this transaction is
        // looked up afresh and never cached (the transaction may not commit).
        auto& by_bar = volatile_timelines.count(timeline) != 0 ? volatile_cells[timeline]
                                                                : timeline_cells[timeline];
        if (auto it = by_bar.find(index); it != by_bar.end()) {
            return it->second;
        }
        Id found;
        ObjectRef tl = after.find(timeline);
        const BarMap* m = tl ? map_of(tl->parent) : nullptr;
        if (m != nullptr && index < m->size()) {
            const Id bar = m->bar_at(index);
            after.for_each_referrer(bar, [&](Id r, std::uint32_t) {
                ObjectRef o = found.is_valid() ? nullptr : after.find(r);
                const auto* cd = o ? o->get_if<CellData>() : nullptr;
                if (cd != nullptr && o->parent == timeline && o->slot == Slot::timeline_cells &&
                    cd->bar == bar) {
                    found = r;
                }
            });
        }
        by_bar.emplace(index, found);
        return found;
    }

    FlowFacts* facts_of(Id flow) {
        if (auto it = flows.find(flow); it != flows.end()) {
            return &it->second;
        }
        const auto* fd = data_of<FlowData>(after, flow);
        const BarMap* m = map_of(flow);
        if (fd == nullptr || m == nullptr) {
            full = true;
            return nullptr;
        }
        FlowFacts f;
        for (Id tl : fd->staff_timelines) {
            if (const auto* td = data_of<StaffTimelineData>(after, tl)) {
                f.timeline_of_staff.emplace(td->staff, tl);
            }
        }
        for (Id k : fd->key_changes) {
            const auto* d = data_of<KeyChangeData>(after, k);
            const auto i = d ? m->index_of(d->position.bar) : std::nullopt;
            if (i && !d->position.offset.is_zero()) {
                f.mid_bar_keys.emplace_back(*i, k);
            }
        }
        for (Id c : fd->instrument_changes) {
            const auto* d = data_of<InstrumentChangeData>(after, c);
            if (d == nullptr) {
                continue;
            }
            f.changes_of_player[d->player].push_back(c);
            const auto i = m->index_of(d->position.bar);
            if (i && !d->position.offset.is_zero()) {
                f.mid_bar_changes.emplace_back(*i, c);
            }
        }
        return &flows.emplace(flow, std::move(f)).first->second;
    }

    const std::vector<std::pair<std::size_t, Id>>& local_keys_of(Id timeline, const BarMap& m) {
        if (auto it = local_keys.find(timeline); it != local_keys.end()) {
            return it->second;
        }
        std::vector<std::pair<std::size_t, Id>> list;
        if (const auto* td = data_of<StaffTimelineData>(after, timeline)) {
            for (Id k : td->local_keys) {
                const auto* d = data_of<LocalKeyChangeData>(after, k);
                const auto i = d ? m.index_of(d->position.bar) : std::nullopt;
                if (i && !d->position.offset.is_zero()) {
                    list.emplace_back(*i, k);
                }
            }
        }
        return local_keys.emplace(timeline, std::move(list)).first->second;
    }

    // The time-anchored trill lines and bar repeats naming `staff` (not
    // kept for staves whose trill lines this transaction touches: the list
    // of `after` may not be `before`'s).
    std::set<Id> volatile_staves;
    std::map<Id, std::vector<Id>> volatile_lists;
    const std::vector<Id>& spanners_of_staff(Id staff) {
        auto& lists = volatile_staves.count(staff) != 0 ? volatile_lists : staff_spanners;
        if (auto it = lists.find(staff); it != lists.end()) {
            return it->second;
        }
        std::vector<Id> list;
        after.for_each_referrer(staff, [&](Id sp, std::uint32_t) {
            const auto* d = data_of<SpannerData>(after, sp);
            if (d != nullptr && d->ends.kind == AnchorKind::time && d->staff == staff &&
                (std::holds_alternative<TrillLine>(d->content) ||
                 std::holds_alternative<BarRepeat>(d->content))) {
                list.push_back(sp);
            }
        });
        return lists.emplace(staff, std::move(list)).first->second;
    }

    // The bar index of a cell, and its timeline.
    std::optional<std::pair<Id, std::size_t>> cell_bar(Id cell) {
        ObjectRef co = after.find(cell);
        const auto* cd = co ? co->get_if<CellData>() : nullptr;
        ObjectRef tl = co ? after.find(co->parent) : nullptr;
        const BarMap* m = tl ? map_of(tl->parent) : nullptr;
        const auto i = (cd && m) ? m->index_of(cd->bar) : std::nullopt;
        if (!i) {
            full = true;
            return std::nullopt;
        }
        return std::make_pair(co->parent, *i);
    }

    // The cells of the bars before and after `cell` on its timeline.
    std::vector<Id> neighbours(Id cell) {
        std::vector<Id> out_cells;
        auto at = cell_bar(cell);
        if (!at) {
            return out_cells;
        }
        if (at->second > 0) {
            if (const Id c = cell_at(at->first, at->second - 1); c.is_valid()) {
                out_cells.push_back(c);
            }
        }
        if (const Id c = cell_at(at->first, at->second + 1); c.is_valid()) {
            out_cells.push_back(c);
        }
        return out_cells;
    }

    // The cells of every timeline of `flow` at bar index `bar`.
    void column(Id flow, std::size_t bar) {
        FlowFacts* f = facts_of(flow);
        if (f == nullptr) {
            return;
        }
        for (const auto& [staff, tl] : f->timeline_of_staff) {
            if (const Id c = cell_at(tl, bar); c.is_valid()) {
                related_cells.insert(c);
            }
        }
    }

    // The cell of an event or note of `after`, as a related cell.
    void relate_element(Id element) {
        if (inside_set.count(element) != 0) {
            return; // in a dependent cell already
        }
        if (!element.is_valid() || after.find(element) == nullptr) {
            return; // INV-003
        }
        const Id cell = cell_of(after, element);
        if (cell.is_valid()) {
            related_cells.insert(cell);
        }
    }

    // Cells in the full index's walking order (flows by ID, timelines and
    // cells in list order), so that grace slots are numbered as there.
    std::vector<IndexCell> in_walk_order(const std::set<Id>& cells) {
        std::vector<std::pair<std::tuple<Id, std::size_t, std::size_t>, IndexCell>> keyed;
        for (Id cell : cells) {
            if (!place_cell(cell)) {
                full = true;
                return {};
            }
            const IndexCell& c = cell_place.at(cell);
            ObjectRef co = after.find(cell);
            const auto* fd = data_of<FlowData>(after, c.flow);
            const auto* td = data_of<StaffTimelineData>(after, co->parent);
            if (fd == nullptr || td == nullptr) {
                full = true;
                return {};
            }
            const auto t = static_cast<std::size_t>(
                std::find(fd->staff_timelines.begin(), fd->staff_timelines.end(), co->parent) -
                fd->staff_timelines.begin());
            const auto k = static_cast<std::size_t>(std::find(td->cells.begin(), td->cells.end(), cell) -
                                                    td->cells.begin());
            keyed.push_back({{c.flow, t, k}, c});
        }
        std::sort(keyed.begin(), keyed.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        std::vector<IndexCell> out_cells;
        for (const auto& [key, c] : keyed) {
            out_cells.push_back(c);
        }
        return out_cells;
    }

    // --- Step 1: what the transaction touched --------------------------------------------

    void classify(Id id, ObjectRef b, ObjectRef a) {
        ObjectRef any = a ? a : b;
        const ObjectKind k = any->kind();
        if (b && a && b->kind() != a->kind() &&
            !(content_kind(b->kind()) && content_kind(a->kind()))) {
            full = true;
            return;
        }
        if (content_kind(k) || cell_hosted_attachment(*any)) {
            for (int version = 0; version < 2; ++version) {
                ObjectRef o = version == 0 ? b : a;
                if (o == nullptr || !(content_kind(o->kind()) || cell_hosted_attachment(*o))) {
                    if (o != nullptr) {
                        full = true;
                    }
                    continue;
                }
                const Id cell = cell_of(version == 0 ? before : after, id);
                if (!cell.is_valid()) {
                    if (version == 1) {
                        // Not in a cell of `after` (orphan, cycle or ossia):
                        // let the full validator report it.
                        report(INV002, id, "touched content not in a timeline cell");
                    }
                    return;
                }
                if (version == 0 && after.find(cell) == nullptr) {
                    // T-M01-15: content of a cell the transaction deleted
                    // (the cell itself is touched and classified too).
                    deleted_cells.insert(cell);
                    continue;
                }
                changed_cells.insert(cell);
            }
            return;
        }
        switch (k) {
        case ObjectKind::attachment:
            // Staff- and system-position attachments (cell-hosted ones are
            // handled above).
            if ((b && cell_hosted_attachment(*b)) || (a && cell_hosted_attachment(*a))) {
                full = true;
                return;
            }
            if (a != nullptr) {
                attachments.insert(id);
            }
            return;
        case ObjectKind::spanner:
            if ((b && !covered_spanner(*b)) || (a && !covered_spanner(*a))) {
                full = true;
                return;
            }
            for (ObjectRef o : {b, a}) {
                const auto* d = o ? o->get_if<SpannerData>() : nullptr;
                if (d != nullptr && std::holds_alternative<TrillLine>(d->content)) {
                    staff_spanners.erase(d->staff);
                    volatile_staves.insert(d->staff);
                }
            }
            if (a != nullptr) {
                spanners.insert(id);
            }
            return;
        case ObjectKind::cell:
            // T-M01-12: a cell created in a staff timeline (its timeline is
            // touched too and classified as gaining it).
            if (b == nullptr && a != nullptr && a->slot == Slot::timeline_cells) {
                ObjectRef tl = after.find(a->parent);
                if (tl == nullptr || tl->kind() != ObjectKind::staff_timeline) {
                    full = true;
                    return;
                }
                changed_cells.insert(id);
                return;
            }
            // T-M01-15: a cell deleted from a staff timeline that the
            // transaction keeps (classified as losing it).
            if (b != nullptr && a == nullptr && b->slot == Slot::timeline_cells) {
                ObjectRef tb = before.find(b->parent);
                ObjectRef ta = after.find(b->parent);
                if (tb == nullptr || ta == nullptr || tb->kind() != ObjectKind::staff_timeline ||
                    ta->kind() != ObjectKind::staff_timeline) {
                    full = true;
                    return;
                }
                deleted_cells.insert(id);
                return;
            }
            if (!(a && b && equal_except(*b, *a, {Slot::cell_voices}))) {
                full = true;
                return;
            }
            changed_cells.insert(id);
            return;
        case ObjectKind::staff_timeline:
            if (!(a && b && equal_except(*b, *a, {Slot::timeline_attachments, Slot::timeline_cells}))) {
                full = true;
                return;
            }
            if (*children_of(a->data, Slot::timeline_cells) != *children_of(b->data, Slot::timeline_cells)) {
                // T-M01-12: the list may only gain cells this transaction
                // created; T-M01-15: and lose cells it deleted (none moved
                // in or out, none reordered).
                if (!cells_created_or_deleted_only(*b, *a)) {
                    full = true;
                    return;
                }
                timeline_cells.erase(id); // the cached lookups of `before`
                volatile_timelines.insert(id);
                content.timelines.push_back({a->parent, id});
            }
            return;
        case ObjectKind::flow:
            if (!(a && b && equal_except(*b, *a, {Slot::flow_spanners, Slot::flow_attachments}))) {
                full = true;
            }
            return;
        default:
            full = true;
            return;
        }
    }

    // Whether `a`'s cell list is `b`'s with only cells inserted that do not
    // exist in `before` (T-M01-12) and only cells removed that do not exist
    // in `after` (T-M01-15), the others in the same order.
    bool cells_created_or_deleted_only(const ObjectRef& b, const ObjectRef& a) const {
        const std::vector<Id>& old = *children_of(b.data, Slot::timeline_cells);
        const std::vector<Id>& now = *children_of(a.data, Slot::timeline_cells);
        std::size_t k = 0;
        for (Id c : now) {
            if (before.find(c) == nullptr) {
                continue; // created by the transaction
            }
            while (k < old.size() && old[k] != c && after.find(old[k]) == nullptr) {
                ++k; // deleted by the transaction
            }
            if (k >= old.size() || old[k] != c) {
                return false;
            }
            ++k;
        }
        for (; k < old.size(); ++k) {
            if (after.find(old[k]) != nullptr) {
                return false;
            }
        }
        return true;
    }

    // T-M01-15: the places of the deleted cells, and the cells of `after`
    // at and beside their bars (as dependent cells). False (full) when a
    // deleted cell's timeline did not lose it as classified.
    bool place_deleted(std::set<Id>& dependent) {
        for (Id cell : deleted_cells) {
            ObjectRef co = before.find(cell);
            const auto* cd = co ? co->get_if<CellData>() : nullptr;
            ObjectRef tl = co ? after.find(co->parent) : nullptr;
            const auto* td = tl ? tl->get_if<StaffTimelineData>() : nullptr;
            if (cd == nullptr || td == nullptr || co->slot != Slot::timeline_cells ||
                volatile_timelines.count(tl->id) == 0) {
                return false;
            }
            const BarMap* m = map_of(tl->parent);
            const auto i = m ? m->index_of(cd->bar) : std::nullopt;
            if (!i) {
                return false;
            }
            deleted.push_back({cell, tl->parent, td->staff, tl->id, *i});
            for (std::size_t j = *i == 0 ? 0 : *i - 1; j <= *i + 1; ++j) {
                if (const Id c = cell_at(tl->id, j); c.is_valid()) {
                    dependent.insert(c);
                }
            }
        }
        return !full;
    }

    void classify_root() {
        for (std::size_t i = 0; i < jubelle_root_slot_count; ++i) {
            if (ScoreAccess::root(before).children[i] != ScoreAccess::root(after).children[i]) {
                full = true;
                return;
            }
        }
        // Metadata, project metadata and save stamps take part in no
        // invariant of section 7 (their values are checked by the Set
        // primitive itself, check_metadata_values).
    }

    // --- Step 2: ownership, identity and references of the touched objects -----------

    // INV-002 for one object of `after`: its owner lists it exactly once in
    // its slot, its owner chain reaches the Score, its child lists name its
    // children only, each once; it is not still listed by its former owner.
    void ownership(Id id) {
        ObjectRef o = after.find(id);
        if (o == nullptr) {
            return;
        }
        auto listed = [&](Id owner, Slot slot, Id child) -> std::size_t {
            std::span<const Id> list;
            if (!owner.is_valid()) {
                if (!slot_is_root(slot)) {
                    return 0;
                }
                list = after.children(Id(), slot);
            } else {
                ObjectRef p = after.find(owner);
                const std::vector<Id>* l = p ? children_of(p->data, slot) : nullptr;
                if (l == nullptr) {
                    return 0;
                }
                list = *l;
            }
            return static_cast<std::size_t>(std::count(list.begin(), list.end(), child));
        };
        if (!slot_accepts(o->slot, o->kind()) || listed(o->parent, o->slot, id) != 1) {
            report(INV002, id, "owner, slot or kind disagree with the child list");
            return;
        }
        // Reachability: every owner up the chain lists its child.
        ObjectRef x = o;
        std::set<Id> seen{id};
        for (int depth = 0;; ++depth) {
            if (!x->parent.is_valid()) {
                break;
            }
            ObjectRef p = after.find(x->parent);
            if (p == nullptr || depth >= max_depth || !seen.insert(p->id).second ||
                listed(p->parent, p->slot, p->id) == 0) {
                report(INV002, id, "object not reachable from the Score (no owner or a cycle)");
                return;
            }
            x = p;
        }
        // A flow, timeline or cell changed only in some child lists (step 1):
        // only the changed part of a changed list is new. (Removed entries
        // are deleted or moved objects, checked as such.)
        ObjectRef b = before.find(id);
        const bool container = b != nullptr && b->kind() == o->kind() &&
                               (o->kind() == ObjectKind::flow || o->kind() == ObjectKind::staff_timeline ||
                                o->kind() == ObjectKind::cell);
        std::set<Id> children;
        for (Slot slot : slots_of(o->kind())) {
            const std::vector<Id>& list = *children_of(o->data, slot);
            if (container) {
                const std::vector<Id>& old = *children_of(b->data, slot);
                if (old == list) {
                    continue;
                }
                std::size_t lo = 0;
                while (lo < old.size() && lo < list.size() && old[lo] == list[lo]) {
                    ++lo;
                }
                std::size_t hi = 0;
                while (hi < old.size() - lo && hi < list.size() - lo &&
                       old[old.size() - 1 - hi] == list[list.size() - 1 - hi]) {
                    ++hi;
                }
                for (std::size_t i = lo; i < list.size() - hi; ++i) {
                    const Id child = list[i];
                    ObjectRef c = after.find(child);
                    if (c == nullptr) {
                        report(INV002, id, "child list names a missing object");
                    } else if (c->parent != id || c->slot != slot || !slot_accepts(slot, c->kind())) {
                        report(INV002, child, "owner, slot or kind disagree with the child list");
                    } else if (std::count(list.begin(), list.end(), child) != 1) {
                        report(INV002, child, "object listed more than once");
                    }
                }
                continue;
            }
            for (Id child : list) {
                ObjectRef c = after.find(child);
                if (c == nullptr) {
                    report(INV002, id, "child list names a missing object");
                } else if (c->parent != id || c->slot != slot || !slot_accepts(slot, c->kind())) {
                    report(INV002, child, "owner, slot or kind disagree with the child list");
                } else if (!children.insert(child).second) {
                    report(INV002, child, "object listed more than once");
                }
            }
        }
        if (b != nullptr && (b->parent != o->parent || b->slot != o->slot) &&
            (b->parent == Id() || after.find(b->parent) != nullptr) &&
            listed(b->parent, b->slot, id) != 0) {
            report(INV002, id, "object listed more than once");
        }
    }

    // INV-003 for the references of one object of `after`.
    void references(Id id) {
        ObjectRef o = after.find(id);
        if (o == nullptr) {
            return;
        }
        for (const OutgoingRef& r : references_of(o->data)) {
            ObjectRef t = after.find(r.target);
            if (t == nullptr) {
                report(INV003, id, "reference to a missing object");
            } else if (!ref_target_accepts(r.field, t->kind())) {
                report(INV003, id, "reference to an object of the wrong kind");
            }
        }
    }

    // INV-004 for the reverse-index entries of one touched object: the
    // primitives change the index only through the objects they write, so
    // the index of `after` differs from a fresh computation only if an entry
    // naming a touched object as referrer is wrong.
    void reverse_entries(Id id) {
        std::map<Id, std::uint32_t> expected;
        std::set<Id> targets;
        if (ObjectRef a = after.find(id)) {
            for (const auto& [t, n] : counted(a->data)) {
                expected[t] = n;
                targets.insert(t);
            }
        }
        if (ObjectRef b = before.find(id)) {
            for (const auto& [t, n] : counted(b->data)) {
                targets.insert(t);
            }
        }
        const auto& index = ScoreAccess::reverse(after);
        for (Id t : targets) {
            const ScoreAccess::ReferrerSet* set = index.find(t);
            const std::uint32_t* n = set ? set->find(id) : nullptr;
            const auto want = expected.find(t);
            const std::uint32_t have = n ? *n : 0;
            if ((want == expected.end() ? 0u : want->second) != have ||
                (set != nullptr && set->size() == 0) || (n != nullptr && *n == 0)) {
                report(INV004, Id(), "reverse-reference index differs from a fresh computation");
                return;
            }
        }
    }

    // --- Step 3: what depends on the changed cells -------------------------------------

    // Every object of a cell's subtree in `after`.
    void cell_objects(Id cell, std::vector<Id>& objects) {
        std::vector<Id> stack{cell};
        while (!stack.empty()) {
            const Id id = stack.back();
            stack.pop_back();
            ObjectRef o = after.find(id);
            if (o == nullptr) {
                continue;
            }
            if (id != cell) {
                objects.push_back(id);
            }
            for (Slot slot : slots_of(o->kind())) {
                const std::vector<Id>& list = *children_of(o->data, slot);
                stack.insert(stack.end(), list.rbegin(), list.rend());
            }
        }
    }

    // A referrer, outside the re-checked cells, of an object whose place,
    // kind or existence may have changed.
    void referrer(Id r, const std::set<Id>& inside) {
        if (inside.count(r) != 0 || touched.count(r) != 0) {
            return;
        }
        ObjectRef o = after.find(r);
        if (o == nullptr) {
            return;
        }
        referrers.insert(r);
        switch (o->kind()) {
        case ObjectKind::note:
            content.tie_sources.push_back(r);
            relate_element(r);
            if (const auto* n = o->get_if<NoteData>()) {
                content.tie_targets.push_back(n->tie_target);
                relate_element(n->tie_target);
            }
            return;
        case ObjectKind::attachment:
            attachments.insert(r);
            if (cell_hosted_attachment(*o)) {
                relate_element(o->parent);
            }
            if (const auto* d = o->get_if<AttachmentData>()) {
                if (const auto* l = alt_if<LyricSyllable>(d->content)) {
                    relate_element(l->extender);
                }
            }
            return;
        case ObjectKind::spanner:
            if (!covered_spanner(*o)) {
                full = true;
                return;
            }
            spanners.insert(r);
            return;
        case ObjectKind::element_override:
            // The element-override checks do not depend on the element's
            // place; its reference is re-checked (INV-003).
            return;
        default:
            // Linked-passage followers, dismissals and other records whose
            // checks read the element's place: the full validator.
            full = true;
            return;
        }
    }

    // The related cells of a re-checked spanner (its anchored elements, its
    // trill-line start) and the time spanners on the changed cells' staves.
    void spanner_cells(Id id) {
        const auto* d = data_of<SpannerData>(after, id);
        ObjectRef o = after.find(id);
        if (d == nullptr || o == nullptr) {
            return;
        }
        if (o->slot != Slot::flow_spanners || map_of(o->parent) == nullptr) {
            full = true;
            return;
        }
        if (d->ends.kind != AnchorKind::time) {
            relate_element(d->ends.start.element);
            relate_element(d->ends.end.element);
            return;
        }
        // The start cell of a trill line (R-087) on its staff.
        if (const auto* trill = std::get_if<TrillLine>(&d->content); trill && !trill->own_symbol) {
            staff_bar_cell(o->parent, d->staff, d->ends.start.position.bar);
        }
        // Grace-slot anchors need the grace positions there.
        for (const Anchor* a : {&d->ends.start.position, &d->ends.end.position}) {
            if (a->grace_slot < 0) {
                grace_anchor(o->parent, d->staff, *a);
            }
        }
        if (const auto* pedal = std::get_if<Pedal>(&d->content)) {
            for (const Anchor& a : pedal->changes) {
                if (a.grace_slot < 0) {
                    grace_anchor(o->parent, d->staff, a);
                }
            }
        }
    }

    // The cell of `staff` at `bar` of `flow`, as a related cell.
    void staff_bar_cell(Id flow, Id staff, Id bar) {
        const BarMap* m = map_of(flow);
        const auto i = m ? m->index_of(bar) : std::nullopt;
        FlowFacts* f = i ? facts_of(flow) : nullptr;
        if (f == nullptr) {
            return; // INV-013
        }
        if (auto it = f->timeline_of_staff.find(staff); it != f->timeline_of_staff.end()) {
            if (const Id c = cell_at(it->second, *i); c.is_valid()) {
                related_cells.insert(c);
            }
        }
    }

    // The cells whose grace positions an anchor with a grace slot needs.
    void grace_anchor(Id flow, Id staff, const Anchor& a) {
        const BarMap* m = map_of(flow);
        const auto i = m ? m->index_of(a.bar) : std::nullopt;
        if (!i) {
            return; // INV-013
        }
        if (staff.is_valid()) {
            staff_bar_cell(flow, staff, a.bar);
        } else {
            column(flow, *i);
        }
    }

    void attachment_cells(Id id) {
        ObjectRef o = after.find(id);
        const auto* d = o ? o->get_if<AttachmentData>() : nullptr;
        if (d == nullptr) {
            return;
        }
        if (o->slot == Slot::timeline_attachments && d->position.grace_slot < 0) {
            ObjectRef tl = after.find(o->parent);
            const auto* td = tl ? tl->get_if<StaffTimelineData>() : nullptr;
            if (td != nullptr) {
                grace_anchor(tl->parent, td->staff, d->position);
            }
        } else if (o->slot == Slot::flow_attachments && d->position.grace_slot < 0) {
            grace_anchor(o->parent, Id(), d->position);
        }
        if (o->slot == Slot::timeline_attachments) {
            if (ObjectRef tl = after.find(o->parent)) {
                map_of(tl->parent);
            }
        } else if (o->slot == Slot::flow_attachments) {
            map_of(o->parent);
        }
        if (const auto* l = alt_if<LyricSyllable>(d->content);
            l != nullptr && inside_set.count(l->extender) == 0) {
            relate_element(l->extender);
        }
        if (cell_hosted_attachment(*o) && inside_set.count(id) == 0) {
            relate_element(o->parent);
        }
    }

    // Spanners, key changes and instrument changes whose checks look at the
    // events of the changed cells by position.
    void positional(const std::map<Id, std::set<std::pair<Id, std::size_t>>>& by_flow,
                    const std::set<Id>& timelines) {
        for (const auto& [flow, cells] : by_flow) {
            const BarMap* m = map_of(flow);
            FlowFacts* f = m ? facts_of(flow) : nullptr;
            if (f == nullptr) {
                full = true;
                return;
            }
            std::set<std::size_t> bars;
            std::set<std::pair<Id, std::size_t>> staff_bars; // (staff, bar index)
            std::set<Id> staves;
            for (const auto& [staff, bar] : cells) {
                bars.insert(bar);
                staff_bars.insert({staff, bar});
                staves.insert(staff);
            }
            // R-087 trill lines starting in a changed bar of their staff;
            // INV-051 bar repeats covering a changed cell. Both name their
            // staff (spanner_staff), so the reverse index of the changed
            // staves finds them.
            for (Id staff : staves) {
                const std::vector<Id> candidates = spanners_of_staff(staff);
                for (Id sp : candidates) {
                    ObjectRef so = after.find(sp);
                    const auto* d = so ? so->get_if<SpannerData>() : nullptr;
                    if (d == nullptr || so->parent != flow || d->ends.kind != AnchorKind::time ||
                        d->staff != staff) {
                        continue;
                    }
                    const auto start = m->index_of(d->ends.start.position.bar);
                    if (const auto* trill = std::get_if<TrillLine>(&d->content);
                        trill && !trill->own_symbol && start &&
                        staff_bars.count({d->staff, *start}) != 0) {
                        spanners.insert(sp);
                        staff_bar_cell(flow, d->staff, d->ends.start.position.bar);
                    } else if (std::holds_alternative<BarRepeat>(d->content)) {
                        const auto end = m->index_of(d->ends.end.position.bar);
                        for (const auto& [st, bar] : staff_bars) {
                            // Over-approximated: from the start bar to the end bar.
                            if (st == d->staff && start && end && *start <= bar && bar <= *end) {
                                bar_repeats.insert(sp);
                            }
                        }
                    }
                }
            }
            // R-109: mid-bar global key changes in a changed bar need the
            // events of every staff there.
            const auto mid_keys = f->mid_bar_keys;
            for (const auto& [i, k] : mid_keys) {
                if (bars.count(i) != 0) {
                    key_changes.insert(k);
                    column(flow, i);
                }
            }
            // R-110: mid-bar local key changes in a changed cell's bar.
            for (Id tl : timelines) {
                ObjectRef to = after.find(tl);
                const auto* td = to ? to->get_if<StaffTimelineData>() : nullptr;
                if (td == nullptr || to->parent != flow || staves.count(td->staff) == 0) {
                    continue;
                }
                for (const auto& [i, k] : local_keys_of(tl, *m)) {
                    if (staff_bars.count({td->staff, i}) != 0) {
                        key_changes.insert(k);
                    }
                }
            }
            // R-018: mid-bar instrument changes in a changed bar need the
            // outgoing instrument's events there.
            const auto mid_changes = f->mid_bar_changes;
            for (const auto& [i, c] : mid_changes) {
                if (bars.count(i) != 0) {
                    content.instrument_changes.push_back(c);
                    column(flow, i);
                }
            }
            content.flows.push_back(flow);
        }
    }

    // SPEC-001-INV-013 (grace slots): every anchor with a grace slot needs a
    // grace position at its time, and the grace positions there are only
    // read through `-slot > positions`. Anchors the scoped checks do not
    // re-run stay valid if no grace position count of a changed cell's
    // staff decreased. Returns false when one did.
    Result<bool> graces_kept(const std::vector<IndexCell>& walked, const std::set<Id>& kept,
                             const std::vector<GraceRange>& exact, const ContentIndex& now) {
        ContentIndex then;
        JM_ASSIGN(then, detail::build_partial_index(before, maps, walked, kept, exact));
        for (const detail::GraceCount& g : detail::grace_counts(then)) {
            if (now.grace_positions(g.flow, g.staff, g.time) < g.count) {
                return false;
            }
        }
        return true;
    }

    Result<void> run(std::span<const Primitive> primitives) {
        touched = touched_by(primitives);
        for (Id id : touched) {
            if (!id.is_valid()) {
                classify_root();
            } else {
                ObjectRef b = before.find(id);
                ObjectRef a = after.find(id);
                if (a != nullptr || b != nullptr) {
                    classify(id, b, a);
                }
            }
            if (full) {
                return {};
            }
        }
        // Ownership (INV-001, INV-002), references (INV-003) and the reverse
        // index (INV-004) of the touched objects; the referrers of deleted
        // objects and of objects whose kind changed; children of deleted
        // objects that survived.
        const std::uint64_t next = after.allocator().next_value();
        for (Id id : touched) {
            if (!id.is_valid()) {
                continue;
            }
            ObjectRef a = after.find(id);
            ObjectRef b = before.find(id);
            reverse_entries(id);
            if (a != nullptr) {
                if (id.value() >= next) {
                    report(INV001, id, "ID not yet allocated by the counter");
                }
                structure_ids.insert(id);
                referrers.insert(id);
            }
            if (b != nullptr && (a == nullptr || a->kind() != b->kind())) {
                after.for_each_referrer(id, [&](Id r, std::uint32_t) { referrers.insert(r); });
            }
            if (b != nullptr && a == nullptr) {
                for (Slot slot : slots_of(b->kind())) {
                    for (Id child : *children_of(b->data, slot)) {
                        if (after.find(child) != nullptr) {
                            structure_ids.insert(child);
                        }
                    }
                }
                if (b->parent.is_valid() && after.find(b->parent) != nullptr) {
                    structure_ids.insert(b->parent);
                    const std::vector<Id>* list = children_of(after.find(b->parent)->data, b->slot);
                    if (list != nullptr && std::find(list->begin(), list->end(), id) != list->end()) {
                        report(INV002, b->parent, "child list names a missing object");
                    }
                } else if (!b->parent.is_valid() && slot_is_root(b->slot)) {
                    const auto list = after.children(Id(), b->slot);
                    if (std::find(list.begin(), list.end(), id) != list.end()) {
                        report(INV002, Id(), "child list names a missing object");
                    }
                }
            }
        }
        for (Id id : structure_ids) {
            ownership(id);
        }
        if (!out.empty()) {
            return {};
        }
        // The changed cells and their neighbours (whose grace slots at the
        // shared barline can change).
        std::set<Id> dependent;
        for (Id cell : changed_cells) {
            if (after.find(cell) == nullptr || !place_cell(cell)) {
                full = true;
                return {};
            }
            dependent.insert(cell);
            for (Id n : neighbours(cell)) {
                dependent.insert(n);
            }
        }
        if (full || !place_deleted(dependent)) {
            full = true;
            return {};
        }
        std::vector<Id> inside_list;
        for (Id cell : dependent) {
            if (!place_cell(cell)) {
                full = true;
                return {};
            }
            content.cells.push_back(cell_place.at(cell));
            cell_objects(cell, inside_list);
        }
        inside_set.insert(inside_list.begin(), inside_list.end());
        const std::set<Id>& inside = inside_set;
        for (Id id : inside_list) {
            ObjectRef o = after.find(id);
            content.rationals.push_back(id);
            if (const auto* n = o->get_if<NoteData>()) {
                content.tie_targets.push_back(id);
                if (n->tie_target.is_valid()) {
                    content.tie_sources.push_back(id);
                    content.tie_targets.push_back(n->tie_target);
                    relate_element(n->tie_target);
                }
            } else if (o->kind() == ObjectKind::attachment) {
                attachments.insert(id);
            }
        }
        // Referrers of everything whose place, kind or existence may have
        // changed: the dependent cells' objects and the touched objects.
        for (Id id : inside_list) {
            after.for_each_referrer(id, [&](Id r, std::uint32_t) { referrer(r, inside); });
        }
        for (Id id : touched) {
            if (!id.is_valid()) {
                continue;
            }
            // Containers changed only in their child lists keep their place;
            // their referrers (layouts naming a flow, ...) are unaffected.
            ObjectRef a = after.find(id);
            ObjectRef b = before.find(id);
            if (a != nullptr && b != nullptr && a->kind() == b->kind() &&
                (a->kind() == ObjectKind::flow || a->kind() == ObjectKind::staff_timeline ||
                 a->kind() == ObjectKind::cell)) {
                continue;
            }
            after.for_each_referrer(id, [&](Id r, std::uint32_t) { referrer(r, inside); });
        }
        if (full) {
            return {};
        }
        // Positional dependents of the changed cells.
        std::map<Id, std::set<std::pair<Id, std::size_t>>> by_flow;
        std::set<Id> timelines;
        for (Id cell : dependent) {
            const IndexCell& c = cell_place.at(cell);
            if (auto at = cell_bar(cell)) {
                by_flow[c.flow].insert({c.staff, at->second});
                timelines.insert(at->first);
            }
        }
        for (const DeletedCell& d : deleted) {
            by_flow[d.flow].insert({d.staff, d.bar});
            timelines.insert(d.timeline);
        }
        positional(by_flow, timelines);
        for (Id id : spanners) {
            spanner_cells(id);
        }
        for (Id id : attachments) {
            attachment_cells(id);
        }
        if (full) {
            return {};
        }
        // The partial index: the dependent and related cells (kept) and
        // their neighbours (walked), grace counts over the kept bars.
        std::set<Id> kept = dependent;
        kept.insert(related_cells.begin(), related_cells.end());
        std::set<Id> walk = kept;
        for (Id cell : kept) {
            if (!place_cell(cell)) {
                return {};
            }
            for (Id n : neighbours(cell)) {
                walk.insert(n);
            }
        }
        if (full) {
            return {};
        }
        std::vector<IndexCell> walked = in_walk_order(walk);
        std::vector<GraceRange> exact;
        if (full) {
            return {};
        }
        for (Id cell : kept) {
            const IndexCell& c = cell_place.at(cell);
            const auto at = cell_bar(cell);
            const BarMap* m = map_of(c.flow);
            if (!at || m == nullptr) {
                return {};
            }
            Rational end;
            JM_ASSIGN(end, m->start_of(at->second).add(m->duration_of(at->second)));
            exact.push_back({c.flow, c.staff, m->start_of(at->second), end});
        }
        ContentIndex index;
        JM_ASSIGN(index, detail::build_partial_index(after, maps, walked, kept, exact));
        // Grace positions of the changed cells' staves did not decrease.
        {
            std::vector<IndexCell> changed_walk;
            std::vector<GraceRange> changed_exact;
            std::set<Id> changed_walk_set;
            for (Id cell : changed_cells) {
                changed_walk_set.insert(cell);
                for (Id n : neighbours(cell)) {
                    changed_walk_set.insert(n);
                }
            }
            // T-M01-15: the cells of `after` beside a deleted cell's bar
            // (in `before` they are its neighbours, unless deleted too).
            for (const DeletedCell& d : deleted) {
                for (std::size_t j = d.bar == 0 ? 0 : d.bar - 1; j <= d.bar + 1; ++j) {
                    if (const Id c = cell_at(d.timeline, j); c.is_valid()) {
                        changed_walk_set.insert(c);
                    }
                }
            }
            changed_walk = in_walk_order(changed_walk_set);
            if (full) {
                return {};
            }
            std::set<Id> changed_kept = changed_cells;
            for (Id cell : changed_cells) {
                const IndexCell& c = cell_place.at(cell);
                const auto at = cell_bar(cell);
                const BarMap* m = map_of(c.flow);
                if (!at || m == nullptr) {
                    return {};
                }
                Rational end;
                JM_ASSIGN(end, m->start_of(at->second).add(m->duration_of(at->second)));
                changed_exact.push_back({c.flow, c.staff, m->start_of(at->second), end});
            }
            // T-M01-15: the deleted cells, walked in `before` (the grace
            // counts do not depend on the walking order).
            for (const DeletedCell& d : deleted) {
                const BarMap* m = map_of(d.flow);
                if (m == nullptr) {
                    return {};
                }
                Rational end;
                JM_ASSIGN(end, m->start_of(d.bar).add(m->duration_of(d.bar)));
                changed_walk.push_back({d.flow, d.staff, d.cell});
                changed_exact.push_back({d.flow, d.staff, m->start_of(d.bar), end});
                changed_kept.insert(d.cell);
            }
            bool kept_graces = true;
            JM_ASSIGN(kept_graces, graces_kept(changed_walk, changed_kept, changed_exact, index));
            if (!kept_graces) {
                full = true;
                return {};
            }
        }
        // The instrument changes of the players concerned (INV-006, R-018).
        {
            std::map<Id, std::set<Id>> players;
            for (Id cell : kept) {
                const IndexCell& c = cell_place.at(cell);
                ObjectRef staff = after.find(c.staff);
                ObjectRef inst = staff ? after.find(staff->parent) : nullptr;
                if (inst != nullptr) {
                    players[c.flow].insert(inst->parent);
                }
            }
            for (Id change : content.instrument_changes) {
                ObjectRef co = after.find(change);
                if (const auto* d = co ? co->get_if<InstrumentChangeData>() : nullptr) {
                    players[co->parent].insert(d->player);
                }
            }
            for (const auto& [flow, set] : players) {
                FlowFacts* f = facts_of(flow);
                if (f == nullptr) {
                    return {};
                }
                std::vector<Id>& ids = content.flow_changes[flow];
                for (Id p : set) {
                    if (auto it = f->changes_of_player.find(p); it != f->changes_of_player.end()) {
                        ids.insert(ids.end(), it->second.begin(), it->second.end());
                    }
                }
            }
        }
        // The checks, with the full validator's code.
        for (Id id : referrers) {
            references(id);
        }
        std::sort(content.tie_sources.begin(), content.tie_sources.end());
        content.tie_sources.erase(std::unique(content.tie_sources.begin(), content.tie_sources.end()),
                                  content.tie_sources.end());
        std::sort(content.tie_targets.begin(), content.tie_targets.end());
        content.tie_targets.erase(std::unique(content.tie_targets.begin(), content.tie_targets.end()),
                                  content.tie_targets.end());
        JM_TRY(detail::check_content_scope(after, maps, index, content, out));
        const std::vector<Id> attachment_list(attachments.begin(), attachments.end());
        JM_TRY(detail::check_attachments_scope(after, maps, index, attachment_list, out));
        const std::vector<Id> spanner_list(spanners.begin(), spanners.end());
        JM_TRY(detail::check_spanners_scope(after, maps, index, spanner_list, out));
        const std::vector<Id> repeat_list(bar_repeats.begin(), bar_repeats.end());
        JM_TRY(detail::check_bar_repeats_scope(after, maps, index, repeat_list, out));
        const std::vector<Id> key_list(key_changes.begin(), key_changes.end());
        JM_TRY(detail::check_key_positions_scope(after, maps, index, key_list, out));
        complete = !full;
        return {};
    }
};

} // namespace

IncrementalCache::IncrementalCache() noexcept = default;
IncrementalCache::~IncrementalCache() = default;
void IncrementalCache::clear() noexcept {
    state_.reset();
}

Result<std::optional<std::vector<Violation>>>
find_scoped_violations(const Score& before, const Score& after, std::span<const Primitive> primitives,
                       IncrementalCache* cache) noexcept {
    using R = Result<std::optional<std::vector<Violation>>>;
    return detail::guarded<R>("find_scoped_violations", [&]() -> R {
        Scoped s{before, after, detail::IncrementalCacheState::of(cache)};
        JM_TRY(s.run(primitives));
        if ((s.full || !s.complete) && s.out.empty()) {
            return std::optional<std::vector<Violation>>();
        }
        return std::optional<std::vector<Violation>>(std::move(s.out));
    });
}

Result<std::optional<std::vector<Violation>>>
find_scoped_violations(const Score& before, const Score& after,
                       std::span<const Primitive> primitives) noexcept {
    return find_scoped_violations(before, after, primitives, nullptr);
}

Result<IncrementalResult> find_incremental_violations(const Score& before, const Score& after,
                                                      std::span<const Primitive> primitives,
                                                      IncrementalCache* cache) noexcept {
    std::optional<std::vector<Violation>> scoped;
    JM_ASSIGN(scoped, find_scoped_violations(before, after, primitives, cache));
    if (scoped && scoped->empty()) {
        return IncrementalResult{{}, IncrementalRoute::scoped};
    }
    IncrementalResult result{{}, IncrementalRoute::full};
    JM_ASSIGN(result.violations, find_document_violations(after));
    return result;
}

Result<void> validate_incremental(const Score& before, const Score& after,
                                  std::span<const Primitive> primitives,
                                  IncrementalCache* cache) noexcept {
    auto v = find_incremental_violations(before, after, primitives, cache);
    if (!v) {
        return core::fail(std::move(v).error());
    }
    if (v->violations.empty()) {
        return {};
    }
    const Violation& first = v->violations.front();
    return core::fail(detail::invariant(first.invariant, first.object));
}

} // namespace jubelle::model
