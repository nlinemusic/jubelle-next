// Test support for the time and content objects (T-M01-06c): builds flows
// with bars, meters, instrument changes and musical content through the
// primitives, as editing commands will. Builds on the organisation test
// support of T-M01-06b (tests/model/organisation/support.h, used unchanged).
#pragma once

#include "../organisation/support.h"
#include "jubelle/model/events.h"
#include "jubelle/model/property.h"
#include "jubelle/model/time.h"

#include <cstdlib>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace jm_test {

using jubelle::core::BaseValue;

inline NoteValue nv(BaseValue base, std::int64_t dots = 0) {
    return NoteValue{base, dots};
}
inline constexpr BaseValue whole = BaseValue::whole;
inline constexpr BaseValue half = BaseValue::half;
inline constexpr BaseValue quarter = BaseValue::quarter;
inline constexpr BaseValue eighth = BaseValue::eighth;
inline constexpr BaseValue sixteenth = BaseValue::n16th;

inline Meter meter(std::int64_t n, std::int64_t d) {
    Meter m;
    m.groups = {MeterGroup{{n}, d}};
    return m;
}

// A description of an item subtree, turned into objects with fresh IDs by
// Doc::make.
struct Item {
    ObjectData data;
    std::vector<Item> children;
    std::vector<Slot> slots; // the owner slot of each child
    Item& add(Slot slot, Item child) {
        children.push_back(std::move(child));
        slots.push_back(slot);
        return *this;
    }
};

inline Item chord(NoteValue v, std::vector<SpelledPitch> pitches) {
    EventData e;
    e.variant = EventVariant::chord;
    e.value = v;
    Item it{e, {}, {}};
    for (const SpelledPitch& p : pitches) {
        NoteData n;
        n.pitch = p;
        it.add(Slot::event_notes, Item{n, {}, {}});
    }
    return it;
}
inline Item note_item(NoteValue v, NoteData n) {
    EventData e;
    e.variant = EventVariant::chord;
    e.value = v;
    Item it{e, {}, {}};
    it.add(Slot::event_notes, Item{n, {}, {}});
    return it;
}
inline Item rest(NoteValue v) {
    EventData e;
    e.variant = EventVariant::rest;
    e.value = v;
    return Item{e, {}, {}};
}
inline Item space(NoteValue v) {
    EventData e;
    e.variant = EventVariant::space;
    e.value = v;
    return Item{e, {}, {}};
}
inline Item bar_rest() {
    EventData e;
    e.variant = EventVariant::rest;
    e.value = nv(whole);
    e.bar_rest = true;
    return Item{e, {}, {}};
}
inline Item tuplet(std::int64_t actual, std::int64_t normal, NoteValue unit,
                   std::vector<Item> items) {
    TupletData t;
    t.actual = actual;
    t.normal = normal;
    t.unit = unit;
    Item it{t, {}, {}};
    for (Item& i : items) {
        it.add(Slot::tuplet_items, std::move(i));
    }
    return it;
}
inline Item tremolo(std::int64_t strokes, Item a, Item b) {
    TremoloData t;
    t.strokes = strokes;
    Item it{t, {}, {}};
    it.add(Slot::tremolo_items, std::move(a));
    it.add(Slot::tremolo_items, std::move(b));
    return it;
}
inline Item with_grace(Item principal, GracePosition position, std::vector<Item> graces) {
    GraceGroupData g;
    g.position = position;
    Item group{g, {}, {}};
    for (Item& i : graces) {
        group.add(Slot::grace_events, std::move(i));
    }
    principal.add(Slot::event_grace_groups, std::move(group));
    return principal;
}

class Doc : public Builder {
public:
    Doc() = default;
    explicit Doc(Score s) : Builder(std::move(s)) {}

    // A flow for the players with `bars` bars of the meter, a meter change
    // at the first bar and each player's first instrument as an instrument
    // change at the flow start. If pickup is set, the first bar is a pickup
    // of that duration.
    Id flow(std::vector<Id> players, std::size_t bars, Meter m = meter(4, 4),
            std::optional<Rational> pickup = std::nullopt) {
        const Id f = add_flow(players);
        const Rational nominal = meter_bar_duration(m).value();
        const Id first = allocate(bars);
        for (std::size_t i = 0; i < bars; ++i) {
            BarData b;
            b.actual_duration = nominal;
            if (i == 0 && pickup) {
                b.actual_duration = *pickup;
                b.irregular = true;
                b.counts_for_numbering = false;
            }
            const Id id = next(first, i);
            apply(CreatePrimitive{f, Slot::flow_bars, i, {Object{id, f, Slot::flow_bars, b}}});
        }
        add_meter(f, first, m);
        for (Id p : players) {
            change(f, p, first_instrument(p), Anchor{first, Rational(), 0});
        }
        return f;
    }

    Id bar(Id flow, std::size_t index) const { return score.children(flow, Slot::flow_bars)[index]; }

    Id add_meter(Id flow, Id at_bar, Meter m) {
        const Id c = allocate(1);
        const std::size_t at = score.children(flow, Slot::flow_meter_changes).size();
        apply(CreatePrimitive{flow,
                              Slot::flow_meter_changes,
                              at,
                              {Object{c, flow, Slot::flow_meter_changes,
                                      MeterChangeData{Anchor{at_bar, Rational(), 0}, std::move(m)}}}});
        return c;
    }

    Id change(Id flow, Id player, Id instrument, Anchor at) {
        const Id c = allocate(1);
        InstrumentChangeData cd;
        cd.player = player;
        cd.instrument = instrument;
        cd.position = at;
        const std::size_t n = score.children(flow, Slot::flow_instrument_changes).size();
        apply(CreatePrimitive{flow,
                              Slot::flow_instrument_changes,
                              n,
                              {Object{c, flow, Slot::flow_instrument_changes, cd}}});
        return c;
    }

    // The staff timeline of (flow, staff), created if missing.
    Id timeline(Id flow, Id staff) {
        for (Id t : score.children(flow, Slot::flow_staff_timelines)) {
            if (std::get<StaffTimelineData>(score.find(t)->data).staff == staff) {
                return t;
            }
        }
        const Id t = allocate(1);
        StaffTimelineData td;
        td.staff = staff;
        const std::size_t at = score.children(flow, Slot::flow_staff_timelines).size();
        apply(CreatePrimitive{
            flow, Slot::flow_staff_timelines, at, {Object{t, flow, Slot::flow_staff_timelines, td}}});
        return t;
    }

    Id clef(Id flow, Id staff, Anchor at, Clef c, ClefAppliesTo applies = ClefAppliesTo::both) {
        const Id tl = timeline(flow, staff);
        const Id id = allocate(1);
        const std::size_t n = score.children(tl, Slot::timeline_clef_changes).size();
        apply(CreatePrimitive{tl,
                              Slot::timeline_clef_changes,
                              n,
                              {Object{id, tl, Slot::timeline_clef_changes,
                                      ClefChangeData{at, c, applies}}}});
        return id;
    }

    Id local_meter(Id flow, Id staff, Id at_bar, Meter m) {
        const Id tl = timeline(flow, staff);
        const Id id = allocate(1);
        const std::size_t n = score.children(tl, Slot::timeline_local_meters).size();
        apply(CreatePrimitive{tl,
                              Slot::timeline_local_meters,
                              n,
                              {Object{id, tl, Slot::timeline_local_meters,
                                      LocalMeterChangeData{Anchor{at_bar, Rational(), 0}, m}}}});
        return id;
    }

    // The voice `number` of the cell (flow, staff, bar), creating the cell
    // and the voice (with no items) if missing.
    Id voice(Id flow, Id staff, Id bar, std::int64_t number = 1) {
        const Id tl = timeline(flow, staff);
        Id cell;
        for (Id c : score.children(tl, Slot::timeline_cells)) {
            if (std::get<CellData>(score.find(c)->data).bar == bar) {
                cell = c;
            }
        }
        if (!cell.is_valid()) {
            cell = allocate(1);
            const std::size_t n = score.children(tl, Slot::timeline_cells).size();
            apply(CreatePrimitive{
                tl, Slot::timeline_cells, n, {Object{cell, tl, Slot::timeline_cells, CellData{bar, {}}}}});
        }
        for (Id v : score.children(cell, Slot::cell_voices)) {
            if (std::get<VoiceData>(score.find(v)->data).number == number) {
                return v;
            }
        }
        const Id v = allocate(1);
        VoiceData vd;
        vd.number = number;
        const std::size_t n = score.children(cell, Slot::cell_voices).size();
        apply(CreatePrimitive{cell, Slot::cell_voices, n, {Object{v, cell, Slot::cell_voices, vd}}});
        return v;
    }

    // Objects for an item description, with fresh IDs (allocated first).
    Subtree make(Id parent, Slot slot, const Item& item) {
        std::size_t count = 0;
        countof(item, count);
        const Id first = allocate(count);
        std::uint64_t next_id = first.value();
        Subtree out;
        build(parent, slot, item, next_id, out);
        return out;
    }

    // Replaces the voice's items (with the on-delete policies); returns the
    // new item roots.
    std::vector<Id> set_items(Id voice_id, const std::vector<Item>& items) {
        std::vector<Subtree> subs;
        for (const Item& i : items) {
            subs.push_back(make(voice_id, Slot::voice_items, i));
        }
        auto plan = plan_replace_items(score, voice_id, subs);
        REQUIRE(plan.has_value());
        for (const Primitive& p : *plan) {
            apply(p);
        }
        return std::vector<Id>(score.children(voice_id, Slot::voice_items).begin(),
                               score.children(voice_id, Slot::voice_items).end());
    }

    // Fills (flow, staff, bar) voice `number` with items.
    std::vector<Id> fill(Id flow, Id staff, Id bar, const std::vector<Item>& items,
                         std::int64_t number = 1) {
        return set_items(voice(flow, staff, bar, number), items);
    }

    std::vector<Id> notes(Id event) const {
        auto c = score.children(event, Slot::event_notes);
        return std::vector<Id>(c.begin(), c.end());
    }

    template <class T>
    const T& data(Id id) const {
        return std::get<T>(score.find(id)->data);
    }

    // Applies a plan of primitives.
    void apply_plan(const std::vector<Primitive>& plan) {
        for (const Primitive& p : plan) {
            apply(p);
        }
    }

private:
    static void countof(const Item& item, std::size_t& n) {
        ++n;
        for (const Item& child : item.children) {
            countof(child, n);
        }
    }
    static Id build(Id parent, Slot slot, const Item& item, std::uint64_t& next_id, Subtree& out) {
        const Id id = Id::from_value(next_id++);
        const std::size_t at = out.size();
        out.push_back(Object{id, parent, slot, item.data});
        for (std::size_t k = 0; k < item.children.size(); ++k) {
            const Id c = build(id, item.slots[k], item.children[k], next_id, out);
            children_of(out[at].data, item.slots[k])->push_back(c);
        }
        return id;
    }
};

// A two-player document: piano-like "Flute" (one standard staff) and a
// B-flat "Trumpet" (transposition down a major second), one flow of four
// 4/4 bars, all valid under the full validator.
struct TimeFixture {
    Doc d;
    Id flute, trumpet, flute_inst, trumpet_inst, flute_staff, trumpet_staff, flow;

    TimeFixture() {
        flute = d.add_player("Flute");
        trumpet = d.add_player("Trumpet", PlayerKind::individual, interval(-1, -2));
        flute_inst = d.first_instrument(flute);
        trumpet_inst = d.first_instrument(trumpet);
        flute_staff = d.first_staff(flute_inst);
        trumpet_staff = d.first_staff(trumpet_inst);
        flow = d.flow({flute, trumpet}, 4);
        REQUIRE(validate_all(d.score).has_value());
    }
    Id bar(std::size_t i) const { return d.bar(flow, i); }
};

// True if find_all_violations reports `inv`.
inline bool violates_all(const Score& s, std::string_view inv) {
    auto v = find_all_violations(s);
    REQUIRE(v.has_value());
    for (const Violation& x : *v) {
        if (x.invariant.view() == inv) {
            return true;
        }
    }
    return false;
}

// The violations of the full validator as text ("" if none), for messages.
inline std::string violations_text(const Score& s) {
    auto v = find_all_violations(s);
    REQUIRE(v.has_value());
    std::string out;
    for (const Violation& x : *v) {
        out += std::string(x.invariant.view()) + " #" + std::to_string(x.object.value()) + " " +
               std::string(x.what.view()) + "; ";
    }
    return out;
}

inline bool valid_all(const Score& s) {
    const bool ok = validate_all(s).has_value();
    if (!ok && std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        std::cerr << "violations: " << violations_text(s) << "\n";
    }
    return ok;
}

// The score with one object's data replaced, built through from_parts (as
// a damaged file would be loaded), for breaking invariants that the
// primitives' value checks do not prevent.
template <class F>
Score with_data(const Score& s, Id id, F&& f) {
    auto parts = s.to_parts();
    REQUIRE(parts.has_value());
    for (Object& o : parts->objects) {
        if (o.id == id) {
            f(o.data);
        }
    }
    auto out = Score::from_parts(*parts);
    REQUIRE(out.has_value());
    return *out;
}

} // namespace jm_test
