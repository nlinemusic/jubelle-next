#include <catch2/catch_test_macros.hpp>
#include "../../src/selection/beat_cycle.h"
#include "jubelle/selection/selection.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>

using namespace jubelle;
using namespace jubelle::model;
using namespace jubelle::selection;
namespace {
template<class T> T must(core::Result<T> result) {
    REQUIRE((result.has_value())); return std::move(*result);
}
template<class T> T must(std::optional<T> result) {
    REQUIRE((result.has_value())); return std::move(*result);
}
Rational frac(std::int64_t n, std::int64_t d) { return must(Rational::make(n, d)); }
SpelledPitch pitch(Letter l, std::int32_t o, Rational alt = {}) { return must(SpelledPitch::make(l, alt, o)); }
template<class R> bool has(const R& ids, Id id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}
struct Fixture {
    Score::Parts parts;
    Id flow, b1, b2, b3, layout, part1;
    Id p1, p2, p3, i1, s1, s2, s3, timeline1, voice1, voice2;
    Id chord, n1, n2, staccato, grace, grace_note, triplet, triplet_note,
        v2note, hidden_note, third_note, bar2note, dynamic, break_id;

    Id add(Id parent, Slot slot, ObjectData value) {
        const Id id = must(parts.allocator.allocate());
        if (parent.is_valid()) {
            auto it = std::find_if(parts.objects.begin(), parts.objects.end(),
                [&](const Object& o){ return o.id == parent; });
            REQUIRE((it != parts.objects.end()));
            auto* list = children_of(it->data, slot); REQUIRE((list != nullptr));
            list->push_back(id);
        } else {
            parts.root_children[root_slot_index(slot)].push_back(id);
        }
        parts.objects.push_back({id, parent, slot, std::move(value)});
        return id;
    }
    template<class T> T& value(Id id) {
        for (auto& o : parts.objects) if (o.id == id) return std::get<T>(o.data);
        std::abort();
    }
    Id player(const char* name, bool trumpet, Id& instrument, Id& staff) {
        PlayerData p; p.name_full = name; p.name_short = name;
        Id id = add({}, Slot::score_players, p);
        InstrumentData i; i.type_id = trumpet ? "brass.trumpet" : "woodwind.flute";
        i.name_full = name; i.name_short = name;
        i.family = trumpet ? InstrumentFamily::brass : InstrumentFamily::woodwind;
        if (trumpet) i.transposition = SpelledInterval::make(-1, Rational::integer(-2));
        instrument = add(id, Slot::player_instruments, i);
        staff = add(instrument, Slot::instrument_staves, StaffData{});
        return id;
    }
    Id make_voice(Id timeline, Id bar, std::int64_t number) {
        Id cell;
        for (Id c : value<StaffTimelineData>(timeline).cells)
            if (value<CellData>(c).bar == bar) cell = c;
        if (!cell.is_valid()) { CellData c; c.bar = bar; cell = add(timeline, Slot::timeline_cells, c); }
        VoiceData v; v.number = number;
        return add(cell, Slot::cell_voices, v);
    }
    Id event(Id owner, Slot slot, core::BaseValue base, bool rest = false, std::int64_t dots = 0) {
        EventData e; e.variant = rest ? EventVariant::rest : EventVariant::chord;
        e.value = {base, dots};
        return add(owner, slot, e);
    }
    Id note(Id owner, SpelledPitch p) {
        NoteData n; n.pitch = p; return add(owner, Slot::event_notes, n);
    }
    Fixture() {
        parts.document_id = DocumentId::from_random_bytes({});
        Id i2, i3;
        p1 = player("Trumpet 1", true, i1, s1);
        p2 = player("Trumpet 2", true, i2, s2);
        p3 = player("Flute", false, i3, s3);
        FlowData f; f.players = {p1, p2, p3};
        flow = add({}, Slot::score_flows, f);
        b1 = add(flow, Slot::flow_bars, BarData{});
        b2 = add(flow, Slot::flow_bars, BarData{});
        b3 = add(flow, Slot::flow_bars, BarData{});
        MeterChangeData meter; meter.position.bar = b1;
        add(flow, Slot::flow_meter_changes, meter);
        KeyChangeData key; key.position.bar = b1;
        add(flow, Slot::flow_key_changes, key);
        TempoMarkData tempo; tempo.position.bar = b1;
        add(flow, Slot::flow_tempo_marks, tempo);
        for (auto [p, i] : {std::pair{p1, i1}, std::pair{p2, i2}, std::pair{p3, i3}}) {
            InstrumentChangeData change; change.player = p; change.instrument = i; change.position.bar = b1;
            add(flow, Slot::flow_instrument_changes, change);
        }
        StaffTimelineData t; t.staff = s1;
        timeline1 = add(flow, Slot::flow_staff_timelines, t);
        t.staff = s2; const Id t2 = add(flow, Slot::flow_staff_timelines, t);
        t.staff = s3; const Id t3 = add(flow, Slot::flow_staff_timelines, t);
        voice1 = make_voice(timeline1, b1, 1);
        chord = event(voice1, Slot::voice_items, core::BaseValue::eighth);
        n1 = note(chord, pitch(Letter::F, 5));
        n2 = note(chord, pitch(Letter::D, 5));
        AttachmentData mark; mark.content = Articulation{ArticulationKind::staccato};
        staccato = add(chord, Slot::event_attachments, mark);
        triplet = add(voice1, Slot::voice_items, TupletData{});
        const Id tr1 = event(triplet, Slot::tuplet_items, core::BaseValue::eighth);
        triplet_note = note(tr1, pitch(Letter::G, 5));
        const Id tr2 = event(triplet, Slot::tuplet_items, core::BaseValue::eighth);
        note(tr2, pitch(Letter::A, 5));
        const Id tr3 = event(triplet, Slot::tuplet_items, core::BaseValue::eighth);
        note(tr3, pitch(Letter::B, 5));
        grace = add(tr1, Slot::event_grace_groups, GraceGroupData{});
        const Id ge = event(grace, Slot::grace_events, core::BaseValue::eighth);
        grace_note = note(ge, pitch(Letter::C, 6));
        event(voice1, Slot::voice_items, core::BaseValue::quarter, true, 1);
        event(voice1, Slot::voice_items, core::BaseValue::quarter, true);
        voice2 = make_voice(timeline1, b1, 2);
        v2note = note(event(voice2, Slot::voice_items, core::BaseValue::quarter), pitch(Letter::F, 4));
        event(voice2, Slot::voice_items, core::BaseValue::half, true, 1);
        const Id vbar2 = make_voice(timeline1, b2, 1);
        bar2note = note(event(vbar2, Slot::voice_items, core::BaseValue::whole), pitch(Letter::C, 5));
        const Id vhidden = make_voice(t2, b1, 1);
        hidden_note = note(event(vhidden, Slot::voice_items, core::BaseValue::whole), pitch(Letter::G, 4));
        const Id vthird = make_voice(t3, b1, 1);
        third_note = note(event(vthird, Slot::voice_items, core::BaseValue::whole), pitch(Letter::G, 4));
        AttachmentData d; d.content = Dynamic{DynamicKind::mf, {}, {}, {}, {}};
        d.position.bar = b1;
        dynamic = add(timeline1, Slot::timeline_attachments, d);
        LayoutData full; full.kind = LayoutKind::full_score;
        full.players = {p1, p2, p3}; full.name = "Full";
        layout = add({}, Slot::score_layouts, full);
        add(layout, Slot::layout_condensing_settings, CondensingSettingsData{});
        break_id = add(layout, Slot::layout_marks, LayoutMarkData{LayoutBreak{b1}});
        for (Id p : {p1, p2, p3}) {
            LayoutData part; part.kind = LayoutKind::part; part.players = {p};
            part.name = "Part " + std::to_string(p.value());
            const Id id = add({}, Slot::score_layouts, part);
            if (p == p1) part1 = id;
            add(id, Slot::layout_condensing_settings, CondensingSettingsData{});
        }
    }
    Score score() const {
        auto result = must(Score::from_parts(parts));
        auto violations = must(find_document_violations(result));
        for (const auto& v : violations)
            std::cerr << v.invariant.view() << " @ " << v.object.value() << ": " << v.what.view() << '\n';
        REQUIRE((violations.empty()));
        return result;
    }
    View view() const { return {42, layout, {s1, s2, s3}, {s1, s3}}; }
    Index index(Revision revision = 1) const { return must(Index::build(score(), revision, view())); }
    void erase_note(Id n) {
        std::erase_if(parts.objects, [&](const Object& o){ return o.id == n; });
        std::erase(value<EventData>(chord).notes, n);
    }
    Id insert_bar(std::size_t position) {
        const Id b = add(flow, Slot::flow_bars, BarData{});
        auto& seq = value<FlowData>(flow).bars;
        seq.pop_back(); seq.insert(seq.begin() + static_cast<std::ptrdiff_t>(position), b);
        return b;
    }
};
TEST_CASE("SPEC-023-R-04 selection") {
    Fixture f; auto idx = f.index();
    const auto none = idx.clear();
    REQUIRE((none.kind() == Kind::none && none.revision() == 1));
    for (auto preset : {Preset::all_music, Preset::notes_only, Preset::markings_only, Preset::voice_1, Preset::voice_2}) {
        const auto filter = Filter::preset(preset);
        REQUIRE((!filter.admits(Category::layout, {})));
        REQUIRE((!filter.admits(Category::playback, {})));
        REQUIRE((!filter.admits(Category::linked_passages, {})));
    }
    const auto all_filter = Filter::preset(Preset::everything);
    REQUIRE((all_filter.admits(Category::layout, {}) && all_filter.admits(Category::playback, {}) &&
          all_filter.admits(Category::linked_passages, {})));
    REQUIRE((!idx.single(Id::from_value(999999))));
    REQUIRE((!idx.single(f.p1))); // not a selectable notation object
    const auto s = must(idx.single(f.n1));
    REQUIRE((s.kind() == Kind::single && s.anchor() == f.n1));
    const auto l = must(idx.add(s, f.n2));
    REQUIRE((l.kind() == Kind::list && l.ids().size() == 2 && l.ids()[0] == f.n1 && l.anchor() == f.n2));
    auto anchor = must(idx.add(l, f.n1));
    REQUIRE((anchor.ids().size() == 2 && anchor.anchor() == f.n1));
    REQUIRE((must(idx.toggle(anchor, f.n1)).anchor() == f.n2));
    REQUIRE((must(idx.toggle(s, f.n1)).kind() == Kind::none));
    REQUIRE((must(idx.change_filter(l, Filter::preset(Preset::notes_only))) == l));
    auto all = must(idx.select_bars(f.flow, f.b1, f.b1, {f.s3, f.s1}));
    REQUIRE((all.range()->staves == std::vector<Id>({f.s1, f.s3})));
    REQUIRE(((all.range()->end == Anchor{f.b1, Rational::integer(1), 0})));
    const auto ids = must(idx.enumerate(all));
    REQUIRE((has(ids, f.n1) && has(ids, f.n2) && has(ids, f.triplet) && has(ids, f.grace_note)));
    REQUIRE((has(ids, f.dynamic) && has(ids, f.staccato) && !has(ids, f.break_id)));
    REQUIRE((!has(ids, f.hidden_note) && !has(ids, f.bar2note)));
    auto everything = must(idx.change_filter(all, Filter::preset(Preset::everything)));
    REQUIRE((has(must(idx.enumerate(everything)), f.break_id)));
    REQUIRE((must(idx.describe(everything)).find("breaks and layout spacers") != std::string::npos));
    auto voice = must(idx.change_filter(all, Filter::preset(Preset::voice_2)));
    auto v2 = must(idx.enumerate(voice));
    REQUIRE((has(v2, f.v2note) && has(v2, f.dynamic) && !has(v2, f.n1) && !has(v2, f.staccato)));
    auto only_notes = must(idx.change_filter(all, Filter::preset(Preset::notes_only)));
    REQUIRE((!has(must(idx.enumerate(only_notes)), f.dynamic)));
    auto list_range = must(idx.to_range(must(idx.list(std::vector<Id>{f.n1, f.third_note}, f.n1))));
    REQUIRE((list_range.range()->staves == std::vector<Id>({f.s1, f.s3})));
    REQUIRE((!has(must(idx.enumerate(list_range)), f.hidden_note)));
    Range r{f.flow, {f.b1, frac(1, 16), 0}, {f.b1, frac(3, 16), 0},
            {f.s1}, {f.b1, frac(1, 16), 0}, {f.b1, frac(3, 16), 0},
            End::end, f.s1, f.s1, {}};
    auto snapped = must(idx.make_range(r));
    REQUIRE((snapped.range()->start.offset == Rational{}));
    REQUIRE((snapped.range()->end.offset == frac(3, 8))); // cut into tuplet expands to end
    auto bar = must(idx.select_bars(f.flow, f.b2, f.b2, {f.s1}));
    auto plus = must(idx.extend(bar, Unit::bar, Direction::next));
    REQUIRE((plus.range()->end.bar == f.b3));
    auto back = must(idx.extend(plus, Unit::bar, Direction::previous));
    REQUIRE((back.range()->start == bar.range()->start && back.range()->end == bar.range()->end));
    auto other = must(idx.extend(back, Unit::bar, Direction::previous));
    REQUIRE((other.range()->start.bar == f.b1 && other.range()->end.bar == f.b2));
    REQUIRE((other.range()->active == End::start));
    auto staff = must(idx.extend_staff(bar, Direction::next));
    REQUIRE((staff.range()->staves == std::vector<Id>({f.s1, f.s3})));
    REQUIRE((staff.range()->start == bar.range()->start && staff.range()->end == bar.range()->end));
    REQUIRE((!f.index(2).enumerate(all))); // stale revision must not enumerate
    View second = f.view(); second.id = 77;
    REQUIRE((!must(Index::build(f.score(), 1, second)).enumerate(all)));
}
TEST_CASE("SPEC-023-R-45 remap") {
    Fixture f; auto prior = f.index();
    auto l = must(prior.list(std::vector<Id>{f.n1, f.n2}, f.n1));
    auto s = must(prior.single(f.n1));
    auto r = must(prior.select_bars(f.flow, f.b1, f.b2, {f.s1, f.s3}));
    f.erase_note(f.n1);
    auto inserted = f.insert_bar(2); // immediately after selected b2
    const auto now = f.index(2);
    auto surviving = must(now.remap(prior, l));
    REQUIRE((surviving.kind() == Kind::list && surviving.ids().size() == 1 &&
          surviving.anchor() == f.n2 && !has(surviving.ids(), f.chord)));
    REQUIRE((must(now.remap(prior, s)).anchor() == f.chord));
    REQUIRE((must(now.remap(prior, s, {{f.n1, f.n2}})).anchor() == f.n2));
    auto unchanged = must(now.remap(prior, r));
    REQUIRE((unchanged.range()->end.bar == f.b2 && unchanged.revision() == 2));
    REQUIRE((unchanged.range()->end.bar != inserted));
    View part{42, f.part1, {f.s1}, {f.s1}};
    auto part_idx = must(Index::build(f.score(), 2, part));
    REQUIRE((must(part_idx.remap(now, unchanged)).range()->staves == std::vector<Id>({f.s1})));
    // Delete the bar immediately following the range: the end-of-bar anchor
    // remains on b2. Deleting b2 itself clips to the preceding survivor, b1.
    auto score = f.score();
    auto pr = must(plan_delete_bars(score, f.flow, std::span<const Id>(&inserted, 1)));
    auto deleted_after = must(apply_all(score, pr));
    REQUIRE((validate_document(deleted_after)));
    auto after_idx = must(Index::build(deleted_after, 3, f.view()));
    auto still = must(after_idx.remap(now, unchanged));
    REQUIRE((still.range()->end.bar == f.b2));
    pr = must(plan_delete_bars(deleted_after, f.flow, std::span<const Id>(&f.b2, 1)));
    auto deleted_end = must(apply_all(deleted_after, pr));
    REQUIRE((validate_document(deleted_end)));
    auto clip_idx = must(Index::build(deleted_end, 4, f.view()));
    auto clipped = must(clip_idx.remap(after_idx, still));
    REQUIRE((clipped.kind() == Kind::range && clipped.range()->start.bar == f.b1 &&
          clipped.range()->end.bar == f.b1));
    // A previously counted result is never accepted on the new revision.
    Query query; query.scope.names = {"Trumpet 1"};
    REQUIRE((!now.evaluate(query, prior.clear()).valid()));
    REQUIRE((!now.find_next(query, prior.clear(), Direction::next).valid()));
}
TEST_CASE("SPEC-023-R-65 chord position") {
    // SPEC-023-R-65 C18: F5, D5, A5, E5 in entry order.
    Fixture f;
    const auto lead = f.note(f.chord, pitch(Letter::A, 5));
    const auto second = f.note(f.chord, pitch(Letter::E, 5));
    const auto idx = f.index();
    const auto chord = must(idx.single(f.chord));
    Query q;
    q.scope.current_selection = true;
    auto search = [&](ChordEdge edge, std::size_t rank = 1) {
        q.criteria = {{ChordPositionCriterion{edge, rank}}};
        return idx.evaluate(q, chord);
    };
    REQUIRE((search(ChordEdge::top).matches == std::vector<Id>{lead}));
    REQUIRE((idx.find_next(q, chord, Direction::next).matches == std::vector<Id>{lead}));
    REQUIRE((idx.apply(q, chord, Combination::replace).selection.anchor() == lead));
    REQUIRE((idx.evaluate(q, must(idx.single(f.n1))).count() == 0));
    REQUIRE((search(ChordEdge::bottom).matches == std::vector<Id>{f.n2}));
    REQUIRE((search(ChordEdge::bottom, 2).matches == std::vector<Id>{second}));
    REQUIRE((search(ChordEdge::top, 2).matches == std::vector<Id>{f.n1}));
    REQUIRE((search(ChordEdge::inner).matches == std::vector<Id>({second, f.n1})));
    q.criteria.front().negated = true;
    REQUIRE((idx.evaluate(q, chord).matches == std::vector<Id>({f.n2, lead})));
    const auto missing = search(ChordEdge::top, 5);
    REQUIRE((missing.valid() && missing.count() == 0));
    REQUIRE((!search(ChordEdge::bottom, 0).valid()));
    REQUIRE((!search(ChordEdge::inner, 2).valid()));
    q.target = Target::rests;
    REQUIRE((!search(ChordEdge::top).valid()));
}

TEST_CASE("SPEC-023-R-66 pitch class") {
    // SPEC-023-R-65 C4, R-66. Concert F4 and F5 on a B-flat trumpet.
    Fixture f;
    const auto micro = f.note(f.chord, pitch(Letter::C, 5, frac(-1, 2)));
    const auto idx = f.index();
    const auto none = idx.clear();
    Query q;
    q.scope.names = {"Trumpet 1"};
    auto find = [&](PitchClassCriterion c) {
        q.criteria = {{c}};
        return idx.evaluate(q, none);
    };
    REQUIRE((!find({{{Letter::F}}}).valid()));
    q.pitch_basis = PitchBasis::sounding;
    const auto fs = find({{{Letter::F}}});
    REQUIRE((fs.count() == 2 && has(fs.matches, f.n1) && has(fs.matches, f.v2note)));
    REQUIRE((idx.find_next(q, none, Direction::previous).matches.front() == fs.matches.back()));
    REQUIRE((find({{{Letter::E, Rational::integer(1)}}}).count() == 0));
    REQUIRE((find({{{Letter::E, Rational::integer(1)}}, true}).matches == fs.matches));
    REQUIRE((find({{{Letter::B, Rational::integer(1)}}, true}).matches == std::vector<Id>{f.bar2note}));
    REQUIRE((find({{{Letter::B, frac(1, 2)}}, true}).matches == std::vector<Id>{micro}));
    REQUIRE((find({{{Letter::B, frac(1, 2)}}}).count() == 0));
    REQUIRE((find({{{Letter::F}, {Letter::D}}}).count() == 3));
    q.pitch_basis = PitchBasis::written;
    REQUIRE((find({{{Letter::G}}}).matches == fs.matches));
    REQUIRE((!find({{}}).valid()));
    REQUIRE((!find({{{Letter::A, Rational::integer(4)}}}).valid()));
    REQUIRE((!find({{{static_cast<Letter>(99)}}}).valid()));
    q.target = Target::rests;
    REQUIRE((!find({{{Letter::F}}}).valid()));
}

TEST_CASE("SPEC-023-R-70 beat tie") {
    // SPEC-023-R-65 C14/C15 and R-70.
    Fixture f;
    const auto items = f.value<TupletData>(f.triplet).items;
    const auto middle = f.value<EventData>(items[1]).notes.front();
    const auto end = f.value<EventData>(items[2]).notes.front();
    for (auto id : {middle, end}) f.value<NoteData>(id).pitch = pitch(Letter::G, 5);
    f.value<NoteData>(f.triplet_note).tie_target = middle;
    f.value<NoteData>(middle).tie_target = end;
    f.value<NoteData>(f.n1).laissez_vibrer = true;
    const auto idx = f.index();
    Query q;
    q.scope.names = {"Trumpet 1"};
    auto run = [&](CriterionValue value) {
        q.criteria = {{value}};
        return idx.evaluate(q, idx.clear());
    };
    // SPEC-023-R-69. Three logical triplet eighths form one quarter.
    const auto chain = must(idx.tie_chain(middle));
    REQUIRE((chain.ids().size() == 3 && chain.ids().front() == f.triplet_note &&
          chain.ids().back() == end && chain.anchor() == middle));
    REQUIRE((!idx.tie_chain(f.chord)));
    REQUIRE((must(idx.tie_chain(f.n1)).ids().size() == 1));
    LengthCriterion length{Relation::equal, {frac(1, 4)}, true};
    const auto totals = run(length);
    REQUIRE((totals.count() == 2 && has(totals.matches, f.triplet_note) && has(totals.matches, f.v2note)));
    q.criteria = {{length, true}};
    REQUIRE((!has(idx.evaluate(q, idx.clear()).matches, middle)));
    length.tied = false;
    REQUIRE((run(length).matches == std::vector<Id>{f.v2note}));
    REQUIRE((run(TieCriterion{TieState::forward}).matches == std::vector<Id>({f.triplet_note, middle})));
    REQUIRE((run(TieCriterion{TieState::incoming}).matches == std::vector<Id>({middle, end})));
    REQUIRE((idx.find_next(q, idx.clear(), Direction::previous).matches == std::vector<Id>{end}));
    REQUIRE((run(TieCriterion{TieState::laissez_vibrer}).matches == std::vector<Id>{f.n1}));
    const auto free = run(TieCriterion{TieState::untied});
    REQUIRE((has(free.matches, f.n2) && !has(free.matches, f.n1) && !has(free.matches, end)));
    REQUIRE((run(BeatCriterion{BeatMatch::downbeat}).count() == 4));
    REQUIRE((run(BeatCriterion{BeatMatch::on}).count() == 4));
    REQUIRE((run(BeatCriterion{BeatMatch::off}).count() == 3));
    REQUIRE((run(BeatCriterion{BeatMatch::number, {2}}).matches == std::vector<Id>{end}));
    REQUIRE((run(BeatCriterion{BeatMatch::offset, {}, frac(1, 8)}).matches == std::vector<Id>{f.triplet_note}));
    REQUIRE((!run(BeatCriterion{BeatMatch::number, {0}}).valid()));
    q.target = Target::dynamics;
    REQUIRE((run(BeatCriterion{BeatMatch::downbeat}).matches == std::vector<Id>{f.dynamic}));
    REQUIRE((!run(TieCriterion{TieState::incoming}).valid()));
    q.target = Target::notes;
    LocalMeterChangeData change;
    change.position.bar = f.b1;
    change.meter.groups = {MeterGroup{{8}, 8}};
    f.add(f.timeline1, Slot::timeline_local_meters, change);
    const auto local = f.index();
    q.criteria = {{BeatCriterion{BeatMatch::on}}, {TupletCriterion{}}};
    REQUIRE((local.evaluate(q, local.clear()).matches == std::vector<Id>{f.triplet_note}));
    REQUIRE((idx.evaluate(q, idx.clear()).count() == 0));

    // A four-quarter pickup in 5/4 starts on beat two. On this staff
    // the equivalent 10/8 grouping starts on beat three.
    Fixture pickup;
    auto& first = pickup.value<BarData>(pickup.b1);
    first.irregular = true;
    first.counts_for_numbering = false;
    const auto initial = pickup.value<FlowData>(pickup.flow).meter_changes.front();
    pickup.value<MeterChangeData>(initial).meter.groups = {MeterGroup{{5}, 4}};
    MeterChangeData reset;
    reset.position.bar = pickup.b2;
    pickup.add(pickup.flow, Slot::flow_meter_changes, reset);
    q.scope.bars = {pickup.b1};
    q.criteria = {{BeatCriterion{BeatMatch::number, {2}}}};
    auto global = pickup.index();
    REQUIRE((has(global.evaluate(q, global.clear()).matches, pickup.n1)));
    change.position.bar = pickup.b1;
    change.meter.groups = {MeterGroup{{10}, 8}};
    pickup.add(pickup.timeline1, Slot::timeline_local_meters, change);
    change.position.bar = pickup.b2;
    change.meter = Meter{};
    pickup.add(pickup.timeline1, Slot::timeline_local_meters, change);
    auto grouped = pickup.index();
    REQUIRE((grouped.evaluate(q, grouped.clear()).count() == 0));
    q.criteria = {{BeatCriterion{BeatMatch::number, {3}}}};
    REQUIRE((has(grouped.evaluate(q, grouped.clear()).matches, pickup.n1)));
    const auto pickup_beat = must(grouped.select_at(pickup.n1, Whole::beat));
    REQUIRE((pickup_beat.range()->start.offset == Rational{}));
    REQUIRE((pickup_beat.range()->end.offset == frac(1, 8)));
}

TEST_CASE("SPEC-023-R-65 phrasing") {
    // SPEC-023-R-65 C7/C9. The slur covers its final event, while
    // the hairpin stops exactly at the first triplet onset.
    Fixture f;
    AttachmentData mark;
    mark.content = JazzArticulation{};
    f.add(f.chord, Slot::event_attachments, mark);
    SpannerData slur;
    slur.content = Slur{};
    slur.scope = SpannerScope::instrument;
    slur.ends.kind = AnchorKind::event;
    slur.ends.start.element = f.chord;
    slur.ends.end.element = f.value<TupletData>(f.triplet).items.front();
    f.add(f.flow, Slot::flow_spanners, slur);
    SpannerData hairpin;
    hairpin.content = Hairpin{};
    hairpin.staff = f.s1;
    hairpin.voice = 1;
    hairpin.ends.start.position.bar = f.b1;
    hairpin.ends.end.position.bar = f.b1;
    hairpin.ends.end.position.offset = frac(1, 8);
    f.add(f.flow, Slot::flow_spanners, hairpin);
    const auto idx = f.index();
    const auto none = idx.clear();
    Query q;
    q.criteria = {{JazzMarkingCriterion{{JazzKind::scoop, JazzKind::fall}}}};
    const std::vector<Id> chord{f.n2, f.n1};
    REQUIRE((idx.evaluate(q, none).matches == chord));
    q.criteria.push_back({UnderPhraseCriterion{{PhraseKind::slur}}});
    REQUIRE((idx.evaluate(q, none).matches == chord));
    q.criteria = {{UnderPhraseCriterion{{PhraseKind::hairpin}}}};
    REQUIRE((idx.evaluate(q, none).matches == chord));
    REQUIRE((idx.find_next(q, none, Direction::previous).matches == std::vector<Id>{f.n1}));
    q.criteria.front().negated = true;
    const auto outside = idx.evaluate(q, none);
    REQUIRE((has(outside.matches, f.v2note) && has(outside.matches, f.triplet_note)));
    q.criteria = {{UnderPhraseCriterion{{PhraseKind::slur}}}};
    const auto inside = idx.evaluate(q, none);
    REQUIRE((inside.count() == 4 && has(inside.matches, f.triplet_note) && has(inside.matches, f.v2note)));
    REQUIRE((!has(inside.matches, f.third_note)));
    q.scope.current_selection = true;
    REQUIRE((idx.evaluate(q, must(idx.single(f.triplet_note))).count() == 1));
    q.criteria = {{JazzMarkingCriterion{{JazzKind::shake}}}};
    REQUIRE((idx.evaluate(q, must(idx.single(f.n1))).count() == 0));
    q.criteria = {{UnderPhraseCriterion{}}};
    REQUIRE((!idx.evaluate(q, none).valid()));
    q.criteria = {{JazzMarkingCriterion{{static_cast<JazzKind>(255)}}}};
    REQUIRE((!idx.evaluate(q, none).valid()));
}

TEST_CASE("SPEC-023-R-65 arranging") {
    // SPEC-023-R-65 C8, C16, C23 and R-66.
    Fixture f;
    f.value<InstrumentData>(f.i1).ranges = InstrumentRanges{
        pitch(Letter::C, 4), pitch(Letter::A, 5), pitch(Letter::C, 5), pitch(Letter::F, 5)};
    auto idx = f.index();
    const auto none = idx.clear();
    Query q;
    auto run = [&](CriterionValue value, bool negate = false) {
        q.criteria = {{value, negate}};
        return idx.evaluate(q, none);
    };
    auto mf = run(OnsetDynamicCriterion{{DynamicKind::mf}});
    REQUIRE((mf.valid() && mf.count() == 3 && has(mf.matches, f.v2note) && has(mf.matches, f.n1)));
    REQUIRE((run(OnsetDynamicCriterion{}).matches == mf.matches));
    REQUIRE((!has(run(OnsetDynamicCriterion{}, true).matches, f.n2)));
    REQUIRE((run(TupletCriterion{}).count() == 3));
    REQUIRE((run(TupletCriterion{std::pair{3, 2}}).count() == 3));
    REQUIRE((idx.find_next(q, none, Direction::next).matches == std::vector<Id>{f.triplet_note}));
    REQUIRE((run(TupletCriterion{std::pair{5, 4}}).count() == 0));
    REQUIRE((!run(TupletCriterion{std::pair{0, 2}}).valid()));
    REQUIRE((!has(run(TupletCriterion{}, true).matches, f.triplet_note)));
    const OutsideRangeCriterion comfortable{PlayingRange::comfortable};
    REQUIRE((!run(comfortable).valid()));
    q.pitch_basis = PitchBasis::sounding;
    const auto outside = run(comfortable);
    REQUIRE((outside.valid() && outside.count() == 4 && has(outside.matches, f.v2note)));
    REQUIRE((!has(outside.matches, f.n1) && !has(outside.matches, f.bar2note)));
    REQUIRE((!has(run(comfortable, true).matches, f.third_note)));
    q.pitch_basis = PitchBasis::written;
    REQUIRE((run(comfortable).matches == outside.matches));
    REQUIRE((run(OutsideRangeCriterion{PlayingRange::professional}).count() == 1));
    q.criteria.push_back({TupletCriterion{}});
    REQUIRE((idx.evaluate(q, none).count() == 1));
    f.value<AttachmentData>(f.dynamic).voice = 2;
    auto scoped = f.index();
    q.pitch_basis.reset();
    q.criteria = {{OnsetDynamicCriterion{}}};
    REQUIRE((scoped.evaluate(q, scoped.clear()).matches == std::vector<Id>{f.v2note}));
}

TEST_CASE("SPEC-023-R-39 beat extension") {
    // SPEC-023-R-39..41. Eighth rests expose the exact beat edges.
    Fixture f;
    const auto voice = f.make_voice(f.timeline1, f.b3, 1);
    std::vector<Id> rests;
    for (int n = 0; n < 8; ++n)
        rests.push_back(f.event(voice, Slot::voice_items, core::BaseValue::eighth, true));
    auto step = [](const Index& idx, const Selection& s, Direction dir = Direction::next) {
        return must(idx.extend(s, Unit::beat, dir));
    };
    const auto idx = f.index();
    const auto bar = must(idx.select_bars(f.flow, f.b2, f.b2, {f.s1}));
    const auto first = step(idx, bar);
    REQUIRE((first.range()->end.bar == f.b3 && first.range()->end.offset == frac(1, 4)));
    const auto second = step(idx, first);
    REQUIRE((second.range()->end.offset == frac(1, 2)));
    const auto shrunk = step(idx, second, Direction::previous);
    REQUIRE((shrunk.range()->end == first.range()->end));
    REQUIRE((step(idx, shrunk, Direction::previous).range()->end == bar.range()->end));
    const auto edge = step(idx, step(idx, second));
    REQUIRE((step(idx, edge) == edge));
    const auto start = must(idx.select_bars(f.flow, f.b1, f.b1, {f.s1}));
    REQUIRE((step(idx, start, Direction::previous) == start));
    LocalMeterChangeData local;
    local.position.bar = f.b3;
    local.meter.groups = {MeterGroup{{3, 3, 2}, 8}};
    f.add(f.timeline1, Slot::timeline_local_meters, local);
    const auto grouped = f.index(2);
    REQUIRE((!grouped.extend(bar, Unit::beat, Direction::next)));
    const auto single = must(grouped.select_bars(f.flow, f.b2, f.b2, {f.s1}));
    const auto mixed = must(grouped.select_bars(f.flow, f.b2, f.b2, {f.s1, f.s3}));
    REQUIRE((step(grouped, single).range()->end.offset == frac(3, 8)));
    REQUIRE((step(grouped, step(grouped, single)).range()->end.offset == frac(3, 4)));
    REQUIRE((step(grouped, mixed).range()->end.offset == frac(1, 4)));
    // R-46/47. A beat beginning exactly at an onset includes it.
    const auto beat = must(grouped.select_at(rests[3], Whole::beat));
    REQUIRE((beat.range()->start.offset == frac(3, 8) && beat.range()->end.offset == frac(3, 4)));
    const auto across = must(grouped.select_at(rests[3], Whole::beat_all));
    REQUIRE((across.range()->start.offset == frac(1, 4) && across.range()->end.offset == frac(1, 2)));
    REQUIRE((across.range()->staves.size() == 3));
    const auto measure = must(grouped.select_at(f.bar2note, Whole::measure));
    REQUIRE((measure.range()->start == single.range()->start && measure.range()->end == single.range()->end));
    REQUIRE((must(grouped.select_at(f.bar2note, Whole::measure_all)).range()->staves.size() == 3));
    const auto staff = must(grouped.select_at(f.n1, Whole::staff));
    REQUIRE((staff.range()->start.bar == f.b1 && staff.range()->end.bar == f.b3));
    REQUIRE((staff.range()->staves == std::vector<Id>{f.s1}));
    REQUIRE((must(grouped.select_at(f.n1, Whole::flow)).range()->staves.size() == 3));
    REQUIRE((!grouped.select_at(Id{}, Whole::beat)));
    const auto last = must(grouped.select_bars(f.flow, f.b3, f.b3, {f.s1}));
    REQUIRE((step(grouped, last, Direction::previous).range()->start.bar == f.b2));
}

TEST_CASE("SPEC-023-R-54 seed") {
    // SPEC-023-R-51..57. The seed need not be inside the search range.
    Fixture f;
    const auto idx = f.index();
    const auto none = idx.clear();
    const auto seed = must(idx.single(f.n1));
    const auto range = must(idx.select_bars(f.flow, f.b1, f.b1, {f.s1}, Filter::preset(Preset::voice_2)));
    using P = SeedProperty;
    using S = SeedScope;
    auto scoped = must(idx.derive(seed, range, P::pitch_class, S::range, PitchBasis::sounding));
    REQUIRE((idx.apply(scoped, range).report.matches == std::vector<Id>{f.v2note}));
    REQUIRE((!idx.derive(seed, none, P::similar, S::range)));
    REQUIRE((!idx.derive(none, seed, P::similar, S::score)));
    REQUIRE((!idx.derive(seed, none, P::pitch, S::score)));
    REQUIRE((!f.index(2).derive(seed, none, P::similar, S::score)));
    auto by = [&](P property, S scope) {
        const auto q = must(idx.derive(seed, none, property, scope));
        return idx.evaluate(q, none);
    };
    REQUIRE((!has(by(P::similar, S::score).matches, f.hidden_note)));
    REQUIRE((has(by(P::similar, S::score).matches, f.third_note)));
    REQUIRE((!has(by(P::same_kind, S::instrument).matches, f.third_note)));
    REQUIRE((!has(by(P::similar, S::staff_voice).matches, f.v2note)));
    REQUIRE((!has(by(P::staff, S::score).matches, f.third_note)));
    REQUIRE((!has(by(P::voice, S::score).matches, f.v2note)));
    REQUIRE((!has(by(P::measure, S::score).matches, f.bar2note)));
    REQUIRE((by(P::value, S::staff).count() == 5));
    REQUIRE((by(P::beat, S::staff).count() == 4));
    const auto pair = must(idx.list(std::vector<Id>{f.n1, f.n2}, f.n1));
    auto q = must(idx.derive(pair, none, P::pitch, S::staff, PitchBasis::written));
    REQUIRE((idx.evaluate(q, none).count() == 2));
    const auto empty = idx.apply(q, seed, Combination::subtract);
    REQUIRE((empty.selection == seed && empty.message == "Nothing found"));
    q.criteria.push_back({ChordPositionCriterion{ChordEdge::top}});
    REQUIRE((idx.apply(q, pair, Combination::intersect).selection.anchor() == f.n1));
    REQUIRE((idx.apply(q, pair, Combination::subtract).selection.anchor() == f.n2));
    const auto mark = must(idx.single(f.staccato));
    auto similar = must(idx.derive(mark, none, P::similar, S::staff));
    REQUIRE((idx.evaluate(similar, none).matches == std::vector<Id>{f.staccato}));
    const auto dynamic = must(idx.single(f.dynamic));
    auto same = must(idx.derive(dynamic, none, P::same_kind, S::score));
    REQUIRE((idx.evaluate(same, none).matches == std::vector<Id>{f.dynamic}));
    const auto mixed = must(idx.list(std::vector<Id>{f.n1, f.dynamic}, f.n1));
    REQUIRE((!idx.derive(mixed, none, P::similar, S::score)));
}
TEST_CASE("SPEC-023-R-87 query") {
    Fixture f; auto idx = f.index(); const auto none = idx.clear();
    const auto before = f.score();
    Query q;
    q.scope.names = {"trumpet 1"};
    q.criteria = {{MarkingCriterion{{ArticulationKind::staccato}}}, {ValueCriterion{{{core::BaseValue::eighth, 0}}}}};
    auto e = idx.evaluate(q, none);
    REQUIRE((e.valid() && e.matches == std::vector<Id>({f.n2, f.n1}) && e.count() == 2));
    REQUIRE((e.per_player.at(f.p1) == 2 && e.hidden == 0));
    // SPEC-023-R-87: two matching notes in a single trumpet chord.
    const auto forward = Direction::next, back = Direction::previous;
    const auto first_hit = idx.find_next(q, none, forward);
    REQUIRE((first_hit.valid() && first_hit.matches == std::vector<Id>{f.n2}));
    REQUIRE((first_hit.per_player.at(f.p1) == 1));
    REQUIRE((idx.find_next(q, none, back).matches == std::vector<Id>{f.n1}));
    REQUIRE((idx.find_next(q, none, forward, f.n2).matches == std::vector<Id>{f.n1}));
    REQUIRE((idx.find_next(q, none, back, f.n1).matches == std::vector<Id>{f.n2}));
    REQUIRE((idx.find_next(q, none, forward, f.chord).matches == first_hit.matches));
    const auto end = idx.find_next(q, none, forward, f.n1);
    REQUIRE((end.valid() && end.count() == 0));
    REQUIRE((idx.find_next(q, none, back, f.n2).count() == 0));
    REQUIRE((!idx.find_next(q, none, forward, Id{}).valid()));
    REQUIRE((!idx.find_next(q, none, static_cast<Direction>(99)).valid()));
    auto selected = idx.apply(q, none, Combination::replace);
    REQUIRE((selected.selection.kind() == Kind::list && selected.selection.anchor() == f.n2));
    REQUIRE((idx.evaluate(q, none).matches == e.matches));
    q.criteria.clear(); q.target = Target::articulations;
    q.criteria = {{ArticulationCriterion{{ArticulationKind::staccato}}}};
    REQUIRE((idx.evaluate(q, none).matches == std::vector<Id>({f.staccato})));
    q.target = Target::notes; q.pitch_basis = PitchBasis::written;
    q.criteria = {{PitchCriterion{Relation::greater, {pitch(Letter::F, 5)}}}};
    auto written = idx.evaluate(q, none);
    REQUIRE((written.valid() && has(written.matches, f.n1) && !has(written.matches, f.n2) &&
          !has(written.matches, f.grace_note)));
    q.pitch_basis = PitchBasis::sounding;
    REQUIRE((!has(idx.evaluate(q, none).matches, f.n1)));
    q.criteria = {{PitchCriterion{Relation::equal, {pitch(Letter::E, 5, Rational::integer(1))}}}};
    REQUIRE((!has(idx.evaluate(q, none).matches, f.n1))); // E sharp is not F natural
    q.criteria = {{PitchCriterion{Relation::enharmonic, {pitch(Letter::E, 5, Rational::integer(1))}}}};
    REQUIRE((has(idx.evaluate(q, none).matches, f.n1)));
    q.criteria = {{PitchCriterion{Relation::greater, {pitch(Letter::F, 5, frac(1, 2))}}}};
    REQUIRE((!has(idx.evaluate(q, none).matches, f.n1)));
    q.pitch_basis.reset();
    q.criteria = {{LengthCriterion{Relation::less, {frac(1, 8)}}}};
    auto short_notes = idx.evaluate(q, none);
    REQUIRE((short_notes.count() == 3 && has(short_notes.matches, f.triplet_note) &&
          !has(short_notes.matches, f.n1) && !has(short_notes.matches, f.grace_note)));
    q.criteria = {{GraceCriterion{true}}};
    REQUIRE((idx.evaluate(q, none).matches == std::vector<Id>({f.grace_note})));
    q.criteria.push_back({LengthCriterion{Relation::greater, {frac(1, 8)}}, true});
    REQUIRE((idx.evaluate(q, none).matches.empty())); // even negated duration never matches grace
    q.criteria = {{VoiceCriterion{{1, 2}}, true}};
    REQUIRE((idx.evaluate(q, none).matches.empty()));
    q.criteria.clear();
    q.scope.names.clear();
    REQUIRE((!has(idx.evaluate(q, none).matches, f.hidden_note)));
    q.scope.hidden_staves = true;
    REQUIRE((has(idx.evaluate(q, none).matches, f.hidden_note)));
    View part{42, f.part1, {f.s1}, {f.s1}};
    auto part_idx = must(Index::build(f.score(), 1, part));
    REQUIRE((!has(part_idx.evaluate(q, part_idx.clear()).matches, f.hidden_note)));
    q.scope.hidden_staves = false;
    q.scope.names = {"Trumpet 2", "Flute"}; // OR within the same scope part
    auto hidden = idx.evaluate(q, none);
    REQUIRE((hidden.count() == 2 && hidden.hidden == 1 && has(hidden.matches, f.hidden_note) &&
          has(hidden.matches, f.third_note)));
    const auto left = idx.find_next(q, none, forward);
    const auto right = idx.find_next(q, none, back);
    REQUIRE((left.hidden + right.hidden == 1));
    REQUIRE((left.matches.front() == hidden.matches.front() && right.matches.front() == hidden.matches.back()));
    q.scope.staves = {f.s3}; // AND across scope parts
    REQUIRE((idx.evaluate(q, none).matches == std::vector<Id>({f.third_note})));
    q.scope = {}; q.scope.current_selection = true;
    auto range = must(idx.select_bars(f.flow, f.b1, f.b1, {f.s1}, Filter::preset(Preset::voice_2)));
    REQUIRE((idx.evaluate(q, range).matches == std::vector<Id>({f.v2note})));
    REQUIRE((idx.find_next(q, range, back).matches == std::vector<Id>{f.v2note}));
    REQUIRE((idx.find_next(q, range, forward, f.v2note).count() == 0));
    auto elt = must(idx.single(f.chord));
    REQUIRE((idx.evaluate(q, elt).matches == std::vector<Id>({f.n2, f.n1})));
    q.scope = {}; q.scope.names = {"Trumpet 1"};
    q.criteria = {{ValueCriterion{{{core::BaseValue::eighth, 0}}}}};
    auto base = must(idx.list(std::vector<Id>{f.bar2note, f.n1}, f.bar2note));
    const auto all = idx.evaluate(q, base);
    for (auto direction : {forward, back}) {
        std::optional<Id> cursor;
        for (std::size_t i = 0; i < all.count(); ++i) {
            const auto hit = idx.find_next(q, base, direction, cursor);
            REQUIRE((hit.valid() && hit.count() == 1));
            cursor = hit.matches.front();
            REQUIRE((cursor == all.matches[direction == forward ? i : all.count() - 1 - i]));
        }
        REQUIRE((idx.find_next(q, base, direction, cursor).count() == 0));
    }
    auto a = idx.apply(q, base, Combination::add);
    REQUIRE((a.selection.ids().front() == f.bar2note && a.selection.anchor() == f.n2 &&
          a.selection.ids().size() == 6));
    REQUIRE((idx.apply(q, base, Combination::intersect).selection.ids().size() == 1));
    REQUIRE((idx.apply(q, base, Combination::subtract).selection.anchor() == f.bar2note));
    q.scope.names = {"Missing"};
    REQUIRE((idx.find_next(q, base, forward).unmatched_names.size() == 1));
    auto empty = idx.apply(q, base, Combination::replace);
    REQUIRE((empty.selection == base && empty.report.unmatched_names.size() == 1 && empty.message == "Nothing found"));
    q.scope.names.clear(); q.target = Target::dynamics;
    REQUIRE((!idx.evaluate(q, none).valid()));
    q.criteria.clear(); q.pitch_basis = PitchBasis::sounding;
    REQUIRE((!idx.evaluate(q, none).valid()));
    q.pitch_basis.reset(); q.scope = {};
    REQUIRE((!f.index(2).evaluate(q, none).valid()));
    REQUIRE((canonically_equal(before, f.score(), CompareAllocator::yes, CompareSaveStamps::yes)));
}
} // namespace
TEST_CASE("SPEC-023-R-54 large pitch class seed") {
    {
        Fixture f;
        std::vector<Id> notes;
        for (int i = 0; i < 256; ++i) {
            const auto bar = f.add(f.flow, Slot::flow_bars, BarData{});
            const auto voice = f.make_voice(f.timeline1, bar, 1);
            const auto chord = f.event(voice, Slot::voice_items, core::BaseValue::whole);
            const auto spelling = i % 2 ? pitch(Letter::C, 4 + i % 3, frac(1, 1))
                                        : pitch(Letter::D, 4 + i % 3, frac(-1, 1));
            notes.push_back(f.note(chord, spelling));
        }
        const auto idx = f.index();
        const auto seed = must(idx.list(notes, notes.front()));
        const auto query = must(idx.derive(seed, idx.clear(), SeedProperty::pitch_class,
                                           SeedScope::score, PitchBasis::written));
        bool found = false;
        for (const auto& criterion : query.criteria) {
            if (const auto* pc = std::get_if<PitchClassCriterion>(&criterion.value)) {
                REQUIRE((pc->values.size() == 2));
                REQUIRE((pc->values[0].letter != pc->values[1].letter));
                found = true;
            }
        }
        REQUIRE((found));
        REQUIRE((idx.evaluate(query, idx.clear()).count() >= notes.size()));
    }
}
TEST_CASE("SPEC-023-R-70 cycle bounds") {
    {
        using jubelle::selection::detail::cycle_shift;
        constexpr std::int64_t max_beat = std::numeric_limits<std::int32_t>::max();
        REQUIRE((cycle_shift(frac(1, 2), max_beat - 1, 1) == frac(max_beat - 1, 2)));
        REQUIRE((!cycle_shift(frac(1, 2), max_beat, 1)));
        REQUIRE((!cycle_shift(frac(1, 2), max_beat + 1, 1)));
        REQUIRE((!cycle_shift(frac(1, 2), max_beat / 4, 4)));
        REQUIRE((!cycle_shift(frac(Rational::max_component, 1), 2, 1)));
    }
}
