#include "jubelle/selection/selection.h"
#include "jubelle/model/spanners.h"

#include <algorithm>
#include <limits>
#include <set>
#include <tuple>

namespace jubelle::selection {
namespace {
using namespace model;
using core::FlowInstant;
template<class R, class T> bool has(const R& items, const T& value) {
    return std::find(items.begin(), items.end(), value) != items.end();
}
template<class T> const T* data(const Score& score, Id id) {
    const auto* obj = score.find(id);
    return obj ? std::get_if<T>(&obj->data) : nullptr;
}
bool valid_voice(std::int64_t v) { return v >= 1 && v <= 8; }
std::optional<Anchor> anchor_at(const BarMap& map, FlowInstant instant, End end) {
    auto position = map.position_at(instant.flow_time);
    if (!position) return {};
    position->grace_slot = instant.grace_slot;
    const auto i = map.index_of(position->bar);
    if (end == End::end && i && *i > 0 && position->offset.is_zero()) {
        position->bar = map.bar_at(*i - 1);
        position->offset = map.duration_of(*i - 1);
    }
    if (end == End::start && position->offset == map.duration_of(*i)) return {};
    return *position;
}
Category attachment_category(const AttachmentData& a) {
    switch (kind_of(a.content)) {
    case AttachmentKind::articulation: case AttachmentKind::jazz_articulation:
    case AttachmentKind::ornament: case AttachmentKind::arpeggio:
    case AttachmentKind::breath_mark: return Category::articulations;
    case AttachmentKind::dynamic: return Category::dynamics;
    case AttachmentKind::text:
        return std::get<Text>(a.content).kind == TextKind::system_text
            ? Category::system_text : Category::staff_text;
    case AttachmentKind::playing_technique: case AttachmentKind::capo_change:
        return Category::staff_text;
    case AttachmentKind::rehearsal_mark: return Category::system_text;
    case AttachmentKind::lyric: return Category::lyrics;
    case AttachmentKind::chord_symbol: case AttachmentKind::fretboard: return Category::harmony;
    case AttachmentKind::fingering: case AttachmentKind::string_number:
    case AttachmentKind::guitar_bend: case AttachmentKind::tapping: return Category::fingering;
    }
    return Category::staff_text;
}
Category spanner_category(const SpannerData& s) {
    switch (kind_of(s.content)) {
    case SpannerKind::slur: return Category::slurs;
    case SpannerKind::hairpin: return Category::dynamics;
    case SpannerKind::tempo_change: case SpannerKind::volta: return Category::system_text;
    case SpannerKind::slash_region: case SpannerKind::bar_repeat: return Category::notes_rests;
    case SpannerKind::playback_passage: return Category::playback;
    default: return Category::lines;
    }
}
} // namespace

Filter Filter::preset(Preset p) {
    Filter f;
    switch (p) {
    case Preset::all_music: break;
    case Preset::everything: f.categories.set(); break;
    case Preset::notes_only: f.categories = 0x0023; break;
    case Preset::markings_only: f.categories = 0x0fdc; break;
    case Preset::voice_1: f.voices = 1; break;
    case Preset::voice_2: f.voices = 2; break;
    }
    return f;
}
bool Filter::admits(Category c, std::optional<std::int64_t> voice) const {
    const auto n = static_cast<unsigned>(c);
    return n >= 1 && n <= 16 && categories[n - 1] &&
        (!voice || (valid_voice(*voice) && voices[static_cast<std::size_t>(*voice - 1)]));
}
Kind Selection::kind() const {
    if (range_) return Kind::range;
    if (ids_.empty()) return Kind::none;
    return single_ ? Kind::single : Kind::list;
}

std::optional<Index> Index::build(Score score, Revision revision, View view) {
    auto content = ContentIndex::build(score);
    if (!content) return {};
    Index index(std::move(score), revision, std::move(view), std::move(*content));
    if (!index.prepare()) return {};
    return index;
}
bool Index::real_staff(Id staff) const {
    const auto* s = data<StaffData>(score_, staff);
    return s && !s->mirror_source.is_valid();
}
Id Index::player_of(Id staff) const {
    const auto* s = score_.find(staff);
    const auto* instrument = s ? score_.find(s->parent) : nullptr;
    return instrument && instrument->kind() == ObjectKind::instrument ? instrument->parent : Id{};
}
bool Index::participates(Id staff, Id flow) const {
    const auto* f = data<FlowData>(score_, flow);
    return real_staff(staff) && f && has(f->players, player_of(staff));
}
bool Index::visible(Id staff) const {
    return !staff.is_valid() || has(view_.visible_staves, staff);
}

std::optional<Index::Location> Index::locate(const Object& obj) const {
    Location loc;
    loc.id = obj.id;
    const auto set_event = [&](Id event) -> bool {
        const auto* p = content_.find(event);
        if (!p || !real_staff(p->staff)) return false;
        auto end = p->flow_start.add(p->duration);
        if (!end) return false;
        loc.flow = p->flow; loc.staff = p->staff; loc.event = p->event;
        loc.start = {p->flow_start, p->grace_slot};
        loc.end = p->grace_slot < 0 ? FlowInstant{p->flow_start, p->grace_slot + 1}
                                    : FlowInstant{*end, 0};
        loc.voice = p->voice_number; loc.grace = p->grace_slot < 0;
        return true;
    };
    // The owned chain leads to the flow and, for staff-position data, to its
    // staff timeline. Ossia events are never treated as ordinary score events.
    for (auto* p = &obj; p; p = score_.find(p->parent)) {
        if (p->kind() == ObjectKind::flow) { loc.flow = p->id; break; }
        if (p->kind() == ObjectKind::layout) { loc.layout = p->id; break; }
        if (p != &obj && p->kind() == ObjectKind::spanner) return {};
        if (const auto* timeline = std::get_if<StaffTimelineData>(&p->data))
            loc.staff = timeline->staff;
    }
    const auto position = [&](Anchor a) -> bool {
        auto it = bars_.find(loc.flow);
        if (it == bars_.end()) return false;
        auto t = it->second.instant(a);
        if (!t) return false;
        loc.start = *t; loc.end = *t;
        return true;
    };
    const auto shown = [&](const LayoutScope& scope) {
        const auto* layout = data<LayoutData>(score_, view_.layout);
        switch (scope.kind) {
        case LayoutScopeKind::all: return true;
        case LayoutScopeKind::score_only: return !layout || layout->kind == LayoutKind::full_score;
        case LayoutScopeKind::parts_only: return layout && layout->kind == LayoutKind::part;
        case LayoutScopeKind::explicit_set: return has(scope.layouts, view_.layout);
        }
        return false;
    };
    loc.range_selectable = true;
    switch (obj.kind()) {
    case ObjectKind::event: {
        const auto& e = std::get<EventData>(obj.data);
        if (e.variant == EventVariant::space || !set_event(obj.id)) return {};
        loc.category = loc.grace ? Category::grace : Category::notes_rests;
        break;
    }
    case ObjectKind::note:
        if (!set_event(content_.event_of_note(obj.id))) return {};
        loc.category = loc.grace ? Category::grace : Category::notes_rests;
        break;
    case ObjectKind::attachment: {
        const auto& a = std::get<AttachmentData>(obj.data);
        if (obj.slot == Slot::note_attachments || obj.slot == Slot::event_attachments) {
            if (!set_event(obj.slot == Slot::note_attachments ?
                content_.event_of_note(obj.parent) : obj.parent)) return {};
        } else {
            if (!position(a.position)) return {};
            loc.voice = a.voice;
        }
        loc.category = attachment_category(a);
        loc.shown_in_layout = shown(a.layout_scope);
        break;
    }
    case ObjectKind::spanner: {
        const auto& s = std::get<SpannerData>(obj.data);
        if (s.ends.kind == AnchorKind::time) {
            loc.staff = s.staff; loc.voice = s.voice;
            if (!position(s.ends.start.position)) return {};
        } else if (!set_event(s.ends.kind == AnchorKind::note ?
                       content_.event_of_note(s.ends.start.element) : s.ends.start.element)) return {};
        const auto it = bars_.find(loc.flow);
        if (it == bars_.end()) return {};
        const auto extent = spanner_extent(score_, obj.id, it->second, content_);
        if (!extent) return {};
        loc.end = {extent->end_time, extent->end.grace_slot};
        loc.shown_in_layout = shown(s.layout_scope);
        if (const auto* playback = std::get_if<PlaybackPassage>(&s.content)) loc.instrument = playback->instrument;
        loc.category = spanner_category(s); break;
    }
    case ObjectKind::clef_change:
        if (!position(std::get<ClefChangeData>(obj.data).position)) return {};
        loc.category = Category::local_changes; break;
    case ObjectKind::local_meter_change:
        if (!position(std::get<LocalMeterChangeData>(obj.data).position)) return {};
        loc.category = Category::local_changes; break;
    case ObjectKind::local_key_change:
        if (!position(std::get<LocalKeyChangeData>(obj.data).position)) return {};
        loc.category = Category::local_changes; break;
    case ObjectKind::tempo_mark:
        if (!position(std::get<TempoMarkData>(obj.data).position)) return {};
        loc.category = Category::system_text; break;
    case ObjectKind::marker:
        if (!position(std::get<MarkerData>(obj.data).position)) return {};
        loc.category = Category::system_text; break;
    case ObjectKind::jump:
        if (!position(std::get<JumpData>(obj.data).position)) return {};
        loc.category = Category::system_text; break;
    case ObjectKind::swing_marking:
        if (!position(std::get<SwingMarkingData>(obj.data).position)) return {};
        loc.category = Category::system_text; break;
    case ObjectKind::link_passage: {
        const auto& p = jubelle_get<LinkPassageData>(obj.data);
        loc.staff = p.staff;
        if (!position(p.start)) return {};
        const auto end = bars_.at(loc.flow).instant(p.end);
        if (!end) return {};
        loc.end = *end; loc.category = Category::linked_passages; break;
    }
    case ObjectKind::timeline_marker:
        if (!position(jubelle_get<TimelineMarkerData>(obj.data).position)) return {};
        loc.range_selectable = false; break;
    case ObjectKind::tempo_point:
        if (!position(std::get<TempoPointData>(obj.data).position)) return {};
        loc.range_selectable = false; break;
    case ObjectKind::layout_mark: {
        const auto& mark = std::get<LayoutMarkData>(obj.data).content;
        Anchor a, end;
        if (const auto* b = std::get_if<LayoutBreak>(&mark)) a.bar = b->bar;
        else if (const auto* l = std::get_if<SystemLock>(&mark)) { a.bar = l->start; end.bar = l->end; }
        else if (const auto* s = std::get_if<StaffSpacer>(&mark)) { a.bar = s->bar; loc.staff = s->staff; }
        else { loc.range_selectable = false; break; }
        const auto* bar = score_.find(a.bar);
        if (!bar || bar->kind() != ObjectKind::bar) return {};
        loc.flow = bar->parent;
        if (!position(a)) return {};
        if (end.bar.is_valid()) {
            const auto* b = data<BarData>(score_, end.bar);
            if (!b) return {};
            end.offset = b->actual_duration;
            const auto t = bars_.at(loc.flow).instant(end);
            if (!t) return {};
            loc.end = *t;
        }
        loc.category = Category::layout; break;
    }
    case ObjectKind::frame_item: case ObjectKind::element_override:
        loc.range_selectable = false; break;
    default: return {};
    }
    if (loc.staff.is_valid() && !real_staff(loc.staff)) return {};
    loc.player = player_of(loc.staff);
    if (loc.instrument.is_valid()) {
        const auto* inst = score_.find(loc.instrument);
        if (!inst || inst->kind() != ObjectKind::instrument) return {};
        loc.player = inst->parent;
    }
    return loc;
}

bool Index::prepare() {
    std::set<Id> seen;
    for (Id s : view_.staff_order)
        if (!real_staff(s) || !seen.insert(s).second) return false;
    seen.clear();
    for (Id s : view_.visible_staves)
        if (!has(view_.staff_order, s) || !seen.insert(s).second) return false;
    std::map<Id, std::size_t> flow_rank, staff_rank;
    for (Id flow : score_.children({}, Slot::score_flows)) {
        auto map = BarMap::build(score_, flow);
        if (!map) return false;
        flow_rank.emplace(flow, flow_rank.size());
        bars_.emplace(flow, std::move(*map));
    }
    for (Id s : view_.staff_order) staff_rank.emplace(s, staff_rank.size());
    for (Id p : score_.children({}, Slot::score_players))
        for (Id i : score_.children(p, Slot::player_instruments))
            for (Id s : score_.children(i, Slot::instrument_staves))
                if (real_staff(s) && !staff_rank.contains(s)) staff_rank.emplace(s, staff_rank.size());
    score_.for_each_object([&](const Object& obj) {
        if (auto loc = locate(obj)) locations_.emplace(obj.id, *loc);
    });
    // Containers take the extent of their descendant events. The union is
    // derived once per index; no scan through all elements per container.
    for (const auto& p : content_.places()) {
        auto loc = location(p.event);
        if (!loc) continue;
        Location interval = *loc;
        for (const auto* event = score_.find(p.event), *parent = event ? score_.find(event->parent) : nullptr;
             parent; parent = score_.find(parent->parent)) {
            const auto k = parent->kind();
            if (k != ObjectKind::tuplet && k != ObjectKind::tremolo && k != ObjectKind::grace_group) break;
            interval.id = parent->id;
            interval.category = k == ObjectKind::grace_group ? Category::grace : Category::notes_rests;
            auto [it, inserted] = locations_.emplace(parent->id, interval);
            if (!inserted) {
                it->second.start = std::min(it->second.start, interval.start);
                it->second.end = std::max(it->second.end, interval.end);
            }
        }
    }
    for (auto& [id, loc] : locations_)
        if (loc.flow.is_valid() && loc.range_selectable) ordered_.push_back(id);
    // SPEC-023-R-81: order simultaneous chord notes low to high,
    // independently of entry order. Keep ID as a deterministic tie-break.
    std::map<Id, Rational> pitches;
    for (Id id : ordered_) {
        const auto* n = std::get_if<NoteData>(&score_.find(id)->data);
        if (n && n->kind == PitchKind::pitched) {
            const auto pitch = n->pitch.semitone();
            if (!pitch) return false;
            pitches.emplace(id, *pitch);
        }
    }
    const auto key = [&](Id id) {
        const auto& l = locations_.at(id);
        const auto flow = flow_rank.find(l.flow), staff = staff_rank.find(l.staff);
        const auto pitch = pitches.find(id);
        const auto height = pitch == pitches.end() ? std::optional<Rational>{} : pitch->second;
        return std::tuple{flow == flow_rank.end() ? flow_rank.size() : flow->second,
            l.start, staff == staff_rank.end() ? staff_rank.size() : staff->second,
            l.voice.value_or(0), l.event, height, id};
    };
    std::sort(ordered_.begin(), ordered_.end(), [&](Id a, Id b){ return key(a) < key(b); });
    for (std::size_t i = 0; i < ordered_.size(); ++i)
        locations_.at(ordered_[i]).ordinal = i + 1;
    return true;
}
const Index::Location* Index::location(Id id) const {
    auto it = locations_.find(id);
    return it == locations_.end() ? nullptr : &it->second;
}
bool Index::fresh(const Selection& s) const {
    return s.document_ == score_.document_id() && s.revision_ == revision_ && s.view_ == view_.id;
}
Selection Index::clear() const { return Selection(score_.document_id(), revision_, view_.id); }
std::optional<Selection> Index::single(Id id) const {
    const Id ids[]{id};
    auto result = list(ids, id);
    if (result) result->single_ = true;
    return result;
}
std::optional<Selection> Index::list(std::span<const Id> ids, Id anchor) const {
    auto s = clear();
    std::set<Id> seen;
    for (Id id : ids) {
        const auto* loc = location(id);
        if (!loc || !loc->shown_in_layout || (loc->layout.is_valid() && loc->layout != view_.layout)) return {};
        if (seen.insert(id).second) s.ids_.push_back(id);
    }
    if (s.ids_.empty()) return s;
    if (!seen.contains(anchor)) return {};
    s.anchor_ = anchor;
    return s;
}
std::vector<FlowInstant> Index::boundaries(const Range& r, Unit unit) const {
    auto it = bars_.find(r.flow);
    if (it == bars_.end()) return {};
    const auto& map = it->second;
    std::vector<FlowInstant> out{{{}, 0}, {map.length(), 0}};
    if (unit != Unit::flow_edge)
        for (std::size_t i = 0; i < map.size(); ++i) out.push_back({map.start_of(i), 0});
    if (unit == Unit::event) {
        for (const auto& p : content_.places()) {
            if (p.flow != r.flow || !has(r.staves, p.staff) ||
                !valid_voice(p.voice_number) || !r.filter.voices[static_cast<std::size_t>(p.voice_number - 1)] ||
                (p.grace_slot < 0 && !r.filter.categories[1])) continue;
            auto end = p.flow_start.add(p.duration);
            if (!end) continue;
            out.push_back({p.flow_start, p.grace_slot});
            out.push_back(p.grace_slot < 0 ? FlowInstant{p.flow_start, p.grace_slot + 1} : FlowInstant{*end, 0});
        }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
std::optional<Range> Index::normalize(Range r) const {
    const auto it = bars_.find(r.flow);
    if (it == bars_.end() || it->second.size() == 0 || r.staves.empty()) return {};
    const auto& map = it->second;
    std::set<Id> requested(r.staves.begin(), r.staves.end());
    if (requested.size() != r.staves.size()) return {};
    r.staves.clear();
    for (Id s : view_.staff_order)
        if (requested.contains(s) && participates(s, r.flow)) r.staves.push_back(s);
    if (r.staves.size() != requested.size() || !has(r.staves, r.anchor_staff) ||
        !has(r.staves, r.active_staff)) return {};
    auto a = map.instant(r.start), b = map.instant(r.end);
    const auto a0 = map.instant(r.anchor_start), a1 = map.instant(r.anchor_end);
    if (!a || !b || !a0 || !a1 || *a >= *b || *a0 >= *a1 || *a0 < *a || *a1 > *b ||
        a->grace_slot > 0 || b->grace_slot > 0 || a0->grace_slot > 0 || a1->grace_slot > 0) return {};
    const auto bounds = boundaries(r, Unit::event);
    auto snap_down = [&](FlowInstant point){ return *std::prev(std::upper_bound(bounds.begin(), bounds.end(), point)); };
    auto snap_up = [&](FlowInstant point){ return *std::lower_bound(bounds.begin(), bounds.end(), point); };
    if (*a < bounds.front() || *b > bounds.back()) return {};
    *a = snap_down(*a); *b = snap_up(*b);
    // An interval may lie wholly within a single atomic block, but cannot
    // cut into one from outside. Expanding may touch another overlapping
    // voice's block, so repeat until all boundaries are stable.
    bool changed;
    do {
        changed = false;
        for (const auto& [id, l] : locations_) {
            const auto k = score_.find(id)->kind();
            if ((k != ObjectKind::tuplet && k != ObjectKind::tremolo) ||
                l.flow != r.flow || !has(r.staves, l.staff) ||
                !r.filter.admits(Category::notes_rests, l.voice)) continue;
            if (*a >= l.start && *b <= l.end) continue;
            if (*a > l.start && *a < l.end) { *a = l.start; changed = true; }
            if (*b > l.start && *b < l.end) { *b = l.end; changed = true; }
        }
    } while (changed);
    auto start = anchor_at(map, *a, End::start), end = anchor_at(map, *b, End::end);
    auto anchor_start = anchor_at(map, snap_down(*a0), End::start);
    auto anchor_end = anchor_at(map, snap_up(*a1), End::end);
    if (!start || !end || !anchor_start || !anchor_end) return {};
    r.start = *start; r.end = *end; r.anchor_start = *anchor_start; r.anchor_end = *anchor_end;
    return r;
}
std::optional<Selection> Index::make_range(Range range) const {
    auto normalized = normalize(std::move(range));
    if (!normalized) return {};
    auto s = clear(); s.range_ = std::move(*normalized); return s;
}
// SPEC-023-R-46/47. Keep whole selections as editable ranges, including
// silent portions of the flow. All-staff commands follow layout order.
std::optional<Selection> Index::select_at(Id seed, Whole unit, Filter filter) const {
    const auto* loc = location(seed);
    if (!loc || !loc->ordinal || static_cast<unsigned>(unit) > static_cast<unsigned>(Whole::flow))
        return {};
    const auto& map = bars_.at(loc->flow);
    if (!map.size()) return {};
    std::vector<Id> staves;
    if (unit == Whole::flow || unit == Whole::measure_all || unit == Whole::beat_all) {
        for (Id id : view_.staff_order)
            if (participates(id, loc->flow)) staves.push_back(id);
    } else if (real_staff(loc->staff)) staves.push_back(loc->staff);
    if (staves.empty()) return {};
    if (unit == Whole::staff || unit == Whole::flow)
        return select_bars(loc->flow, map.bar_at(0), map.bar_at(map.size() - 1), std::move(staves), filter);
    const auto pos = map.position_at(loc->start.flow_time);
    if (!pos || loc->start.flow_time == map.length()) return {};
    if (unit == Whole::measure || unit == Whole::measure_all)
        return select_bars(loc->flow, pos->bar, pos->bar, std::move(staves), filter);
    Range r;
    r.flow = loc->flow;
    r.staves = std::move(staves);
    r.anchor_staff = r.staves.front();
    r.active_staff = r.staves.back();
    r.filter = filter;
    const FlowInstant point{loc->start.flow_time, 0};
    const auto edges = nearby_beats(r, point, Direction::next);
    const auto right = std::upper_bound(edges.begin(), edges.end(), point);
    if (right == edges.begin() || right == edges.end()) return {};
    const auto start = anchor_at(map, *std::prev(right), End::start);
    const auto end = anchor_at(map, *right, End::end);
    if (!start || !end) return {};
    r.start = r.anchor_start = *start;
    r.end = r.anchor_end = *end;
    return make_range(std::move(r));
}

std::optional<Selection> Index::select_bars(Id flow, Id first, Id last, std::vector<Id> staves,
                                            Filter filter) const {
    const auto i = bars_.find(flow);
    if (i == bars_.end() || staves.empty()) return {};
    const auto f = i->second.index_of(first), l = i->second.index_of(last);
    if (!f || !l || *f > *l) return {};
    Range r{flow, {first, {}, 0}, {last, i->second.duration_of(*l), 0}, std::move(staves),
            {first, {}, 0}, {last, i->second.duration_of(*l), 0}, End::end, {}, {}, filter};
    r.anchor_staff = r.staves.front(); r.active_staff = r.staves.back();
    return make_range(std::move(r));
}
std::optional<std::vector<Id>> Index::enumerate(const Selection& s) const {
    if (!fresh(s)) return {};
    if (!s.range_) return s.ids_;
    const auto& r = *s.range_;
    const auto& map = bars_.at(r.flow);
    const auto a = map.instant(r.start), b = map.instant(r.end);
    if (!a || !b) return {};
    std::vector<Id> ids;
    for (Id id : ordered_) {
        const auto& l = locations_.at(id);
        const bool instrument_selected = !l.instrument.is_valid() ||
            std::any_of(r.staves.begin(), r.staves.end(), [&](Id staff) {
                const auto* o = score_.find(staff); return o && o->parent == l.instrument;
            });
        if (l.flow != r.flow || !l.shown_in_layout || !instrument_selected ||
            (l.staff.is_valid() && !has(r.staves, l.staff)) ||
            (l.layout.is_valid() && l.layout != view_.layout) || !r.filter.admits(l.category, l.voice) ||
            l.start < *a || l.start >= *b) continue;
        const auto k = score_.find(id)->kind();
        if ((k == ObjectKind::spanner || k == ObjectKind::link_passage ||
             k == ObjectKind::tuplet || k == ObjectKind::tremolo || k == ObjectKind::layout_mark) &&
             l.end > *b) continue;
        ids.push_back(id);
    }
    return ids;
}
std::optional<std::string> Index::describe(const Selection& s) const {
    if (!fresh(s)) return {};
    if (s.kind() == Kind::none) return "No selection";
    if (s.kind() == Kind::single) return "1 element selected";
    if (s.kind() == Kind::list) return std::to_string(s.ids_.size()) + " elements selected";
    const auto& r = *s.range_;
    const auto& map = bars_.at(r.flow);
    const auto label = [&](Anchor a) {
        auto beat = map.bar_and_beat(a);
        if (beat && beat->display_text) return *beat->display_text;
        if (beat && beat->number) return std::to_string(*beat->number);
        return std::string("unnumbered");
    };
    std::string out = "Bars " + label(r.start) + "–" + label(r.end) + ", " +
        std::to_string(r.staves.size()) + (r.staves.size() == 1 ? " staff" : " staves");
    if (r.filter != Filter::preset(Preset::all_music)) {
        out += " · filter: voices ";
        bool first = true;
        for (std::size_t i = 0; i < 8; ++i) if (r.filter.voices[i]) {
            if (!first) out += ", ";
            out += std::to_string(i + 1); first = false;
        }
        if (first) out += "none";
        out += "; ";
        constexpr const char* labels[]{"notes and rests", "grace notes", "articulations and ornaments",
            "dynamics and hairpins", "slurs", "ties", "other lines", "staff text and expressions",
            "system text, tempo and rehearsal marks", "chord symbols and fretboard diagrams",
            "lyrics", "fingerings and string numbers", "breaks and layout spacers",
            "playback passages", "linked-passage markers", "clefs and local key/meter changes"};
        first = true;
        for (std::size_t i = 0; i < 16; ++i) if (r.filter.categories[i]) {
            if (!first) out += ", ";
            out += labels[i]; first = false;
        }
        if (first) out += "no categories";
    }
    return out;
}
std::optional<Selection> Index::to_list(const Selection& s) const {
    auto ids = enumerate(s);
    if (!ids) return {};
    if (ids->empty()) return clear();
    return list(*ids, s.range_ ? ids->front() : s.anchor_);
}
std::optional<Selection> Index::to_range(const Selection& s) const {
    if (!fresh(s)) return {};
    if (s.range_) return s;
    if (s.ids_.empty()) return clear();
    const auto* first = location(s.ids_.front());
    if (!first || !first->flow.is_valid() || !first->staff.is_valid()) return {};
    auto a = first->start, b = first->end;
    std::vector<Id> staves;
    for (Id id : s.ids_) {
        const auto* l = location(id);
        if (!l || l->flow != first->flow || !l->staff.is_valid() || l->start >= l->end) return {};
        if (!has(staves, l->staff)) staves.push_back(l->staff);
        a = std::min(a, l->start); b = std::max(b, l->end);
    }
    const auto& map = bars_.at(first->flow);
    const auto start = anchor_at(map, a, End::start), end = anchor_at(map, b, End::end);
    if (!start || !end) return {};
    return make_range({first->flow, *start, *end, staves, *start, *end, End::end,
                       first->staff, location(s.ids_.back())->staff, {}});
}
std::optional<Selection> Index::add(const Selection& s, Id id) const {
    auto current = enumerate(s);
    if (!current) return {};
    if (!has(*current, id)) current->push_back(id);
    return list(*current, id);
}
std::optional<Selection> Index::remove(const Selection& s, Id id) const {
    auto current = enumerate(s);
    if (!current) return {};
    std::erase(*current, id);
    if (current->empty()) return clear();
    return list(*current, has(*current, s.anchor_) ? s.anchor_ : current->back());
}
std::optional<Selection> Index::toggle(const Selection& s, Id id) const {
    auto current = enumerate(s);
    if (!current) return {};
    return has(*current, id) ? remove(s, id) : add(s, id);
}
std::optional<Selection> Index::change_filter(const Selection& s, Filter f) const {
    if (!fresh(s)) return {};
    if (!s.range_) return s;
    auto r = *s.range_; r.filter = f; return make_range(r);
}
std::optional<Selection> Index::extend(const Selection& s, Unit unit, Direction direction) const {
    if (!fresh(s) || !s.range_) return {};
    auto r = *s.range_;
    const auto& map = bars_.at(r.flow);
    const auto a0 = *map.instant(r.anchor_start), a1 = *map.instant(r.anchor_end);
    auto point = *map.instant(r.active == End::start ? r.start : r.end);
    // At the anchor interval itself, outward movement on either side starts
    // at that edge. The user does not need a keystroke that only changes
    // the internal active end without changing the visible selection.
    if (*map.instant(r.start) == a0 && *map.instant(r.end) == a1)
        point = direction == Direction::previous ? a0 : a1;
    auto bounds = unit == Unit::beat ? nearby_beats(r, point, direction) : boundaries(r, unit);
    if (bounds.empty()) return {};
    auto next = direction == Direction::next ? std::upper_bound(bounds.begin(), bounds.end(), point)
        : std::lower_bound(bounds.begin(), bounds.end(), point);
    if (direction == Direction::previous) {
        if (next == bounds.begin()) return s;
        --next;
    } else if (next == bounds.end()) return s;
    // Crossing the anchor does not truncate the original unit.
    const auto a = std::min(a0, *next), b = std::max(a1, *next);
    auto start = anchor_at(map, a, End::start), end = anchor_at(map, b, End::end);
    if (!start || !end) return {};
    r.start = *start; r.end = *end;
    if (*next <= a0) r.active = End::start;
    else if (*next >= a1) r.active = End::end;
    else r.active = direction == Direction::previous ? End::start : End::end;
    return make_range(std::move(r));
}
std::optional<Selection> Index::extend_staff(const Selection& s, Direction direction) const {
    if (!fresh(s) || !s.range_) return {};
    auto r = *s.range_;
    std::vector<Id> staffs;
    for (Id id : view_.staff_order)
        if (visible(id) && participates(id, r.flow)) staffs.push_back(id);
    auto i = std::find(staffs.begin(), staffs.end(), r.active_staff);
    auto a = std::find(staffs.begin(), staffs.end(), r.anchor_staff);
    if (i == staffs.end() || a == staffs.end()) return {};
    if (direction == Direction::next) { if (++i == staffs.end()) return s; }
    else { if (i == staffs.begin()) return s; --i; }
    r.active_staff = *i;
    r.staves.assign(std::min(a, i), std::max(a, i) + 1);
    // Staff extension must preserve time; refuse if new staff boundaries
    // cannot represent it. Caller can explicitly create a resnapped range.
    auto result = make_range(r);
    if (!result || result->range()->start != r.start || result->range()->end != r.end) return {};
    return result;
}
std::optional<Selection> Index::remap(const Index& old, const Selection& s,
                                       const std::map<Id, Id>& hints) const {
    if (!old.fresh(s) || old.score_.document_id() != score_.document_id() ||
        old.view_.id != view_.id) return {};
    const auto live = [&](Id id) {
        const auto* l = location(id);
        return l && l->shown_in_layout && (!l->layout.is_valid() || l->layout == view_.layout) &&
            (old.view_.layout == view_.layout || visible(l->staff));
    };
    const auto successor = [&](Id id) {
        const auto it = hints.find(id);
        return it != hints.end() && live(it->second) ? it->second : Id{};
    };
    if (!s.range_) {
        if (s.kind() == Kind::single) {
            const Id id = s.ids_.front();
            if (live(id)) return single(id);
            // A layout switch hides this live item; do not replace it.
            if (score_.find(id)) return clear();
            if (const Id next = successor(id); next.is_valid()) return single(next);
            const auto* obj = old.score_.find(id);
            const auto* prev = old.location(id);
            if (obj && prev && (obj->kind() == ObjectKind::event || obj->kind() == ObjectKind::note)) {
                if (obj->kind() == ObjectKind::note && live(prev->event)) return single(prev->event);
                auto map = bars_.find(prev->flow), oldmap = old.bars_.find(prev->flow);
                if (map != bars_.end() && oldmap != old.bars_.end()) {
                    auto a = anchor_at(oldmap->second, prev->start, End::start);
                    auto resolved = a ? std::optional{map->second.instant(*a)} : std::nullopt;
                    // The live event at the same bar/offset/voice is the
                    // only fallback; never widen to another chord's notes.
                    if (resolved && *resolved)
                        for (const auto& p : content_.places())
                            if (p.flow == prev->flow && p.staff == prev->staff &&
                                p.voice_number == prev->voice &&
                                FlowInstant{p.flow_start, p.grace_slot} == **resolved && live(p.event))
                                return single(p.event);
                }
            }
            return clear();
        }
        std::vector<Id> ids;
        std::set<Id> survivors, inserted;
        for (Id id : s.ids_) if (live(id)) survivors.insert(id);
        Id anchor;
        for (Id id : s.ids_) {
            Id next = live(id) ? id : (score_.find(id) ? Id{} : successor(id));
            if (next.is_valid()) {
                if (id == s.anchor_) anchor = next;
                if (id != next && survivors.contains(next)) continue;
                if (inserted.insert(next).second) ids.push_back(next);
            }
        }
        if (ids.empty()) return clear();
        return list(ids, has(ids, anchor) ? anchor : ids.back());
    }
    auto r = *s.range_;
    auto it = bars_.find(r.flow), oi = old.bars_.find(r.flow);
    if (it == bars_.end() || oi == old.bars_.end() || it->second.size() == 0) return clear();
    const auto& map = it->second;
    const auto& prior = oi->second;
    auto first_old = prior.index_of(r.start.bar), last_old = prior.index_of(r.end.bar);
    if (!first_old || !last_old || *first_old > *last_old) return clear();
    bool survives = false;
    for (std::size_t p = *first_old; p <= *last_old; ++p)
        if (map.index_of(prior.bar_at(p))) { survives = true; break; }
    if (!survives) return clear();
    std::erase_if(r.staves, [&](Id id) {
        return !has(view_.staff_order, id) || !participates(id, r.flow) ||
               (old.view_.layout != view_.layout && !visible(id));
    });
    if (r.staves.empty()) return clear();
    if (!has(r.staves, r.anchor_staff)) r.anchor_staff = r.staves.front();
    if (!has(r.staves, r.active_staff)) r.active_staff = r.anchor_staff;
    const auto map_endpoint = [&](Anchor a, End end) -> std::optional<Anchor> {
        const auto prev = prior.index_of(a.bar);
        if (!prev) return {};
        if (const auto n = map.index_of(a.bar)) {
            if (map.duration_of(*n) == prior.duration_of(*prev)) return a;
            // Rebar: use the old absolute flow time, clamped to the new end.
            auto instant = prior.instant(a);
            if (!instant) return {};
            instant->flow_time = std::min(instant->flow_time, map.length());
            return anchor_at(map, *instant, end);
        }
        if (end == End::start) {
            for (std::size_t p = *prev + 1; p < prior.size(); ++p)
                if (map.index_of(prior.bar_at(p))) return Anchor{prior.bar_at(p), {}, 0};
        } else {
            for (std::size_t p = *prev; p > 0;) {
                --p;
                if (auto n = map.index_of(prior.bar_at(p)))
                    return Anchor{prior.bar_at(p), map.duration_of(*n), 0};
            }
        }
        return {};
    };
    const auto a = map_endpoint(r.start, End::start), b = map_endpoint(r.end, End::end);
    if (!a || !b) return clear();
    const auto lo = map.instant(*a), hi = map.instant(*b);
    if (!lo || !hi || *lo >= *hi) return clear();
    r.start = *a; r.end = *b;
    const auto aa = map_endpoint(r.anchor_start, End::start), bb = map_endpoint(r.anchor_end, End::end);
    auto al = aa ? map.instant(*aa) : prior.instant(r.anchor_start);
    auto ah = bb ? map.instant(*bb) : prior.instant(r.anchor_end);
    if (aa && bb && al && ah && std::max(*lo, *al) < std::min(*hi, *ah)) {
        const auto start = anchor_at(map, std::max(*lo, *al), End::start);
        const auto end = anchor_at(map, std::min(*hi, *ah), End::end);
        if (!start || !end) return clear();
        r.anchor_start = *start; r.anchor_end = *end;
    } else {
        auto bounds = boundaries(r, Unit::event);
        if (r.active == End::end) {
            auto next = std::upper_bound(bounds.begin(), bounds.end(), *lo);
            r.anchor_start = *a;
            r.anchor_end = *anchor_at(map, next == bounds.end() ? *hi : std::min(*hi, *next), End::end);
        } else {
            auto prev = std::lower_bound(bounds.begin(), bounds.end(), *hi);
            r.anchor_end = *b;
            r.anchor_start = *anchor_at(map, prev == bounds.begin() ? *lo : std::max(*lo, *std::prev(prev)), End::start);
        }
    }
    auto result = make_range(r);
    return result ? result : std::optional<Selection>(clear());
}
} // namespace jubelle::selection
