// Test support for the incremental validator (T-M02-04): a small document
// holding every kind of music the scoped checks look at (ties across
// barlines, tuplets, two-note tremolos, grace groups at a barline, a clef
// change on a grace slot, attachments of every host, slurs, hairpins, a
// trill line, a bar repeat, mid-bar key and instrument changes, a drum kit
// with unpitched notes, a second flow), and a seeded generator of
// transactions over every primitive kind, many of them breaking invariants
// on purpose. Builds on the layout support of T-M01-06f
// (tests/model/layouts/layout_support.h, used unchanged).
#pragma once

#include "../layouts/layout_support.h"
#include "jubelle/core/hash.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace jm_test {

struct IncRng {
    std::uint64_t state;
    std::uint64_t next() {
        state += 0x9E3779B97F4A7C15u;
        return jubelle::core::mix64(state);
    }
    std::size_t below(std::size_t n) { return n == 0 ? 0 : static_cast<std::size_t>(next() % n); }
    std::int64_t range(std::int64_t lo, std::int64_t hi) {
        return lo + static_cast<std::int64_t>(next() % static_cast<std::uint64_t>(hi - lo + 1));
    }
    bool chance(unsigned percent) { return below(100) < percent; }
    template <class T>
    const T& pick(const std::vector<T>& v) {
        return v[below(v.size())];
    }
};

// The rich document. Every staff of flow A (four 4/4 bars) has music; flow B
// (two 3/4 bars) has the flute and the piano.
struct RichFixture {
    LayoutDoc d;
    Id flute, piano, perc, flute_inst, piccolo_inst, piano_inst, perc_inst;
    Id flute_staff, piccolo_staff, upper, lower, perc_staff, kit, snare;
    Id flow, flow_b;
    Id full, flute_part, piano_part, perc_part;

    Id bar(std::size_t i) const { return d.bar(flow, i); }
    Anchor at(std::size_t bar_index, Rational offset = Rational(), std::int32_t grace = 0) const {
        return Anchor{bar(bar_index), offset, grace};
    }
    static Item q(Letter l, std::int32_t octave = 5) { return chord(nv(quarter), {pitch(l, 0, octave)}); }
    static Item drum(Id component, NoteValue v) {
        NoteData n;
        n.kind = PitchKind::unpitched;
        n.component = component;
        return note_item(v, n);
    }

    RichFixture() {
        const LayoutFixture fx;
        d = LayoutDoc(fx.d.score);
        flute = fx.flute;
        piano = fx.piano;
        flute_inst = fx.flute_inst;
        piano_inst = fx.piano_inst;
        flute_staff = fx.flute_staff;
        upper = fx.upper;
        lower = fx.lower;
        flow = fx.flow;
        full = fx.full;
        flute_part = fx.flute_part;
        piano_part = fx.piano_part;
        // A piccolo for the flute player, taking over mid-bar in bar 3 (R-018).
        piccolo_inst = d.add_instrument(flute, "Piccolo");
        piccolo_staff = d.first_staff(piccolo_inst);
        // Percussion: a kit, a percussion staff, unpitched notes.
        perc = d.add_player("Drums");
        perc_inst = d.first_instrument(perc);
        perc_staff = d.first_staff(perc_inst);
        kit = d.add_kit();
        snare = d.score.children(kit, Slot::kit_components)[0];
        d.set(perc_inst, Property::instrument_drum_kit, kit);
        StaffTypeSpec perc_type;
        perc_type.kind = StaffKind::percussion;
        d.set(perc_staff, Property::staff_type, perc_type);
        d.set(perc_staff, Property::staff_line_count, std::int64_t{1});
        std::vector<Id> players = d.score.find(flow) ? d.score.find(flow)->get<FlowData>().players
                                                    : std::vector<Id>{};
        players.push_back(perc);
        std::sort(players.begin(), players.end());
        d.set(flow, Property::flow_players, players);
        d.Doc::change(flow, perc, perc_inst, at(0));
        perc_part = d.layout(LayoutKind::part, {perc}, "Drums");
        std::vector<Id> shown = d.layout_data(full).players;
        shown.push_back(perc);
        d.set(full, Property::layout_players, shown);

        // Flute: lyrics with an extender in bar 0; bar 3 hands over to the
        // piccolo at the half (rests from there).
        const auto f0 = d.fill(flow, flute_staff, bar(0), {q(Letter::C), q(Letter::D), q(Letter::E), q(Letter::F)});
        LyricSyllable lyric;
        lyric.text = {run("La")};
        lyric.extender = f0[2];
        d.attach(f0[0], lyric);
        d.fill(flow, flute_staff, bar(1), {chord(nv(half), {pitch(Letter::G, 0, 5)}), rest(nv(half))});
        d.fill(flow, flute_staff, bar(3), {q(Letter::A), q(Letter::B), rest(nv(quarter)), rest(nv(quarter))});
        d.fill(flow, piccolo_staff, bar(3), {rest(nv(quarter)), rest(nv(quarter)), q(Letter::C, 6), q(Letter::D, 6)});
        d.Doc::change(flow, flute, piccolo_inst, at(3, rat(1, 2)));

        // Piano upper: a tie across the barline 0|1, a tuplet, a second
        // voice, grace groups (one after the last event of bar 2, at the
        // barline 2|3), a clef change on that grace slot, a tremolo.
        const auto u0 = d.fill(flow, upper, bar(0), {q(Letter::C), q(Letter::D), q(Letter::E), q(Letter::F)});
        const auto u1 = d.fill(flow, upper, bar(1),
                               {tuplet(3, 2, nv(eighth), {chord(nv(eighth), {pitch(Letter::F, 0, 5)}),
                                                          chord(nv(eighth), {pitch(Letter::G, 0, 5)}),
                                                          chord(nv(eighth), {pitch(Letter::A, 0, 5)})}),
                                q(Letter::B), chord(nv(half), {pitch(Letter::C, 0, 6), pitch(Letter::E, 0, 6)})});
        const Id tuplet_first = d.score.children(u1[0], Slot::tuplet_items)[0];
        d.set(d.notes(u0[3]).front(), Property::note_tie_target, d.notes(tuplet_first).front());
        d.fill(flow, upper, bar(1), {rest(nv(half)), rest(nv(half))}, 2);
        d.fill(flow, upper, bar(2),
               {with_grace(q(Letter::C), GracePosition::before,
                           {chord(nv(eighth), {pitch(Letter::B, 0, 4)}), chord(nv(eighth), {pitch(Letter::A, 0, 4)})}),
                q(Letter::D), q(Letter::E),
                with_grace(q(Letter::F), GracePosition::after, {chord(nv(sixteenth), {pitch(Letter::G, 0, 5)})})});
        d.fill(flow, upper, bar(3),
               {tremolo(3, chord(nv(half), {pitch(Letter::C, 0, 5)}), chord(nv(half), {pitch(Letter::E, 0, 5)})),
                chord(nv(half), {pitch(Letter::G, 0, 5)})});
        d.clef(flow, upper, at(3, Rational(), -1), Clef{});

        // Piano lower: articulations, a slur across the barline, a trill
        // line starting at a trill ornament, staff text, a mid-bar clef and
        // local key change.
        const auto l0 = d.fill(flow, lower, bar(0), {q(Letter::C, 3), q(Letter::D, 3), q(Letter::E, 3), q(Letter::F, 3)});
        const auto l1 = d.fill(flow, lower, bar(1), {q(Letter::G, 3), q(Letter::A, 3), q(Letter::B, 3), q(Letter::C, 4)});
        d.fill(flow, lower, bar(2), {q(Letter::D, 3), q(Letter::E, 3), q(Letter::F, 3), q(Letter::G, 3)});
        d.fill(flow, lower, bar(3), {chord(nv(whole), {pitch(Letter::C, 0, 3)})});
        d.attach(d.notes(l0[1]).front(), Articulation{ArticulationKind::staccato});
        d.attach(l0[2], Articulation{ArticulationKind::accent});
        d.attach(l1[0], Ornament{});
        d.span(flow, spanner_data(TrillLine{}, time_ends(at(1), at(1, rat(1, 2))), SpannerScope::voice, lower, 1));
        d.span(flow, spanner_data(Slur{}, note_ends(d.notes(l0[2]).front(), d.notes(l1[1]).front()),
                                  SpannerScope::instrument));
        d.span(flow, spanner_data(Hairpin{}, time_ends(at(0), at(1, rat(1, 2))), SpannerScope::staff, upper));
        d.staff_attach(flow, lower, at(2, rat(1, 4)), Text{TextKind::staff_text, {run("dolce")}, {}});
        d.system_attach(flow, at(1), Text{TextKind::system_text, {run("Allegro")}, {}});
        d.clef(flow, lower, at(2, rat(1, 4)), Clef{});
        d.local_key(flow, lower, at(1, rat(1, 4)), std_key(1, KeyMode::major));

        // Drums: unpitched notes in bars 0 to 2, a bar repeat over bar 3.
        for (std::size_t b = 0; b < 3; ++b) {
            d.fill(flow, perc_staff, bar(b),
                   {drum(snare, nv(quarter)), drum(snare, nv(quarter)), drum(snare, nv(half))});
        }
        d.span(flow, spanner_data(BarRepeat{}, time_ends(at(3), Anchor{bar(3), rat(1), 0}), SpannerScope::staff,
                                  perc_staff));

        // A mid-bar global key change at an event position.
        d.key(flow, at(2, rat(1, 2)), std_key(2, KeyMode::major));

        // Flow B: two 3/4 bars for the flute and the piano.
        flow_b = d.flow({flute, piano}, 2, meter(3, 4));
        d.key(flow_b, Anchor{d.bar(flow_b, 0), Rational(), 0}, std_key(0, KeyMode::major));
        d.tempo(flow_b, Anchor{d.bar(flow_b, 0), Rational(), 0}, 90);
        for (std::size_t b = 0; b < 2; ++b) {
            d.fill(flow_b, flute_staff, d.bar(flow_b, b), {q(Letter::E), q(Letter::F), q(Letter::G)});
            d.fill(flow_b, upper, d.bar(flow_b, b), {chord(nv(half, 1), {pitch(Letter::C, 0, 5)})});
        }
        auto v = find_document_violations(d.score);
        REQUIRE(v.has_value());
        for (const Violation& x : *v) {
            UNSCOPED_INFO(x.invariant.view() << " at " << x.object.value() << ": " << x.what.view());
        }
        REQUIRE(v->empty());
    }
};

// --- The transaction generator ----------------------------------------------------------

class TransactionGenerator {
public:
    IncRng& rng;
    const Score& s;
    std::vector<Id> ids;                          // every live object
    std::map<ObjectKind, std::vector<Id>> by_kind; // live objects by kind
    std::vector<Primitive> out;                   // the transaction so far
    Score working;                                // s with `out` applied

    TransactionGenerator(IncRng& r, const Score& score) : rng(r), s(score), working(score) {
        s.for_each_object([&](const ObjectRef& o) {
            ids.push_back(o.id);
            by_kind[o.kind()].push_back(o.id);
        });
    }

    Id any() { return ids.empty() ? Id() : rng.pick(ids); }
    Id of_kind(ObjectKind k) {
        auto it = by_kind.find(k);
        return it == by_kind.end() || it->second.empty() ? Id() : rng.pick(it->second);
    }
    // Mostly music objects, sometimes anything.
    Id target() {
        static const ObjectKind music[] = {ObjectKind::event, ObjectKind::note,   ObjectKind::voice,
                                           ObjectKind::tuplet, ObjectKind::tremolo, ObjectKind::grace_group,
                                           ObjectKind::attachment, ObjectKind::spanner, ObjectKind::cell};
        if (rng.chance(80)) {
            const Id id = of_kind(music[rng.below(std::size(music))]);
            if (id.is_valid()) {
                return id;
            }
        }
        return any();
    }

    bool push(jubelle::core::Result<Primitive> p) {
        if (!p) {
            return false;
        }
        auto next = apply_primitive(working, *p);
        if (!next) {
            return false;
        }
        working = std::move(next).value();
        out.push_back(std::move(p).value());
        return true;
    }
    template <class P>
    bool push(jubelle::core::Result<P> p) {
        if (!p) {
            return false;
        }
        return push(jubelle::core::Result<Primitive>(Primitive(std::move(p).value())));
    }
    bool push_all(jubelle::core::Result<std::vector<Primitive>> plan) {
        if (!plan) {
            return false;
        }
        Score w = working;
        for (const Primitive& p : *plan) {
            auto next = apply_primitive(w, p);
            if (!next) {
                return false;
            }
            w = std::move(next).value();
        }
        working = std::move(w);
        out.insert(out.end(), plan->begin(), plan->end());
        return true;
    }

    // --- Values ---
    Rational small_rational() {
        static const std::int64_t num[] = {0, 1, 1, 3, 1, 1, -1, 2, 5};
        static const std::int64_t den[] = {1, 4, 2, 4, 8, 3, 4, 1, 16};
        const std::size_t i = rng.below(std::size(num));
        return Rational::make(num[i], den[i]).value();
    }
    NoteValue note_value() {
        static const BaseValue bases[] = {BaseValue::whole, BaseValue::half, BaseValue::quarter,
                                          BaseValue::eighth, BaseValue::n16th};
        return NoteValue{bases[rng.below(std::size(bases))], rng.chance(20) ? 1 : 0};
    }
    SpelledPitch spelled() {
        return SpelledPitch::make(static_cast<Letter>(rng.below(7)), Rational::integer(static_cast<std::int32_t>(rng.range(-1, 1))),
                                  static_cast<std::int32_t>(rng.range(2, 6)))
            .value();
    }
    Anchor anchor() {
        const Id flow = of_kind(ObjectKind::flow);
        const auto bars = working.children(flow, Slot::flow_bars);
        Anchor a;
        a.bar = bars.empty() ? any() : bars[rng.below(bars.size())];
        a.offset = rng.chance(50) ? Rational() : small_rational();
        a.grace_slot = rng.chance(85) ? 0 : static_cast<std::int32_t>(rng.range(-2, 0));
        return a;
    }

    // A changed value of the same type, or nullopt.
    std::optional<PropertyValue> mutate(PropertyValue v, Property p) {
        bool done = std::visit(
            [&](auto& x) -> bool {
                using T = std::remove_cvref_t<decltype(x)>;
                // T-M01-14: one return at the end, so that no instantiation
                // has unreachable code (MSVC C4702).
                bool changed = true;
                if constexpr (std::is_same_v<T, bool>) {
                    x = !x;
                } else if constexpr (std::is_same_v<T, std::int64_t>) {
                    x = rng.chance(50) ? x + (rng.chance(50) ? 1 : -1) : rng.range(-2, 9);
                } else if constexpr (std::is_same_v<T, std::optional<std::int64_t>>) {
                    if (x && rng.chance(40)) {
                        x.reset();
                    } else {
                        x = rng.range(-1, 8);
                    }
                } else if constexpr (std::is_same_v<T, Rational>) {
                    x = small_rational();
                } else if constexpr (std::is_same_v<T, std::optional<Rational>>) {
                    if (x && rng.chance(40)) {
                        x.reset();
                    } else {
                        x = small_rational();
                    }
                } else if constexpr (std::is_same_v<T, Id>) {
                    x = rng.chance(15) ? Id() : (rng.chance(60) ? of_kind(working.find(x) ? working.find(x)->kind()
                                                                                          : ObjectKind::note)
                                                                 : any());
                } else if constexpr (std::is_same_v<T, std::vector<Id>>) {
                    if (!x.empty() && rng.chance(50)) {
                        x.erase(x.begin() + static_cast<std::ptrdiff_t>(rng.below(x.size())));
                    } else {
                        x.push_back(any());
                    }
                } else if constexpr (std::is_same_v<T, NoteValue>) {
                    x = note_value();
                } else if constexpr (std::is_same_v<T, SpelledPitch>) {
                    x = spelled();
                } else if constexpr (std::is_same_v<T, std::optional<SpelledPitch>>) {
                    if (x && rng.chance(50)) {
                        x.reset();
                    } else {
                        x = spelled();
                    }
                } else if constexpr (std::is_same_v<T, EventVariant>) {
                    x = static_cast<EventVariant>(rng.below(3));
                } else if constexpr (std::is_same_v<T, PitchKind>) {
                    x = static_cast<PitchKind>(rng.below(3));
                } else if constexpr (std::is_same_v<T, GracePosition>) {
                    x = x == GracePosition::before ? GracePosition::after : GracePosition::before;
                } else if constexpr (std::is_same_v<T, Anchor>) {
                    x = anchor();
                } else if constexpr (std::is_same_v<T, SpannerEnds>) {
                    if (x.kind == AnchorKind::time) {
                        (rng.chance(50) ? x.start.position : x.end.position) = anchor();
                    } else {
                        const ObjectKind k = x.kind == AnchorKind::note ? ObjectKind::note : ObjectKind::event;
                        (rng.chance(50) ? x.start.element : x.end.element) = of_kind(k);
                    }
                } else if constexpr (std::is_same_v<T, AttachmentContent>) {
                    if (auto* l = alt_if<LyricSyllable>(x)) {
                        l->extender = rng.chance(30) ? Id() : of_kind(ObjectKind::event);
                    } else if (auto* o = alt_if<Ornament>(x)) {
                        o->kind = o->kind == OrnamentKind::trill ? OrnamentKind::mordent : OrnamentKind::trill;
                    } else if (rng.chance(50)) {
                        x = Ornament{};
                    } else {
                        x = Articulation{ArticulationKind::tenuto};
                    }
                } else if constexpr (std::is_same_v<T, SpannerContent>) {
                    if (auto* t = std::get_if<TrillLine>(&x)) {
                        t->own_symbol = !t->own_symbol;
                    } else if (auto* br = std::get_if<BarRepeat>(&x)) {
                        br->group_size = br->group_size == 1 ? 2 : 1;
                    } else {
                        return false;
                    }
                } else if constexpr (std::is_same_v<T, KeySignature>) {
                    x.fifths = rng.range(-3, 3);
                } else {
                    changed = false;
                }
                return changed;
            },
            v);
        (void)p;
        if (!done) {
            return std::nullopt;
        }
        return v;
    }

    std::vector<Property> properties_of(ObjectKind k) {
        std::vector<Property> ps;
        for (std::size_t i = 0; i < jubelle_property_count; ++i) {
            const auto p = static_cast<Property>(i);
            const PropertyInfo& info = property_info(p);
            if (!info.on_root && info.owner == k) {
                ps.push_back(p);
            }
        }
        return ps;
    }

    // --- Primitives ---
    bool set_one() {
        const Id id = target();
        ObjectRef o = working.find(id);
        if (o == nullptr) {
            return false;
        }
        const auto ps = properties_of(o->kind());
        if (ps.empty()) {
            return false;
        }
        // Common music edits more often: pitch, value, tie, variant.
        Property p = rng.pick(ps);
        if (o->kind() == ObjectKind::note && rng.chance(60)) {
            p = rng.chance(50) ? Property::note_pitch : Property::note_tie_target;
        } else if (o->kind() == ObjectKind::event && rng.chance(50)) {
            p = rng.chance(60) ? Property::event_value : Property::event_variant;
        }
        auto value = get_property(working, id, p);
        if (!value) {
            return false;
        }
        std::optional<PropertyValue> v = mutate(*value, p);
        if (p == Property::note_tie_target && rng.chance(70)) {
            v = PropertyValue(next_note(id));
        }
        if (!v) {
            return false;
        }
        return push(make_set(working, id, p, *v));
    }

    // The first note of the event after this note's event in its voice (or
    // the next bar's first event): a plausible tie target.
    Id next_note(Id note) {
        ObjectRef n = working.find(note);
        ObjectRef e = n ? working.find(n->parent) : nullptr;
        if (e == nullptr) {
            return Id();
        }
        ObjectRef list_owner = working.find(e->parent);
        const std::vector<Id>* list = list_owner ? children_of(list_owner->data, e->slot) : nullptr;
        if (list != nullptr) {
            auto it = std::find(list->begin(), list->end(), e->id);
            if (it != list->end() && std::next(it) != list->end()) {
                const auto notes = working.children(*std::next(it), Slot::event_notes);
                if (!notes.empty()) {
                    return notes.front();
                }
            }
        }
        return of_kind(ObjectKind::note);
    }

    bool delete_one() {
        const Id id = target();
        if (!id.is_valid()) {
            return false;
        }
        if (rng.chance(50)) {
            return push_all(plan_delete(working, id));
        }
        return push(make_delete(working, id));
    }

    // A copy of an object's subtree with fresh IDs (internal parent links
    // remapped; references kept as they are, so copies of tied notes tie
    // into the same target), into the same or another owner of that kind.
    bool create_one() {
        const Id id = target();
        ObjectRef o = working.find(id);
        if (o == nullptr) {
            return false;
        }
        auto sub = subtree_of(working, id);
        if (!sub) {
            return false;
        }
        const std::uint64_t first = working.allocator().next_value();
        if (!push(jubelle::core::Result<Primitive>(Primitive(AllocateIdsPrimitive{sub->size()})))) {
            return false;
        }
        std::map<Id, Id> map;
        for (std::size_t i = 0; i < sub->size(); ++i) {
            map[(*sub)[i].id] = Id::from_value(first + i);
        }
        Id parent = o->parent;
        if (parent.is_valid() && rng.chance(40)) {
            if (ObjectRef p = working.find(parent)) {
                const Id other = of_kind(p->kind());
                if (other.is_valid()) {
                    parent = other;
                }
            }
        }
        for (Object& x : *sub) {
            x.id = map.at(x.id);
            if (auto it = map.find(x.parent); it != map.end()) {
                x.parent = it->second;
            } else {
                x.parent = parent;
            }
            for (Slot slot : slots_of(x.kind())) {
                for (Id& c : *children_of(x.data, slot)) {
                    if (auto it = map.find(c); it != map.end()) {
                        c = it->second;
                    }
                }
            }
        }
        const std::size_t n = working.children(parent, o->slot).size();
        return push(jubelle::core::Result<Primitive>(Primitive(
            CreatePrimitive{parent, o->slot, rng.below(n + 1), std::move(*sub)})));
    }

    bool move_one() {
        const Id id = target();
        ObjectRef o = working.find(id);
        if (o == nullptr || !o->parent.is_valid()) {
            return false;
        }
        Id parent = o->parent;
        if (rng.chance(60)) {
            if (ObjectRef p = working.find(parent)) {
                const Id other = of_kind(p->kind());
                if (other.is_valid()) {
                    parent = other;
                }
            }
        }
        const std::size_t n = working.children(parent, o->slot).size();
        return push(make_move(working, id, parent, o->slot, rng.below(n + 1)));
    }

    // Replaces a voice's items: a value change, a dropped, duplicated or
    // swapped item, or a merge of two quarters into a half (valid), with the
    // planner (on-delete policies) or the raw primitive.
    bool replace_one() {
        const Id voice = of_kind(ObjectKind::voice);
        if (!voice.is_valid()) {
            return false;
        }
        std::vector<Subtree> items;
        for (Id item : working.children(voice, Slot::voice_items)) {
            auto sub = subtree_of(working, item);
            if (!sub) {
                return false;
            }
            items.push_back(std::move(*sub));
        }
        const int how = static_cast<int>(rng.below(5));
        if (items.empty()) {
            return false;
        }
        const std::size_t k = rng.below(items.size());
        if (how == 0) {
            if (auto* e = std::get_if<EventData>(&items[k].front().data)) {
                e->value = note_value();
            }
        } else if (how == 1) {
            items.erase(items.begin() + static_cast<std::ptrdiff_t>(k));
        } else if (how == 2 && items.size() > 1) {
            std::swap(items[k], items[(k + 1) % items.size()]);
        } else if (how == 3 && k + 1 < items.size()) {
            // Merge item k and k+1 into item k with the sum's value when both
            // are quarter events.
            auto* a = std::get_if<EventData>(&items[k].front().data);
            auto* b = std::get_if<EventData>(&items[k + 1].front().data);
            if (a && b && a->value == NoteValue{BaseValue::quarter, 0} && b->value == a->value) {
                a->value = NoteValue{BaseValue::half, 0};
                items.erase(items.begin() + static_cast<std::ptrdiff_t>(k + 1));
            } else {
                a = nullptr;
            }
        } else {
            // Duplicate with fresh IDs.
            const std::uint64_t first = working.allocator().next_value();
            if (!push(jubelle::core::Result<Primitive>(Primitive(AllocateIdsPrimitive{items[k].size()})))) {
                return false;
            }
            Subtree copy = items[k];
            std::map<Id, Id> map;
            for (std::size_t i = 0; i < copy.size(); ++i) {
                map[copy[i].id] = Id::from_value(first + i);
            }
            for (Object& x : copy) {
                x.id = map.at(x.id);
                if (auto it = map.find(x.parent); it != map.end()) {
                    x.parent = it->second;
                }
                for (Slot slot : slots_of(x.kind())) {
                    for (Id& c : *children_of(x.data, slot)) {
                        if (auto it = map.find(c); it != map.end()) {
                            c = it->second;
                        }
                    }
                }
            }
            items.insert(items.begin() + static_cast<std::ptrdiff_t>(k), std::move(copy));
        }
        if (rng.chance(60)) {
            return push_all(plan_replace_items(working, voice, std::move(items)));
        }
        return push(make_replace_items(working, voice, std::move(items)));
    }

    // Typical valid edits: a pitch change, an attachment added or removed.
    bool edit_one() {
        switch (rng.below(4)) {
        case 0: {
            const Id note = of_kind(ObjectKind::note);
            ObjectRef o = working.find(note);
            if (o == nullptr || o->get<NoteData>().kind != PitchKind::pitched) {
                return false;
            }
            return push(make_set(working, note, Property::note_pitch, spelled()));
        }
        case 1: {
            const Id host = rng.chance(50) ? of_kind(ObjectKind::event) : of_kind(ObjectKind::note);
            ObjectRef o = working.find(host);
            if (o == nullptr) {
                return false;
            }
            const Id a = Id::from_value(working.allocator().next_value());
            if (!push(jubelle::core::Result<Primitive>(Primitive(AllocateIdsPrimitive{1})))) {
                return false;
            }
            const Slot slot = o->kind() == ObjectKind::note ? Slot::note_attachments : Slot::event_attachments;
            AttachmentContent c = rng.chance(50) ? AttachmentContent(Articulation{ArticulationKind::staccato})
                                                 : AttachmentContent(Ornament{});
            return push(jubelle::core::Result<Primitive>(Primitive(CreatePrimitive{
                host, slot, working.children(host, slot).size(), {Object{a, host, slot, att(c)}}})));
        }
        case 2: {
            const Id a = of_kind(ObjectKind::attachment);
            return a.is_valid() && push_all(plan_delete(working, a));
        }
        default: {
            // Toggle a tie to the next chord's first note.
            const Id note = of_kind(ObjectKind::note);
            ObjectRef o = working.find(note);
            if (o == nullptr) {
                return false;
            }
            const Id t = o->get<NoteData>().tie_target.is_valid() ? Id() : next_note(note);
            return push(make_set(working, note, Property::note_tie_target, t));
        }
        }
    }

    // One transaction of one to three steps; empty if nothing applied.
    std::vector<Primitive> transaction() {
        const std::size_t steps = 1 + rng.below(3);
        for (std::size_t i = 0; i < steps; ++i) {
            for (int attempt = 0; attempt < 4; ++attempt) {
                bool ok = false;
                const std::size_t what = rng.below(100);
                if (what < 22) {
                    ok = set_one();
                } else if (what < 40) {
                    ok = replace_one();
                } else if (what < 52) {
                    ok = delete_one();
                } else if (what < 64) {
                    ok = create_one();
                } else if (what < 74) {
                    ok = move_one();
                } else if (what < 78) {
                    ok = push(jubelle::core::Result<Primitive>(Primitive(AllocateIdsPrimitive{1 + rng.below(3)})));
                } else {
                    ok = edit_one();
                }
                if (ok) {
                    break;
                }
            }
        }
        return out;
    }
};

inline std::string violation_text(const std::vector<Violation>& v) {
    std::string out;
    for (const Violation& x : v) {
        out += std::string(x.invariant.view()) + "@" + std::to_string(x.object.value()) + ":" +
               std::string(x.what.view()) + "; ";
    }
    return out;
}

inline bool same_violations(const std::vector<Violation>& a, const std::vector<Violation>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].invariant.view() != b[i].invariant.view() || a[i].object != b[i].object ||
            a[i].what.view() != b[i].what.view()) {
            return false;
        }
    }
    return true;
}

} // namespace jm_test
