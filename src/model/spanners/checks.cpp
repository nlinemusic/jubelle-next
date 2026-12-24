// jubelle_model (T-M01-06d): invariant checks of spanners (SPEC-001 section
// 7): INV-030 (order and flow of the ends), INV-031 (scope and bar
// alignment), INV-013 (time anchors, pedal change points), INV-009 (their
// rationals), R-087 (trill lines), R-088 (ossia cells) and R-089 (cue
// sources); and the entry point check_markings, which also runs the
// attachment checks. Called from the registered checker of the full
// validator (src/model/events/checks.cpp) with its bar maps and content
// index.
#include "markings_internal.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/spanners.h"

#include <algorithm>
#include <numeric>

namespace jubelle::model::detail {

using core::FlowInstant;
using core::Result;
using core::StaticText;

namespace {

constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV013 = "SPEC-001-INV-013";
constexpr StaticText INV030 = "SPEC-001-INV-030";
constexpr StaticText INV031 = "SPEC-001-INV-031";
constexpr StaticText R087 = "SPEC-001-R-087";
constexpr StaticText R088 = "SPEC-001-R-088";
constexpr StaticText R089 = "SPEC-001-R-089";

struct SpannerChecker {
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

    static bool normalised(const Rational& r) {
        return r.den() > 0 && std::gcd(r.num(), r.den()) == 1;
    }

    void rationals(Id id, const SpannerData& d) {
        bool ok = normalised(d.ends.start.position.offset) && normalised(d.ends.end.position.offset);
        for (const PlaybackParam& p : d.playback) {
            ok = ok && normalised(p.value);
        }
        if (const auto* pedal = std::get_if<Pedal>(&d.content)) {
            for (const Anchor& a : pedal->changes) {
                ok = ok && normalised(a.offset);
            }
        } else if (const auto* g = std::get_if<Glissando>(&d.content)) {
            ok = ok && (!g->start || normalised(g->start->value));
        }
        if (!ok) {
            report(INV009, id, "rational not normalised");
        }
    }

    // The most grace positions at time t on the staff (or, for system
    // anchors, on any staff of the flow).
    std::int32_t graces(Id flow, Id staff, Rational t) const {
        if (staff.is_valid()) {
            return index.grace_positions(flow, staff, t);
        }
        std::int32_t n = 0;
        if (const auto* fd = data_of<FlowData>(flow)) {
            for (Id tl : fd->staff_timelines) {
                if (const auto* td = data_of<StaffTimelineData>(tl)) {
                    n = std::max(n, index.grace_positions(flow, td->staff, t));
                }
            }
        }
        return n;
    }

    // INV-013 for a time anchor; end_of_bar: an end-of-bar anchor is
    // permitted (spanner ends, SPEC-001-R-038).
    std::optional<FlowInstant> anchor(const BarMap& m, Id flow, Id staff, const Anchor& a,
                                      bool end_of_bar, Id at) {
        const auto i = m.index_of(a.bar);
        if (!i) {
            report(INV013, at, "anchor's bar is not a bar of the spanner's flow");
            return std::nullopt;
        }
        const Rational duration = m.duration_of(*i);
        if (a.offset.sign() < 0 || a.offset > duration || (!end_of_bar && a.offset == duration) ||
            a.grace_slot > 0) {
            report(INV013, at, "anchor's offset or grace slot outside the bar");
            return std::nullopt;
        }
        auto instant = m.instant(a);
        if (!instant) {
            report(INV013, at, "anchor not convertible to flow time");
            return std::nullopt;
        }
        if (a.grace_slot < 0 && -a.grace_slot > graces(flow, staff, instant->flow_time)) {
            report(INV013, at, "grace slot without a grace position");
            return std::nullopt;
        }
        return *instant;
    }

    bool at_bar_start(const Anchor& a) const { return a.offset.is_zero() && a.grace_slot == 0; }

    void time_spanner(Id flow, const BarMap& m, Id id, const SpannerData& d,
                      const SpannerRules& rules) {
        const auto start = anchor(m, flow, d.staff, d.ends.start.position, false, id);
        const auto end = anchor(m, flow, d.staff, d.ends.end.position, true, id);
        if (!start || !end) {
            return;
        }
        if (!(*start < *end)) {
            report(INV030, id, "time range without start < end");
        }
        if (rules.bar_aligned) {
            const Anchor& e = d.ends.end.position;
            const auto ei = m.index_of(e.bar);
            const bool end_ok = e.grace_slot == 0 && (e.offset.is_zero() ||
                                                      (ei && e.offset == m.duration_of(*ei)));
            if (!at_bar_start(d.ends.start.position) || !end_ok) {
                report(INV031, id, "bar-aligned spanner not at bar boundaries");
            }
        }
        if (const auto* pedal = std::get_if<Pedal>(&d.content)) {
            std::optional<FlowInstant> previous = start;
            for (const Anchor& c : pedal->changes) {
                const auto at = anchor(m, flow, d.staff, c, false, id);
                if (!at) {
                    continue;
                }
                // [confirm] SPEC-001-R-085: change points lie strictly inside
                // the span, strictly ordered.
                if (!(*previous < *at) || !(*at < *end)) {
                    report(INV030, id, "pedal change point not strictly inside the span, in order");
                }
                previous = at;
            }
        }
        if (const auto* trill = std::get_if<TrillLine>(&d.content); trill && !trill->own_symbol) {
            trill_start(flow, id, d);
        }
        if (std::holds_alternative<Ossia>(d.content)) {
            ossia(m, id, d, *start, *end);
        }
        if (const auto* cue = std::get_if<Cue>(&d.content)) {
            cue_source(id, d, *cue);
        }
    }

    // R-087: a trill line without its own symbol starts at an event (of its
    // staff and voice) carrying a trill ornament.
    void trill_start(Id flow, Id id, const SpannerData& d) {
        const Anchor& a = d.ends.start.position;
        for (const EventPlace& p : index.places()) {
            if (p.flow != flow || p.staff != d.staff || !d.voice || p.voice_number != *d.voice ||
                p.bar != a.bar || p.offset != a.offset || p.grace_slot != a.grace_slot) {
                continue;
            }
            for (Id att : s.children(p.event, Slot::event_attachments)) {
                const auto* ad = data_of<AttachmentData>(att);
                const auto* orn = ad ? std::get_if<Ornament>(&ad->content) : nullptr;
                if (orn != nullptr && orn->kind == OrnamentKind::trill) {
                    return;
                }
            }
        }
        report(R087, id, "trill line not starting at an event with a trill ornament");
    }

    // R-088: an ossia's cells are cells of bars it covers, one per bar.
    void ossia(const BarMap& m, Id id, const SpannerData& d, FlowInstant start, FlowInstant end) {
        std::set<Id> bars;
        for (Id c : d.cells) {
            const auto* cd = data_of<CellData>(c);
            if (cd == nullptr) {
                continue; // INV-002
            }
            const auto i = m.index_of(cd->bar);
            bool ok = i.has_value() && bars.insert(cd->bar).second;
            if (ok) {
                auto bar_end = m.start_of(*i).add(m.duration_of(*i));
                ok = m.start_of(*i) >= start.flow_time && bar_end && *bar_end <= end.flow_time;
            }
            if (!ok) {
                report(R088, c, "ossia cell not of a covered bar, or two cells for one bar");
            }
        }
        (void)id;
    }

    // R-089: the source staff belongs to the source instrument, which
    // belongs to the source player; the cue is not on its own source staff
    // [confirm].
    void cue_source(Id id, const SpannerData& d, const Cue& cue) {
        const Object* staff = s.find(cue.staff);
        const Object* inst = s.find(cue.instrument);
        if (staff == nullptr || inst == nullptr || staff->parent != cue.instrument ||
            inst->parent != cue.player || cue.staff == d.staff) {
            report(R089, id, "cue source staff, instrument and player do not belong together");
        }
    }

    void element_spanner(Id flow, Id id, const SpannerData& d, const SpannerRules& rules) {
        auto place = [&](Id element) -> const EventPlace* {
            const Id event = d.ends.kind == AnchorKind::note ? index.event_of_note(element) : element;
            return index.find(event);
        };
        const EventPlace* a = place(d.ends.start.element);
        const EventPlace* b = place(d.ends.end.element);
        if (a == nullptr || b == nullptr) {
            report(INV030, id, "anchored note or event is not placed in the flow's content");
            return;
        }
        if (a->flow != flow || b->flow != flow) {
            report(INV030, id, "anchored notes or events not in the spanner's flow");
            return;
        }
        const FlowInstant ia{a->flow_start, a->grace_slot};
        const FlowInstant ib{b->flow_start, b->grace_slot};
        if (rules.strict ? !(ia < ib) : (ib < ia)) {
            report(INV030, id, "spanner start does not precede its end");
        }
        if (rules.pitched) {
            const auto* na = data_of<NoteData>(d.ends.start.element);
            const auto* nb = data_of<NoteData>(d.ends.end.element);
            if (na == nullptr || nb == nullptr || na->kind != PitchKind::pitched ||
                nb->kind != PitchKind::pitched) {
                report(INV030, id, "hammer-on or pull-off between notes that are not pitched");
            }
        }
        bool scope_ok = true;
        switch (d.scope) {
        case SpannerScope::voice:
            scope_ok = a->staff == b->staff && a->voice_number == b->voice_number;
            break;
        case SpannerScope::staff:
            scope_ok = a->staff == b->staff;
            break;
        case SpannerScope::instrument: {
            const Object* sa = s.find(a->staff);
            const Object* sb = s.find(b->staff);
            scope_ok = sa != nullptr && sb != nullptr && sa->parent == sb->parent;
            // [confirm] SPEC-001-R-085: a cross-staff tremolo joins two
            // different staves (on one staff it is SPEC-001-R-062's
            // container).
            if (std::holds_alternative<CrossStaffTremolo>(d.content)) {
                scope_ok = scope_ok && a->staff != b->staff;
            }
            break;
        }
        default:
            break;
        }
        if (!scope_ok) {
            report(INV031, id, "spanner ends outside its scope");
        }
    }

    void run(std::span<const Id> flows) {
        for (Id flow : flows) {
            const auto* fd = data_of<FlowData>(flow);
            auto mit = maps.find(flow);
            if (fd == nullptr || mit == maps.end()) {
                continue;
            }
            for (Id id : fd->spanners) {
                one(flow, mit->second, id);
            }
        }
    }

    // Every check of one spanner of `flow` (T-M02-04: the body of run,
    // shared with the scoped checks of the incremental validator).
    void one(Id flow, const BarMap& m, Id id) {
        const auto* d = data_of<SpannerData>(id);
        if (d == nullptr) {
            return; // INV-002
        }
        rationals(id, *d);
        const SpannerRules rules = spanner_rules(kind_of(d->content));
        if (d->ends.kind == AnchorKind::time) {
            time_spanner(flow, m, id, *d, rules);
        } else {
            element_spanner(flow, id, *d, rules);
        }
    }
};

} // namespace

Result<void> check_spanners_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                  const ContentIndex& index, std::span<const Id> spanners,
                                  std::vector<Violation>& out) {
    return guarded<Result<void>>("check_spanners_scope", [&]() -> Result<void> {
        SpannerChecker c{s, maps, index, out};
        for (Id id : spanners) {
            const Object* o = s.find(id);
            if (o == nullptr || o->slot != Slot::flow_spanners) {
                continue;
            }
            auto mit = maps.find(o->parent);
            const auto* fd = c.data_of<FlowData>(o->parent);
            if (fd == nullptr || mit == maps.end()) {
                continue;
            }
            c.one(o->parent, mit->second, id);
        }
        return {};
    });
}

Result<void> check_markings(const Score& s, const std::map<Id, BarMap>& maps,
                            const ContentIndex& index, std::vector<Violation>& out) {
    JM_TRY(check_attachments(s, maps, index, out));
    return guarded<Result<void>>("check_spanners", [&]() -> Result<void> {
        std::vector<Id> flows;
        s.for_each_object([&](const Object& o) {
            if (o.kind() == ObjectKind::flow) {
                flows.push_back(o.id);
            }
        });
        std::sort(flows.begin(), flows.end());
        SpannerChecker c{s, maps, index, out};
        c.run(flows);
        return {};
    });
}

} // namespace jubelle::model::detail
