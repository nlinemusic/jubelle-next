// jubelle_model (T-M01-06f): invariant checks of layouts and condensing data
// (SPEC-001 section 7, "Layouts and condensing"): INV-042 (consistency part;
// the presence part is check_layout_presence), INV-043, INV-044, INV-045,
// INV-052, INV-013 and INV-009 for these objects, and the rules R-112,
// R-117, R-118, R-120, R-121, R-123, R-126 and R-128. Called from the
// registered checker of T-M01-06c (src/model/events/checks.cpp) with its bar
// maps and content index.
#include "layouts_internal.h"

#include "../organisation/score_internal.h"
#include "../structure/structure_internal.h"
#include "jubelle/model/condensing.h"

#include <algorithm>
#include <numeric>
#include <tuple>

namespace jubelle::model::detail {

using core::Result;
using core::StaticText;

namespace {

constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV013 = "SPEC-001-INV-013";
constexpr StaticText INV042 = "SPEC-001-INV-042";
constexpr StaticText INV043 = "SPEC-001-INV-043";
constexpr StaticText INV044 = "SPEC-001-INV-044";
constexpr StaticText INV045 = "SPEC-001-INV-045";
constexpr StaticText INV052 = "SPEC-001-INV-052";
constexpr StaticText R112 = "SPEC-001-R-112";
constexpr StaticText R117 = "SPEC-001-R-117";
constexpr StaticText R118 = "SPEC-001-R-118";
constexpr StaticText R120 = "SPEC-001-R-120";
constexpr StaticText R121 = "SPEC-001-R-121";
constexpr StaticText R123 = "SPEC-001-R-123";
constexpr StaticText R126 = "SPEC-001-R-126";
constexpr StaticText R128 = "SPEC-001-R-128";

bool normalised(const Rational& r) {
    return r.den() > 0 && std::gcd(r.num(), r.den()) == 1;
}
bool normalised(const std::optional<Rational>& r) {
    return !r || normalised(*r);
}
bool normalised(const SpaceOffset& o) {
    return normalised(o.x) && normalised(o.y);
}
bool normalised(const std::optional<SpaceOffset>& o) {
    return !o || normalised(*o);
}
bool normalised(const PhraseRestThreshold& t) {
    return normalised(t.all_players_beats) && normalised(t.one_player_bars);
}

struct Checker {
    const Score& s;
    const std::map<Id, BarMap>& maps;
    const ContentIndex& index;
    std::vector<Violation>& out;

    void report(StaticText inv, Id at, StaticText what) { out.push_back({inv, at, what}); }

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }

    // The flow of a bar and its index there, or nullopt (INV-003 reports a
    // missing bar).
    std::optional<std::pair<Id, std::size_t>> place(Id bar) const {
        const Object* b = s.find(bar);
        if (b == nullptr || b->kind() != ObjectKind::bar) {
            return std::nullopt;
        }
        auto m = maps.find(b->parent);
        if (m == maps.end()) {
            return std::nullopt;
        }
        auto i = m->second.index_of(bar);
        if (!i) {
            return std::nullopt;
        }
        return std::make_pair(b->parent, *i);
    }

    // A bar range: both bars in one flow, start not after end; the flow and
    // the indices, or nullopt after reporting `inv`.
    std::optional<std::tuple<Id, std::size_t, std::size_t>> bar_range(Id start, Id end, Id at,
                                                                     StaticText inv) {
        auto a = place(start);
        auto b = place(end);
        if (!a || !b) {
            return std::nullopt; // INV-003
        }
        if (a->first != b->first || a->second > b->second) {
            report(inv, at, "range bars not in one flow in order");
            return std::nullopt;
        }
        return std::make_tuple(a->first, a->second, b->second);
    }

    // Whether `staff` belongs to a player taking part in `flow`.
    bool staff_in_flow(Id staff, Id flow) const {
        const Object* st = s.find(staff);
        const Object* inst = st ? s.find(st->parent) : nullptr;
        const auto* fd = data_of<FlowData>(flow);
        if (inst == nullptr || fd == nullptr) {
            return false;
        }
        return std::binary_search(fd->players.begin(), fd->players.end(), inst->parent);
    }

    void layout(Id lid, const LayoutData& d, std::map<Id, Id>& part_of_player,
                bool& seen_full_score) {
        // SPEC-001-INV-042 (consistency): one full score at most, part
        // layouts show exactly one player, one part layout per player,
        // players without duplicates.
        if (d.kind == LayoutKind::full_score) {
            if (seen_full_score) {
                report(INV042, lid, "more than one full-score layout");
            }
            seen_full_score = true;
        }
        std::vector<Id> sorted = d.players;
        std::sort(sorted.begin(), sorted.end());
        if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
            report(INV042, lid, "layout shows a player twice");
        }
        for (Id p : d.players) {
            const Object* po = s.find(p);
            if (po != nullptr && po->kind() == ObjectKind::player && po->parent.is_valid()) {
                report(INV042, lid, "layout shows a player that is not a score player");
            }
        }
        if (d.kind == LayoutKind::part) {
            if (d.players.size() != 1) {
                report(INV042, lid, "part layout does not show exactly one player");
            } else if (!part_of_player.emplace(d.players.front(), lid).second) {
                report(INV042, lid, "second part layout for one player");
            }
        }
        // [confirm] SPEC-001-R-112: system-item players are players shown.
        for (Id p : d.system_item_players) {
            if (std::find(d.players.begin(), d.players.end(), p) == d.players.end()) {
                report(R112, lid, "system-item player not shown by the layout");
            }
        }
        // SPEC-001-R-126: exactly one condensing settings object.
        if (d.condensing_settings.size() != 1) {
            report(R126, lid, "layout without exactly one condensing settings object");
        } else if (const auto* cs = data_of<CondensingSettingsData>(d.condensing_settings.front())) {
            // SPEC-001-INV-045.
            if (d.kind == LayoutKind::part && d.players.size() == 1 && cs->enabled) {
                report(INV045, lid, "condensing enabled in a single-player part layout");
            }
            const CondensingOptions& o = cs->options;
            if (!normalised(o.phrase_rest) || !normalised(o.min_phrase_bars)) {
                report(INV009, d.condensing_settings.front(), "rational not normalised");
            }
        }
        marks(d);
        overrides(d);
        groups(lid, d);
        changes(lid, d);
    }

    void marks(const LayoutData& d) {
        std::set<std::tuple<Id, BreakKind>> breaks;
        std::set<Id> rest_breaks;
        std::set<Id> factors;
        std::set<std::pair<Id, Id>> visibility;
        // Bars-per-system ranges per flow: (first index, last index, id).
        std::map<Id, std::vector<std::tuple<std::size_t, std::size_t, Id>>> per_flow;
        for (Id m : d.marks) {
            const auto* md = data_of<LayoutMarkData>(m);
            if (md == nullptr) {
                continue; // INV-002
            }
            std::visit(
                [&](const auto& c) {
                    using C = std::remove_cvref_t<decltype(c)>;
                    if constexpr (std::is_same_v<C, LayoutBreak>) {
                        if (!breaks.emplace(c.bar, c.kind).second) {
                            report(INV043, m, "two breaks of one kind at one bar");
                        }
                    } else if constexpr (std::is_same_v<C, MultiBarRestBreak>) {
                        if (!rest_breaks.insert(c.bar).second) {
                            report(R123, m, "two multi-bar-rest breaks at one bar");
                        }
                    } else if constexpr (std::is_same_v<C, SystemLock>) {
                        bar_range(c.start, c.end, m, R117);
                    } else if constexpr (std::is_same_v<C, KeepTogether>) {
                        bar_range(c.start, c.end, m, INV052);
                    } else if constexpr (std::is_same_v<C, BarsPerSystem>) {
                        if (c.min < 0 || c.min > 64 || c.max < 0 || c.max > 64 ||
                            (c.min > 0 && c.max > 0 && c.min > c.max)) {
                            report(INV052, m, "bars-per-system min or max out of range");
                        }
                        if (auto r = bar_range(c.start, c.end, m, INV052)) {
                            per_flow[std::get<0>(*r)].emplace_back(std::get<1>(*r),
                                                                   std::get<2>(*r), m);
                        }
                    } else if constexpr (std::is_same_v<C, WidthFactor>) {
                        if (c.thousandths < 100 || c.thousandths > 10'000 ||
                            c.thousandths == 1000) {
                            report(INV052, m, "width factor out of range or exactly 1000");
                        }
                        if (!factors.insert(c.bar).second) {
                            report(INV052, m, "two width factors at one bar");
                        }
                    } else if constexpr (std::is_same_v<C, StaffSpacer>) {
                        if (!normalised(c.distance)) {
                            report(INV009, m, "rational not normalised");
                        }
                        if (auto p = place(c.bar); p && !staff_in_flow(c.staff, p->first)) {
                            report(R118, m, "spacer staff not in the bar's flow");
                        }
                    } else if constexpr (std::is_same_v<C, StaffVisibilityRange>) {
                        if (auto r = bar_range(c.start, c.end, m, INV052);
                            r && !staff_in_flow(c.staff, std::get<0>(*r))) {
                            report(R120, m, "visibility range staff not in the flow");
                        }
                    } else if constexpr (std::is_same_v<C, SystemVisibilityOverride>) {
                        if (!visibility.emplace(c.staff, c.bar).second) {
                            report(INV052, m, "two system visibility overrides at one staff and bar");
                        }
                        if (auto p = place(c.bar); p && !staff_in_flow(c.staff, p->first)) {
                            report(R120, m, "visibility override staff not in the bar's flow");
                        }
                    }
                },
                md->content);
        }
        // SPEC-001-INV-052: bars-per-system ranges of one layout do not
        // overlap.
        for (auto& [flow, ranges] : per_flow) {
            std::sort(ranges.begin(), ranges.end());
            for (std::size_t i = 1; i < ranges.size(); ++i) {
                if (std::get<0>(ranges[i]) <= std::get<1>(ranges[i - 1])) {
                    report(INV052, std::get<2>(ranges[i]), "bars-per-system ranges overlap");
                }
            }
        }
    }

    void overrides(const LayoutData& d) {
        std::set<Id> staves;
        for (Id o : d.staff_overrides) {
            const auto* od = data_of<StaffOverrideData>(o);
            if (od == nullptr) {
                continue;
            }
            if (!staves.insert(od->staff).second) {
                report(R120, o, "two staff overrides for one staff");
            }
            if (!normalised(od->values.size_factor) || !normalised(od->values.distance_to_next)) {
                report(INV009, o, "rational not normalised");
            }
        }
        std::set<std::tuple<Id, std::string, std::int64_t>> targets;
        for (Id o : d.element_overrides) {
            const auto* od = data_of<ElementOverrideData>(o);
            if (od == nullptr) {
                continue;
            }
            const OverrideTarget& t = od->target;
            if (!targets.emplace(t.element, t.role, t.ordinal).second) {
                report(R121, o, "two element overrides for one target");
            }
            const OverrideValues& v = od->values;
            bool ok = normalised(v.offset) && normalised(v.beam_slope) && normalised(v.stem_length);
            for (const SpaceOffset& p : v.curve) {
                ok = ok && normalised(p);
            }
            if (!ok) {
                report(INV009, o, "rational not normalised");
            }
        }
    }

    void groups(Id lid, const LayoutData& d) {
        std::set<Id> grouped;
        for (Id g : d.condensing_groups) {
            const auto* gd = data_of<CondensingGroupData>(g);
            if (gd == nullptr) {
                continue;
            }
            std::vector<Id> sorted = gd->players;
            std::sort(sorted.begin(), sorted.end());
            const bool distinct =
                std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end();
            if (gd->players.size() < 2 || gd->players.size() > 4 || !distinct) {
                report(INV044, g, "condensing group without 2 to 4 distinct players");
                continue;
            }
            for (Id p : gd->players) {
                if (!grouped.insert(p).second) {
                    report(INV044, g, "player in two condensing groups of one layout");
                }
                // [confirm] SPEC-001-R-127: a group's players are shown by
                // its layout.
                if (std::find(d.players.begin(), d.players.end(), p) == d.players.end()) {
                    report(INV044, g, "condensing group player not shown by the layout");
                }
            }
            if (!condensing_group_compatible(s, lid, gd->players)) {
                report(INV044, g, "condensing group players not compatible");
            }
        }
    }

    void changes(Id lid, const LayoutData& d) {
        for (Id c : d.condensing_changes) {
            const auto* cd = data_of<CondensingChangeData>(c);
            if (cd == nullptr) {
                continue;
            }
            const CondensingOptionOverrides& o = cd->overrides;
            if ((o.phrase_rest && !normalised(*o.phrase_rest)) || !normalised(o.min_phrase_bars)) {
                report(INV009, c, "rational not normalised");
            }
            if (cd->group.is_valid()) {
                const Object* g = s.find(cd->group);
                if (g != nullptr && g->parent != lid) {
                    report(R128, c, "condensing change names another layout's group");
                }
            }
            for (Id p : cd->players) {
                if (std::find(d.players.begin(), d.players.end(), p) == d.players.end()) {
                    report(R128, c, "condensing change player not shown by the layout");
                }
            }
            // SPEC-001-INV-013 for its Positions; the end in the same flow,
            // after the start.
            auto start = place(cd->position.bar);
            if (!start) {
                report(INV013, c, "condensing change position not on a bar of a flow");
                continue;
            }
            const BarMap& m = maps.at(start->first);
            auto a = check_point_anchor(s, m, index, start->first, Id(), cd->position, true, c,
                                        out);
            if (cd->end) {
                auto end = place(cd->end->bar);
                if (!end) {
                    report(INV013, c, "condensing change end not on a bar of a flow");
                    continue;
                }
                if (end->first != start->first) {
                    report(R128, c, "condensing change end in another flow");
                    continue;
                }
                auto b = check_point_anchor(s, m, index, start->first, Id(), *cd->end, true, c,
                                            out);
                if (a && b && !(*a < *b)) {
                    report(R128, c, "condensing change end not after its start");
                }
            }
        }
    }

    void run() {
        std::map<Id, Id> part_of_player;
        bool seen_full_score = false;
        for (Id l : s.children(Id(), Slot::score_layouts)) {
            if (const auto* d = data_of<LayoutData>(l)) {
                layout(l, *d, part_of_player, seen_full_score);
            }
        }
    }
};

} // namespace

Result<void> check_layouts(const Score& s, const std::map<Id, BarMap>& maps,
                           const ContentIndex& index, std::vector<Violation>& out) {
    Checker c{s, maps, index, out};
    c.run();
    return {};
}

Result<void> check_layout_presence(const Score& s, std::vector<Violation>& out) {
    std::size_t full_scores = 0;
    const LayoutData* full = nullptr;
    std::map<Id, std::size_t> parts;
    for (Id l : s.children(Id(), Slot::score_layouts)) {
        const Object* o = s.find(l);
        const auto* d = o ? std::get_if<LayoutData>(&o->data) : nullptr;
        if (d == nullptr) {
            continue;
        }
        if (d->kind == LayoutKind::full_score) {
            ++full_scores;
            full = d;
        } else if (d->kind == LayoutKind::part && d->players.size() == 1) {
            ++parts[d->players.front()];
        }
    }
    if (full_scores != 1) {
        out.push_back({INV042, Id(), "not exactly one full-score layout"});
    }
    for (Id p : s.children(Id(), Slot::score_players)) {
        if (parts[p] != 1) {
            out.push_back({INV042, p, "player without exactly one part layout"});
        }
        // [confirm] SPEC-001-R-112 "full score: all players".
        if (full != nullptr &&
            std::find(full->players.begin(), full->players.end(), p) == full->players.end()) {
            out.push_back({R112, p, "player not shown by the full score"});
        }
    }
    return {};
}

} // namespace jubelle::model::detail
