// T-M01-15: one long live session on one document (SPEC-001-R-170, R-180;
// SPEC-002-R-91, R-94). Mixed edits (every primitive kind, many breaking
// invariants on purpose), paste-like replacements of whole cells (deleting
// and creating timeline cells), undo and redo, all through one
// ModelDocument that keeps its incremental-validation cache for the whole
// session. After every step the document's verdict, and the incremental
// validator with a cache kept as the document keeps its own, are compared
// with the full validator. The session also edits everything a bar map is
// built from (bars, their durations and numbering, meter changes, flows), and
// each bar map kept with a Score is compared in content with one built from
// an equivalent Score that keeps none, whose full validation must give the
// same result: at every step in optimised builds; in unoptimised builds
// (their CI time) at every step, undo and redo that writes a flow, a bar or a
// meter change, and at every 16th of the others.
#include "incremental_support.h"

#include "jubelle/model/transaction.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <string_view>
#include <tuple>
#include <cstdlib>
#include <memory>
#include <optional>
#include <set>

using namespace jm_test;

namespace {

struct NullServices final : jubelle::snapshots::Services {
    jubelle::snapshots::Word milliseconds() noexcept override { return 0; }
    void schedule(bool) noexcept override {}
    void cancelJobs() noexcept override {}
    void dropHistory() noexcept override {}
    void infoLongHold(jubelle::snapshots::Word) noexcept override {}
    void chargeHistory(jubelle::snapshots::Word, jubelle::snapshots::Word) noexcept override {}
};

const RichFixture& session_fixture() {
    static const RichFixture fx;
    return fx;
}

// Steps of the session: 100,000 in Release and Debug; the sanitizer and
// single-threaded builds 10,000 (their CI time limit, as the other
// properties); JUBELLE_PROPERTY_CASES overrides.
std::uint64_t session_steps() {
    if (const char* env = std::getenv("JUBELLE_PROPERTY_CASES")) {
        const auto n = std::strtoull(env, nullptr, 10);
        if (n > 0) {
            return n;
        }
    }
#if JUBELLE_SANITIZER_BUILD || JUBELLE_SINGLE_THREAD
    return 10000;
#else
    return 100000;
#endif
}

std::optional<Score> session_apply(const Score& s, const std::vector<Primitive>& tx) {
    auto r = apply_all(s, tx);
    if (!r) {
        return std::nullopt;
    }
    return std::move(r).value();
}

Id timeline_in(const Score& s, Id flow, Id staff) {
    for (Id tl : s.children(flow, Slot::flow_staff_timelines)) {
        ObjectRef o = s.find(tl);
        if (o && o->get<StaffTimelineData>().staff == staff) {
            return tl;
        }
    }
    return Id();
}

// The subtree of a new cell for `bar` (one voice of chords and rests
// filling `values`), with IDs from `next`.
Subtree new_cell(Id tl, Id bar, const std::vector<NoteValue>& values, std::uint64_t& next, IncRng& rng) {
    auto fresh = [&]() { return Id::from_value(next++); };
    const Id cell = fresh(), voice = fresh();
    Subtree tree;
    tree.push_back(Object{cell, tl, Slot::timeline_cells, CellData{bar, {voice}}});
    VoiceData vd;
    vd.number = 1;
    tree.push_back(Object{voice, cell, Slot::cell_voices, vd});
    std::vector<Id> items;
    for (const NoteValue& v : values) {
        const Id ev = fresh();
        EventData ed;
        const bool chord = rng.chance(75);
        ed.variant = chord ? EventVariant::chord : EventVariant::rest;
        ed.value = v;
        if (chord) {
            const Id n = fresh();
            ed.notes = {n};
            NoteData nd;
            nd.pitch = pitch(static_cast<Letter>(rng.below(7)), 0, 4);
            tree.push_back(Object{ev, voice, Slot::voice_items, ed});
            tree.push_back(Object{n, ev, Slot::event_notes, nd});
        } else {
            tree.push_back(Object{ev, voice, Slot::voice_items, ed});
        }
        items.push_back(ev);
    }
    std::get<VoiceData>(tree[1].data).items = items;
    return tree;
}

// A paste-like replacement: over a run of one to three bars of one to three
// staves of a flow, the existing cells are deleted (with their on-delete
// policies) and new cells created in their place (sometimes not for every
// staff-bar: then the bar becomes a bar rest). Mostly valid.
std::vector<Primitive> paste_like(const RichFixture& fx, const Score& cur, IncRng& rng) {
    const Id flow = rng.chance(80) ? fx.flow : fx.flow_b;
    const auto bars = cur.children(flow, Slot::flow_bars);
    if (bars.empty()) {
        return {};
    }
    std::vector<Id> staves = {fx.flute_staff, fx.upper, fx.lower};
    if (flow == fx.flow && rng.chance(20)) {
        staves.push_back(fx.perc_staff); // pitched notes on it: broken
    }
    const std::size_t first = rng.below(bars.size());
    const std::size_t count = std::min<std::size_t>(1 + rng.below(3), bars.size() - first);
    const std::size_t nstaves = 1 + rng.below(staves.size());
    const std::size_t s0 = rng.below(staves.size());
    Score w = cur;
    std::vector<Primitive> tx;
    std::vector<std::pair<Id, Id>> targets; // (timeline, bar)
    for (std::size_t k = 0; k < nstaves; ++k) {
        const Id tl = timeline_in(w, flow, staves[(s0 + k) % staves.size()]);
        if (!tl.is_valid()) {
            continue;
        }
        for (std::size_t b = first; b < first + count; ++b) {
            targets.emplace_back(tl, bars[b]);
            const auto cells = w.children(tl, Slot::timeline_cells);
            for (Id c : std::vector<Id>(cells.begin(), cells.end())) {
                ObjectRef co = w.find(c);
                if (co == nullptr || co->get<CellData>().bar != bars[b]) {
                    continue;
                }
                auto plan = rng.chance(90) ? plan_delete(w, c) : jubelle::core::Result<std::vector<Primitive>>(
                                                                     std::vector<Primitive>{});
                if (plan && plan->empty()) {
                    auto raw = make_delete(w, c); // without policies: may break ties into it
                    if (!raw) {
                        return {};
                    }
                    plan = std::vector<Primitive>{Primitive(std::move(raw).value())};
                }
                if (!plan) {
                    return {};
                }
                auto next = session_apply(w, *plan);
                if (!next) {
                    return {};
                }
                w = std::move(*next);
                tx.insert(tx.end(), plan->begin(), plan->end());
            }
        }
    }
    const bool three = flow == fx.flow_b;
    std::size_t need = 0;
    std::vector<std::vector<NoteValue>> fills;
    for (std::size_t i = 0; i < targets.size(); ++i) {
        std::vector<NoteValue> values = three ? std::vector<NoteValue>{nv(quarter), nv(half)}
                                              : std::vector<NoteValue>{nv(half), nv(quarter), nv(eighth), nv(eighth)};
        if (rng.chance(5)) {
            values.pop_back(); // does not fill the bar: broken
        }
        if (rng.chance(10)) {
            values.clear(); // left as a bar rest
        }
        need += values.empty() ? 0 : 2 + 2 * values.size();
        fills.push_back(std::move(values));
    }
    if (need > 0) {
        const std::uint64_t base = w.allocator().next_value();
        std::uint64_t next = base;
        const Primitive alloc = AllocateIdsPrimitive{need};
        auto wa = session_apply(w, {alloc});
        if (!wa) {
            return {};
        }
        w = std::move(*wa);
        tx.push_back(alloc);
        for (std::size_t i = 0; i < targets.size(); ++i) {
            if (fills[i].empty()) {
                continue;
            }
            const auto& [tl, bar] = targets[i];
            const std::size_t at = rng.below(w.children(tl, Slot::timeline_cells).size() + 1);
            Primitive create = CreatePrimitive{tl, Slot::timeline_cells, at, new_cell(tl, bar, fills[i], next, rng)};
            auto wc = session_apply(w, {create});
            if (!wc) {
                return {};
            }
            w = std::move(*wc);
            tx.push_back(std::move(create));
        }
    }
    return tx;
}

Id cell_in(const Score& s, Id tl, Id bar) {
    for (Id c : s.children(tl, Slot::timeline_cells)) {
        if (s.find(c)->get<CellData>().bar == bar) {
            return c;
        }
    }
    return Id();
}

bool has_invariant(const std::vector<Violation>& v, std::string_view inv) {
    return std::any_of(v.begin(), v.end(), [&](const Violation& x) { return x.invariant.view() == inv; });
}

// --- The bar maps kept with a Score ----------------------------------------------------

// The same document built again from its parts: it keeps no bar maps.
Score without_maps(const Score& s) {
    auto parts = s.to_parts();
    REQUIRE(parts.has_value());
    auto again = Score::from_parts(*parts);
    REQUIRE(again.has_value());
    return std::move(again).value();
}

// Whether two bar maps answer every query alike; if not, what differs.
std::string map_difference(const Score& s, const BarMap& a, const BarMap& b) {
    if (a.flow() != b.flow()) return "flow";
    if (a.size() != b.size()) return "size";
    if (a.length() != b.length()) return "length";
    for (std::size_t i = 0; i < a.size(); ++i) {
        const std::string at = " of bar " + std::to_string(i);
        if (a.bar_at(i) != b.bar_at(i)) return "ID" + at;
        if (a.index_of(b.bar_at(i)) != b.index_of(b.bar_at(i))) return "index" + at;
        if (a.start_of(i) != b.start_of(i)) return "start" + at;
        if (a.duration_of(i) != b.duration_of(i)) return "duration" + at;
        if (a.is_pickup(i) != b.is_pickup(i)) return "pickup" + at;
        const Meter* x = a.meter_at(i);
        const Meter* y = b.meter_at(i);
        if ((x == nullptr) != (y == nullptr) || (x != nullptr && !(*x == *y))) return "meter" + at;
        // The displayed number and text, and the beat.
        const auto p = a.bar_and_beat(Anchor{a.bar_at(i), Rational(), 0});
        const auto q = b.bar_and_beat(Anchor{b.bar_at(i), Rational(), 0});
        if (p.has_value() != q.has_value() || (p && !(*p == *q))) return "number" + at;
    }
    // The inputs, by which a kept map is dropped.
    std::string inputs;
    s.for_each_object([&](const ObjectRef& o) {
        if (inputs.empty() && a.reads(o.id) != b.reads(o.id)) {
            inputs = "input " + std::to_string(o.id.value());
        }
    });
    return inputs;
}

// Compares every bar map kept with `s` with one built from `bare` (equal to
// `s`, keeping none); returns how many `s` keeps.
std::size_t check_kept_maps(const Score& s, const Score& bare) {
    std::size_t kept = 0;
    for (Id flow : s.children(Id(), Slot::score_flows)) {
        const auto a = BarMap::build(s, flow);
        const auto again = BarMap::build(s, flow);
        const auto b = BarMap::build(bare, flow);
        const auto b_again = BarMap::build(bare, flow);
        REQUIRE(a.has_value() == b.has_value());
        if (!a) {
            continue;
        }
        REQUIRE_FALSE(b->same_data(*b_again)); // `bare` keeps no map
        const std::string difference = map_difference(s, *a, *b);
        if (!difference.empty()) {
            INFO("flow " << flow.value() << ": the bar map differs in the " << difference);
            REQUIRE(difference.empty());
        }
        kept += a->same_data(*again) ? 1 : 0;
    }
    return kept;
}

// What a transaction changes of the inputs of a bar map.
enum MapInput : std::size_t {
    bar_inserted, bar_deleted, bar_duration, bar_numbering, meter_added, meter_moved, meter_changed,
    meter_removed, flow_added, flow_removed, flow_reordered, map_input_count
};
constexpr const char* map_input_names[] = {
    "bar inserted", "bar deleted", "bar duration", "bar numbering", "meter added", "meter moved",
    "meter changed", "meter removed", "flow added", "flow removed", "flow reordered"};
static_assert(std::size(map_input_names) == map_input_count);

std::set<MapInput> map_inputs(const std::vector<Primitive>& tx) {
    std::set<MapInput> out;
    for (const Primitive& primitive : tx) {
        if (const auto* c = std::get_if<CreatePrimitive>(&primitive)) {
            const ObjectKind k = c->subtree.front().kind();
            if (k == ObjectKind::bar) out.insert(bar_inserted);
            if (k == ObjectKind::meter_change) out.insert(meter_added);
            if (k == ObjectKind::flow) out.insert(flow_added);
        } else if (const auto* d = std::get_if<DeletePrimitive>(&primitive)) {
            const ObjectKind k = d->subtree.front().kind();
            if (k == ObjectKind::bar) out.insert(bar_deleted);
            if (k == ObjectKind::meter_change) out.insert(meter_removed);
            if (k == ObjectKind::flow) out.insert(flow_removed);
        } else if (const auto* v = std::get_if<SetPrimitive>(&primitive)) {
            if (v->property == Property::bar_actual_duration) out.insert(bar_duration);
            if (v->property == Property::bar_counts_for_numbering || v->property == Property::bar_numbering_restart ||
                v->property == Property::bar_display_text) {
                out.insert(bar_numbering);
            }
            if (v->property == Property::meter_position) out.insert(meter_moved);
            if (v->property == Property::meter_value) out.insert(meter_changed);
        } else if (const auto* m = std::get_if<MovePrimitive>(&primitive)) {
            if (m->new_slot == Slot::score_flows) out.insert(flow_reordered);
        }
    }
    return out;
}

// Whether a transaction writes a flow (its lists included), a bar or a meter
// change: the objects a bar map is built from.
bool writes_map_input(const Score& before, const std::vector<Primitive>& tx) {
    auto input = [&](Id id) {
        ObjectRef o = before.find(id);
        return o && (o.kind() == ObjectKind::flow || o.kind() == ObjectKind::bar ||
                     o.kind() == ObjectKind::meter_change);
    };
    if (!map_inputs(tx).empty()) {
        return true;
    }
    return std::any_of(tx.begin(), tx.end(), [&](const Primitive& primitive) {
        if (const auto* c = std::get_if<CreatePrimitive>(&primitive)) return input(c->parent);
        if (const auto* d = std::get_if<DeletePrimitive>(&primitive)) return input(d->parent);
        if (const auto* v = std::get_if<SetPrimitive>(&primitive)) return input(v->id);
        if (const auto* m = std::get_if<MovePrimitive>(&primitive)) {
            return input(m->id) || input(m->old_parent) || input(m->new_parent);
        }
        return false;
    });
}

#if defined(NDEBUG)
constexpr std::uint64_t map_check_interval = 1;
#else
constexpr std::uint64_t map_check_interval = 16;
#endif

// An edit of the inputs of a bar map: mostly valid, sometimes breaking an
// invariant (a bar holding music shortened, a second meter at a bar, ...).
std::vector<Primitive> structure_edit(const RichFixture& fx, const Score& cur, IncRng& rng) {
    const auto flows = cur.children(Id(), Slot::score_flows);
    if (flows.empty()) {
        return {};
    }
    const Id flow = flows[rng.below(flows.size())];
    const auto bars = cur.children(flow, Slot::flow_bars);
    const auto meters = cur.children(flow, Slot::flow_meter_changes);
    const auto map = BarMap::build(cur, flow);
    if (!map || bars.empty()) {
        return {};
    }
    const std::size_t at = rng.below(bars.size());
    const Meter* here = map->meter_at(at);
    const Rational nominal = here != nullptr ? meter_bar_duration(*here).value_or(rat(1)) : rat(1);
    std::vector<Primitive> tx;
    Score w = cur;
    auto push = [&](std::vector<Primitive> more) {
        auto next = session_apply(w, more);
        if (!next) {
            return false;
        }
        w = std::move(*next);
        tx.insert(tx.end(), more.begin(), more.end());
        return true;
    };
    auto put = [&](Id id, Property p, PropertyValue v) {
        auto prim = make_set(w, id, p, std::move(v));
        return prim.has_value() && push({Primitive(std::move(*prim))});
    };
    // Another meter with the same bar duration (mostly), so that the bars
    // stay regular.
    auto other_meter = [&]() {
        if (rng.chance(15)) {
            return meter(5, 8);
        }
        const std::int64_t factor = rng.chance(50) ? 2 : 4;
        return meter(nominal.num() * factor, nominal.den() * factor);
    };
    switch (rng.below(11)) {
    case 0:
    case 1: {
        if (bars.size() >= 10) {
            return {};
        }
        auto plan = plan_insert_bars(cur, flow, rng.below(bars.size() + 1), 1 + rng.below(2),
                                     rng.chance(80) ? nominal : rat(1, 2));
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 2:
    case 3: {
        const Id gone[] = {bars[at]};
        auto plan = plan_delete_bars(cur, flow, gone);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 4: {
        // A bar without music (mostly) made shorter or longer, or regular.
        std::size_t k = at;
        for (std::size_t i = 0; i < bars.size() && rng.chance(95); ++i, k = (k + 1) % bars.size()) {
            bool music = false;
            cur.for_each_referrer(bars[k], [&](Id r, std::uint32_t) {
                music = music || cur.find(r)->kind() == ObjectKind::cell;
            });
            if (!music) {
                break;
            }
        }
        const Rational d = rng.chance(30) ? nominal : rat(1 + static_cast<std::int64_t>(rng.below(5)), 4);
        if (!put(bars[k], Property::bar_irregular, true) || !put(bars[k], Property::bar_actual_duration, d)) {
            return {};
        }
        return tx;
    }
    case 5: {
        const Property p = rng.chance(50) ? Property::bar_counts_for_numbering
                           : rng.chance(50) ? Property::bar_numbering_restart
                                            : Property::bar_display_text;
        PropertyValue v = p == Property::bar_counts_for_numbering
                              ? PropertyValue(!cur.find(bars[at])->get<BarData>().counts_for_numbering)
                          : p == Property::bar_numbering_restart
                              ? PropertyValue(std::optional<std::int64_t>(rng.range(1, 40)))
                              : PropertyValue(std::optional<std::string>(std::to_string(at) + "a"));
        put(bars[at], p, std::move(v));
        return tx;
    }
    case 6: {
        const Id id = Id::from_value(cur.allocator().next_value());
        push({AllocateIdsPrimitive{1},
              CreatePrimitive{flow, Slot::flow_meter_changes, rng.below(meters.size() + 1),
                              {Object{id, flow, Slot::flow_meter_changes,
                                      MeterChangeData{Anchor{bars[at], Rational(), 0}, other_meter()}}}}});
        return tx;
    }
    case 7: {
        if (meters.empty()) {
            return {};
        }
        const Id m = meters[rng.below(meters.size())];
        put(m, Property::meter_position, Anchor{bars[at], Rational(), 0});
        return tx;
    }
    case 8: {
        if (meters.empty()) {
            return {};
        }
        const Id m = meters[rng.below(meters.size())];
        if (rng.chance(40)) {
            put(m, Property::meter_value, other_meter());
            return tx;
        }
        auto plan = plan_delete(cur, m);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 9: {
        if (flows.size() < 4 && (flows.size() < 3 || rng.chance(50))) {
            if (cur.find(fx.piano) == nullptr || cur.children(fx.piano, Slot::player_instruments).empty()) {
                return {}; // the generator's edits removed the piano
            }
            LayoutDoc d(cur);
            const Id f = d.flow({fx.piano}, 1 + rng.below(4), rng.chance(50) ? meter(3, 4) : meter(6, 8));
            d.key(f, Anchor{d.bar(f, 0), Rational(), 0}, std_key(0, KeyMode::major));
            d.tempo(f, Anchor{d.bar(f, 0), Rational(), 0}, 100);
            return d.log;
        }
        if (flow == fx.flow || flow == fx.flow_b) {
            return {};
        }
        auto plan = plan_delete(cur, flow);
        return plan ? *plan : std::vector<Primitive>{};
    }
    default: {
        auto move = make_move(cur, flow, Id(), Slot::score_flows, rng.below(flows.size()));
        if (move) {
            push({Primitive(std::move(*move))});
        }
        return tx;
    }
    }
}

struct SessionStats {
    // Committed edits, and committed undos and redos, that changed each
    // input of a bar map; steps with at least two flows; kept maps compared.
    std::array<std::uint64_t, map_input_count> inputs{}, inputs_replayed{};
    std::uint64_t structure = 0, two_flows = 0, maps_survived = 0, maps_published = 0;
    std::uint64_t map_checks = 0;
    std::uint64_t objects = 0; // live objects, summed over the commits
    std::uint64_t steps = 0, edits = 0, pastes = 0, undos = 0, redos = 0, committed = 0, rejected = 0,
                  scoped = 0, max_depth = 0;
};

} // namespace

TEST_CASE("SPEC-001-R-180 SPEC-002-R-94 a long live session of at least 100000 mixed edits, paste-like cell "
          "replacements, undos and redos on one document: the document's verdict and the incremental validator "
          "equal the full validator after every step") {
    const RichFixture& fx = session_fixture();
    NullServices services;
    auto created = ModelDocument::create(fx.d.score, services);
    REQUIRE(created.has_value());
    std::unique_ptr<ModelDocument> doc = std::move(created).value();
    Score cur = fx.d.score;
    RevisionNumber revision = 0;
    // As the document keeps its own: valid for `cur`, cleared after a commit
    // the scoped checks did not decide.
    IncrementalCache shadow;
    std::vector<std::shared_ptr<const ChangeSet>> done, undone;
    IncRng rng{0x5E55100Du};
    SessionStats st;
    const std::uint64_t steps = session_steps();
    for (std::uint64_t step = 0; step < steps; ++step) {
        ++st.steps;
        // What to do: undo more often the deeper the history (the document
        // stays close to the fixture's richness),
        const std::size_t what = rng.below(100);
        // and more often still once edits have removed much of its music.
        const std::size_t undo_share = cur.object_count() * 10 < fx.d.score.object_count() * 8
                                           ? 60
                                           : 18 + std::min<std::size_t>(done.size() / 4, 30);
        enum class Op { edit, paste, undo, redo, structure } op;
        if (!done.empty() && what < undo_share) {
            op = Op::undo;
        } else if (!undone.empty() && what < undo_share + 10) {
            op = Op::redo;
        } else if (what >= 75) {
            op = Op::paste;
        } else if (what >= 62) {
            op = Op::structure;
        } else {
            op = Op::edit;
        }
        std::vector<Primitive> tx;
        std::shared_ptr<const ChangeSet> target;
        if (op == Op::undo) {
            target = done.back();
            for (auto it = target->primitives.rbegin(); it != target->primitives.rend(); ++it) {
                auto inv = inverse(*it);
                REQUIRE(inv.has_value());
                if (*inv) {
                    tx.push_back(std::move(**inv));
                }
            }
        } else if (op == Op::redo) {
            target = undone.back();
            for (const Primitive& p : target->primitives) {
                if (!std::holds_alternative<AllocateIdsPrimitive>(p)) {
                    tx.push_back(p);
                }
            }
        } else if (op == Op::paste) {
            tx = paste_like(fx, cur, rng);
        } else if (op == Op::structure) {
            tx = structure_edit(fx, cur, rng);
        } else {
            TransactionGenerator g(rng, cur);
            tx = g.transaction();
        }
        if (tx.empty() && op != Op::undo && op != Op::redo) {
            continue;
        }
        const std::optional<Score> after = session_apply(cur, tx);
        if (!after) {
            // Not applicable (a redo over later edits): the document must
            // refuse it too.
            REQUIRE((op == Op::undo || op == Op::redo));
            auto r = op == Op::undo ? doc->undo(*target) : doc->redo(*target);
            REQUIRE_FALSE(r.has_value());
            (op == Op::undo ? done : undone).pop_back();
            continue;
        }
        auto inc = find_incremental_violations(cur, *after, tx, &shadow);
        REQUIRE(inc.has_value());
        auto full = find_document_violations(*after);
        REQUIRE(full.has_value());
        if (!same_violations(inc->violations, *full)) {
            INFO("step " << step);
            INFO("incremental: " << violation_text(inc->violations));
            INFO("full: " << violation_text(*full));
            REQUIRE(same_violations(inc->violations, *full));
        }
        // The same step on the document's own value: the bar maps it keeps
        // that survive the change (also one that will be refused) equal
        // those of the same document without kept maps, and full validation
        // gives the same result with and without them.
        const std::uint64_t interval = map_check_interval; // not constant: MSVC C4127
        std::optional<Score> bare_copy;
        if (step % interval == 0 || writes_map_input(cur, tx)) {
            ++st.map_checks;
            const std::optional<Score> live = session_apply(doc->acquire({0, 0})->score, tx);
            REQUIRE(live.has_value());
            bare_copy = without_maps(*live);
            const Score& bare = *bare_copy;
            INFO("step " << step << " op " << static_cast<int>(op));
            st.maps_survived += check_kept_maps(*live, bare);
            const auto with = find_document_violations(*live);
            const auto without = find_document_violations(bare);
            REQUIRE(with.has_value());
            REQUIRE(without.has_value());
            INFO("with kept maps: " << violation_text(*with));
            INFO("without: " << violation_text(*without));
            REQUIRE(same_violations(*with, *without));
            REQUIRE(same_violations(*without, *full));
        }
        jubelle::core::Result<std::shared_ptr<const ChangeSet>> r =
            op == Op::undo   ? doc->undo(*target)
            : op == Op::redo ? doc->redo(*target)
                             : doc->submit({revision, false, false, 0, "edit", tx});
        if (r.has_value() != full->empty()) {
            INFO("step " << step << " op " << static_cast<int>(op) << ": the document "
                         << (r.has_value() ? "accepted" : "refused") << ", the full validator found "
                         << violation_text(*full));
            if (!r.has_value()) {
                INFO("error code " << static_cast<int>(r.error().code()));
            }
            REQUIRE(r.has_value() == full->empty());
        }
        if (r.has_value()) {
            ++st.committed;
            revision = (*r)->after;
            cur = *after;
            if (bare_copy) {
                const Score& bare = *bare_copy;
                // The published value keeps the bar map of every flow.
                INFO("step " << step << " op " << static_cast<int>(op) << ", published");
                const Score now = doc->acquire({0, 0})->score;
                REQUIRE(canonically_equal(now, bare, CompareAllocator::no, CompareSaveStamps::yes));
                const std::size_t kept = check_kept_maps(now, bare);
                REQUIRE(kept == now.children(Id(), Slot::score_flows).size());
                st.maps_published += kept;
                st.two_flows += kept >= 2 ? 1 : 0;
            }
            for (MapInput input : map_inputs(tx)) {
                ++(op == Op::undo || op == Op::redo ? st.inputs_replayed : st.inputs)[input];
            }
            if (inc->route != IncrementalRoute::scoped) {
                shadow.clear();
            } else {
                ++st.scoped;
            }
            if (op == Op::undo) {
                done.pop_back();
                undone.push_back(target);
                ++st.undos;
            } else if (op == Op::redo) {
                undone.pop_back();
                done.push_back(target);
                ++st.redos;
            } else {
                if ((*r)->undoable) {
                    done.push_back(*r);
                }
                if (rng.chance(70)) {
                    undone.clear(); // a new edit usually ends the redo chain
                }
                ++(op == Op::paste ? st.pastes : op == Op::structure ? st.structure : st.edits);
            }
            st.objects += cur.object_count();
            st.max_depth = std::max<std::uint64_t>(st.max_depth, done.size());
        } else {
            ++st.rejected;
            if (op == Op::undo) {
                done.pop_back(); // the top change can always be undone; see below
                FAIL("undo of the last change refused at step " << step);
            } else if (op == Op::redo) {
                undone.pop_back();
            }
        }
        if (step % 256 == 0) {
            doc->collect();
        }
    }
    std::printf("[T-M01-15] long session: %llu steps; committed %llu (%llu edits, %llu paste-like, %llu undos, "
                "%llu redos), %llu refused; %llu decided by the scoped checks; history depth up to %llu\n",
                static_cast<unsigned long long>(st.steps), static_cast<unsigned long long>(st.committed),
                static_cast<unsigned long long>(st.edits), static_cast<unsigned long long>(st.pastes),
                static_cast<unsigned long long>(st.undos), static_cast<unsigned long long>(st.redos),
                static_cast<unsigned long long>(st.rejected), static_cast<unsigned long long>(st.scoped),
                static_cast<unsigned long long>(st.max_depth));
    std::printf("[T-M01-15] bar maps: checked at %llu steps; %llu structure edits; %llu surviving and %llu published maps equal to fresh ones; "
                "%llu checked commits with two flows or more; committed edits (undos and redos):",
                static_cast<unsigned long long>(st.map_checks),
                static_cast<unsigned long long>(st.structure), static_cast<unsigned long long>(st.maps_survived),
                static_cast<unsigned long long>(st.maps_published), static_cast<unsigned long long>(st.two_flows));
    for (std::size_t i = 0; i < map_input_count; ++i) {
        std::printf(" %s %llu (%llu)", map_input_names[i], static_cast<unsigned long long>(st.inputs[i]),
                    static_cast<unsigned long long>(st.inputs_replayed[i]));
    }
    std::printf("; %llu objects on average (the fixture: %llu)\n",
                static_cast<unsigned long long>(st.objects / std::max<std::uint64_t>(st.committed, 1)),
                static_cast<unsigned long long>(fx.d.score.object_count()));
    // Every input of a bar map was changed, undone and redone; most of the
    // session has several flows, and maps outlive changes.
    if (steps >= 10000) {
        for (std::size_t i = 0; i < map_input_count; ++i) {
            INFO(map_input_names[i]);
            CHECK(st.inputs[i] >= 10);
            CHECK(st.inputs_replayed[i] >= 10);
        }
    }
    // The document stays rich in music.
    CHECK(st.objects * 10 > st.committed * fx.d.score.object_count() * 6);
    CHECK(st.two_flows * 4 > st.map_checks);
    CHECK(st.maps_survived > st.map_checks);
    CHECK(st.steps >= std::min<std::uint64_t>(steps, 100000));
    // The session exercises every operation, both routes and refusals.
    CHECK(st.pastes * 20 > st.committed);
    CHECK(st.undos * 10 > st.committed);
    CHECK(st.redos * 50 > st.committed);
    CHECK(st.scoped * 5 > st.committed);
    CHECK(st.rejected * 10 > st.steps);
    doc->close();
    while (doc->backlog() != 0) {
        doc->collect();
    }
}

TEST_CASE("SPEC-001-R-180 cell-deleting edits are decided by the scoped checks with the full validator's verdict") {
    const RichFixture& fx = session_fixture();
    const Score s = fx.d.score;
    auto verdict = [&](const std::vector<Primitive>& tx) {
        const Score after = session_apply(s, tx).value();
        auto inc = find_incremental_violations(s, after, tx);
        REQUIRE(inc.has_value());
        auto full = find_document_violations(after);
        REQUIRE(full.has_value());
        INFO("incremental: " << violation_text(inc->violations));
        INFO("full: " << violation_text(*full));
        CHECK(same_violations(inc->violations, *full));
        return std::make_pair(inc->route, *full);
    };
    auto planned = [&](Id flow, Id staff, Id bar) {
        const Id c = cell_in(s, timeline_in(s, flow, staff), bar);
        REQUIRE(c.is_valid());
        auto plan = plan_delete(s, c);
        REQUIRE(plan.has_value());
        return *plan;
    };
    SECTION("a plain cell (the flute's bar 1, which becomes a bar rest)") {
        auto [route, full] = verdict(planned(fx.flow, fx.flute_staff, fx.bar(1)));
        CHECK(full.empty());
        CHECK(route == IncrementalRoute::scoped);
    }
    SECTION("a cell holding the target of a tie, with its policies (the tie is removed)") {
        auto [route, full] = verdict(planned(fx.flow, fx.upper, fx.bar(1)));
        CHECK(full.empty());
        CHECK(route == IncrementalRoute::scoped);
    }
    SECTION("cells of two flows and three staves in one transaction") {
        std::vector<Primitive> tx = planned(fx.flow, fx.flute_staff, fx.bar(1));
        Score w = session_apply(s, tx).value();
        for (const auto& [flow, staff, bar] :
             {std::tuple{fx.flow_b, fx.flute_staff, fx.d.bar(fx.flow_b, 0)},
              std::tuple{fx.flow_b, fx.upper, fx.d.bar(fx.flow_b, 1)}}) {
            auto plan = plan_delete(w, cell_in(w, timeline_in(w, flow, staff), bar));
            REQUIRE(plan.has_value());
            w = session_apply(w, *plan).value();
            tx.insert(tx.end(), plan->begin(), plan->end());
        }
        auto [route, full] = verdict(tx);
        CHECK(full.empty());
        CHECK(route == IncrementalRoute::scoped);
    }
    SECTION("broken: a cell holding the target of a tie, without policies (INV-003)") {
        const Id c = cell_in(s, timeline_in(s, fx.flow, fx.upper), fx.bar(1));
        auto raw = make_delete(s, c);
        REQUIRE(raw.has_value());
        auto [route, full] = verdict({Primitive(*raw)});
        CHECK(has_invariant(full, "SPEC-001-INV-003"));
        CHECK(route == IncrementalRoute::full);
    }
    SECTION("broken: the cell whose grace position a clef change at the barline needs") {
        // Bar 2 of the piano's upper staff ends with an after-grace group;
        // the clef change at (bar 3, 0, grace slot -1) needs it (INV-013).
        auto [route, full] = verdict(planned(fx.flow, fx.upper, fx.bar(2)));
        CHECK(!full.empty());
        CHECK(route == IncrementalRoute::full);
    }
    SECTION("broken: the cell starting a trill line at its trill ornament (R-087)") {
        auto [route, full] = verdict(planned(fx.flow, fx.lower, fx.bar(1)));
        CHECK(!full.empty());
        CHECK(route == IncrementalRoute::full);
    }
    SECTION("deleted and created again in one transaction (a paste over existing music)") {
        const Id tl = timeline_in(s, fx.flow, fx.flute_staff);
        std::vector<Primitive> tx = planned(fx.flow, fx.flute_staff, fx.bar(1));
        Score w = session_apply(s, tx).value();
        std::uint64_t next = w.allocator().next_value();
        IncRng rng{7};
        const Primitive alloc = AllocateIdsPrimitive{8};
        tx.push_back(alloc);
        tx.push_back(CreatePrimitive{tl, Slot::timeline_cells, 1,
                                     new_cell(tl, fx.bar(1), {nv(half), nv(quarter), nv(quarter)}, next, rng)});
        auto [route, full] = verdict(tx);
        CHECK(full.empty());
        CHECK(route == IncrementalRoute::scoped);
    }
    SECTION("through the document: undo of a cell creation and redo of a deletion keep the cache in step") {
        NullServices services;
        auto doc = ModelDocument::create(s, services);
        REQUIRE(doc.has_value());
        auto del = (*doc)->submit({0, false, false, 0, "delete", planned(fx.flow, fx.flute_staff, fx.bar(1))});
        REQUIRE(del.has_value());
        REQUIRE((*doc)->undo(**del).has_value());
        REQUIRE((*doc)->redo(**del).has_value());
        // The bar is empty again: a new cell there is accepted, a second
        // one refused (R-045).
        const Score cur = (*doc)->acquire({0, 0})->score;
        const Id tl = timeline_in(cur, fx.flow, fx.flute_staff);
        IncRng rng{9};
        const std::vector<NoteValue> four{nv(quarter), nv(quarter), nv(quarter), nv(quarter)};
        auto make = [&](const Score& now, std::size_t at) {
            std::uint64_t next = now.allocator().next_value();
            return std::vector<Primitive>{AllocateIdsPrimitive{10},
                                          CreatePrimitive{tl, Slot::timeline_cells, at, new_cell(tl, fx.bar(1), four, next, rng)}};
        };
        auto c1 = (*doc)->submit({3, false, false, 0, "cell", make(cur, 1)});
        REQUIRE(c1.has_value());
        auto c2 = (*doc)->submit({4, false, false, 0, "cell", make((*doc)->acquire({0, 0})->score, 2)});
        REQUIRE_FALSE(c2.has_value());
        CHECK(invariant_of(c2.error()) == "SPEC-001-R-045");
        (*doc)->close();
    }
}
