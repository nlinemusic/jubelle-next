// Property-based tests (SPEC-001-R-201, QuickCheck-style; Claessen and Hughes
// 2000) over every primitive so far, with the objects of T-M01-06g: seeded
// random primitive sequences.
//
// Each case is a short sequence of primitives (one "transaction") generated
// at random against the current document: linked-passage groups (with
// correspondence, own marks and guessed notes), timeline markers,
// dismissals, score and layout styles, engraving rules, applied-style
// records, generation records, playback setups, stem-export setups and
// articulation-playback records; Sets of every T-M01-06g property with valid
// and invalid values; explicit layout sets on attachments; planned and raw
// deletes (cascade, nullify, group repair) of these objects and of staves,
// players, layouts, notes, events and instruments; moves; bar insertion and
// deletion (R-162); musical content (ReplaceItems); Apply Part Layout and
// page-turn break removal; copy and paste of markers; ID allocation. For
// every case:
//  1. the document it started from is unchanged afterwards (persistence);
//  2. if every primitive applied, the inverses in reverse order restore the
//     start exactly (SPEC-001-R-172, R-200);
//  3. the result is kept only if the strongest validator the fixture
//     qualifies for passes (validate_document), as a transaction would
//     (SPEC-001-R-170), so every kept document satisfies every invariant;
//  4. a failed sequence leaves the document unchanged (R-201 item 4);
//  5. on kept documents, the link role of every event and the repeats
//     overview are computed without error;
// and the same seed gives the same final documents (R-201 item 5,
// SPEC-002-R-115).
//
// At least 100 000 cases (task acceptance); JUBELLE_PROPERTY_CASES raises
// the count. T-M01-06g.
#include "jubelle_support.h"
#include "jubelle/core/hash.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <iostream>

using namespace jm_test;

namespace {

struct Rng {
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
    template <class E>
    E enumeration(E last) {
        return static_cast<E>(below(static_cast<std::size_t>(last) + 1));
    }
};

struct Gen {
    Rng& rng;
    const Score& s;

    std::vector<Id> of(ObjectKind k) const {
        std::vector<Id> v;
        s.for_each_object([&](const Object& o) {
            if (o.kind() == k) {
                v.push_back(o.id);
            }
        });
        return v;
    }
    Id pick_of(ObjectKind k) {
        const std::vector<Id> v = of(k);
        return v.empty() ? Id() : rng.pick(v);
    }
    Id any_object() {
        std::vector<Id> all;
        s.for_each_object([&](const Object& o) { all.push_back(o.id); });
        return all.empty() ? Id() : rng.pick(all);
    }
    Id flow() { return pick_of(ObjectKind::flow); }
    Id staff() { return pick_of(ObjectKind::staff); }
    Id bar_of(Id flow_id) {
        const auto bars = s.children(flow_id, Slot::flow_bars);
        if (bars.empty()) {
            return Id();
        }
        return rng.chance(97) ? bars[rng.below(bars.size())] : pick_of(ObjectKind::bar);
    }
    std::vector<Id> sorted_subset(ObjectKind k, unsigned percent) {
        std::vector<Id> v;
        for (Id x : of(k)) {
            if (rng.chance(percent)) {
                v.push_back(x);
            }
        }
        if (rng.chance(3) && v.size() > 1) {
            std::swap(v[0], v[1]);
        }
        return v;
    }
    Rational rational() { return rat(rng.range(-2, 8), rng.range(1, 4)); }
    // A point anchor in a flow (sometimes an end-of-bar or bad one).
    Anchor anchor(Id flow_id) {
        const Id b = bar_of(flow_id);
        const Rational off = rng.chance(85) ? rat(rng.range(0, 3), 4) : rat(rng.range(0, 5), 4);
        return Anchor{b, off, rng.chance(97) ? 0 : -1};
    }
    // A range [start, end) in normal form, mostly valid.
    std::pair<Anchor, Anchor> range(Id flow_id) {
        const auto bars = s.children(flow_id, Slot::flow_bars);
        if (bars.empty()) {
            return {};
        }
        const std::size_t a = rng.below(bars.size());
        const std::size_t b = rng.chance(90) ? a + rng.below(std::min<std::size_t>(2, bars.size() - a))
                                             : rng.below(bars.size());
        Anchor start{bars[a], rng.chance(80) ? Rational() : rat(1, 2), 0};
        const Rational dur = std::get<BarData>(s.find(bars[b])->data).actual_duration;
        Anchor end{bars[b], rng.chance(85) ? dur : rat(rng.range(0, 4), 4), 0};
        return {start, end};
    }
    std::vector<std::int64_t> voices(std::size_t n) {
        std::vector<std::int64_t> v;
        for (std::size_t i = 0; i < n; ++i) {
            v.push_back(rng.chance(80) ? static_cast<std::int64_t>(i + 1) : rng.range(0, 9));
        }
        return v;
    }
    // The staves of the players taking part in a flow.
    std::vector<Id> flow_staves(Id flow_id) {
        std::vector<Id> out;
        for (Id p : std::get<FlowData>(s.find(flow_id)->data).players) {
            for (Id i : s.children(p, Slot::player_instruments)) {
                for (Id st : s.children(i, Slot::instrument_staves)) {
                    out.push_back(st);
                }
            }
        }
        return out;
    }
    // The events of a passage's staff whose onset lies in the passage, in
    // its first voice (all events when the passage cannot be placed).
    std::vector<Id> events_in(Id flow_id, Id passage) {
        const auto& pd = std::get<LinkPassageData>(s.find(passage)->data);
        std::vector<Id> all = events_on(flow_id, pd.staff);
        auto m = BarMap::build(s, flow_id);
        auto index = ContentIndex::build(s);
        if (!m || !index || rng.chance(10)) {
            return all;
        }
        auto a = m->flow_time(pd.start);
        auto b = m->flow_time(pd.end);
        std::vector<Id> out;
        for (Id e : all) {
            const EventPlace* p = index->find(e);
            if (a && b && p != nullptr && !(p->flow_start < *a) && p->flow_start < *b &&
                p->voice_number == pd.voices.front() && p->grace_slot == 0) {
                out.push_back(e);
            }
        }
        return out;
    }
    // The events of a staff in a flow.
    std::vector<Id> events_on(Id flow_id, Id staff_id) {
        std::vector<Id> out;
        s.for_each_object([&](const Object& o) {
            if (o.kind() != ObjectKind::event) {
                return;
            }
            const Object* v = s.find(o.parent);
            const Object* c = v ? s.find(v->parent) : nullptr;
            const Object* t = c ? s.find(c->parent) : nullptr;
            const auto* td = t ? std::get_if<StaffTimelineData>(&t->data) : nullptr;
            if (td != nullptr && td->staff == staff_id && t->parent == flow_id) {
                out.push_back(o.id);
            }
        });
        return out;
    }
    LinkGroupData group() {
        LinkGroupData g;
        g.categories = CategorySet{static_cast<std::uint8_t>(rng.range(0, rng.chance(95) ? 31 : 63))};
        return g;
    }
    PitchRelation pitch() {
        PitchRelation p;
        p.kind = rng.enumeration(PitchRelationKind::scale_steps);
        if (p.kind == PitchRelationKind::scale_steps) {
            p.steps = rng.range(-3, 3);
        } else if (p.kind != PitchRelationKind::independent || rng.chance(5)) {
            p.interval = SpelledInterval::make(rng.range(-7, 7), rat(rng.range(-12, 12)));
        }
        return p;
    }
    // Correspondence between a follower's leader events and its own.
    std::vector<CorrespondenceEntry> correspondence(Id follower) {
        std::vector<CorrespondenceEntry> out;
        const Object* f = s.find(follower);
        const Object* g = f ? s.find(f->parent) : nullptr;
        if (g == nullptr) {
            return out;
        }
        const auto lead = s.children(g->id, Slot::link_group_leader);
        const auto fp = s.children(follower, Slot::link_follower_passage);
        if (lead.empty() || fp.empty()) {
            return out;
        }
        const Id flow_id = g->parent;
        const auto le = events_in(flow_id, lead.front());
        const auto fe = events_in(flow_id, fp.front());
        for (std::size_t i = 0; i < le.size() && i < fe.size(); ++i) {
            if (rng.chance(50)) {
                out.push_back({le[i], {fe[i]}});
            }
        }
        if (rng.chance(5) && !out.empty()) {
            out.front().followers.push_back(out.front().followers.front());
        }
        return out;
    }
    std::vector<OwnMark> own_marks(Id follower) {
        std::vector<OwnMark> out;
        const auto fp = s.children(follower, Slot::link_follower_passage);
        const Object* f = s.find(follower);
        if (fp.empty() || f == nullptr) {
            return out;
        }
        const Id flow_id = s.find(f->parent)->parent;
        for (Id e : events_in(flow_id, fp.front())) {
            if (rng.chance(30)) {
                out.push_back({e, CategorySet{static_cast<std::uint8_t>(rng.range(rng.chance(95) ? 1 : 0, 63))}});
            }
        }
        return out;
    }
    std::vector<Id> guessed(Id follower) {
        std::vector<Id> out;
        const auto fp = s.children(follower, Slot::link_follower_passage);
        const Object* f = s.find(follower);
        if (fp.empty() || f == nullptr) {
            return out;
        }
        const Id flow_id = s.find(f->parent)->parent;
        for (Id e : events_in(flow_id, fp.front())) {
            for (Id n : s.children(e, Slot::event_notes)) {
                if (rng.chance(20)) {
                    out.push_back(n);
                }
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }
    StyleValue style_value() {
        switch (rng.below(7)) {
        case 0:
            return rng.chance(50);
        case 1:
            return std::int64_t{rng.range(-10, 5000)};
        case 2:
            return std::string("standard");
        case 3: {
            FontReference f;
            f.family = rng.chance(95) ? "Bravura" : "";
            return f;
        }
        case 4:
            return LibraryRef{rng.chance(70) ? pick_of(ObjectKind::text_style) : any_object()};
        case 5:
            return rng.enumeration(StyleSentinel::none);
        default:
            return std::vector<std::int64_t>{1, 2};
        }
    }
    StyleSettings settings() {
        static const char* ids[] = {"page.margin", "spacing.note", "text.size", "fonts.music",
                                    "chordSymbols.convention", "a..b"};
        StyleSettings out;
        for (const char* id : ids) {
            if (rng.chance(25)) {
                out.push_back({id, style_value()});
            }
        }
        std::sort(out.begin(), out.end(), [](const StyleSetting& a, const StyleSetting& b) { return a.id < b.id; });
        if (rng.chance(3) && out.size() > 1) {
            std::swap(out[0], out[1]);
        }
        return out;
    }
    LayoutScope layout_scope() {
        LayoutScope l;
        l.kind = rng.enumeration(LayoutScopeKind::explicit_set);
        if (l.kind == LayoutScopeKind::explicit_set) {
            l.layouts = sorted_subset(ObjectKind::layout, 40);
        }
        return l;
    }
    RuleScope rule_scope() {
        RuleScope r;
        r.kind = rng.enumeration(RuleScopeKind::instrument);
        switch (r.kind) {
        case RuleScopeKind::player_group:
            r.group = pick_of(ObjectKind::player_group);
            break;
        case RuleScopeKind::family:
            r.family = rng.enumeration(InstrumentFamily::other);
            break;
        case RuleScopeKind::instrument_type:
            r.instrument_type = rng.chance(90) ? "test.Flute" : "";
            break;
        case RuleScopeKind::instrument:
            r.instrument = pick_of(ObjectKind::instrument);
            break;
        default:
            break;
        }
        return r;
    }
    EngravingRuleData rule() {
        EngravingRuleData r;
        r.scope = rule_scope();
        r.target = rng.chance(95) ? "dynamics" : "Dyn";
        r.setting = "dynamics.distance";
        r.value = style_value();
        r.enabled = rng.chance(80);
        r.layouts = layout_scope();
        return r;
    }
    GenerationRange gen_range(Id flow_id) {
        auto r = range(flow_id);
        return GenerationRange{rng.chance(95) ? staff() : any_object(), r.first, r.second};
    }
    GenerationRecordData generation(Id flow_id) {
        GenerationRecordData g;
        g.technique = rng.chance(95) ? "four-way-close" : "Four";
        g.melody = gen_range(flow_id);
        if (rng.chance(60)) {
            g.targets.push_back(gen_range(flow_id));
        }
        g.chord_sources = sorted_subset(ObjectKind::staff, 20);
        g.report = "ok";
        return g;
    }
    PlaybackSetupData setup() {
        PlaybackSetupData p;
        p.instrument = rng.chance(95) ? pick_of(ObjectKind::instrument) : any_object();
        p.source.kind = rng.enumeration(SoundSourceKind::plugin);
        if (p.source.kind != SoundSourceKind::none) {
            p.source.id = "sound";
        }
        if (p.source.kind == SoundSourceKind::plugin && rng.chance(50)) {
            p.plugin_state = PluginState{"sound", "1", {1, 2, 3}};
        }
        if (p.source.kind == SoundSourceKind::soundfont && rng.chance(50)) {
            p.source.program = rng.range(0, 130);
        }
        p.mixer.pan = rat(rng.range(-3, 3), 2);
        p.trim = rational();
        if (rng.chance(30)) {
            p.bend_range = rng.range(0, 50);
        }
        return p;
    }
    StemExportData stem() {
        StemExportData x;
        x.instrument = pick_of(ObjectKind::instrument);
        const Id c = pick_of(ObjectKind::drum_component);
        if (c.is_valid() && rng.chance(70)) {
            x.groups.push_back(StemGroup{"Kit", {c}});
            if (rng.chance(10)) {
                x.groups.push_back(StemGroup{"Again", {c}});
            }
        }
        return x;
    }
    ArticulationPlaybackData articulation_playback() {
        ArticulationPlaybackData a;
        if (rng.chance(60)) {
            a.instrument = pick_of(ObjectKind::instrument);
        }
        a.blocks = {ArticulationOverrideBlock{"staccato", {{"length", rat(rng.range(1, 3), 4)}}}};
        if (!a.instrument.is_valid() || rng.chance(5)) {
            a.dynamic_levels = {DynamicLevel{InstrumentFamily::other, "ff", rational()}};
        }
        if (a.instrument.is_valid() || rng.chance(5)) {
            a.dynamic_trim = rational();
        }
        return a;
    }
    TimelineMarkerData marker(Id flow_id) {
        TimelineMarkerData m;
        m.name = rng.chance(95) ? "Marker" : "";
        m.position = anchor(flow_id);
        if (rng.chance(30)) {
            m.colour = Colour{1, 2, 3, 255};
        }
        return m;
    }
    DismissalData dismissal() {
        DismissalData d;
        d.check = "range.professional";
        const ObjectKind kinds[] = {ObjectKind::note, ObjectKind::event, ObjectKind::bar,
                                    ObjectKind::staff, ObjectKind::attachment};
        const Id e = pick_of(kinds[rng.below(5)]);
        if (e.is_valid() || rng.chance(10)) {
            d.elements = {e};
        }
        d.kind = rng.enumeration(DismissalKind::dismissed);
        d.fingerprint = rng.chance(95) ? "abc1" : "ZZ";
        const Id f = flow();
        if (rng.chance(40) && f.is_valid()) {
            d.position = anchor(f);
        }
        return d;
    }

    // A value for property p of object id: usually of the right type and
    // often valid.
    PropertyValue value(Property p, Id id) {
        const Object* o = s.find(id);
        const Id fl = [&] {
            for (const Object* x = o; x != nullptr; x = x->parent.is_valid() ? s.find(x->parent) : nullptr) {
                if (x->kind() == ObjectKind::flow) {
                    return x->id;
                }
            }
            return flow();
        }();
        switch (p) {
        case Property::link_group_categories:
            return group().categories;
        case Property::link_group_restored_from:
            return rng.chance(50) ? Id() : any_object();
        case Property::link_passage_staff:
            return staff();
        case Property::link_passage_voices:
            return voices(1 + rng.below(2));
        case Property::link_passage_start:
            return range(fl).first;
        case Property::link_passage_end:
            return range(fl).second;
        case Property::link_follower_categories:
            return rng.chance(50) ? std::optional<CategorySet>() : std::optional<CategorySet>(group().categories);
        case Property::link_follower_pitch:
            return pitch();
        case Property::link_follower_correspondence:
            return correspondence(id);
        case Property::link_follower_own_marks:
            return own_marks(id);
        case Property::link_follower_guessed_notes:
            return guessed(id);
        case Property::timeline_marker_name:
            return std::string(rng.chance(95) ? "Marker" : "");
        case Property::timeline_marker_position:
            return anchor(fl);
        case Property::timeline_marker_colour:
            return std::optional<Colour>();
        case Property::timeline_marker_comment:
            return rng.chance(50) ? std::optional<std::string>() : std::optional<std::string>("note");
        case Property::timeline_marker_created:
            return std::string(rng.chance(95) ? "2026-12-17" : "yesterday");
        case Property::dismissal_check:
            return std::string(rng.chance(95) ? "range.amateur" : "Range");
        case Property::dismissal_check_version:
            return std::int64_t{rng.range(-1, 5)};
        case Property::dismissal_elements:
            return dismissal().elements;
        case Property::dismissal_position:
            return dismissal().position;
        case Property::dismissal_kind:
            return rng.enumeration(DismissalKind::dismissed);
        case Property::dismissal_fingerprint:
            return dismissal().fingerprint;
        case Property::style_settings:
            return settings();
        case Property::rule_scope:
            return rule_scope();
        case Property::rule_target:
            return rule().target;
        case Property::rule_setting:
            return std::string(rng.chance(95) ? "slurs.height" : "");
        case Property::rule_value:
            return style_value();
        case Property::rule_enabled:
            return rng.chance(50);
        case Property::rule_layouts:
            return layout_scope();
        case Property::applied_style_kind:
            return rng.enumeration(AppliedStyleKind::style_file);
        case Property::applied_style_name:
        case Property::applied_style_library_id:
            return std::string(rng.chance(95) ? "Big band" : "");
        case Property::applied_style_version:
            return std::string("2");
        case Property::applied_style_date:
        case Property::generation_created:
            return std::string(rng.chance(95) ? "2026-12-17" : "soon");
        case Property::generation_technique:
            return generation(fl).technique;
        case Property::generation_options:
            return std::vector<ImportOption>{{"drop", std::int64_t{2}}};
        case Property::generation_melody:
            return gen_range(fl);
        case Property::generation_targets:
            return generation(fl).targets;
        case Property::generation_chord_sources:
            return sorted_subset(ObjectKind::staff, 30);
        case Property::generation_rule_set_version:
        case Property::generation_report:
            return std::string("v");
        case Property::playback_setup_instrument:
        case Property::stem_export_instrument:
        case Property::articulation_playback_instrument:
            return rng.chance(20) ? Id() : pick_of(ObjectKind::instrument);
        case Property::playback_setup_source:
            return setup().source;
        case Property::playback_setup_plugin_state:
            return setup().plugin_state;
        case Property::playback_setup_mixer:
            return setup().mixer;
        case Property::playback_setup_trim:
            return rational();
        case Property::playback_setup_bend_range:
            return setup().bend_range;
        case Property::playback_setup_keyswitch_map:
            return rng.chance(50) ? std::optional<std::string>() : std::optional<std::string>("map");
        case Property::stem_export_groups:
            return stem().groups;
        case Property::articulation_playback_blocks:
            return articulation_playback().blocks;
        case Property::articulation_playback_dynamic_levels:
            return articulation_playback().dynamic_levels;
        case Property::articulation_playback_dynamic_trim:
            return articulation_playback().dynamic_trim;
        default:
            return Id();
        }
    }
};

// A link group subtree: leader and one or two followers, mostly on distinct
// staves of the flow's players.
std::vector<Primitive> link_group(Gen& g, JubelleDoc& b, Id flow) {
    const auto range = g.range(flow);
    const std::size_t nv = 1 + (g.rng.chance(20) ? 1u : 0u);
    std::vector<Id> staves = g.flow_staves(flow);
    for (std::size_t i = staves.size(); i > 1; --i) {
        std::swap(staves[i - 1], staves[g.rng.below(i)]);
    }
    auto staff_at = [&](std::size_t i) {
        return g.rng.chance(95) && i < staves.size() ? staves[i] : g.staff();
    };
    std::vector<LinkPassageData> followers;
    const std::size_t nf = g.rng.chance(5) ? 0 : 1 + g.rng.below(2);
    for (std::size_t i = 0; i < nf; ++i) {
        auto r = g.rng.chance(85) ? range : g.range(flow);
        followers.push_back(passage_data(staff_at(i + 1), r.first, r.second, g.voices(g.rng.chance(95) ? nv : 3 - nv)));
    }
    LinkFollowerData f;
    f.pitch = g.rng.chance(70) ? PitchRelation{} : g.pitch();
    b.log.push_back(
        b.link_primitive(flow, passage_data(staff_at(0), range.first, range.second, g.voices(nv)), std::move(followers), f));
    return b.log;
}

// One random transaction against s.
std::vector<Primitive> random_sequence(Rng& rng, const Score& s) {
    Gen g{rng, s};
    JubelleDoc b(s);
    const bool big = s.object_count() > 700;
    const Id flow = g.flow();
    auto create = [&](Id owner, Slot slot, ObjectData data) {
        b.log.push_back(b.create_in(owner, slot, std::move(data)));
        return b.log;
    };
    if (!flow.is_valid()) {
        return {AllocateIdsPrimitive{1}};
    }
    switch (rng.below(25)) {
    case 0:
    case 1: // a linked-passage group
        if (big) {
            return {AllocateIdsPrimitive{1}};
        }
        return link_group(g, b, flow);
    case 2:
    case 3:
    case 23: { // correspondence, own marks or guessed notes of a follower
        const Id f = g.pick_of(ObjectKind::link_follower);
        if (!f.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Property props[] = {Property::link_follower_correspondence, Property::link_follower_own_marks,
                                  Property::link_follower_guessed_notes};
        const Property p = props[rng.below(3)];
        auto set = make_set(s, f, p, g.value(p, f));
        return set ? std::vector<Primitive>{*set} : std::vector<Primitive>{};
    }
    case 4: // a timeline marker
        return create(flow, Slot::flow_timeline_markers, g.marker(flow));
    case 5: // a dismissal
        return create(Id(), Slot::score_dismissals, g.dismissal());
    case 6: { // a score or layout style
        const Id layout = g.pick_of(ObjectKind::layout);
        if (layout.is_valid() && rng.chance(60)) {
            return create(layout, Slot::layout_style, StyleData{g.settings()});
        }
        return create(Id(), Slot::score_style, StyleData{g.settings()});
    }
    case 7: // an engraving rule or an applied-style record
        if (rng.chance(70)) {
            return create(Id(), Slot::score_engraving_rules, g.rule());
        }
        return create(Id(), Slot::score_applied_styles,
                      AppliedStyleData{rng.enumeration(AppliedStyleKind::style_file), "Style", "id", "1", "2026-12-17"});
    case 8: // a generation record
        return create(flow, Slot::flow_generation_records, g.generation(flow));
    case 9: // playback records
        switch (rng.below(3)) {
        case 0:
            return create(Id(), Slot::score_playback_setups, g.setup());
        case 1:
            return create(Id(), Slot::score_stem_exports, g.stem());
        default:
            return create(Id(), Slot::score_articulation_playback, g.articulation_playback());
        }
    case 10:
    case 11:
    case 12: { // set a property of a T-M01-06g object
        std::vector<Id> objects;
        s.for_each_object([&](const Object& o) {
            if (static_cast<std::size_t>(o.kind()) >= layout_object_kind_count) {
                objects.push_back(o.id);
            }
        });
        if (objects.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id id = rng.pick(objects);
        std::vector<Property> props;
        for (std::size_t i = layout_property_count; i < jubelle_property_count; ++i) {
            const PropertyInfo& info = property_info(static_cast<Property>(i));
            if (info.owner == s.find(id)->kind()) {
                props.push_back(info.property);
            }
        }
        if (props.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Property p = rng.pick(props);
        auto set = make_set(s, id, p, g.value(p, id));
        return set ? std::vector<Primitive>{*set} : std::vector<Primitive>{};
    }
    case 13:
    case 14: { // planned delete (policies, group repair)
        const ObjectKind kinds[] = {ObjectKind::link_passage, ObjectKind::link_follower,
                                    ObjectKind::link_group,   ObjectKind::staff,
                                    ObjectKind::note,         ObjectKind::event,
                                    ObjectKind::layout,       ObjectKind::player,
                                    ObjectKind::timeline_marker, ObjectKind::dismissal,
                                    ObjectKind::style,        ObjectKind::engraving_rule,
                                    ObjectKind::generation_record, ObjectKind::text_style,
                                    ObjectKind::drum_component, ObjectKind::attachment};
        const Id x = g.pick_of(kinds[rng.below(16)]);
        if (!x.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        auto plan = plan_delete(s, x);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 15: { // a raw delete (no policies)
        const Id x = rng.chance(70) ? g.pick_of(static_cast<ObjectKind>(
                                          layout_object_kind_count +
                                          rng.below(jubelle_object_kind_count - layout_object_kind_count)))
                                    : g.any_object();
        if (!x.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        auto del = make_delete(s, x);
        return del ? std::vector<Primitive>{*del} : std::vector<Primitive>{};
    }
    case 16: { // bar insertion and deletion
        const auto bars = s.children(flow, Slot::flow_bars);
        if (rng.chance(40) && !big) {
            auto plan = plan_insert_bars(s, flow, rng.below(bars.size() + 1), 1, rat(1));
            return plan ? *plan : std::vector<Primitive>{};
        }
        std::vector<Id> cut;
        for (Id bar : bars) {
            if (rng.chance(25)) {
                cut.push_back(bar);
            }
        }
        if (cut.empty()) {
            cut.push_back(bars[rng.below(bars.size())]);
        }
        auto plan = plan_delete_bars(s, flow, cut);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 17:
    case 18: { // musical content
        const Id staff = g.staff();
        const Id bar = g.bar_of(flow);
        if (!staff.is_valid() || !bar.is_valid() || s.find(bar)->parent != flow || big ||
            std::get<BarData>(s.find(bar)->data).actual_duration != rat(1)) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id player = s.find(s.find(staff)->parent)->parent;
        const auto& fd = std::get<FlowData>(s.find(flow)->data);
        if (!std::binary_search(fd.players.begin(), fd.players.end(), player) ||
            std::get<StaffData>(s.find(staff)->data).type.kind != StaffKind::standard) {
            return {AllocateIdsPrimitive{1}};
        }
        std::vector<Item> items;
        if (rng.chance(25)) {
            items = {bar_rest()};
        } else {
            items = {chord(nv(half), {pitch(Letter::C, 0, 5)}), chord(nv(half), {pitch(Letter::D, 0, 5)})};
        }
        b.fill(flow, staff, bar, items, rng.chance(85) ? 1 : 2);
        return b.log;
    }
    case 19: { // a move: a follower to another group, a marker within its flow
        const Id f = g.pick_of(rng.chance(50) ? ObjectKind::link_follower : ObjectKind::timeline_marker);
        if (!f.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Object* o = s.find(f);
        Id parent = o->parent;
        if (o->kind() == ObjectKind::link_follower && rng.chance(60)) {
            const Id other = g.pick_of(ObjectKind::link_group);
            if (other.is_valid()) {
                parent = other;
            }
        }
        const std::size_t size = s.children(parent, o->slot).size() - (parent == o->parent ? 1u : 0u);
        auto mv = make_move(s, f, parent, o->slot, rng.below(size + 1));
        return mv ? std::vector<Primitive>{*mv} : std::vector<Primitive>{};
    }
    case 20: { // Apply Part Layout, page-turn breaks, explicit layout sets
        const Id a = g.pick_of(ObjectKind::layout);
        const Id c = g.pick_of(ObjectKind::layout);
        if (!a.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        if (rng.chance(30)) {
            const Id bar = g.bar_of(flow);
            b.log.push_back(b.create_in(a, Slot::layout_marks,
                                        LayoutMarkData{LayoutBreak{bar, BreakKind::system_break,
                                                                   rng.enumeration(BreakOrigin::import)}}));
            return b.log;
        }
        if (rng.chance(30)) {
            auto plan = plan_remove_page_turn_breaks(s, rng.chance(50) ? a : Id());
            return plan ? *plan : std::vector<Primitive>{};
        }
        if (rng.chance(40)) {
            const Id att = g.pick_of(ObjectKind::attachment);
            if (!att.is_valid()) {
                return {AllocateIdsPrimitive{1}};
            }
            auto set = make_set(s, att, Property::attachment_layout_scope, g.layout_scope());
            return set ? std::vector<Primitive>{*set} : std::vector<Primitive>{};
        }
        auto plan = plan_apply_part_layout(s, a, {c});
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 21: { // copy and paste a marker or a link group into a flow
        const Id x = g.pick_of(rng.chance(50) ? ObjectKind::timeline_marker : ObjectKind::link_group);
        if (!x.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        const std::vector<Id> roots{x};
        auto frag = copy_fragment(s, roots);
        REQUIRE(frag.has_value());
        RebindMap rebind;
        for (ObjectKind k : {ObjectKind::bar, ObjectKind::staff}) {
            for (Id y : g.of(k)) {
                if (rng.chance(90)) {
                    rebind.emplace_back(y, y);
                }
            }
        }
        const Slot slot = s.find(x)->slot;
        auto pasted = paste_fragment(s, *frag, PasteTarget{s.find(x)->parent, slot, 0}, rebind);
        return pasted ? pasted->primitives : std::vector<Primitive>{};
    }
    case 22: { // text styles, text, playback passages
        if (rng.chance(30)) {
            TextStyleData t;
            t.name = rng.chance(50) ? "Alpha" : "Beta";
            return create(Id(), Slot::score_text_styles, t);
        }
        const Id staff = g.staff();
        if (!staff.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id tl = b.timeline(flow, staff);
        return create(tl, Slot::timeline_attachments, att(Text{TextKind::staff_text, {run("Text")}, {}}, g.anchor(flow)));
    }
    default:
        return {AllocateIdsPrimitive{static_cast<std::uint64_t>(rng.range(0, 3))}};
    }
}

struct Stats {
    std::uint64_t cases = 0;
    std::uint64_t applied = 0;
    std::uint64_t committed = 0;
    std::uint64_t kinds = 0; // T-M01-06g kinds seen in final documents (bit set)
    std::uint64_t links = 0; // committed documents holding a link group with correspondence
    std::uint64_t roles = 0; // link roles computed
};

// The fixture: JubelleFixture's score with music on every staff in bar 0
// and a percussion player with a kit (for stem-export setups), shown by the
// full score and its own part.
Score start_score() {
    JubelleFixture fx;
    fx.quarters(fx.flute_staff, 0);
    fx.quarters(fx.upper, 0);
    fx.quarters(fx.lower, 0);
    fx.quarters(fx.upper, 1);
    const Id perc = fx.d.add_player("Percussion", PlayerKind::percussion_multi);
    const Id kit = fx.d.add_kit();
    fx.d.set(fx.d.first_instrument(perc), Property::instrument_drum_kit, kit);
    fx.d.layout(LayoutKind::part, {perc}, "Percussion");
    std::vector<Id> shown = fx.d.layout_data(fx.full).players;
    shown.push_back(perc);
    fx.d.set(fx.full, Property::layout_players, shown);
    REQUIRE(valid_document(fx.d.score));
    return fx.d.score;
}

std::string run(std::uint64_t seed, std::uint64_t cases, std::uint64_t length, Stats& stats) {
    const Score base = start_score();
    std::string finals;
    std::uint64_t done = 0;
    for (std::uint64_t doc = 0; done < cases; ++doc) {
        Rng rng{seed * 1000003u + doc};
        Score cur = base;
        for (std::uint64_t k = 0; k < length && done < cases; ++k, ++done) {
            ++stats.cases;
            const Score start = cur;
            const std::string start_dump = k % 8 == 0 ? dump(cur) : std::string();
            const std::vector<Primitive> seq = random_sequence(rng, cur);
            auto after = apply_all(cur, seq);
            REQUIRE(cur == start); // 1 and 4
            if (!start_dump.empty()) {
                REQUIRE(dump(cur) == start_dump);
            }
            if (!after) {
                continue;
            }
            ++stats.applied;
            Score undo = *after; // 2
            for (auto it = seq.rbegin(); it != seq.rend(); ++it) {
                auto inv = inverse(*it);
                REQUIRE(inv.has_value());
                if (inv->has_value()) {
                    auto next = apply_primitive(undo, **inv);
                    REQUIRE(next.has_value());
                    undo = *next;
                }
            }
            REQUIRE(canonically_equal(undo, cur, CompareAllocator::no, CompareSaveStamps::yes));
            if (validate_document(*after).has_value()) { // 3
                cur = *after;
                ++stats.committed;
                bool linked = false;
                cur.for_each_object([&](const Object& o) {
                    if (const auto* f = std::get_if<LinkFollowerData>(&o.data); f && !f->correspondence.empty()) {
                        linked = true;
                    }
                });
                stats.links += linked ? 1u : 0u;
                if (k % 7 == 0) { // 5
                    cur.for_each_object([&](const Object& o) {
                        if (o.kind() == ObjectKind::event) {
                            REQUIRE(link_role(cur, o.id).has_value());
                            ++stats.roles;
                        }
                    });
                    for (Id f : cur.children(Id(), Slot::score_flows)) {
                        REQUIRE(repeat_switches(cur, f).has_value());
                    }
                }
            }
        }
        cur.for_each_object([&](const Object& o) {
            if (static_cast<std::size_t>(o.kind()) >= layout_object_kind_count) {
                stats.kinds |= std::uint64_t{1} << (static_cast<unsigned>(o.kind()) -
                                                    static_cast<unsigned>(layout_object_kind_count));
            }
        });
        auto v = find_document_violations(cur);
        REQUIRE(v.has_value());
        REQUIRE(v->empty());
        if (doc % 97 == 0) {
            finals += dump(cur);
        }
    }
    return finals;
}

std::uint64_t configured_cases() {
    if (const char* env = std::getenv("JUBELLE_PROPERTY_CASES")) {
        const auto n = std::strtoull(env, nullptr, 10);
        if (n > 100000) {
            return n;
        }
    }
    return 100000;
}

} // namespace

TEST_CASE("SPEC-001-R-201 SPEC-001-R-200 SPEC-001-R-172 SPEC-001-R-181 at least 100000 random sequences over "
          "every primitive so far, the Jubelle-specific records included, keep every invariant, invert "
          "exactly and leave earlier values unchanged",
          "[model][property]") {
    Stats stats;
    run(0x06A9u, configured_cases(), 25, stats);
    if (std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        std::cout << "property: cases " << stats.cases << ", applied " << stats.applied << ", committed "
                  << stats.committed << ", kinds " << stats.kinds << ", links " << stats.links << ", roles "
                  << stats.roles << "\n";
    }
    INFO("cases " << stats.cases << ", applied " << stats.applied << ", committed " << stats.committed
                  << ", kinds " << stats.kinds << ", links " << stats.links);
    CHECK(stats.cases >= 100000);
    CHECK(stats.applied > stats.cases / 2);
    CHECK(stats.committed > stats.cases / 10);
    CHECK(stats.committed < stats.applied);
    CHECK(stats.links > 100);
    CHECK(stats.roles > 1000);
    // Every kind of T-M01-06g occurs in some final document.
    CHECK(stats.kinds == (std::uint64_t{1} << (jubelle_object_kind_count - layout_object_kind_count)) - 1);
}

TEST_CASE("SPEC-001-R-201 SPEC-002-R-115 the same seed gives the same documents with the "
          "Jubelle-specific records, IDs included",
          "[model][property]") {
    Stats a;
    Stats b;
    const std::string first = run(91, 2000, 25, a);
    const std::string second = run(91, 2000, 25, b);
    CHECK(first == second);
    CHECK(a.committed == b.committed);
    Stats c;
    CHECK(run(92, 2000, 25, c) != first);
}
