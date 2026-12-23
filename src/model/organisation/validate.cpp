// jubelle_model: invariant checker for the organisation objects (SPEC-001
// section 7, SPEC-001-R-181).
#include "jubelle/model/validate.h"

#include "score_internal.h"
#include "../structure/structure_internal.h"
#include "../layouts/layouts_internal.h"

#include <algorithm>
#include <array>
#include <map>
#include <numeric>
#include <set>

namespace jubelle::model {

using core::Result;
using core::StaticText;
using detail::ScoreAccess;

namespace {

constexpr StaticText INV001 = "SPEC-001-INV-001";
constexpr StaticText INV002 = "SPEC-001-INV-002";
constexpr StaticText INV003 = "SPEC-001-INV-003";
constexpr StaticText INV004 = "SPEC-001-INV-004";
constexpr StaticText INV005 = "SPEC-001-INV-005";
constexpr StaticText INV006 = "SPEC-001-INV-006";
constexpr StaticText INV007 = "SPEC-001-INV-007";
constexpr StaticText INV008 = "SPEC-001-INV-008";
constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV025 = "SPEC-001-INV-025";
// [confirm] SPEC-001-R-014 states that player groups hold adjacent players but
// §7 gives the rule no invariant number; it is reported under the
// requirement's ID.
constexpr StaticText R014 = "SPEC-001-R-014";

constexpr std::array<StaticText, 11> checked = {INV001, INV002, INV003, INV004, INV005, INV006,
                                                INV007, INV008, INV009, INV025, R014};

constexpr Slot root_slots[] = {Slot::score_players, Slot::score_player_groups,
                               Slot::score_flows,   Slot::score_drum_kits,
                               Slot::score_tunings, Slot::score_import_records,
                               // T-M01-06e: libraries and playback settings.
                               Slot::score_swing_feels, Slot::score_text_styles,
                               Slot::score_chord_conventions, Slot::score_techniques,
                               Slot::score_playback_settings,
                               // T-M01-06f: layouts.
                               Slot::score_layouts,
                               // T-M01-06g: the Jubelle-specific root slots.
                               Slot::score_dismissals, Slot::score_style,
                               Slot::score_engraving_rules, Slot::score_applied_styles,
                               Slot::score_playback_setups, Slot::score_stem_exports,
                               Slot::score_articulation_playback};

struct Checker {
    const Score& s;
    std::vector<Violation> out;

    void report(StaticText inv, Id at, StaticText what) { out.push_back({inv, at, what}); }

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }

    void inv001() {
        const std::uint64_t next = s.allocator().next_value();
        s.for_each_object([&](const Object& o) {
            if (!o.id.is_valid()) {
                report(INV001, o.id, "ID is 0");
            } else if (o.id.value() >= next) {
                report(INV001, o.id, "ID not yet allocated by the counter");
            }
        });
    }

    void inv002() {
        std::set<Id> visited;
        std::vector<Id> stack;
        auto visit_list = [&](Id owner, Slot slot, std::span<const Id> list) {
            for (Id child : list) {
                const Object* c = s.find(child);
                if (c == nullptr) {
                    report(INV002, owner, "child list names a missing object");
                    continue;
                }
                if (c->parent != owner || c->slot != slot || !slot_accepts(slot, c->kind())) {
                    report(INV002, child, "owner, slot or kind disagree with the child list");
                    continue;
                }
                if (!visited.insert(child).second) {
                    report(INV002, child, "object listed more than once");
                    continue;
                }
                stack.push_back(child);
            }
        };
        for (Slot slot : root_slots) {
            visit_list(Id(), slot, s.children(Id(), slot));
        }
        while (!stack.empty()) {
            const Id id = stack.back();
            stack.pop_back();
            const Object* o = s.find(id);
            for (Slot slot : slots_of(o->kind())) {
                visit_list(id, slot, *children_of(o->data, slot));
            }
        }
        s.for_each_object([&](const Object& o) {
            if (visited.count(o.id) == 0) {
                report(INV002, o.id, "object not reachable from the Score (no owner or a cycle)");
            }
        });
    }

    void inv003() {
        s.for_each_object([&](const Object& o) {
            for (const OutgoingRef& r : references_of(o.data)) {
                const Object* t = s.find(r.target);
                if (t == nullptr) {
                    report(INV003, o.id, "reference to a missing object");
                } else if (!ref_target_accepts(r.field, t->kind())) { // T-M01-06f
                    report(INV003, o.id, "reference to an object of the wrong kind");
                }
            }
        });
    }

    Result<void> inv004() {
        ScoreAccess::ReverseIndex fresh;
        JM_ASSIGN(fresh, ScoreAccess::recompute_reverse(s));
        if (!(fresh == ScoreAccess::reverse(s))) {
            report(INV004, Id(), "reverse-reference index differs from a fresh computation");
        }
        return {};
    }

    void inv005() {
        s.for_each_object([&](const Object& o) {
            if (const auto* inst = std::get_if<InstrumentData>(&o.data)) {
                if (inst->staves.empty()) {
                    report(INV005, o.id, "instrument without a staff");
                }
            } else if (const auto* st = std::get_if<StaffData>(&o.data)) {
                const LineCountRange range = line_count_range(st->type.kind);
                if (st->line_count < range.min || st->line_count > range.max) {
                    report(INV005, o.id, "line count outside the staff type's range");
                } else if (st->type.kind == StaffKind::tablature) {
                    const auto* parentInstrument = data_of<InstrumentData>(o.parent);
                    const auto* tuning = parentInstrument ? data_of<TuningData>(parentInstrument->tuning) : nullptr;
                    if (tuning == nullptr) {
                        report(INV005, o.id, "tablature staff of an instrument without tuning");
                    } else if (static_cast<std::size_t>(st->line_count) != tuning->strings.size()) {
                        report(INV005, o.id, "tablature line count differs from string count");
                    }
                }
            }
        });
    }

    void inv006() {
        s.for_each_object([&](const Object& o) {
            const auto* flow = std::get_if<FlowData>(&o.data);
            if (flow == nullptr) {
                return;
            }
            for (Id cid : flow->instrument_changes) {
                const auto* change = data_of<InstrumentChangeData>(cid);
                if (change == nullptr) {
                    continue; // INV-002
                }
                const auto* player = data_of<PlayerData>(change->player);
                if (player == nullptr) {
                    continue; // INV-003
                }
                if (player->kind == PlayerKind::percussion_multi) {
                    continue; // excluded (SPEC-001-R-017)
                }
                const Object* inst = s.find(change->instrument);
                if (inst == nullptr || inst->parent != change->player) {
                    report(INV006, cid, "instrument change names another player's instrument");
                }
                // [confirm] SPEC-001-INV-006: change records only for players
                // taking part in the flow (no content exists for others,
                // INV-008).
                if (!std::binary_search(flow->players.begin(), flow->players.end(),
                                        change->player)) {
                    report(INV006, cid, "instrument change for a player not taking part");
                }
            }
        });
    }

    void inv007() {
        s.for_each_object([&](const Object& o) {
            const auto* st = std::get_if<StaffData>(&o.data);
            if (st == nullptr || !st->mirror_source.is_valid()) {
                return;
            }
            const Object* src = s.find(st->mirror_source);
            const auto* src_staff = src ? std::get_if<StaffData>(&src->data) : nullptr;
            if (src_staff == nullptr || src->id == o.id || src_staff->mirror_source.is_valid() ||
                src->parent != o.parent) {
                report(INV007, o.id, "mirror source is not a non-mirror staff of the instrument");
            }
        });
    }

    void inv008() {
        s.for_each_object([&](const Object& o) {
            const auto* flow = std::get_if<FlowData>(&o.data);
            if (flow == nullptr) {
                return;
            }
            for (std::size_t i = 0; i < flow->players.size(); ++i) {
                const Object* p = s.find(flow->players[i]);
                if (p == nullptr || p->kind() != ObjectKind::player || p->parent.is_valid()) {
                    report(INV008, o.id, "flow names a player that is not a score player");
                }
                if (i > 0 && flow->players[i - 1] == flow->players[i]) {
                    report(INV008, o.id, "flow names a player twice");
                }
            }
        });
    }

    void rational(const Rational& r, Id at) {
        if (r.den() <= 0 || std::gcd(r.num(), r.den()) != 1) {
            report(INV009, at, "rational not normalised");
        }
    }

    void inv009() {
        s.for_each_object([&](const Object& o) {
            std::visit(
                [&](const auto& d) {
                    using T = std::remove_cvref_t<decltype(d)>;
                    if constexpr (std::is_same_v<T, InstrumentData>) {
                        rational(d.transposition.semitones(), o.id);
                        if (d.ranges) {
                            rational(d.ranges->professional_low.alteration(), o.id);
                            rational(d.ranges->professional_high.alteration(), o.id);
                            rational(d.ranges->comfortable_low.alteration(), o.id);
                            rational(d.ranges->comfortable_high.alteration(), o.id);
                        }
                    } else if constexpr (std::is_same_v<T, StaffData>) {
                        rational(d.size_factor, o.id);
                    } else if constexpr (std::is_same_v<T, InstrumentChangeData>) {
                        rational(d.position.offset, o.id);
                    } else if constexpr (std::is_same_v<T, TuningData>) {
                        for (const TuningString& str : d.strings) {
                            rational(str.pitch.alteration(), o.id);
                        }
                    } else if constexpr (std::is_same_v<T, ImportRecordData>) {
                        for (const ImportOption& opt : d.options) {
                            if (const auto* r = std::get_if<Rational>(&opt.value)) {
                                rational(*r, o.id);
                            }
                        }
                    }
                },
                o.data);
        });
    }

    void inv025() {
        s.for_each_object([&](const Object& o) {
            if (const auto* t = std::get_if<TuningData>(&o.data)) {
                for (const TuningString& str : t->strings) {
                    if (!concert_pitch_in_range(str.pitch)) {
                        report(INV025, o.id, "tuning string pitch outside C-1 to G9");
                    }
                }
            } else if (const auto* i = std::get_if<InstrumentData>(&o.data)) {
                if (i->ranges && !(concert_pitch_in_range(i->ranges->professional_low) &&
                                   concert_pitch_in_range(i->ranges->professional_high) &&
                                   concert_pitch_in_range(i->ranges->comfortable_low) &&
                                   concert_pitch_in_range(i->ranges->comfortable_high))) {
                    report(INV025, o.id, "instrument range pitch outside C-1 to G9");
                }
            }
        });
    }

    void r014() {
        const std::span<const Id> order = s.children(Id(), Slot::score_players);
        std::map<Id, std::size_t> position;
        for (std::size_t i = 0; i < order.size(); ++i) {
            position.emplace(order[i], i);
        }
        s.for_each_object([&](const Object& o) {
            const auto* g = std::get_if<PlayerGroupData>(&o.data);
            if (g == nullptr) {
                return;
            }
            std::vector<std::size_t> at;
            for (Id m : g->members) {
                auto it = position.find(m);
                if (it == position.end()) {
                    report(R014, o.id, "group member is not a score player");
                    return;
                }
                at.push_back(it->second);
            }
            for (std::size_t i = 1; i < at.size(); ++i) {
                if (at[i] != at[i - 1] + 1) {
                    report(R014, o.id, "group members are not adjacent players in score order");
                    return;
                }
            }
            if (const auto* parent = data_of<PlayerGroupData>(o.parent)) {
                for (Id m : g->members) {
                    if (std::find(parent->members.begin(), parent->members.end(), m) ==
                        parent->members.end()) {
                        report(R014, o.id, "subgroup member not in the enclosing group");
                        return;
                    }
                }
            }
        });
    }
};

} // namespace

bool concert_pitch_in_range(const SpelledPitch& pitch) noexcept {
    const std::int64_t step = pitch.step();
    if (step < -7 || step > 7 * 9 + 4) { // C-1 .. G9
        return false;
    }
    auto semitone = pitch.semitone();
    if (!semitone) {
        return false;
    }
    return *semitone >= Rational::integer(0) && *semitone <= Rational::integer(127) &&
           pitch.alteration() >= Rational::integer(-3) &&
           pitch.alteration() <= Rational::integer(3);
}

std::span<const StaticText> checked_invariants() noexcept {
    return checked;
}

Result<std::vector<Violation>> find_violations(const Score& score) noexcept {
    return detail::guarded<Result<std::vector<Violation>>>("find_violations",
                                                           [&]() -> Result<std::vector<Violation>> {
                                                               Checker c{score, {}};
                                                               c.inv001();
                                                               c.inv002();
                                                               c.inv003();
                                                               JM_TRY(c.inv004());
                                                               c.inv005();
                                                               c.inv006();
                                                               c.inv007();
                                                               c.inv008();
                                                               c.inv009();
                                                               c.inv025();
                                                               c.r014();
                                                               return std::move(c.out);
                                                           });
}

Result<std::vector<Violation>> find_all_violations(const Score& score) noexcept {
    std::vector<Violation> out;
    JM_ASSIGN(out, find_violations(score));
    for (const InvariantChecker& checker : registered_checkers()) {
        JM_TRY(detail::guarded<Result<void>>(
            "find_all_violations", [&]() -> Result<void> { return checker.check(score, out); }));
    }
    return out;
}

Result<void> validate_all(const Score& score) noexcept {
    auto v = find_all_violations(score);
    if (!v) {
        return core::fail(std::move(v).error());
    }
    if (v->empty()) {
        return {};
    }
    const Violation& first = v->front();
    return core::fail(detail::invariant(first.invariant, first.object));
}

std::vector<StaticText> all_checked_invariants() {
    std::vector<StaticText> out(checked.begin(), checked.end());
    for (const InvariantChecker& checker : registered_checkers()) {
        for (StaticText label : checker.labels) {
            if (std::none_of(out.begin(), out.end(),
                             [&](StaticText x) { return x.view() == label.view(); })) {
                out.push_back(label);
            }
        }
    }
    return out;
}

// T-M01-06e: the complete validator (validate.h).
Result<std::vector<Violation>> find_complete_violations(const Score& score) noexcept {
    std::vector<Violation> out;
    JM_ASSIGN(out, find_all_violations(score));
    JM_TRY(detail::guarded<Result<void>>("find_complete_violations", [&]() -> Result<void> {
        return detail::check_flow_start_presence(score, out);
    }));
    return out;
}

Result<void> validate_complete(const Score& score) noexcept {
    auto v = find_complete_violations(score);
    if (!v) {
        return core::fail(std::move(v).error());
    }
    if (v->empty()) {
        return {};
    }
    const Violation& first = v->front();
    return core::fail(detail::invariant(first.invariant, first.object));
}

std::span<const StaticText> flow_start_invariants() noexcept {
    static constexpr StaticText labels[] = {"SPEC-001-INV-011", "SPEC-001-INV-038"};
    return labels;
}

// T-M01-06f: the document validator (validate.h).
Result<std::vector<Violation>> find_document_violations(const Score& score) noexcept {
    std::vector<Violation> out;
    JM_ASSIGN(out, find_complete_violations(score));
    JM_TRY(detail::guarded<Result<void>>("find_document_violations", [&]() -> Result<void> {
        return detail::check_layout_presence(score, out);
    }));
    return out;
}

Result<void> validate_document(const Score& score) noexcept {
    auto v = find_document_violations(score);
    if (!v) {
        return core::fail(std::move(v).error());
    }
    if (v->empty()) {
        return {};
    }
    const Violation& first = v->front();
    return core::fail(detail::invariant(first.invariant, first.object));
}

std::span<const StaticText> layout_presence_invariants() noexcept {
    static constexpr StaticText labels[] = {"SPEC-001-INV-042", "SPEC-001-R-112"};
    return labels;
}

Result<void> validate(const Score& score) noexcept {
    auto v = find_violations(score);
    if (!v) {
        return core::fail(std::move(v).error());
    }
    if (v->empty()) {
        return {};
    }
    const Violation& first = v->front();
    return core::fail(detail::invariant(first.invariant, first.object));
}

} // namespace jubelle::model
