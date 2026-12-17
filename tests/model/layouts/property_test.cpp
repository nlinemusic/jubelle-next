// Property-based tests (SPEC-001-R-201, QuickCheck-style; Claessen and Hughes
// 2000) over every primitive so far, with the objects of T-M01-06f: seeded
// random primitive sequences.
//
// Each case is a short sequence of primitives (one "transaction") generated
// at random against the current document: layouts (full score, parts,
// custom), every kind of layout mark, staff and element overrides (by
// element and by derived key), frames and frame items, condensing settings,
// groups and changes; Sets of every T-M01-06f property with valid and invalid
// values; planned and raw deletes (forbid, nullify, cascade) of layout
// objects, players, staves, flows, notes and text styles; moves; bar
// insertion and deletion (R-119, R-162); musical content (ReplaceItems);
// bars-per-system ranges and width factors (R-117); new players with their
// part layouts; copy and paste of frames; text styles and styled text; ID
// allocation. For every case:
//  1. the document it started from is unchanged afterwards (persistence);
//  2. if every primitive applied, the inverses in reverse order restore the
//     start exactly (SPEC-001-R-172, R-200);
//  3. the result is kept only if the document validator passes
//     (validate_document: validate_all, the flow-start presence checks and
//     the layout presence checks), as a transaction would (SPEC-001-R-170),
//     so every kept document satisfies every invariant;
//  4. a failed sequence leaves the document unchanged (R-201 item 4);
//  5. on kept documents, effective staff visibility is computed without
//     error for every layout and staff;
// and the same seed gives the same final documents (R-201 item 5,
// SPEC-002-R-115).
//
// At least 100 000 cases (task acceptance); JUBELLE_PROPERTY_CASES raises
// the count. T-M01-06f.
#include "layout_support.h"
#include "jubelle/core/hash.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <iostream>
#include <map>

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
    Id bar() { return pick_of(ObjectKind::bar); }
    Id staff() { return pick_of(ObjectKind::staff); }
    Id flow() { return pick_of(ObjectKind::flow); }
    Id layout() { return pick_of(ObjectKind::layout); }
    // A bar after `first` in its flow (or `first`), sometimes before it.
    Id bar_from(Id first) {
        const Object* b = s.find(first);
        if (b == nullptr) {
            return bar();
        }
        const auto bars = s.children(b->parent, Slot::flow_bars);
        const auto at = static_cast<std::size_t>(std::find(bars.begin(), bars.end(), first) - bars.begin());
        if (rng.chance(5)) {
            return bars[rng.below(bars.size())];
        }
        return bars[at + rng.below(bars.size() - at)];
    }
    Rational rational() { return rat(rng.range(-1, 8), rng.range(1, 4)); }
    std::vector<Id> subset(ObjectKind k, bool sorted) {
        std::vector<Id> v;
        for (Id x : of(k)) {
            if (rng.chance(40)) {
                v.push_back(x);
            }
        }
        if (!sorted) {
            for (std::size_t i = v.size(); i > 1; --i) {
                std::swap(v[i - 1], v[rng.below(i)]);
            }
            if (!v.empty() && rng.chance(5)) {
                v.push_back(v.front());
            }
        } else if (rng.chance(3) && v.size() > 1) {
            std::swap(v[0], v[1]);
        }
        return v;
    }
    Anchor anchor() {
        const Id b = bar();
        if (!b.is_valid()) {
            return Anchor{};
        }
        const Rational off = rng.chance(80) ? rat(rng.range(0, 3), 4) : rat(rng.range(0, 5), 4);
        return Anchor{b, off, rng.chance(95) ? 0 : -1};
    }
    TextRun text_run() {
        TextRun r;
        r.kind = rng.chance(80) ? RunKind::text : RunKind::field;
        r.value = r.kind == RunKind::field ? "page" : (rng.chance(97) ? "Text" : "");
        r.bold = rng.chance(20);
        if (rng.chance(30)) {
            r.style = rng.chance(90) ? pick_of(ObjectKind::text_style) : any_object();
        }
        return r;
    }
    std::vector<TextRun> runs(bool allow_empty) {
        std::vector<TextRun> v;
        const std::size_t n = allow_empty ? rng.below(3) : 1 + rng.below(2);
        for (std::size_t i = 0; i < n; ++i) {
            v.push_back(text_run());
        }
        return v;
    }
    PageSetup page_setup() {
        PageSetup p;
        p.page_class = rng.enumeration(PageClass::custom);
        p.orientation = rng.enumeration(Orientation::landscape);
        const PageSize size = page_class_size(p.page_class);
        if (p.page_class == PageClass::custom) {
            p.width = rng.range(40'000, 400'000);
            p.height = rng.range(40'000, 400'000);
        } else {
            const bool portrait = p.orientation == Orientation::portrait;
            p.width = portrait ? size.width : size.height;
            p.height = portrait ? size.height : size.width;
            if (rng.chance(5)) {
                std::swap(p.width, p.height);
            }
        }
        p.odd.top = rng.range(0, 61'000);
        p.even.outer = rng.range(0, 60'000);
        p.staff_height = rng.range(1'900, 12'100);
        p.two_sided = rng.chance(50);
        return p;
    }
    PageTemplates templates() {
        PageTemplates t;
        t.odd.header_right = runs(true);
        t.first.footer_centre = runs(true);
        return t;
    }
    LayoutMarkContent mark() {
        const Id b = bar();
        switch (rng.below(9)) {
        case 0:
            return LayoutBreak{b, rng.enumeration(BreakKind::no_break), rng.enumeration(BreakOrigin::import)};
        case 1:
            return SystemLock{b, bar_from(b)};
        case 2:
            return KeepTogether{b, bar_from(b)};
        case 3:
            return BarsPerSystem{b, bar_from(b), rng.range(-1, 9), rng.range(0, 65)};
        case 4:
            return WidthFactor{b, rng.chance(90) ? rng.range(100, 3000) : 1000};
        case 5:
            return StaffSpacer{b, staff(), rng.enumeration(SpacerKind::fixed), rat(rng.range(-1, 6), 2)};
        case 6:
            return StaffVisibilityRange{staff(), b, bar_from(b)};
        case 7:
            return SystemVisibilityOverride{staff(), b, rng.enumeration(SystemVisibility::hidden)};
        default:
            return MultiBarRestBreak{b};
        }
    }
    StaffOverrideValues staff_values() {
        StaffOverrideValues v;
        if (rng.chance(50)) v.visibility = rng.enumeration(StaffVisibilitySetting::always_shown);
        if (rng.chance(30)) v.size_factor = rational();
        if (rng.chance(20)) v.line_count = rng.range(0, 6);
        if (rng.chance(20)) v.name = std::string(rng.chance(90) ? "Name" : "");
        if (rng.chance(20)) v.bracket = rng.enumeration(BracketHint::sub_bracket);
        if (rng.chance(20)) v.distance_to_next = rational();
        return v;
    }
    OverrideTarget target() {
        OverrideTarget t;
        const ObjectKind kinds[] = {ObjectKind::note, ObjectKind::event, ObjectKind::bar,
                                    ObjectKind::attachment, ObjectKind::instrument_change,
                                    ObjectKind::condensing_group};
        t.element = pick_of(kinds[rng.below(6)]);
        if (rng.chance(40)) {
            const char* roles[] = {"beam", "barNumber", "multiBarRest", "tie", "Bad role"};
            t.role = roles[rng.below(5)];
            t.ordinal = rng.range(-1, 2);
        }
        return t;
    }
    OverrideValues override_values() {
        OverrideValues v;
        if (rng.chance(50)) v.offset = SpaceOffset{rational(), rational()};
        v.keep_position = rng.chance(20);
        if (rng.chance(20)) v.visible = rng.chance(50);
        if (rng.chance(20)) v.placement = rng.enumeration(OverridePlacement::below);
        if (rng.chance(10)) v.stem_length = rational();
        if (rng.chance(10)) v.alignment = rng.enumeration(TextAlignment::right);
        if (rng.chance(10)) v.curve = {SpaceOffset{rational(), rational()}};
        return v;
    }
    FrameData frame() {
        FrameData f;
        f.kind = rng.enumeration(FrameKind::image);
        switch (rng.below(3)) {
        case 0:
            f.placement = FramePlacement{FramePosition::before_bar, bar(), Id()};
            break;
        case 1:
            f.placement = FramePlacement{FramePosition::flow_start, Id(), flow()};
            break;
        default:
            f.placement = FramePlacement{FramePosition::after_flow_end, Id(), flow()};
            break;
        }
        if (f.kind == FrameKind::horizontal_spacer) {
            f.size.width = rng.range(0, 30'000);
        } else if (rng.chance(50)) {
            f.size.height = rng.range(0, 90'000);
        }
        return f;
    }
    FrameItemData frame_item() {
        FrameItemData i;
        if (rng.chance(70)) {
            i.content = FrameText{runs(rng.chance(5))};
        } else {
            i.content = FrameImage{rng.chance(95) ? "image.png" : ""};
        }
        i.placement = FrameItemPlacement{rng.enumeration(HorizontalAlign::right),
                                         rng.enumeration(VerticalAlign::bottom), rng.range(-500, 500), 0};
        return i;
    }
    CondensingOptions options() {
        CondensingOptions o;
        o.max_chord_span = rng.range(-1, 49);
        o.allow_crossing = rng.chance(50);
        o.unison_label = rng.enumeration(UnisonLabel::unis);
        o.mix_transpositions = rng.chance(50);
        if (rng.chance(10)) o.families = {InstrumentFamily::brass, InstrumentFamily::woodwind};
        if (rng.chance(10)) o.min_phrase_bars = rational();
        return o;
    }
    CondensingChangeData change(Id layout) {
        CondensingChangeData c;
        c.position = anchor();
        if (rng.chance(40)) {
            Anchor e = anchor();
            if (rng.chance(70)) e.bar = bar_from(c.position.bar);
            c.end = e;
        }
        const LayoutData* ld = std::get_if<LayoutData>(&s.find(layout)->data);
        if (rng.chance(40) && ld != nullptr && !ld->condensing_groups.empty()) {
            c.group = rng.pick(ld->condensing_groups);
        } else if (ld != nullptr) {
            for (Id p : ld->players) {
                if (rng.chance(50)) c.players.push_back(p);
            }
            std::sort(c.players.begin(), c.players.end());
        }
        c.action = rng.enumeration(CondensingAction::reset_to_automatic);
        if (rng.chance(30)) c.overrides.unison_label = rng.enumeration(UnisonLabel::unis);
        if (rng.chance(10)) c.overrides.max_chord_span = rng.range(-1, 49);
        return c;
    }
    std::vector<Id> group_players(Id layout) {
        std::vector<Id> v;
        const LayoutData* ld = std::get_if<LayoutData>(&s.find(layout)->data);
        if (ld != nullptr && rng.chance(60)) {
            // Players of one instrument type (compatible, R-127).
            std::map<std::string, std::vector<Id>> by_type;
            for (Id p : ld->players) {
                const auto& pd = std::get<PlayerData>(s.find(p)->data);
                if (!pd.instruments.empty()) {
                    by_type[std::get<InstrumentData>(s.find(pd.instruments.front())->data).type_id]
                        .push_back(p);
                }
            }
            for (const auto& [type, players] : by_type) {
                if (players.size() >= 2 && rng.chance(70)) {
                    for (Id p : players) {
                        if (v.size() < 2 || rng.chance(30)) v.push_back(p);
                    }
                    return v;
                }
            }
        }
        if (ld != nullptr) {
            for (Id p : ld->players) {
                if (rng.chance(60)) v.push_back(p);
            }
        }
        if (rng.chance(10)) v.push_back(pick_of(ObjectKind::player));
        return v;
    }

    // A value for property p of object id: usually of the right type and
    // often valid.
    PropertyValue value(Property p, Id id) {
        const Object* o = s.find(id);
        switch (p) {
        case Property::layout_name:
            return std::string(rng.chance(95) ? "Layout" : "");
        case Property::layout_kind:
            return rng.enumeration(LayoutKind::custom);
        case Property::layout_players:
            return subset(ObjectKind::player, false);
        case Property::layout_concert_pitch:
        case Property::layout_multibar_rests:
        case Property::condensing_enabled:
            return rng.chance(50);
        case Property::layout_hidden_flows:
        case Property::layout_new_page_flows:
            return subset(ObjectKind::flow, true);
        case Property::layout_page_setup:
            return page_setup();
        case Property::layout_bar_numbers:
            return rng.enumeration(BarNumberShow::none);
        case Property::layout_instrument_names:
            return InstrumentNameSettings{rng.enumeration(InstrumentNameKind::none),
                                          rng.enumeration(InstrumentNameKind::none)};
        case Property::layout_system_item_players: {
            std::vector<Id> v;
            for (Id x : std::get<LayoutData>(o->data).players) {
                if (rng.chance(30)) v.push_back(x);
            }
            std::sort(v.begin(), v.end());
            v.erase(std::unique(v.begin(), v.end()), v.end());
            return v;
        }
        case Property::layout_page_templates:
            return templates();
        case Property::layout_mark_content:
            return mark();
        case Property::staff_override_staff:
            return staff();
        case Property::staff_override_values:
            return staff_values();
        case Property::element_override_target:
            return target();
        case Property::element_override_values:
            return override_values();
        case Property::frame_kind:
            return rng.enumeration(FrameKind::image);
        case Property::frame_placement:
            return frame().placement;
        case Property::frame_size:
            return frame().size;
        case Property::frame_item_content:
            return frame_item().content;
        case Property::frame_item_placement:
            return frame_item().placement;
        case Property::condensing_options:
            return options();
        case Property::condensing_group_players:
            return group_players(o->parent);
        case Property::condensing_change_position:
            return anchor();
        case Property::condensing_change_end:
            return rng.chance(50) ? std::optional<Anchor>() : std::optional<Anchor>(anchor());
        case Property::condensing_change_group:
            return change(o->parent).group;
        case Property::condensing_change_players:
            return change(o->parent).players;
        case Property::condensing_change_action:
            return rng.enumeration(CondensingAction::reset_to_automatic);
        case Property::condensing_change_overrides:
            return change(o->parent).overrides;
        default:
            return Id();
        }
    }
};

// One random transaction against s.
std::vector<Primitive> random_sequence(Rng& rng, const Score& s) {
    Gen g{rng, s};
    LayoutDoc b(s);
    const bool big = s.object_count() > 700;
    const Id layout = g.layout();
    auto create = [&](Id owner, Slot slot, ObjectData data) {
        b.log.push_back(b.create_in(owner, slot, std::move(data)));
        return b.log;
    };
    switch (rng.below(22)) {
    case 0:
    case 1: // a layout mark
        if (!layout.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        return create(layout, Slot::layout_marks, LayoutMarkData{g.mark()});
    case 2: // a staff override
        if (!layout.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        return create(layout, Slot::layout_staff_overrides, StaffOverrideData{g.staff(), g.staff_values()});
    case 3: // an element override
        if (!layout.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        return create(layout, Slot::layout_element_overrides,
                      ElementOverrideData{g.target(), g.override_values()});
    case 4: { // a frame, sometimes with an item
        if (!layout.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id frame = g.pick_of(ObjectKind::frame);
        if (frame.is_valid() && rng.chance(50)) {
            return create(frame, Slot::frame_items, g.frame_item());
        }
        return create(layout, Slot::layout_frames, g.frame());
    }
    case 5: // a condensing group
        if (!layout.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        return create(layout, Slot::layout_condensing_groups, CondensingGroupData{g.group_players(layout)});
    case 6: // a condensing change
        if (!layout.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        return create(layout, Slot::layout_condensing_changes, g.change(layout));
    case 7:
    case 8:
    case 9: { // set a property of a T-M01-06f object
        std::vector<Id> objects;
        s.for_each_object([&](const Object& o) {
            if (static_cast<std::size_t>(o.kind()) >= structure_object_kind_count) {
                objects.push_back(o.id);
            }
        });
        if (objects.empty()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id id = rng.pick(objects);
        std::vector<Property> props;
        for (std::size_t i = structure_property_count; i < layout_property_count; ++i) {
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
    case 10:
    case 11: { // planned delete (policies), mostly of T-M01-06f objects
        const ObjectKind kinds[] = {ObjectKind::layout_mark, ObjectKind::staff_override,
                                    ObjectKind::element_override, ObjectKind::frame,
                                    ObjectKind::frame_item, ObjectKind::condensing_group,
                                    ObjectKind::condensing_change, ObjectKind::layout,
                                    ObjectKind::player, ObjectKind::staff, ObjectKind::note,
                                    ObjectKind::text_style, ObjectKind::condensing_settings,
                                    ObjectKind::flow, ObjectKind::attachment};
        const Id x = g.pick_of(kinds[rng.below(15)]);
        if (!x.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        auto plan = plan_delete(s, x);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 12: { // a raw delete (no policies)
        const Id x = rng.chance(70) ? g.pick_of(static_cast<ObjectKind>(
                                          structure_object_kind_count +
                                          rng.below(layout_object_kind_count - structure_object_kind_count)))
                                    : g.any_object();
        if (!x.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        auto del = make_delete(s, x);
        return del ? std::vector<Primitive>{*del} : std::vector<Primitive>{};
    }
    case 13: { // bar insertion and deletion
        const Id flow = g.flow();
        if (!flow.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const auto bars = s.children(flow, Slot::flow_bars);
        if (rng.chance(50) && !big) {
            auto plan = plan_insert_bars(s, flow, rng.below(bars.size() + 1), 1 + rng.below(2), rat(1));
            return plan ? *plan : std::vector<Primitive>{};
        }
        std::vector<Id> cut;
        for (Id bar : bars) {
            if (rng.chance(30)) {
                cut.push_back(bar);
            }
        }
        if (cut.empty()) {
            cut.push_back(bars[rng.below(bars.size())]);
        }
        auto plan = plan_delete_bars(s, flow, cut);
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 14: { // musical content (notes for element overrides)
        const Id flow = g.flow();
        const Id staff = g.staff();
        const Id bar = g.bar();
        if (!flow.is_valid() || !staff.is_valid() || !bar.is_valid() || s.find(bar)->parent != flow ||
            big || std::get<BarData>(s.find(bar)->data).actual_duration != rat(1)) {
            return {AllocateIdsPrimitive{1}};
        }
        // Only staves of players taking part in the flow.
        const Id player = s.find(s.find(staff)->parent)->parent;
        const auto& fd = std::get<FlowData>(s.find(flow)->data);
        if (!std::binary_search(fd.players.begin(), fd.players.end(), player)) {
            return {AllocateIdsPrimitive{1}};
        }
        std::vector<Item> items;
        if (rng.chance(30)) {
            items = {bar_rest()};
        } else {
            items = {chord(nv(half), {pitch(Letter::C, 0, 5)}), chord(nv(half), {pitch(Letter::D, 0, 5)})};
        }
        b.fill(flow, staff, bar, items);
        return b.log;
    }
    case 15: { // bars per system and width factors (R-117)
        const Id bar = g.bar();
        if (!layout.is_valid() || !bar.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        if (rng.chance(50)) {
            const std::int64_t n = rng.range(0, 8);
            auto plan = plan_set_bars_per_system(s, layout, bar, g.bar_from(bar), n, rng.chance(80) ? n : 0);
            return plan ? *plan : std::vector<Primitive>{};
        }
        auto plan = plan_set_width_factor(s, layout, bar, rng.chance(30) ? 1000 : rng.range(100, 2000));
        return plan ? *plan : std::vector<Primitive>{};
    }
    case 16: { // a move within or between lists
        const ObjectKind kinds[] = {ObjectKind::frame, ObjectKind::layout, ObjectKind::layout_mark,
                                    ObjectKind::condensing_group, ObjectKind::frame_item};
        const Id x = g.pick_of(kinds[rng.below(5)]);
        if (!x.is_valid()) {
            return {AllocateIdsPrimitive{1}};
        }
        const Object* o = s.find(x);
        Id parent = o->parent;
        if (parent.is_valid() && rng.chance(40)) {
            const Id other = g.pick_of(s.find(parent)->kind());
            if (other.is_valid()) {
                parent = other;
            }
        }
        const std::size_t size = s.children(parent, o->slot).size() - (parent == o->parent ? 1u : 0u);
        auto mv = make_move(s, x, parent, o->slot, rng.below(size + 1));
        return mv ? std::vector<Primitive>{*mv} : std::vector<Primitive>{};
    }
    case 17: { // a new player with its part layout, shown by the full score
        if (big || !rng.chance(30)) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id p = b.add_player(rng.chance(50) ? "Trumpet" : "Horn");
        if (rng.chance(90)) {
            b.layout(LayoutKind::part, {p}, "Part");
        }
        for (Id l : s.children(Id(), Slot::score_layouts)) {
            const auto& ld = std::get<LayoutData>(s.find(l)->data);
            if (ld.kind == LayoutKind::full_score && rng.chance(95)) {
                std::vector<Id> shown = ld.players;
                shown.push_back(p);
                b.set(l, Property::layout_players, shown);
            }
        }
        return b.log;
    }
    case 18: { // a custom layout (or a second score or part, refused)
        if (big) {
            return {AllocateIdsPrimitive{1}};
        }
        const LayoutKind kind = rng.chance(85) ? LayoutKind::custom : rng.enumeration(LayoutKind::part);
        auto plan = plan_create_layout(s, kind, "New", g.subset(ObjectKind::player, false));
        return plan ? plan->primitives : std::vector<Primitive>{};
    }
    case 19: { // copy and paste a frame into a layout
        const Id frame = g.pick_of(ObjectKind::frame);
        if (!frame.is_valid() || !layout.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        const std::vector<Id> roots{frame};
        auto frag = copy_fragment(s, roots);
        REQUIRE(frag.has_value());
        RebindMap rebind;
        for (ObjectKind k : {ObjectKind::bar, ObjectKind::flow}) {
            for (Id x : g.of(k)) {
                if (rng.chance(90)) {
                    rebind.emplace_back(x, x);
                }
            }
        }
        auto pasted = paste_fragment(s, *frag, PasteTarget{layout, Slot::layout_frames, 0}, rebind);
        return pasted ? pasted->primitives : std::vector<Primitive>{};
    }
    case 20: { // text styles and styled text
        if (rng.chance(40) || g.of(ObjectKind::text_style).empty()) {
            TextStyleData t;
            t.name = rng.chance(50) ? "Alpha" : "Beta";
            return create(Id(), Slot::score_text_styles, t);
        }
        const Id flow = g.flow();
        const Id staff = g.staff();
        if (!flow.is_valid() || !staff.is_valid() || big) {
            return {AllocateIdsPrimitive{1}};
        }
        const Id tl = b.timeline(flow, staff);
        return create(tl, Slot::timeline_attachments,
                      att(Text{TextKind::staff_text, g.runs(false), {}}, g.anchor()));
    }
    default:
        return {AllocateIdsPrimitive{static_cast<std::uint64_t>(rng.range(0, 3))}};
    }
}

struct Stats {
    std::uint64_t cases = 0;
    std::uint64_t applied = 0;
    std::uint64_t committed = 0;
    std::uint64_t kinds = 0;      // T-M01-06f kinds seen in final documents (bit set)
    std::uint64_t mark_kinds = 0; // layout mark kinds seen in final documents
    std::uint64_t visibility = 0; // effective visibilities computed
};

std::string run(std::uint64_t seed, std::uint64_t cases, std::uint64_t length, Stats& stats) {
    const LayoutFixture fx;
    std::string finals;
    std::uint64_t done = 0;
    for (std::uint64_t doc = 0; done < cases; ++doc) {
        Rng rng{seed * 1000003u + doc};
        Score cur = fx.d.score;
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
                if (k % 5 == 0) { // 5
                    for (Id l : cur.children(Id(), Slot::score_layouts)) {
                        for (Id f : cur.children(Id(), Slot::score_flows)) {
                            const auto bars = cur.children(f, Slot::flow_bars);
                            cur.for_each_object([&](const Object& o) {
                                if (o.kind() != ObjectKind::staff) {
                                    return;
                                }
                                auto v = effective_staff_visibility(cur, l, o.id, bars.front(), bars.back(),
                                                                    true, true);
                                REQUIRE(v.has_value());
                                ++stats.visibility;
                            });
                        }
                    }
                }
            }
        }
        cur.for_each_object([&](const Object& o) {
            if (static_cast<std::size_t>(o.kind()) >= structure_object_kind_count) {
                stats.kinds |= std::uint64_t{1} << (static_cast<unsigned>(o.kind()) -
                                                    static_cast<unsigned>(structure_object_kind_count));
            }
            if (const auto* m = std::get_if<LayoutMarkData>(&o.data)) {
                stats.mark_kinds |= std::uint64_t{1} << static_cast<unsigned>(kind_of(m->content));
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
          "every primitive so far, layouts and condensing data included, keep every invariant, invert "
          "exactly and leave earlier values unchanged",
          "[model][property]") {
    Stats stats;
    run(0x1A70u, configured_cases(), 25, stats);
    if (std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        std::cout << "property: cases " << stats.cases << ", applied " << stats.applied << ", committed "
                  << stats.committed << ", kinds " << stats.kinds << ", mark kinds " << stats.mark_kinds
                  << ", visibilities " << stats.visibility << "\n";
    }
    INFO("cases " << stats.cases << ", applied " << stats.applied << ", committed " << stats.committed);
    CHECK(stats.cases >= 100000);
    CHECK(stats.applied > stats.cases / 2);
    CHECK(stats.committed > stats.cases / 10);
    CHECK(stats.committed < stats.applied);
    CHECK(stats.visibility > 1000);
    // Every kind of T-M01-06f and every kind of layout mark occurs in some
    // final document.
    CHECK(stats.kinds == (std::uint64_t{1} << (layout_object_kind_count - structure_object_kind_count)) - 1);
    CHECK(stats.mark_kinds == 0x1FFu);
}

TEST_CASE("SPEC-001-R-201 SPEC-002-R-115 the same seed gives the same documents with layouts and "
          "condensing data, IDs included",
          "[model][property]") {
    Stats a;
    Stats b;
    const std::string first = run(77, 2000, 25, a);
    const std::string second = run(77, 2000, 25, b);
    CHECK(first == second);
    CHECK(a.committed == b.committed);
    Stats c;
    CHECK(run(78, 2000, 25, c) != first);
}
