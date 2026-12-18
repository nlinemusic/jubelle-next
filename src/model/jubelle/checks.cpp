// jubelle_model (T-M01-06g): invariant checks of the Jubelle-specific records
// (SPEC-001 section 7, "Jubelle-specific"): INV-047 with its refinements
// SPEC-141-INV-01 to INV-06 (INV-07 holds by construction: a group whose
// passages differ in duration is checked by the same rules), INV-049,
// INV-013 for these records' Positions, and the rules R-112 (one style
// override per layout), R-134/R-139, R-141, R-142, R-143, R-145, R-149,
// R-152 and R-153. Called from the registered checker of T-M01-06c
// (src/model/events/checks.cpp) with its bar maps and content index.
#include "jubelle_internal.h"

#include "../organisation/score_internal.h"
#include "../structure/structure_internal.h"

#include <algorithm>
#include <tuple>

namespace jubelle::model::detail {

using core::FlowInstant;
using core::Result;
using core::StaticText;

namespace {

constexpr StaticText INV013 = "SPEC-001-INV-013";
constexpr StaticText INV047 = "SPEC-001-INV-047";
constexpr StaticText INV049 = "SPEC-001-INV-049";
constexpr StaticText L01 = "SPEC-141-INV-01";
constexpr StaticText L02 = "SPEC-141-INV-02";
constexpr StaticText L03 = "SPEC-141-INV-03";
constexpr StaticText L04 = "SPEC-141-INV-04";
constexpr StaticText L05 = "SPEC-141-INV-05";
constexpr StaticText L06 = "SPEC-141-INV-06";
constexpr StaticText R112 = "SPEC-001-R-112";
constexpr StaticText R134 = "SPEC-001-R-134";
constexpr StaticText R139 = "SPEC-001-R-139";
constexpr StaticText R141 = "SPEC-001-R-141";
constexpr StaticText R142 = "SPEC-001-R-142";
constexpr StaticText R143 = "SPEC-001-R-143";
constexpr StaticText R145 = "SPEC-001-R-145";
constexpr StaticText R149 = "SPEC-001-R-149";
constexpr StaticText R152 = "SPEC-001-R-152";
constexpr StaticText R153 = "SPEC-001-R-153";

// A resolved passage: its flow-time range, staff and voices.
struct PassagePlace {
    Id id;
    Id staff;
    std::vector<std::int64_t> voices;
    Rational start;
    Rational end;
};

struct Checker {
    const Score& s;
    const std::map<Id, BarMap>& maps;
    const ContentIndex& index;
    std::vector<Violation>& out;

    void report(StaticText inv, Id at, StaticText what) { out.push_back({inv, at, what}); }

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        if (o == nullptr) {
            return nullptr;
        }
        if constexpr (is_jubelle_kind_data<T>) {
            return jubelle_if<T>(o->data);
        } else {
            return std::get_if<T>(&o->data);
        }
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

    const BarMap* map_of(Id flow) const {
        auto it = maps.find(flow);
        return it == maps.end() ? nullptr : &it->second;
    }

    // A staff range of `flow` [start, end): both Positions valid (end may be
    // an end-of-bar anchor), start before end.
    std::optional<std::pair<Rational, Rational>> range(Id flow, Id staff, const Anchor& start,
                                                       const Anchor& end, Id at, StaticText inv) {
        const BarMap* m = map_of(flow);
        if (m == nullptr) {
            return std::nullopt;
        }
        auto a = check_point_anchor(s, *m, index, flow, staff, start, false, at, out);
        auto b = check_point_anchor(s, *m, index, flow, staff, end, true, at, out);
        if (!a || !b) {
            return std::nullopt;
        }
        if (!(*a < *b)) {
            report(inv, at, "range start not before its end");
            return std::nullopt;
        }
        return std::make_pair(a->flow_time, b->flow_time);
    }

    // --- Linked passages ---------------------------------------------------------------------

    std::optional<PassagePlace> passage(Id flow, Id pid) {
        const auto* p = data_of<LinkPassageData>(pid);
        if (p == nullptr) {
            return std::nullopt;
        }
        if (!staff_in_flow(p->staff, flow)) {
            report(L01, pid, "passage not on a staff of a player taking part in the flow");
        }
        // SPEC-141-R-09 normal form: start never at the end of its bar, end
        // never at the start of a bar (an end-of-bar anchor instead).
        if (p->end.offset.sign() == 0) {
            report(L02, pid, "passage end at a bar start instead of an end-of-bar anchor");
        }
        auto r = range(flow, p->staff, p->start, p->end, pid, L02);
        if (!r) {
            return std::nullopt;
        }
        return PassagePlace{pid, p->staff, p->voices, r->first, r->second};
    }

    // The place of an element for own marks (SPEC-141-INV-05): the staff,
    // voice (0 = any) and flow time of its host event or start position.
    struct ElementPlace {
        Id staff;
        std::int64_t voice = 0;
        Rational time;
    };
    std::optional<ElementPlace> event_place(Id event) const {
        const EventPlace* ep = index.find(event);
        if (ep == nullptr) {
            return std::nullopt;
        }
        return ElementPlace{ep->staff, ep->voice_number, ep->flow_start};
    }
    std::optional<ElementPlace> element_place(Id element) const {
        const Object* o = s.find(element);
        if (o == nullptr) {
            return std::nullopt;
        }
        switch (o->kind()) {
        case ObjectKind::event:
            return event_place(element);
        case ObjectKind::note:
            return event_place(index.event_of_note(element));
        case ObjectKind::attachment: {
            const auto& a = std::get<AttachmentData>(o->data);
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
            if (const auto* tl = std::get_if<StaffTimelineData>(&host->data)) {
                const BarMap* m = map_of(host->parent);
                auto t = m ? m->flow_time(a.position) : core::Result<Rational>(Rational());
                if (m == nullptr || !t) {
                    return std::nullopt;
                }
                return ElementPlace{tl->staff, a.voice.value_or(0), *t};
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
            const BarMap* m = map_of(o->parent);
            auto t = m ? m->flow_time(sp.ends.start.position) : core::Result<Rational>(Rational());
            if (m == nullptr || !t) {
                return std::nullopt;
            }
            return ElementPlace{sp.staff, sp.voice.value_or(0), *t};
        }
        default:
            return std::nullopt;
        }
    }

    static bool contains(const PassagePlace& p, Id staff, std::int64_t voice, Rational t) {
        return p.staff == staff && !(t < p.start) && t < p.end &&
               (voice == 0 ||
                std::find(p.voices.begin(), p.voices.end(), voice) != p.voices.end());
    }

    void group(Id flow, Id gid, const LinkGroupData& g,
               std::vector<std::tuple<Id, std::int64_t, Rational, Rational, Id>>& spans) {
        if (g.leader.size() != 1 || g.followers.empty()) {
            report(INV047, gid, "group without exactly one leader and at least one follower");
            report(L01, gid, "group without exactly one leader and at least one follower");
        }
        std::optional<PassagePlace> leader;
        if (!g.leader.empty()) {
            leader = passage(flow, g.leader.front());
        }
        auto add_spans = [&](const PassagePlace& p) {
            for (std::int64_t v : p.voices) {
                spans.emplace_back(p.staff, v, p.start, p.end, p.id);
            }
        };
        if (leader) {
            add_spans(*leader);
        }
        for (Id fid : g.followers) {
            const auto* f = data_of<LinkFollowerData>(fid);
            if (f == nullptr) {
                continue;
            }
            if (f->passage.size() != 1) {
                report(INV047, fid, "follower without exactly one passage");
                continue;
            }
            auto fp = passage(flow, f->passage.front());
            if (!fp) {
                continue;
            }
            add_spans(*fp);
            follower(fid, *f, leader, *fp);
        }
    }

    void follower(Id fid, const LinkFollowerData& f, const std::optional<PassagePlace>& leader,
                  const PassagePlace& fp) {
        // SPEC-141-INV-06: percussion and rhythm-slash followers keep their
        // own pitches.
        if (f.pitch.kind != PitchRelationKind::independent) {
            if (const auto* st = data_of<StaffData>(fp.staff);
                st != nullptr && st->type.kind != StaffKind::standard &&
                st->type.kind != StaffKind::tablature) {
                report(L06, fid, "pitch relation on a percussion or slash staff");
            }
        }
        if (!leader) {
            return;
        }
        if (leader->voices.size() != fp.voices.size()) {
            report(L02, fid, "follower voice list differs in length from the leader's");
            return;
        }
        // SPEC-141-INV-04: correspondence.
        std::set<Id> keys;
        std::set<Id> values;
        for (const CorrespondenceEntry& e : f.correspondence) {
            const EventPlace* lp = index.find(e.leader);
            const auto lv = lp ? std::find(leader->voices.begin(), leader->voices.end(),
                                           lp->voice_number)
                               : leader->voices.end();
            if (lp == nullptr || lv == leader->voices.end() ||
                !contains(*leader, lp->staff, lp->voice_number, lp->flow_start)) {
                report(L04, fid, "correspondence key not a leader event in the leader passage");
                report(INV047, fid, "correspondence key outside the leader passage");
                continue;
            }
            keys.insert(e.leader);
            const std::int64_t voice =
                fp.voices[static_cast<std::size_t>(lv - leader->voices.begin())];
            for (Id fe : e.followers) {
                const EventPlace* p = index.find(fe);
                if (p == nullptr || p->voice_number != voice ||
                    !contains(fp, p->staff, voice, p->flow_start)) {
                    report(L04, fid, "correspondence value not a follower event in its voice");
                    report(INV047, fid, "correspondence value outside the follower passage");
                } else if (!values.insert(fe).second) {
                    report(L04, fid, "follower event in two correspondence entries");
                }
            }
        }
        // Grace events only if their principal events are paired.
        for (const CorrespondenceEntry& e : f.correspondence) {
            const EventPlace* lp = index.find(e.leader);
            if (lp != nullptr && lp->grace_slot < 0 && keys.count(lp->principal) == 0) {
                report(L04, fid, "grace key whose principal event is not paired");
            }
            for (Id fe : e.followers) {
                const EventPlace* p = index.find(fe);
                if (p != nullptr && p->grace_slot < 0 && values.count(p->principal) == 0) {
                    report(L04, fid, "grace value whose principal event is not paired");
                }
            }
        }
        // SPEC-141-INV-05: own marks and guessed notes.
        for (const OwnMark& m : f.own_marks) {
            auto place = element_place(m.element);
            if (!place || !contains(fp, place->staff, place->voice, place->time)) {
                report(L05, fid, "own mark outside the follower passage");
                report(INV047, fid, "own mark outside the follower passage");
            }
        }
        for (Id n : f.guessed_notes) {
            const auto* nd = data_of<NoteData>(n);
            auto place = element_place(n);
            if (nd == nullptr || nd->kind != PitchKind::pitched || !place ||
                !contains(fp, place->staff, place->voice, place->time)) {
                report(L05, fid, "guessed note not a pitched note in the follower passage");
                continue;
            }
            auto it = std::find_if(f.own_marks.begin(), f.own_marks.end(),
                                   [&](const OwnMark& m) { return m.element == n; });
            if (it != f.own_marks.end() && it->categories.has(SyncCategory::pitch)) {
                report(L05, fid, "note both guessed and own for pitch");
            }
        }
    }

    void flows() {
        for (Id flow : s.children(Id(), Slot::score_flows)) {
            const auto* fd = data_of<FlowData>(flow);
            if (fd == nullptr) {
                continue;
            }
            std::vector<std::tuple<Id, std::int64_t, Rational, Rational, Id>> spans;
            for (Id gid : fd->link_groups) {
                if (const auto* g = data_of<LinkGroupData>(gid)) {
                    group(flow, gid, *g, spans);
                }
            }
            // SPEC-141-INV-03: one element, one passage.
            std::sort(spans.begin(), spans.end());
            for (std::size_t i = 1; i < spans.size(); ++i) {
                const auto& a = spans[i - 1];
                const auto& b = spans[i];
                if (std::get<0>(a) == std::get<0>(b) && std::get<1>(a) == std::get<1>(b) &&
                    std::get<2>(b) < std::get<3>(a)) {
                    report(L03, std::get<4>(b), "passages overlap in one staff and voice");
                }
            }
            const BarMap* m = map_of(flow);
            for (Id id : fd->timeline_markers) {
                const auto* d = data_of<TimelineMarkerData>(id);
                if (d != nullptr && m != nullptr) {
                    check_point_anchor(s, *m, index, flow, Id(), d->position, true, id, out);
                }
            }
            for (Id id : fd->generation_records) {
                const auto* d = data_of<GenerationRecordData>(id);
                if (d == nullptr) {
                    continue;
                }
                auto staff_range = [&](const GenerationRange& r) {
                    if (r.staff.is_valid() && !staff_in_flow(r.staff, flow)) {
                        report(R149, id, "generation range on a staff outside the flow");
                    }
                    range(flow, r.staff, r.start, r.end, id, R149);
                };
                staff_range(d->melody);
                for (const GenerationRange& t : d->targets) {
                    staff_range(t);
                }
            }
        }
    }

    // --- Score-level records -----------------------------------------------------------------

    void dismissals() {
        for (Id id : s.children(Id(), Slot::score_dismissals)) {
            const auto* d = data_of<DismissalData>(id);
            if (d == nullptr || !d->position) {
                continue;
            }
            const Object* bar = s.find(d->position->bar);
            const BarMap* m = bar ? map_of(bar->parent) : nullptr;
            if (m == nullptr) {
                report(INV013, id, "dismissal position not on a bar of a flow");
                report(R142, id, "dismissal position not on a bar of a flow");
                continue;
            }
            check_point_anchor(s, *m, index, bar->parent, Id(), *d->position, true, id, out);
        }
    }

    void styles() {
        if (s.children(Id(), Slot::score_style).size() > 1) {
            report(R143, Id(), "more than one score style");
        }
        for (Id lid : s.children(Id(), Slot::score_layouts)) {
            if (s.children(lid, Slot::layout_style).size() > 1) {
                report(R112, lid, "more than one style override in a layout");
            }
        }
        auto check = [&](Id id) {
            const auto* st = data_of<StyleData>(id);
            if (st == nullptr) {
                return;
            }
            if (const StyleValue* v = find_setting(st->settings, chord_convention_setting)) {
                const auto* r = std::get_if<LibraryRef>(v);
                const Object* t = r ? s.find(r->target) : nullptr;
                if (t == nullptr || t->kind() != ObjectKind::chord_convention) {
                    report(R143, id, "chord-symbol convention setting not a convention");
                }
            }
            if (const StyleValue* v = find_setting(st->settings, music_font_setting)) {
                if (!std::holds_alternative<FontReference>(*v)) {
                    report(R143, id, "music font setting not a font reference");
                }
            }
        };
        for (Id id : s.children(Id(), Slot::score_style)) {
            check(id);
        }
        for (Id lid : s.children(Id(), Slot::score_layouts)) {
            for (Id id : s.children(lid, Slot::layout_style)) {
                check(id);
            }
        }
    }

    void rules() {
        for (Id id : s.children(Id(), Slot::score_engraving_rules)) {
            const auto* r = data_of<EngravingRuleData>(id);
            if (r == nullptr) {
                continue;
            }
            if (r->scope.kind == RuleScopeKind::player_group && !r->scope.group.is_valid()) {
                report(R145, id, "player-group rule without its group");
            }
            if (r->scope.kind == RuleScopeKind::instrument && !r->scope.instrument.is_valid()) {
                report(R145, id, "instrument rule without its instrument");
            }
        }
    }

    // One record per instrument; the instrument has the kit the setup
    // needs.
    void playback() {
        std::set<Id> setups;
        for (Id id : s.children(Id(), Slot::score_playback_setups)) {
            const auto* d = data_of<PlaybackSetupData>(id);
            if (d != nullptr && !setups.insert(d->instrument).second) {
                report(R152, id, "two playback setups for one instrument");
            }
        }
        std::set<Id> stems;
        for (Id id : s.children(Id(), Slot::score_stem_exports)) {
            const auto* d = data_of<StemExportData>(id);
            if (d == nullptr) {
                continue;
            }
            if (!stems.insert(d->instrument).second) {
                report(R153, id, "two stem-export setups for one instrument");
            }
            const auto* inst = data_of<InstrumentData>(d->instrument);
            if (inst == nullptr) {
                continue; // INV-003
            }
            if (!inst->drum_kit.is_valid()) {
                report(R153, id, "stem-export setup of an instrument without a drum kit");
            }
            std::set<Id> seen;
            for (const StemGroup& g : d->groups) {
                for (Id c : g.components) {
                    const Object* co = s.find(c);
                    if (co != nullptr && co->parent != inst->drum_kit) {
                        report(INV049, id, "component not of the instrument's kit");
                    }
                    if (!seen.insert(c).second) {
                        report(INV049, id, "component in more than one group");
                    }
                }
            }
        }
        bool score_level = false;
        std::set<Id> levels;
        for (Id id : s.children(Id(), Slot::score_articulation_playback)) {
            const auto* d = data_of<ArticulationPlaybackData>(id);
            if (d == nullptr) {
                continue;
            }
            if (!d->instrument.is_valid()) {
                if (score_level) {
                    report(R134, id, "two score-level articulation playback records");
                }
                score_level = true;
            } else if (!levels.insert(d->instrument).second) {
                report(R134, id, "two articulation playback records for one instrument");
            }
            if (d->instrument.is_valid() && !d->dynamic_levels.empty()) {
                report(R139, id, "dynamic level table outside the score level");
            }
        }
    }

    void markers() {
        for (Id flow : s.children(Id(), Slot::score_flows)) {
            const auto* fd = data_of<FlowData>(flow);
            if (fd == nullptr) {
                continue;
            }
            for (Id id : fd->timeline_markers) {
                if (data_of<TimelineMarkerData>(id) != nullptr && map_of(flow) == nullptr) {
                    report(R141, id, "timeline marker in a flow without a bar map");
                }
            }
        }
    }
};

bool has_jubelle(const Score& s) {
    for (Slot slot : {Slot::score_dismissals, Slot::score_style, Slot::score_engraving_rules,
                      Slot::score_applied_styles, Slot::score_playback_setups,
                      Slot::score_stem_exports, Slot::score_articulation_playback}) {
        if (!s.children(Id(), slot).empty()) {
            return true;
        }
    }
    for (Id flow : s.children(Id(), Slot::score_flows)) {
        for (Slot slot : {Slot::flow_link_groups, Slot::flow_timeline_markers,
                          Slot::flow_generation_records}) {
            if (!s.children(flow, slot).empty()) {
                return true;
            }
        }
    }
    for (Id lid : s.children(Id(), Slot::score_layouts)) {
        if (!s.children(lid, Slot::layout_style).empty()) {
            return true;
        }
    }
    return false;
}

} // namespace

Result<void> check_jubelle(const Score& s, const std::map<Id, BarMap>& maps,
                           const ContentIndex& index, std::vector<Violation>& out) {
    if (!has_jubelle(s)) {
        return {};
    }
    Checker c{s, maps, index, out};
    c.flows();
    c.markers();
    c.dismissals();
    c.styles();
    c.rules();
    c.playback();
    return {};
}

} // namespace jubelle::model::detail
