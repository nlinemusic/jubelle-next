// jubelle_model (T-M01-06f): the nullify policies of layout and condensing
// references (SPEC-001-R-161) and the rules for layout data when bars are
// deleted (SPEC-001-R-119, R-162 items 2 and 3).
#include "layouts_internal.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/edit.h"

#include <algorithm>

namespace jubelle::model::detail {

using core::Result;

namespace {

bool is_nullify(RefField field) {
    return ref_field_info(field).on_delete == DeletePolicy::nullify;
}

// A working document with the primitives applied so far.
struct Work {
    Score w;
    std::vector<Primitive> out;
    Result<void> emit(Primitive p) {
        JM_ASSIGN(w, apply_primitive(w, p));
        out.push_back(std::move(p));
        return {};
    }
    Result<void> set(Id id, Property p, PropertyValue v) {
        SetPrimitive s{};
        JM_ASSIGN(s, make_set(w, id, p, std::move(v)));
        return emit(std::move(s));
    }
    Result<void> remove(Id id) {
        if (w.find(id) == nullptr) {
            return {};
        }
        std::vector<Primitive> del;
        JM_ASSIGN(del, plan_delete(w, id));
        for (Primitive& p : del) {
            JM_TRY(emit(std::move(p)));
        }
        return {};
    }
};

} // namespace

Result<LayoutNullifyPlan> layout_nullify(const Score& s, Id referrer, const std::set<Id>& gone) {
    LayoutNullifyPlan plan;
    const Object* o = s.find(referrer);
    if (o == nullptr || !is_layout(o->data)) {
        return plan;
    }
    ObjectData updated = o->data;
    rewrite_layout_refs(updated, [&](RefField field, Id t) -> std::optional<Id> {
        if (is_nullify(field) && gone.count(t) != 0) {
            return std::nullopt;
        }
        return t;
    });
    auto emit = [&](Property p, PropertyValue before, PropertyValue after) {
        if (!(before == after)) {
            plan.sets.push_back(SetPrimitive{referrer, p, std::move(before), std::move(after)});
        }
    };
    if (const auto* now = std::get_if<LayoutData>(&updated)) {
        const auto& was = std::get<LayoutData>(o->data);
        emit(Property::layout_players, was.players, now->players);
        emit(Property::layout_hidden_flows, was.hidden_flows, now->hidden_flows);
        emit(Property::layout_new_page_flows, was.new_page_flows, now->new_page_flows);
        emit(Property::layout_system_item_players, was.system_item_players,
             now->system_item_players);
    } else if (const auto* g = std::get_if<CondensingGroupData>(&updated)) {
        // [confirm] A group left with fewer than 2 players is deleted.
        if (g->players.size() < 2) {
            plan.delete_referrer = true;
            plan.sets.clear();
            return plan;
        }
        emit(Property::condensing_group_players, std::get<CondensingGroupData>(o->data).players,
             g->players);
    } else if (const auto* c = std::get_if<CondensingChangeData>(&updated)) {
        // [confirm] A change left with neither group nor player is deleted.
        if (!c->group.is_valid() && c->players.empty()) {
            plan.delete_referrer = true;
            plan.sets.clear();
            return plan;
        }
        emit(Property::condensing_change_players, std::get<CondensingChangeData>(o->data).players,
             c->players);
    }
    return plan;
}

Result<std::vector<Primitive>>
plan_layouts_in_deleted_bars(const Score& s, Id flow, const BarMap& map,
                             const std::set<std::size_t>& deleted) {
    Work work{s, {}};
    // The index of a bar of this flow, or nullopt for bars of other flows.
    auto at = [&](Id bar) { return map.index_of(bar); };
    auto is_deleted = [&](Id bar) {
        auto i = at(bar);
        return i && deleted.count(*i) != 0;
    };
    // The first surviving bar after the run containing index i, or nullopt.
    auto after_run = [&](std::size_t i) -> std::optional<std::size_t> {
        std::size_t j = i;
        while (j < map.size() && deleted.count(j) != 0) {
            ++j;
        }
        return j < map.size() ? std::optional<std::size_t>(j) : std::nullopt;
    };
    // The last surviving bar before the run containing index i, or nullopt.
    auto before_run = [&](std::size_t i) -> std::optional<std::size_t> {
        std::size_t j = i;
        while (deleted.count(j) != 0) {
            if (j == 0) {
                return std::nullopt;
            }
            --j;
        }
        return j;
    };
    std::size_t last_alive = map.size();
    for (std::size_t i = map.size(); i > 0; --i) {
        if (deleted.count(i - 1) == 0) {
            last_alive = i - 1;
            break;
        }
    }
    if (last_alive == map.size()) {
        return core::fail(precondition_at("plan_delete_bars: every bar", flow));
    }

    for (Id layout : s.children(Id(), Slot::score_layouts)) {
        const auto* ld = std::get_if<LayoutData>(&s.find(layout)->data);
        if (ld == nullptr) {
            continue;
        }
        // Layout marks.
        for (Id m : ld->marks) {
            const Object* mo = work.w.find(m);
            const auto* md = mo ? std::get_if<LayoutMarkData>(&mo->data) : nullptr;
            if (md == nullptr) {
                continue;
            }
            auto point = [&](Id bar, auto make, auto same) -> Result<void> {
                if (!is_deleted(bar)) {
                    return {};
                }
                const std::size_t dest = after_run(*at(bar)).value_or(last_alive);
                const Id dest_bar = map.bar_at(dest);
                // R-162 item 3: one of the same kind already at the
                // destination makes the moved one deleted.
                for (Id other : std::get<LayoutData>(work.w.find(layout)->data).marks) {
                    const auto* od = std::get_if<LayoutMarkData>(&work.w.find(other)->data);
                    if (other != m && od != nullptr && same(od->content, dest_bar)) {
                        return work.remove(m);
                    }
                }
                return work.set(m, Property::layout_mark_content, LayoutMarkContent(make(dest_bar)));
            };
            auto range = [&](Id start, Id end, auto make) -> Result<void> {
                const auto a = at(start);
                const auto b = at(end);
                if (!a || !b || (deleted.count(*a) == 0 && deleted.count(*b) == 0)) {
                    return {};
                }
                std::optional<std::size_t> first;
                std::optional<std::size_t> last;
                for (std::size_t i = *a; i <= *b && i < map.size(); ++i) {
                    if (deleted.count(i) == 0) {
                        if (!first) {
                            first = i;
                        }
                        last = i;
                    }
                }
                if (!first) {
                    return work.remove(m);
                }
                return work.set(m, Property::layout_mark_content,
                                LayoutMarkContent(make(map.bar_at(*first), map.bar_at(*last))));
            };
            const LayoutMarkContent content = md->content;
            Result<void> r = std::visit(
                [&](const auto& c) -> Result<void> {
                    using C = std::remove_cvref_t<decltype(c)>;
                    if constexpr (std::is_same_v<C, LayoutBreak>) {
                        return point(
                            c.bar,
                            [&](Id b) {
                                LayoutBreak moved = c;
                                moved.bar = b;
                                return moved;
                            },
                            [&](const LayoutMarkContent& o, Id b) {
                                const auto* x = std::get_if<LayoutBreak>(&o);
                                return x != nullptr && x->bar == b && x->kind == c.kind;
                            });
                    } else if constexpr (std::is_same_v<C, MultiBarRestBreak>) {
                        return point(
                            c.bar, [](Id b) { return MultiBarRestBreak{b}; },
                            [](const LayoutMarkContent& o, Id b) {
                                const auto* x = std::get_if<MultiBarRestBreak>(&o);
                                return x != nullptr && x->bar == b;
                            });
                    } else if constexpr (std::is_same_v<C, SystemLock> ||
                                         std::is_same_v<C, KeepTogether> ||
                                         std::is_same_v<C, BarsPerSystem> ||
                                         std::is_same_v<C, StaffVisibilityRange>) {
                        return range(c.start, c.end, [&](Id a, Id b) {
                            C clipped = c;
                            clipped.start = a;
                            clipped.end = b;
                            return clipped;
                        });
                    } else {
                        // Width factors, system visibility overrides and
                        // spacers go with their bar (mark_bar: cascade).
                        return {};
                    }
                },
                content);
            JM_TRY(r);
        }
        // Frames placed before a deleted bar [confirm].
        for (Id f : ld->frames) {
            const Object* fo = work.w.find(f);
            const auto* fd = fo ? std::get_if<FrameData>(&fo->data) : nullptr;
            if (fd == nullptr || fd->placement.position != FramePosition::before_bar ||
                !is_deleted(fd->placement.bar)) {
                continue;
            }
            FramePlacement moved;
            if (auto dest = after_run(*at(fd->placement.bar))) {
                moved.position = FramePosition::before_bar;
                moved.bar = map.bar_at(*dest);
            } else {
                moved.position = FramePosition::after_flow_end;
                moved.flow = flow;
            }
            JM_TRY(work.set(f, Property::frame_placement, moved));
        }
        // Condensing changes [confirm].
        for (Id c : ld->condensing_changes) {
            const Object* co = work.w.find(c);
            const auto* found = co ? std::get_if<CondensingChangeData>(&co->data) : nullptr;
            if (found == nullptr) {
                continue;
            }
            // A copy: the primitives below replace the working document.
            const CondensingChangeData value = *found;
            const CondensingChangeData* cd = &value;
            const bool start_gone = is_deleted(cd->position.bar);
            const bool end_gone = cd->end && is_deleted(cd->end->bar);
            if (!start_gone && !end_gone) {
                continue;
            }
            if (cd->end) {
                // R-162 item 2: a range is clipped.
                Anchor start = cd->position;
                Anchor end = *cd->end;
                if (start_gone) {
                    auto dest = after_run(*at(start.bar));
                    if (!dest) {
                        JM_TRY(work.remove(c));
                        continue;
                    }
                    start = Anchor{map.bar_at(*dest), Rational(), 0};
                }
                if (end_gone) {
                    auto dest = before_run(*at(end.bar));
                    if (!dest) {
                        JM_TRY(work.remove(c));
                        continue;
                    }
                    end = Anchor{map.bar_at(*dest), map.duration_of(*dest), 0};
                }
                auto a = map.instant(start);
                auto b = map.instant(end);
                if (!a || !b || !(*a < *b)) {
                    JM_TRY(work.remove(c));
                    continue;
                }
                if (start != cd->position) {
                    JM_TRY(work.set(c, Property::condensing_change_position, start));
                }
                if (end != *cd->end) {
                    JM_TRY(work.set(c, Property::condensing_change_end, std::optional<Anchor>(end)));
                }
                continue;
            }
            // R-162 item 3: a point anchor moves to the start of the first
            // bar after the run, else to the end of the flow.
            Anchor dest;
            if (auto i = after_run(*at(cd->position.bar))) {
                dest = Anchor{map.bar_at(*i), Rational(), 0};
            } else {
                dest = Anchor{map.bar_at(last_alive), map.duration_of(last_alive), 0};
            }
            bool clash = false;
            for (Id other : std::get<LayoutData>(work.w.find(layout)->data).condensing_changes) {
                const auto* od = std::get_if<CondensingChangeData>(&work.w.find(other)->data);
                if (other != c && od != nullptr && !od->end && od->position == dest &&
                    od->group == cd->group && od->players == cd->players) {
                    clash = true;
                }
            }
            if (clash) {
                JM_TRY(work.remove(c));
            } else {
                JM_TRY(work.set(c, Property::condensing_change_position, dest));
            }
        }
    }
    return std::move(work.out);
}

} // namespace jubelle::model::detail
