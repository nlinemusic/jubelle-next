// jubelle_model (T-M01-06g): queries and planners for the Jubelle-specific
// records (jubelle/model/jubelle.h): linked-passage queries (SPEC-141-R-16,
// R-17), articulation-playback resolution (SPEC-001-R-137, R-139), the
// repeats overview (R-140), dismissal staleness (R-142), style levels and
// engraving-rule precedence (R-115, R-143, R-145, R-146), page-turn break
// removal (R-147) and Apply Part Layout (R-148).
#include "jubelle_internal.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/edit.h"

#include <algorithm>
#include <tuple>

namespace jubelle::model {

using core::Result;

namespace {

template <class T>
const T* data_of(const Score& s, Id id) {
    const Object* o = s.find(id);
    return o ? std::get_if<T>(&o->data) : nullptr;
}

Id flow_of(const Score& s, Id id) {
    const Object* o = s.find(id);
    while (o != nullptr && o->kind() != ObjectKind::flow) {
        o = o->parent.is_valid() ? s.find(o->parent) : nullptr;
    }
    return o == nullptr ? Id() : o->id;
}

// The flow-time range of a passage.
Result<std::pair<Rational, Rational>> passage_range(const Score& s, const BarMap& m, Id passage) {
    const auto* p = data_of<LinkPassageData>(s, passage);
    if (p == nullptr) {
        return core::fail(detail::precondition_at("passage", passage));
    }
    Rational a;
    Rational b;
    JM_ASSIGN(a, m.flow_time(p->start));
    JM_ASSIGN(b, m.flow_time(p->end));
    return std::make_pair(a, b);
}

std::vector<Id> passages_of_group(const Score& s, Id group) {
    std::vector<Id> out;
    for (Id p : s.children(group, Slot::link_group_leader)) {
        out.push_back(p);
    }
    for (Id f : s.children(group, Slot::link_group_followers)) {
        for (Id p : s.children(f, Slot::link_follower_passage)) {
            out.push_back(p);
        }
    }
    return out;
}

// Where an element sounds: its flow, staff, voice (0 = all) and flow time.
struct Place {
    Id flow;
    Id staff;
    std::int64_t voice = 0;
    Rational time;
};

std::optional<Place> place_of(const Score& s, const ContentIndex& index, Id element) {
    auto event_place = [&](Id event) -> std::optional<Place> {
        const EventPlace* ep = index.find(event);
        if (ep == nullptr) {
            return std::nullopt;
        }
        return Place{ep->flow, ep->staff, ep->voice_number, ep->flow_start};
    };
    const Object* o = s.find(element);
    if (o == nullptr) {
        return std::nullopt;
    }
    auto time_at = [&](Id flow, const Anchor& a) -> std::optional<Rational> {
        auto m = BarMap::build(s, flow);
        if (!m) {
            return std::nullopt;
        }
        auto t = m->flow_time(a);
        return t ? std::optional<Rational>(*t) : std::nullopt;
    };
    switch (o->kind()) {
    case ObjectKind::event:
        return event_place(element);
    case ObjectKind::note:
        return event_place(index.event_of_note(element));
    case ObjectKind::attachment: {
        const Object* host = s.find(o->parent);
        if (host == nullptr) {
            return std::nullopt;
        }
        if (host->kind() == ObjectKind::event) {
            return event_place(host->id);
        }
        if (host->kind() == ObjectKind::note) {
            return event_place(index.event_of_note(host->id));
        }
        const auto& a = std::get<AttachmentData>(o->data);
        if (const auto* tl = std::get_if<StaffTimelineData>(&host->data)) {
            auto t = time_at(host->parent, a.position);
            if (!t) {
                return std::nullopt;
            }
            return Place{host->parent, tl->staff, a.voice.value_or(0), *t};
        }
        return std::nullopt;
    }
    case ObjectKind::spanner: {
        const auto& sp = std::get<SpannerData>(o->data);
        if (sp.ends.kind == AnchorKind::note) {
            return event_place(index.event_of_note(sp.ends.start.element));
        }
        if (sp.ends.kind == AnchorKind::event) {
            return event_place(sp.ends.start.element);
        }
        auto t = time_at(o->parent, sp.ends.start.position);
        if (!t) {
            return std::nullopt;
        }
        return Place{o->parent, sp.staff, sp.voice.value_or(0), *t};
    }
    default:
        return std::nullopt;
    }
}

const PlaybackParam* find_param(const PlaybackOverrides& block, std::string_view id) {
    for (const PlaybackParam& p : block) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

const ArticulationOverrideBlock* find_block(const std::vector<ArticulationOverrideBlock>& blocks,
                                            std::string_view articulation) {
    for (const ArticulationOverrideBlock& b : blocks) {
        if (b.articulation == articulation) {
            return &b;
        }
    }
    return nullptr;
}

// Work with primitives applied as they are planned.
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
        if (s.old_value == s.new_value) {
            return {};
        }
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
    Result<Id> create(Id parent, Slot slot, ObjectData data) {
        const Id id = Id::from_value(w.allocator().next_value());
        JM_TRY(emit(AllocateIdsPrimitive{1}));
        const std::size_t at = w.children(parent, slot).size();
        JM_TRY(emit(CreatePrimitive{parent, slot, at, {Object{id, parent, slot, std::move(data)}}}));
        return id;
    }
};

// The staves a layout shows, in player, instrument and staff order.
std::vector<Id> layout_staves(const Score& s, const LayoutData& l) {
    std::vector<Id> out;
    for (Id p : l.players) {
        for (Id i : s.children(p, Slot::player_instruments)) {
            for (Id st : s.children(i, Slot::instrument_staves)) {
                out.push_back(st);
            }
        }
    }
    return out;
}

bool player_in_group(const Score& s, Id group, Id player) {
    const auto* g = data_of<PlayerGroupData>(s, group);
    if (g == nullptr) {
        return false;
    }
    if (std::find(g->members.begin(), g->members.end(), player) != g->members.end()) {
        return true;
    }
    for (Id sub : g->subgroups) {
        if (player_in_group(s, sub, player)) {
            return true;
        }
    }
    return false;
}

} // namespace

// --- Linked passages ------------------------------------------------------------------------

CategorySet effective_categories(const LinkGroupData& group,
                                 const LinkFollowerData& follower) noexcept {
    return follower.categories.value_or(group.categories);
}

Result<Rational> passage_duration(const Score& score, Id passage) noexcept {
    return detail::guarded<Result<Rational>>("passage_duration", [&]() -> Result<Rational> {
        const Id flow = flow_of(score, passage);
        if (!detail::is_link_passage(score, passage) || !flow.is_valid()) {
            return core::fail(detail::precondition_at("passage_duration", passage));
        }
        BarMap m;
        JM_ASSIGN(m, BarMap::build(score, flow));
        std::pair<Rational, Rational> r;
        JM_ASSIGN(r, passage_range(score, m, passage));
        return r.second.subtract(r.first);
    });
}

Result<bool> rhythm_paused(const Score& score, Id group) noexcept {
    return detail::guarded<Result<bool>>("rhythm_paused", [&]() -> Result<bool> {
        const Object* g = score.find(group);
        if (g == nullptr || g->kind() != ObjectKind::link_group) {
            return core::fail(detail::precondition_at("rhythm_paused", group));
        }
        std::optional<Rational> first;
        for (Id p : passages_of_group(score, group)) {
            Rational d;
            JM_ASSIGN(d, passage_duration(score, p));
            if (first && !(*first == d)) {
                return true;
            }
            first = d;
        }
        return false;
    });
}

Result<std::vector<Id>> passages_intersecting(const Score& score, Id flow, Id staff,
                                              const std::vector<std::int64_t>& voices,
                                              Rational start, Rational end) noexcept {
    return detail::guarded<Result<std::vector<Id>>>(
        "passages_intersecting", [&]() -> Result<std::vector<Id>> {
            const auto* fd = data_of<FlowData>(score, flow);
            if (fd == nullptr) {
                return core::fail(detail::precondition_at("passages_intersecting", flow));
            }
            BarMap m;
            JM_ASSIGN(m, BarMap::build(score, flow));
            std::vector<std::pair<Rational, Id>> hits;
            for (Id g : fd->link_groups) {
                for (Id p : passages_of_group(score, g)) {
                    const auto* pd = data_of<LinkPassageData>(score, p);
                    if (pd == nullptr || pd->staff != staff) {
                        continue;
                    }
                    const bool voice = std::any_of(voices.begin(), voices.end(), [&](std::int64_t v) {
                        return std::find(pd->voices.begin(), pd->voices.end(), v) != pd->voices.end();
                    });
                    auto r = passage_range(score, m, p);
                    if (!voice || !r) {
                        continue;
                    }
                    if (r->first < end && start < r->second) {
                        hits.emplace_back(r->first, p);
                    }
                }
            }
            std::sort(hits.begin(), hits.end());
            std::vector<Id> out;
            for (const auto& h : hits) {
                out.push_back(h.second);
            }
            return out;
        });
}

Result<LinkRole> link_role(const Score& score, Id element) noexcept {
    return detail::guarded<Result<LinkRole>>("link_role", [&]() -> Result<LinkRole> {
        if (score.find(element) == nullptr) {
            return core::fail(detail::precondition_at("link_role", element));
        }
        LinkRole role;
        ContentIndex index;
        JM_ASSIGN(index, ContentIndex::build(score));
        auto place = place_of(score, index, element);
        if (!place) {
            return role;
        }
        // A point query: the passage whose [start, end) holds the time.
        BarMap m;
        JM_ASSIGN(m, BarMap::build(score, place->flow));
        const auto* fd = data_of<FlowData>(score, place->flow);
        for (Id g : fd->link_groups) {
            for (Id p : passages_of_group(score, g)) {
                const auto* pd = data_of<LinkPassageData>(score, p);
                auto r = passage_range(score, m, p);
                if (pd == nullptr || !r || pd->staff != place->staff ||
                    place->time < r->first || !(place->time < r->second)) {
                    continue;
                }
                if (place->voice != 0 &&
                    std::find(pd->voices.begin(), pd->voices.end(), place->voice) ==
                        pd->voices.end()) {
                    continue;
                }
                const Object* po = score.find(p);
                role.group = g;
                if (po->slot == Slot::link_group_leader) {
                    role.kind = LinkRoleKind::leader;
                    return role;
                }
                role.kind = LinkRoleKind::follower;
                role.follower = po->parent;
                const auto& f = std::get<LinkFollowerData>(score.find(po->parent)->data);
                for (const OwnMark& mk : f.own_marks) {
                    if (mk.element == element) {
                        role.own = mk.categories;
                    }
                }
                role.guessed = std::binary_search(f.guessed_notes.begin(), f.guessed_notes.end(),
                                                  element);
                return role;
            }
        }
        return role;
    });
}

// --- Articulation playback ------------------------------------------------------------------

Result<ResolvedPlayback> resolve_articulation_playback(const Score& score, Id element,
                                                       std::string_view articulation,
                                                       std::string_view parameter) noexcept {
    return detail::guarded<Result<ResolvedPlayback>>(
        "resolve_articulation_playback", [&]() -> Result<ResolvedPlayback> {
            const Object* o = score.find(element);
            const PlaybackOverrides* own = nullptr;
            if (o != nullptr) {
                if (const auto* a = std::get_if<AttachmentData>(&o->data)) {
                    own = &a->playback;
                } else if (const auto* sp = std::get_if<SpannerData>(&o->data)) {
                    own = &sp->playback;
                }
            }
            if (own == nullptr) {
                return core::fail(detail::precondition_at("resolve_articulation_playback", element));
            }
            // (1) The element's own override block.
            if (const PlaybackParam* p = find_param(*own, parameter)) {
                return ResolvedPlayback{p->value, PlaybackLevel::element, element};
            }
            ContentIndex index;
            JM_ASSIGN(index, ContentIndex::build(score));
            auto place = place_of(score, index, element);
            const Object* staff = place ? score.find(place->staff) : nullptr;
            if (staff == nullptr) {
                return core::fail(detail::precondition_at("resolve_articulation_playback", element));
            }
            const Id instrument = staff->parent;
            // (2) Playback passages of the instrument covering the time: the
            // later-starting one with a block for this kind wins.
            BarMap m;
            JM_ASSIGN(m, BarMap::build(score, place->flow));
            std::optional<std::pair<Rational, Id>> best;
            const ArticulationOverrideBlock* best_block = nullptr;
            for (Id sid : score.children(place->flow, Slot::flow_spanners)) {
                const auto* sd = data_of<SpannerData>(score, sid);
                const auto* pp = sd ? std::get_if<PlaybackPassage>(&sd->content) : nullptr;
                if (pp == nullptr || pp->instrument != instrument) {
                    continue;
                }
                auto a = m.flow_time(sd->ends.start.position);
                auto b = m.flow_time(sd->ends.end.position);
                if (!a || !b || place->time < *a || !(place->time < *b)) {
                    continue;
                }
                const ArticulationOverrideBlock* block = find_block(pp->blocks, articulation);
                if (block == nullptr) {
                    continue;
                }
                if (!best || best->first < *a || (best->first == *a && best->second < sid)) {
                    best = std::make_pair(*a, sid);
                    best_block = block;
                }
            }
            if (best_block != nullptr) {
                if (const PlaybackParam* p = find_param(best_block->parameters, parameter)) {
                    return ResolvedPlayback{p->value, PlaybackLevel::passage, best->second};
                }
            }
            // (3) The instrument level, (4) the score level.
            auto level = [&](Id inst) -> std::optional<ResolvedPlayback> {
                for (Id r : score.children(Id(), Slot::score_articulation_playback)) {
                    const auto* d = data_of<ArticulationPlaybackData>(score, r);
                    if (d == nullptr || d->instrument != inst) {
                        continue;
                    }
                    if (const auto* b = find_block(d->blocks, articulation)) {
                        if (const PlaybackParam* p = find_param(b->parameters, parameter)) {
                            return ResolvedPlayback{p->value,
                                                    inst.is_valid() ? PlaybackLevel::instrument
                                                                    : PlaybackLevel::score,
                                                    r};
                        }
                    }
                }
                return std::nullopt;
            };
            if (auto r = level(instrument)) {
                return *r;
            }
            if (auto r = level(Id())) {
                return *r;
            }
            return ResolvedPlayback{};
        });
}

Result<std::optional<Rational>> dynamic_level(const Score& score, Id instrument,
                                              std::string_view dynamic) noexcept {
    return detail::guarded<Result<std::optional<Rational>>>(
        "dynamic_level", [&]() -> Result<std::optional<Rational>> {
            const auto* inst = data_of<InstrumentData>(score, instrument);
            if (inst == nullptr) {
                return core::fail(detail::precondition_at("dynamic_level", instrument));
            }
            std::optional<Rational> base;
            Rational trim;
            for (Id r : score.children(Id(), Slot::score_articulation_playback)) {
                const auto* d = data_of<ArticulationPlaybackData>(score, r);
                if (d == nullptr) {
                    continue;
                }
                if (!d->instrument.is_valid()) {
                    for (const DynamicLevel& l : d->dynamic_levels) {
                        if (l.family == inst->family && l.dynamic == dynamic) {
                            base = l.decibels;
                        }
                    }
                } else if (d->instrument == instrument && d->dynamic_trim) {
                    trim = *d->dynamic_trim;
                }
            }
            if (!base) {
                return std::optional<Rational>();
            }
            Rational sum;
            JM_ASSIGN(sum, base->add(trim));
            return std::optional<Rational>(sum);
        });
}

// --- Repeat switches ------------------------------------------------------------------------

Result<std::vector<RepeatSwitch>> repeat_switches(const Score& score, Id flow) noexcept {
    return detail::guarded<Result<std::vector<RepeatSwitch>>>(
        "repeat_switches", [&]() -> Result<std::vector<RepeatSwitch>> {
            const auto* fd = data_of<FlowData>(score, flow);
            if (fd == nullptr) {
                return core::fail(detail::precondition_at("repeat_switches", flow));
            }
            BarMap m;
            JM_ASSIGN(m, BarMap::build(score, flow));
            // (bar index, rank, ID): voltas at their first bar, end repeats at
            // their bar's end, jumps at their position [confirm].
            std::vector<std::tuple<std::size_t, int, Id, RepeatSwitch>> rows;
            for (std::size_t i = 0; i < m.size(); ++i) {
                const auto* b = data_of<BarData>(score, m.bar_at(i));
                if (b != nullptr && b->end_repeat) {
                    rows.emplace_back(i, 1, m.bar_at(i),
                                      RepeatSwitch{m.bar_at(i), ObjectKind::bar, b->end_repeat->play});
                }
            }
            for (Id sid : fd->spanners) {
                const auto* sd = data_of<SpannerData>(score, sid);
                const auto* v = sd ? std::get_if<Volta>(&sd->content) : nullptr;
                auto i = v ? m.index_of(sd->ends.start.position.bar) : std::nullopt;
                if (i) {
                    rows.emplace_back(*i, 0, sid, RepeatSwitch{sid, ObjectKind::spanner, v->play});
                }
            }
            for (Id jid : fd->jumps) {
                const auto* j = data_of<JumpData>(score, jid);
                auto i = j ? m.index_of(j->position.bar) : std::nullopt;
                if (i) {
                    rows.emplace_back(*i, 2, jid, RepeatSwitch{jid, ObjectKind::jump, j->play});
                }
            }
            std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
                return std::tie(std::get<0>(a), std::get<1>(a), std::get<2>(a)) <
                       std::tie(std::get<0>(b), std::get<1>(b), std::get<2>(b));
            });
            std::vector<RepeatSwitch> out;
            for (const auto& r : rows) {
                out.push_back(std::get<3>(r));
            }
            return out;
        });
}

Result<std::vector<Primitive>> plan_set_repeat_switches(const Score& score, Id flow,
                                                        bool play) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_set_repeat_switches", [&]() -> Result<std::vector<Primitive>> {
            std::vector<RepeatSwitch> rows;
            JM_ASSIGN(rows, repeat_switches(score, flow));
            Work work{score, {}};
            for (const RepeatSwitch& r : rows) {
                if (r.play == play) {
                    continue;
                }
                const Object* o = work.w.find(r.object);
                if (const auto* b = std::get_if<BarData>(&o->data)) {
                    EndRepeat e = *b->end_repeat;
                    e.play = play;
                    JM_TRY(work.set(r.object, Property::bar_end_repeat, std::optional<EndRepeat>(e)));
                } else if (const auto* sd = std::get_if<SpannerData>(&o->data)) {
                    Volta v = std::get<Volta>(sd->content);
                    v.play = play;
                    JM_TRY(work.set(r.object, Property::spanner_content, SpannerContent(v)));
                } else {
                    JM_TRY(work.set(r.object, Property::jump_play, play));
                }
            }
            return std::move(work.out);
        });
}

// --- Dismissals -----------------------------------------------------------------------------

bool dismissal_is_stale(const DismissalData& dismissal, std::string_view fingerprint,
                        std::int64_t check_version) noexcept {
    return dismissal.fingerprint != fingerprint || dismissal.check_version != check_version;
}

// --- Style and engraving rules --------------------------------------------------------------

const StyleValue* find_setting(const StyleSettings& settings, std::string_view id) noexcept {
    auto it = std::lower_bound(settings.begin(), settings.end(), id,
                               [](const StyleSetting& s, std::string_view k) { return s.id < k; });
    return it != settings.end() && it->id == id ? &it->value : nullptr;
}

Id score_style(const Score& score) noexcept {
    auto list = score.children(Id(), Slot::score_style);
    return list.empty() ? Id() : list.front();
}

Id layout_style(const Score& score, Id layout) noexcept {
    auto list = score.children(layout, Slot::layout_style);
    return list.empty() ? Id() : list.front();
}

bool layout_in_scope(const LayoutScope& scope, Id layout, LayoutKind kind) noexcept {
    switch (scope.kind) {
    case LayoutScopeKind::all:
        return true;
    case LayoutScopeKind::score_only:
        return kind == LayoutKind::full_score;
    case LayoutScopeKind::parts_only:
        return kind == LayoutKind::part;
    case LayoutScopeKind::explicit_set:
        return std::binary_search(scope.layouts.begin(), scope.layouts.end(), layout);
    }
    return false;
}

Result<std::optional<Id>> winning_engraving_rule(const Score& score, Id layout, Id instrument,
                                                 std::string_view target,
                                                 std::string_view setting) noexcept {
    return detail::guarded<Result<std::optional<Id>>>(
        "winning_engraving_rule", [&]() -> Result<std::optional<Id>> {
            const auto* l = data_of<LayoutData>(score, layout);
            if (l == nullptr) {
                return core::fail(detail::precondition_at("winning_engraving_rule", layout));
            }
            const auto* inst = data_of<InstrumentData>(score, instrument);
            const Object* io = score.find(instrument);
            std::optional<Id> best;
            int best_rank = -1;
            for (Id r : score.children(Id(), Slot::score_engraving_rules)) {
                const auto* d = data_of<EngravingRuleData>(score, r);
                if (d == nullptr || !d->enabled || d->target != target || d->setting != setting ||
                    !layout_in_scope(d->layouts, layout, l->kind)) {
                    continue;
                }
                int rank = -1;
                switch (d->scope.kind) {
                case RuleScopeKind::whole_score:
                    rank = 0;
                    break;
                case RuleScopeKind::player_group:
                    rank = inst && player_in_group(score, d->scope.group, io->parent) ? 1 : -1;
                    break;
                case RuleScopeKind::family:
                    rank = inst && inst->family == d->scope.family ? 1 : -1;
                    break;
                case RuleScopeKind::instrument_type:
                    rank = inst && inst->type_id == d->scope.instrument_type ? 2 : -1;
                    break;
                case RuleScopeKind::instrument:
                    rank = inst && d->scope.instrument == instrument ? 3 : -1;
                    break;
                }
                // Narrower scope wins; at equal scope, the later rule.
                if (rank >= 0 && rank >= best_rank) {
                    best = r;
                    best_rank = rank;
                }
            }
            return best;
        });
}

Result<StyleLevels> style_levels(const Score& score, Id layout, Id instrument,
                                 std::string_view target, std::string_view setting) noexcept {
    return detail::guarded<Result<StyleLevels>>("style_levels", [&]() -> Result<StyleLevels> {
        StyleLevels out;
        std::optional<Id> rule;
        JM_ASSIGN(rule, winning_engraving_rule(score, layout, instrument, target, setting));
        if (const auto* st = data_of<StyleData>(score, layout_style(score, layout))) {
            if (const StyleValue* v = find_setting(st->settings, setting)) {
                out.levels.layout_style = *v;
                out.layout_style = layout_style(score, layout);
            }
        }
        if (rule) {
            out.levels.engraving_rule = std::get<EngravingRuleData>(score.find(*rule)->data).value;
            out.engraving_rule = *rule;
        }
        if (const auto* st = data_of<StyleData>(score, score_style(score))) {
            if (const StyleValue* v = find_setting(st->settings, setting)) {
                out.levels.score_style = *v;
                out.score_style = score_style(score);
            }
        }
        out.applied_style = newest_applied_style(score);
        return out;
    });
}

Id newest_applied_style(const Score& score) noexcept {
    auto list = score.children(Id(), Slot::score_applied_styles);
    return list.empty() ? Id() : list.back();
}

// --- Page-turn breaks and Apply Part Layout -------------------------------------------------

Result<std::vector<Primitive>> plan_remove_page_turn_breaks(const Score& score,
                                                            Id layout) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_remove_page_turn_breaks", [&]() -> Result<std::vector<Primitive>> {
            std::vector<Id> layouts;
            if (layout.is_valid()) {
                if (data_of<LayoutData>(score, layout) == nullptr) {
                    return core::fail(detail::precondition_at("plan_remove_page_turn_breaks", layout));
                }
                layouts.push_back(layout);
            } else {
                for (Id l : score.children(Id(), Slot::score_layouts)) {
                    layouts.push_back(l);
                }
            }
            Work work{score, {}};
            for (Id l : layouts) {
                const std::vector<Id> marks(score.children(l, Slot::layout_marks).begin(),
                                            score.children(l, Slot::layout_marks).end());
                for (Id mk : marks) {
                    const auto* d = data_of<LayoutMarkData>(score, mk);
                    const auto* b = d ? std::get_if<LayoutBreak>(&d->content) : nullptr;
                    if (b != nullptr && b->origin == BreakOrigin::page_turn_tool) {
                        JM_TRY(work.remove(mk));
                    }
                }
            }
            return std::move(work.out);
        });
}

Result<std::vector<Primitive>> plan_apply_part_layout(const Score& score, Id source,
                                                      const std::vector<Id>& destinations) noexcept {
    return detail::guarded<Result<std::vector<Primitive>>>(
        "plan_apply_part_layout", [&]() -> Result<std::vector<Primitive>> {
            const auto* src = data_of<LayoutData>(score, source);
            if (src == nullptr) {
                return core::fail(detail::precondition_at("plan_apply_part_layout", source));
            }
            for (Id d : destinations) {
                if (d == source || data_of<LayoutData>(score, d) == nullptr) {
                    return core::fail(detail::precondition_at("plan_apply_part_layout", d));
                }
            }
            auto copied = [](const LayoutMarkContent& c) {
                switch (kind_of(c)) {
                case LayoutMarkKind::layout_break:
                case LayoutMarkKind::system_lock:
                case LayoutMarkKind::keep_together:
                case LayoutMarkKind::bars_per_system:
                case LayoutMarkKind::width_factor:
                case LayoutMarkKind::staff_spacer:
                    return true;
                default:
                    return false;
                }
            };
            auto page_or_spacing = [](const std::string& id) {
                return id.rfind("page.", 0) == 0 || id.rfind("spacing.", 0) == 0;
            };
            const std::vector<Id> src_staves = layout_staves(score, *src);
            std::vector<LayoutMarkContent> src_marks;
            for (Id mk : score.children(source, Slot::layout_marks)) {
                if (const auto* d = data_of<LayoutMarkData>(score, mk); d && copied(d->content)) {
                    src_marks.push_back(d->content);
                }
            }
            StyleSettings src_style;
            if (const auto* st = data_of<StyleData>(score, layout_style(score, source))) {
                for (const StyleSetting& s : st->settings) {
                    if (page_or_spacing(s.id)) {
                        src_style.push_back(s);
                    }
                }
            }
            Work work{score, {}};
            for (Id dest : destinations) {
                const LayoutData dd = std::get<LayoutData>(work.w.find(dest)->data);
                const std::vector<Id> staves = layout_staves(work.w, dd);
                const bool spacers = staves.size() == src_staves.size();
                // Remove the destination's records of the copied kinds.
                const std::vector<Id> marks(work.w.children(dest, Slot::layout_marks).begin(),
                                            work.w.children(dest, Slot::layout_marks).end());
                for (Id mk : marks) {
                    const auto* d = data_of<LayoutMarkData>(work.w, mk);
                    if (d == nullptr || !copied(d->content) ||
                        (!spacers && kind_of(d->content) == LayoutMarkKind::staff_spacer)) {
                        continue;
                    }
                    JM_TRY(work.remove(mk));
                }
                for (LayoutMarkContent c : src_marks) {
                    if (auto* b = std::get_if<LayoutBreak>(&c)) {
                        b->origin = BreakOrigin::apply_part_layout;
                    }
                    if (auto* sp = std::get_if<StaffSpacer>(&c)) {
                        if (!spacers) {
                            continue;
                        }
                        auto it = std::find(src_staves.begin(), src_staves.end(), sp->staff);
                        if (it == src_staves.end()) {
                            continue;
                        }
                        sp->staff = staves[static_cast<std::size_t>(it - src_staves.begin())];
                    }
                    JM_TRY(work.create(dest, Slot::layout_marks, LayoutMarkData{c}));
                }
                JM_TRY(work.set(dest, Property::layout_page_setup, src->page_setup));
                // Page and spacing style values [confirm].
                StyleSettings merged;
                const Id dst_style = layout_style(work.w, dest);
                if (const auto* st = data_of<StyleData>(work.w, dst_style)) {
                    for (const StyleSetting& s : st->settings) {
                        if (!page_or_spacing(s.id)) {
                            merged.push_back(s);
                        }
                    }
                }
                merged.insert(merged.end(), src_style.begin(), src_style.end());
                std::sort(merged.begin(), merged.end(),
                          [](const StyleSetting& a, const StyleSetting& b) { return a.id < b.id; });
                if (dst_style.is_valid()) {
                    JM_TRY(work.set(dst_style, Property::style_settings, merged));
                } else if (!merged.empty()) {
                    JM_TRY(work.create(dest, Slot::layout_style, StyleData{merged}));
                }
            }
            return std::move(work.out);
        });
}

} // namespace jubelle::model
