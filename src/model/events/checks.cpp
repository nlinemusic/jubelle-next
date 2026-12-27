// jubelle_model (T-M01-06c): invariant checks of the time and content
// objects (SPEC-001 section 7), registered with the full validator
// (registry.cpp, jubelle/model/validate.h).
#include "checks_internal.h"

#include "../organisation/errors.h"
#include "../organisation/score_internal.h"
#include "../spanners/markings_internal.h"
#include "../structure/structure_internal.h"
#include "../layouts/layouts_internal.h"
#include "../jubelle/jubelle_internal.h"
#include "../organisation/incremental_internal.h"
#include "jubelle/model/events.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>
#include <tuple>

namespace jubelle::model::detail {

using core::Result;
using core::StaticText;

namespace {

constexpr StaticText R012 = "SPEC-001-R-012";
constexpr StaticText R018 = "SPEC-001-R-018";
constexpr StaticText R045 = "SPEC-001-R-045";
constexpr StaticText INV006 = "SPEC-001-INV-006";
constexpr StaticText INV007 = "SPEC-001-INV-007";
constexpr StaticText INV008 = "SPEC-001-INV-008";
constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV010 = "SPEC-001-INV-010";
constexpr StaticText INV011 = "SPEC-001-INV-011";
constexpr StaticText INV012 = "SPEC-001-INV-012";
constexpr StaticText INV013 = "SPEC-001-INV-013";
constexpr StaticText INV014 = "SPEC-001-INV-014";
constexpr StaticText INV015 = "SPEC-001-INV-015";
constexpr StaticText INV016 = "SPEC-001-INV-016";
constexpr StaticText INV017 = "SPEC-001-INV-017";
constexpr StaticText INV018 = "SPEC-001-INV-018";
constexpr StaticText INV019 = "SPEC-001-INV-019";
constexpr StaticText INV020 = "SPEC-001-INV-020";
constexpr StaticText INV021 = "SPEC-001-INV-021";
constexpr StaticText INV022 = "SPEC-001-INV-022";
constexpr StaticText INV023 = "SPEC-001-INV-023";
constexpr StaticText INV024 = "SPEC-001-INV-024";
constexpr StaticText INV025 = "SPEC-001-INV-025";
constexpr StaticText INV026 = "SPEC-001-INV-026";
constexpr StaticText INV027 = "SPEC-001-INV-027";
constexpr StaticText INV028 = "SPEC-001-INV-028";

constexpr StaticText labels[] = {R012,   R045,   INV009, INV010, INV011, INV012, INV013,
                                 INV006, R018,   INV007, INV008, INV014, INV015, INV016,
                                 INV017, INV018, INV019, INV020, INV021, INV022, INV023,
                                 INV024, INV025, INV026, INV027, INV028,
                                 // T-M01-06d: attachments and spanners (the checks
                                 // of src/model/spanners/checks.cpp, run below).
                                 "SPEC-001-INV-029", "SPEC-001-INV-030", "SPEC-001-INV-031",
                                 "SPEC-001-INV-032", "SPEC-001-INV-033", "SPEC-001-INV-034",
                                 "SPEC-001-R-081", "SPEC-001-R-087", "SPEC-001-R-088",
                                 "SPEC-001-R-089",
                                 // T-M01-06e: structure, tempo, swing and keys (the
                                 // checks of src/model/structure, tempo and keys,
                                 // run below; INV-009 and INV-013 are listed above).
                                 "SPEC-001-INV-035", "SPEC-001-INV-036", "SPEC-001-INV-037",
                                 "SPEC-001-INV-039", "SPEC-001-INV-040", "SPEC-001-INV-041",
                                 "SPEC-001-INV-048", "SPEC-001-INV-051", "SPEC-001-R-006",
                                 "SPEC-001-R-073", "SPEC-001-R-078", "SPEC-001-R-097",
                                 "SPEC-001-R-101", "SPEC-001-R-104", "SPEC-001-R-105",
                                 "SPEC-001-R-109", "SPEC-001-R-110", "SPEC-001-R-111",
                                 "SPEC-001-R-215",
                                 // T-M01-06f: layouts and condensing data (the
                                 // checks of src/model/layouts, run below).
                                 "SPEC-001-INV-042", "SPEC-001-INV-043", "SPEC-001-INV-044",
                                 "SPEC-001-INV-045", "SPEC-001-INV-052", "SPEC-001-R-112",
                                 "SPEC-001-R-117", "SPEC-001-R-118", "SPEC-001-R-120",
                                 "SPEC-001-R-121", "SPEC-001-R-123", "SPEC-001-R-126",
                                 "SPEC-001-R-128",
                                 // T-M01-06g: the Jubelle-specific records (the
                                 // checks of src/model/jubelle, run below).
                                 "SPEC-001-INV-047", "SPEC-001-INV-049", "SPEC-141-INV-01",
                                 "SPEC-141-INV-02", "SPEC-141-INV-03", "SPEC-141-INV-04",
                                 "SPEC-141-INV-05", "SPEC-141-INV-06", "SPEC-001-R-134",
                                 "SPEC-001-R-139", "SPEC-001-R-141", "SPEC-001-R-142",
                                 "SPEC-001-R-143", "SPEC-001-R-145", "SPEC-001-R-149",
                                 "SPEC-001-R-152", "SPEC-001-R-153"};

struct Checker {
    const Score& s;
    std::vector<Violation>& out;
    // T-M02-04: the bar maps and the content index are passed in, so that
    // the scoped checks of the incremental validator (check_content_scope)
    // run the same code with the bar maps of the touched flows and a
    // partial index.
    const std::map<Id, BarMap>& maps; // flow -> bar map (flows whose map builds)
    const ContentIndex& index;

    void report(StaticText inv, Id at, StaticText what) { out.push_back({inv, at, what}); }

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }

    // The flow owning an object (walking up the owners), or none.
    Id flow_of(Id id) const {
        for (const Object* o = s.find(id); o != nullptr; o = s.find(o->parent)) {
            if (o->kind() == ObjectKind::flow) {
                return o->id;
            }
            if (!o->parent.is_valid()) {
                break;
            }
        }
        return Id();
    }

    std::vector<Id> sorted_flows() const {
        std::vector<Id> flows;
        s.for_each_object([&](const Object& o) {
            if (o.kind() == ObjectKind::flow) {
                flows.push_back(o.id);
            }
        });
        std::sort(flows.begin(), flows.end());
        return flows;
    }

    // --- Time -------------------------------------------------------------------------

    void rational(const Rational& r, Id at) {
        if (r.den() <= 0 || std::gcd(r.num(), r.den()) != 1) {
            report(INV009, at, "rational not normalised");
        }
    }

    void inv009() {
        s.for_each_object([&](const Object& o) { rationals_of(o); });
    }

    // INV-009 for one object (T-M02-04: the body of inv009, shared with the
    // scoped checks).
    void rationals_of(const Object& o) {
        {
            std::visit(
                [&](const auto& d) {
                    using T = std::remove_cvref_t<decltype(d)>;
                    if constexpr (std::is_same_v<T, BarData>) {
                        rational(d.actual_duration, o.id);
                        if (d.section_pause) {
                            rational(*d.section_pause, o.id);
                        }
                    } else if constexpr (std::is_same_v<T, MeterChangeData> ||
                                         std::is_same_v<T, LocalMeterChangeData>) {
                        rational(d.position.offset, o.id);
                        for (const Rational& b : d.meter.beats) {
                            rational(b, o.id);
                        }
                    } else if constexpr (std::is_same_v<T, ClefChangeData>) {
                        rational(d.position.offset, o.id);
                    } else if constexpr (std::is_same_v<T, EventData>) {
                        if (d.explicit_duration) {
                            rational(*d.explicit_duration, o.id);
                        }
                    } else if constexpr (std::is_same_v<T, GraceGroupData>) {
                        if (d.playback_duration) {
                            rational(d.playback_duration->value, o.id);
                        }
                    } else if constexpr (std::is_same_v<T, NoteData>) {
                        rational(d.pitch.alteration(), o.id);
                        if (d.written_override) {
                            rational(d.written_override->alteration(), o.id);
                        }
                        if (d.tuning_cents) {
                            rational(*d.tuning_cents, o.id);
                        }
                    }
                },
                o.data);
        }
    }

    void flow_time_checks(Id flow) {
        const auto& fd = *data_of<FlowData>(flow);
        if (fd.bars.empty()) {
            report(R012, flow, "flow without a bar");
        }
        auto it = maps.find(flow);
        if (it == maps.end()) {
            return;
        }
        const BarMap& m = it->second;
        // INV-011: a global meter at the first bar. (The global key of the
        // invariant is section 5.12's, a later task.)
        if (m.size() > 0) {
            bool first = false;
            for (Id c : fd.meter_changes) {
                const auto* cd = data_of<MeterChangeData>(c);
                if (cd != nullptr && cd->position.bar == m.bar_at(0)) {
                    first = true;
                }
            }
            if (!first) {
                report(INV011, flow, "first bar without a global meter");
            }
        }
        // INV-010.
        for (std::size_t i = 0; i < m.size(); ++i) {
            const auto* bd = data_of<BarData>(m.bar_at(i));
            if (bd->actual_duration.sign() <= 0) {
                report(INV010, m.bar_at(i), "bar duration not positive");
                continue;
            }
            const Meter* meter = m.meter_at(i);
            if (meter == nullptr || meter->open || bd->irregular) {
                continue;
            }
            auto nominal = meter_bar_duration(*meter);
            if (!nominal || *nominal != bd->actual_duration) {
                report(INV010, m.bar_at(i), "regular bar differs from its meter's duration");
            }
        }
        // INV-012 (global) and INV-013 (meter positions).
        std::set<std::size_t> seen;
        for (Id c : fd.meter_changes) {
            const auto* cd = data_of<MeterChangeData>(c);
            if (cd == nullptr) {
                continue;
            }
            if (!position_ok(m, cd->position, c)) {
                continue;
            }
            if (!cd->position.offset.is_zero() || cd->position.grace_slot != 0) {
                report(INV012, c, "global meter change not at a bar start");
            }
            if (!seen.insert(*m.index_of(cd->position.bar)).second) {
                report(INV012, c, "two global meter changes at one bar");
            }
        }
        // Instrument changes: positions (INV-013).
        for (Id c : fd.instrument_changes) {
            const auto* cd = data_of<InstrumentChangeData>(c);
            if (cd == nullptr || !position_ok(m, cd->position, c)) {
                continue;
            }
            if (cd->position.grace_slot < 0) {
                bool found = false;
                for (Id staff : staves_of_player(cd->player)) {
                    found = found || grace_ok(m, flow, staff, cd->position);
                }
                if (!found) {
                    report(INV013, c, "grace slot without a grace position");
                }
            }
        }
        // Timelines: local meters and clef changes.
        for (Id tl : fd.staff_timelines) {
            const auto* td = data_of<StaffTimelineData>(tl);
            if (td == nullptr) {
                continue;
            }
            std::map<std::size_t, Id> locals;
            for (Id c : td->local_meters) {
                const auto* cd = data_of<LocalMeterChangeData>(c);
                if (cd == nullptr || !position_ok(m, cd->position, c)) {
                    continue;
                }
                if (!cd->position.offset.is_zero() || cd->position.grace_slot != 0) {
                    report(INV012, c, "local meter change not at a bar start");
                }
                if (!locals.emplace(*m.index_of(cd->position.bar), c).second) {
                    report(INV012, c, "two local meter changes at one bar");
                }
            }
            for (auto lit = locals.begin(); lit != locals.end(); ++lit) {
                const auto next = std::next(lit);
                const std::size_t end = next == locals.end() ? m.size() : next->first;
                const auto* cd = data_of<LocalMeterChangeData>(lit->second);
                if (cd->meter.open) {
                    continue;
                }
                auto local = meter_bar_duration(cd->meter);
                for (std::size_t k = lit->first; k < end; ++k) {
                    const Meter* global = m.meter_at(k);
                    if (global == nullptr || global->open) {
                        continue;
                    }
                    auto g = meter_bar_duration(*global);
                    if (!local || !g || *local != *g) {
                        report(INV012, lit->second,
                               "local meter's bar duration differs from the global meter");
                        break;
                    }
                }
            }
            for (Id c : td->clef_changes) {
                const auto* cd = data_of<ClefChangeData>(c);
                if (cd == nullptr || !position_ok(m, cd->position, c)) {
                    continue;
                }
                if (cd->position.grace_slot < 0 && !grace_ok(m, flow, td->staff, cd->position)) {
                    report(INV013, c, "grace slot without a grace position");
                }
            }
        }
    }

    // INV-013: a live bar of the flow; 0 <= offset < duration (no end-of-bar
    // anchors among this task's kinds); grace slot <= 0.
    bool position_ok(const BarMap& m, const Anchor& a, Id at) {
        const auto index = m.index_of(a.bar);
        if (!index) {
            report(INV013, at, "position's bar is not a bar of the owner's flow");
            return false;
        }
        if (a.offset.sign() < 0 || a.offset >= m.duration_of(*index) || a.grace_slot > 0) {
            report(INV013, at, "position's offset or grace slot outside the bar");
            return false;
        }
        return true;
    }

    bool grace_ok(const BarMap& m, Id flow, Id staff, const Anchor& a) {
        auto t = m.flow_time(a);
        return t && -a.grace_slot <= index.grace_positions(flow, staff, *t);
    }

    std::vector<Id> staves_of_player(Id player) const {
        std::vector<Id> out;
        if (const auto* p = data_of<PlayerData>(player)) {
            for (Id i : p->instruments) {
                if (const auto* inst = data_of<InstrumentData>(i)) {
                    out.insert(out.end(), inst->staves.begin(), inst->staves.end());
                }
            }
        }
        return out;
    }

    // --- Cells and timelines (R-045, INV-007, INV-008) ----------------------------------

    void cell_structure(Id flow) {
        const auto& fd = *data_of<FlowData>(flow);
        std::set<Id> staves;
        for (Id tl : fd.staff_timelines) {
            const auto* td = data_of<StaffTimelineData>(tl);
            if (td == nullptr) {
                continue;
            }
            if (!staves.insert(td->staff).second) {
                report(R045, tl, "two timelines for one staff in a flow");
            }
            timeline_cells(fd, flow, tl, *td);
        }
    }

    // The cells of one timeline (the body of cell_structure; T-M01-12:
    // shared with the scoped checks of cell creation).
    void timeline_cells(const FlowData& fd, Id flow, Id tl, const StaffTimelineData& td) {
        auto mit = maps.find(flow);
        std::set<Id> bars;
        for (Id c : td.cells) {
            const auto* cd = data_of<CellData>(c);
            if (cd == nullptr) {
                continue;
            }
            if (mit == maps.end() || !mit->second.index_of(cd->bar)) {
                report(R045, c, "cell of a bar that is not in the flow");
            }
            if (!bars.insert(cd->bar).second) {
                report(R045, c, "two cells for one staff and bar");
            }
        }
        if (td.cells.empty()) {
            return;
        }
        const Object* staff = s.find(td.staff);
        const auto* sd = staff ? std::get_if<StaffData>(&staff->data) : nullptr;
        if (sd == nullptr) {
            return; // INV-003
        }
        if (sd->mirror_source.is_valid()) {
            report(INV007, tl, "mirror staff with cells");
        }
        const Object* inst = s.find(staff->parent);
        if (inst != nullptr &&
            !std::binary_search(fd.players.begin(), fd.players.end(), inst->parent)) {
            report(INV008, tl, "cells for a staff of a player not taking part");
        }
    }

    // --- Instrument changes against content (INV-006, R-018) ----------------------------

    struct Change {
        Id id;
        Id instrument;
        core::FlowInstant at;
        Anchor position;
    };

    using PerPlayer = std::map<Id, std::vector<Change>>;

    // The instrument changes of a flow by player, in list order, with their
    // instants (T-M02-04: shared by instrument_changes and the scoped checks).
    PerPlayer changes_by_player(const FlowData& fd, const BarMap& m) const {
        return changes_by_player(fd.instrument_changes, m);
    }
    PerPlayer changes_by_player(const std::vector<Id>& changes, const BarMap& m) const {
        PerPlayer per_player;
        for (Id c : changes) {
            const auto* cd = data_of<InstrumentChangeData>(c);
            if (cd == nullptr) {
                continue;
            }
            auto at = m.instant(cd->position);
            if (!at) {
                continue; // INV-013
            }
            per_player[cd->player].push_back({c, cd->instrument, *at, cd->position});
        }
        return per_player;
    }

    // R-018 for the change list[i] (i > 0): at a bar start or at an event
    // position in voice 1 of the outgoing instrument.
    void change_position(Id flow, const std::vector<Change>& list, std::size_t i) {
        if (list[i].position.offset.is_zero()) {
            return;
        }
        const auto* outgoing = data_of<InstrumentData>(list[i - 1].instrument);
        bool found = false;
        for (const EventPlace& p : index.places()) {
            if (p.flow == flow && p.voice_number == 1 && p.bar == list[i].position.bar &&
                p.offset == list[i].position.offset && outgoing != nullptr &&
                std::find(outgoing->staves.begin(), outgoing->staves.end(), p.staff) !=
                    outgoing->staves.end()) {
                found = true;
                break;
            }
        }
        if (!found) {
            report(R018, list[i].id,
                   "instrument change neither at a bar start nor at a voice-1 event");
        }
    }

    // Content only on the active instrument's staves (INV-006), for one
    // place of the flow.
    void active_instrument(const EventPlace& p, PerPlayer& per_player) {
        const auto* ed = data_of<EventData>(p.event);
        if (ed == nullptr || ed->variant != EventVariant::chord) {
            return;
        }
        const Object* staff = s.find(p.staff);
        const Object* inst = staff ? s.find(staff->parent) : nullptr;
        if (inst == nullptr) {
            return;
        }
        const auto* pd = data_of<PlayerData>(inst->parent);
        if (pd == nullptr || pd->kind == PlayerKind::percussion_multi) {
            return;
        }
        const auto& list = per_player[inst->parent];
        const core::FlowInstant at{p.flow_start, p.grace_slot};
        Id active;
        // [confirm] SPEC-001-INV-006: a change at grace slot 0 also
        // covers the grace notes at its time (they lead into the
        // incoming instrument's note); a change at a grace slot covers
        // the later grace slots.
        for (const Change& c : list) {
            if (c.at.flow_time < at.flow_time ||
                (c.at.flow_time == at.flow_time &&
                 (c.at.grace_slot == 0 || c.at.grace_slot <= at.grace_slot))) {
                active = c.instrument;
            }
        }
        if (active != inst->id) {
            report(INV006, p.event, "content on a staff of an inactive instrument");
        }
    }

    void instrument_changes(Id flow) {
        const auto& fd = *data_of<FlowData>(flow);
        auto mit = maps.find(flow);
        if (mit == maps.end()) {
            return;
        }
        const BarMap& m = mit->second;
        PerPlayer per_player = changes_by_player(fd, m);
        for (Id player : fd.players) {
            const auto* pd = data_of<PlayerData>(player);
            if (pd == nullptr || pd->kind == PlayerKind::percussion_multi) {
                continue; // excluded (SPEC-001-R-017)
            }
            const auto& list = per_player[player];
            if (list.empty()) {
                if (m.size() > 0) {
                    report(INV006, flow, "player taking part without an instrument change");
                }
                continue;
            }
            if (m.size() > 0 &&
                (list.front().position.bar != m.bar_at(0) || !list.front().position.offset.is_zero())) {
                report(INV006, list.front().id, "first instrument change not at the flow start");
            }
            for (std::size_t i = 1; i < list.size(); ++i) {
                if (!(list[i - 1].at < list[i].at)) {
                    report(INV006, list[i].id, "instrument changes not strictly ordered");
                }
                change_position(flow, list, i);
            }
        }
        // Content only on the active instrument's staves.
        for (const EventPlace& p : index.places()) {
            if (p.flow != flow) {
                continue;
            }
            active_instrument(p, per_player);
        }
    }

    // --- Voices, items, events and notes ---------------------------------------------

    struct Ctx {
        Id flow;
        Id staff;
        const StaffData* staff_data = nullptr;
        const Object* instrument = nullptr;
        Rational bar_duration;
    };

    void cells(Id flow) {
        const auto& fd = *data_of<FlowData>(flow);
        auto mit = maps.find(flow);
        for (Id tl : fd.staff_timelines) {
            const auto* td = data_of<StaffTimelineData>(tl);
            if (td == nullptr) {
                continue;
            }
            Ctx c = timeline_ctx(flow, *td);
            for (Id cell : td->cells) {
                cell_content(c, mit == maps.end() ? nullptr : &mit->second, cell);
            }
        }
    }

    // The context of a timeline's cells (T-M02-04: shared by cells and the
    // scoped checks).
    Ctx timeline_ctx(Id flow, const StaffTimelineData& td) const {
        Ctx c{flow, td.staff, data_of<StaffData>(td.staff), nullptr, Rational()};
        if (const Object* st = s.find(td.staff)) {
            c.instrument = s.find(st->parent);
        }
        return c;
    }

    // The checks of one cell's voices (the body of cells).
    void cell_content(Ctx c, const BarMap* m, Id cell) {
        const auto* cd = data_of<CellData>(cell);
        if (cd == nullptr || m == nullptr) {
            return;
        }
        const auto index_of_bar = m->index_of(cd->bar);
        if (!index_of_bar) {
            return; // R-045
        }
        c.bar_duration = m->duration_of(*index_of_bar);
        std::set<std::int64_t> numbers;
        for (Id v : cd->voices) {
            const auto* vd = data_of<VoiceData>(v);
            if (vd == nullptr) {
                continue;
            }
            if (vd->number < 1 || vd->number > 8) {
                report(INV022, v, "voice number outside 1-8");
            }
            // [confirm] SPEC-001-INV-022: voice numbers are distinct
            // within a cell.
            if (!numbers.insert(vd->number).second) {
                report(INV022, v, "two voices with one number in a cell");
            }
            voice(c, v, *vd);
        }
    }

    void voice(const Ctx& c, Id v, const VoiceData& vd) {
        auto total = items(c, vd.items, Rational::integer(1), Container::voice, vd.items.size());
        if (!total) {
            report(INV014, v, "voice durations cannot be computed");
        } else if (*total != c.bar_duration) {
            report(INV014, v, "voice durations do not sum to the bar's duration");
        }
    }

    enum class Container { voice, tuplet, tremolo };

    // The logical durations of an item list, summed, checking each item.
    Result<Rational> items(const Ctx& c, const std::vector<Id>& list, Rational scale,
                           Container where, std::size_t siblings) {
        Rational sum;
        for (Id id : list) {
            const Object* o = s.find(id);
            if (o == nullptr) {
                return core::fail(precondition("missing item"));
            }
            Rational d;
            if (const auto* e = std::get_if<EventData>(&o->data)) {
                event(c, id, *e, where, siblings, false);
                if (e->bar_rest) {
                    d = c.bar_duration;
                } else if (e->explicit_duration) {
                    d = *e->explicit_duration;
                } else {
                    auto plain = plain_duration(e->value);
                    if (!plain) {
                        return core::fail(std::move(plain).error());
                    }
                    JM_ASSIGN(d, plain->multiply(scale));
                    if (where == Container::tremolo) {
                        JM_ASSIGN(d, d.multiply(Rational::make(1, 2).value()));
                    }
                }
            } else if (const auto* t = std::get_if<TupletData>(&o->data)) {
                if (t->items.empty() || t->actual < 1 || t->normal < 1) {
                    report(INV015, id, "tuplet empty or with a ratio term below 1");
                    if (t->actual < 1 || t->normal < 1) {
                        return core::fail(precondition("tuplet ratio"));
                    }
                }
                Rational ratio, inner, unit, normal;
                JM_ASSIGN(ratio, Rational::make(t->normal, t->actual));
                JM_ASSIGN(inner, scale.multiply(ratio));
                JM_ASSIGN(unit, plain_duration(t->unit));
                JM_ASSIGN(normal, Rational::from_integer(t->normal));
                JM_ASSIGN(d, unit.multiply(normal));
                JM_ASSIGN(d, d.multiply(scale));
                auto content = items(c, t->items, inner, Container::tuplet, t->items.size());
                if (!content || *content != d) {
                    report(INV015, id, "tuplet content does not sum to actual x unit");
                }
            } else if (const auto* tr = std::get_if<TremoloData>(&o->data)) {
                bool ok = tr->items.size() == 2;
                std::optional<NoteValue> value;
                for (Id m : tr->items) {
                    const auto* ed = data_of<EventData>(m);
                    if (ed == nullptr || ed->variant != EventVariant::chord) {
                        ok = false;
                    } else if (value && !(*value == ed->value)) {
                        ok = false;
                    } else {
                        value = ed->value;
                    }
                }
                if (!ok) {
                    report(INV016, id, "two-note tremolo without exactly two equal chords");
                }
                JM_ASSIGN(d, items(c, tr->items, scale, Container::tremolo, tr->items.size()));
            } else {
                return core::fail(precondition("not an item"));
            }
            JM_ASSIGN(sum, sum.add(d));
        }
        return sum;
    }

    void event(const Ctx& c, Id id, const EventData& e, Container where, std::size_t siblings,
               bool grace) {
        // INV-019.
        if (e.variant != EventVariant::chord && !e.notes.empty()) {
            report(INV019, id, "rest or space with notes");
        }
        if (e.bar_rest &&
            (e.variant != EventVariant::rest || where != Container::voice || siblings != 1 || grace)) {
            report(INV019, id, "bar rest not the only rest of its voice");
        }
        // INV-018.
        if (e.variant == EventVariant::chord) {
            if (e.notes.empty()) {
                report(INV018, id, "chord without a note");
            }
            std::set<std::tuple<int, Rational, std::int32_t>> pitches;
            std::set<std::pair<Id, Id>> drums;
            for (Id n : e.notes) {
                const auto* nd = data_of<NoteData>(n);
                if (nd == nullptr) {
                    continue;
                }
                if (nd->kind == PitchKind::pitched &&
                    !pitches
                         .insert({static_cast<int>(nd->pitch.letter()), nd->pitch.alteration(),
                                  nd->pitch.octave()})
                         .second) {
                    report(INV018, id, "two notes with one spelled pitch in a chord");
                }
                if (nd->kind == PitchKind::unpitched &&
                    !drums.insert({nd->component, nd->variant}).second) {
                    report(INV018, id, "two unpitched notes with one component and variant");
                }
                note(c, n, *nd);
            }
        }
        // INV-021.
        if (e.staff_shift != 0) {
            const auto* inst = c.instrument ? std::get_if<InstrumentData>(&c.instrument->data)
                                            : nullptr;
            bool ok = false;
            if (inst != nullptr) {
                auto it = std::find(inst->staves.begin(), inst->staves.end(), c.staff);
                if (it != inst->staves.end()) {
                    const auto at = static_cast<std::int64_t>(it - inst->staves.begin());
                    const std::int64_t target = at + e.staff_shift;
                    ok = target >= 0 && target < static_cast<std::int64_t>(inst->staves.size());
                }
            }
            if (!ok) {
                report(INV021, id, "staff shift to a staff the instrument does not have");
            }
        }
        // INV-017: grace groups and grace events.
        bool before = false;
        bool after = false;
        for (Id g : e.grace_groups) {
            const auto* gd = data_of<GraceGroupData>(g);
            if (gd == nullptr) {
                continue;
            }
            if (grace) {
                report(INV017, g, "grace group attached to a grace event");
            }
            bool& seen = gd->position == GracePosition::before ? before : after;
            if (seen) {
                // [confirm] SPEC-001-R-052: at most one group before and one
                // after an event.
                report(INV017, g, "two grace groups on one side of an event");
            }
            seen = true;
            if (gd->events.empty()) {
                // [confirm] SPEC-001-R-052: a grace group holds at least one
                // event.
                report(INV017, g, "empty grace group");
            }
            for (Id ge : gd->events) {
                const auto* gde = data_of<EventData>(ge);
                if (gde == nullptr) {
                    continue;
                }
                if (gde->bar_rest || gde->explicit_duration || gde->variant == EventVariant::space) {
                    report(INV017, ge, "grace event with a duration or a space");
                }
                event(c, ge, *gde, where, siblings, true);
            }
        }
    }

    void note(const Ctx& c, Id id, const NoteData& n) {
        const StaffKind kind = c.staff_data ? c.staff_data->type.kind : StaffKind::standard;
        const auto* inst = c.instrument ? std::get_if<InstrumentData>(&c.instrument->data) : nullptr;
        // INV-020.
        if (n.kind == PitchKind::pitched &&
            !(kind == StaffKind::standard || kind == StaffKind::tablature)) {
            report(INV020, id, "pitched note on a percussion or slash staff");
        }
        if (n.kind == PitchKind::unpitched) {
            const Object* comp = s.find(n.component);
            const Object* var = n.variant.is_valid() ? s.find(n.variant) : nullptr;
            const bool ok = kind == StaffKind::percussion && inst != nullptr &&
                            inst->drum_kit.is_valid() && comp != nullptr &&
                            comp->kind() == ObjectKind::drum_component &&
                            comp->parent == inst->drum_kit &&
                            (!n.variant.is_valid() ||
                             (var != nullptr && var->parent == n.component));
            if (!ok) {
                report(INV020, id, "unpitched note not on a kit component of its instrument");
            }
        }
        if (n.kind != PitchKind::pitched) {
            return;
        }
        // INV-025.
        if (!concert_pitch_in_range(n.pitch)) {
            report(INV025, id, "note pitch outside C-1 to G9");
        }
        // INV-023: written = concert - transposition, by semitones.
        if (n.written_override && inst != nullptr) {
            auto concert = n.pitch.semitone();
            auto written = n.written_override->semitone();
            bool ok = false;
            if (concert && written) {
                auto expected = concert->subtract(inst->transposition.semitones());
                ok = expected && *expected == *written;
            }
            if (!ok) {
                report(INV023, id, "written override not enharmonic to the transposed pitch");
            }
        }
        // INV-024.
        if (n.string_index && inst != nullptr) {
            const auto* tuning = data_of<TuningData>(inst->tuning);
            bool ok = false;
            if (tuning != nullptr && *n.string_index >= 0 &&
                *n.string_index < static_cast<std::int64_t>(tuning->strings.size())) {
                const TuningString& str = tuning->strings[static_cast<std::size_t>(*n.string_index)];
                auto pitch = n.pitch.semitone();
                auto open = str.pitch.semitone();
                if (pitch && open) {
                    auto fret = pitch->subtract(*open);
                    if (fret && tuning->capo) {
                        fret = fret->subtract(Rational::from_integer(*tuning->capo).value());
                    }
                    // [confirm] SPEC-001-INV-024: a fret is a whole number
                    // from 0 to the fret count; a microtonal pitch has no
                    // fret.
                    ok = fret && fret->is_integer() && fret->sign() >= 0 &&
                         fret->num() <= tuning->frets;
                }
            }
            if (!ok) {
                report(INV024, id, "string assignment without a fret in range");
            }
        }
    }

    // --- Ossia cells (T-M01-06d, SPEC-001-R-088) ------------------------------------------
    //
    // The cells an ossia owns follow the cell invariants: each voice is
    // checked as a voice of a staff timeline is. Their placement (bars
    // covered by the ossia, one cell per bar) is checked with the spanners.
    void ossia_cells(Id flow) {
        const auto& fd = *data_of<FlowData>(flow);
        auto mit = maps.find(flow);
        if (mit == maps.end()) {
            return;
        }
        for (Id sp : fd.spanners) {
            const auto* sd = data_of<SpannerData>(sp);
            if (sd == nullptr || sd->cells.empty()) {
                continue;
            }
            Ctx c{flow, sd->staff, data_of<StaffData>(sd->staff), nullptr, Rational()};
            if (const Object* st = s.find(sd->staff)) {
                c.instrument = s.find(st->parent);
            }
            for (Id cell : sd->cells) {
                const auto* cd = data_of<CellData>(cell);
                const auto index_of_bar = cd ? mit->second.index_of(cd->bar) : std::nullopt;
                if (!index_of_bar) {
                    continue; // R-088 (the spanner checks)
                }
                c.bar_duration = mit->second.duration_of(*index_of_bar);
                std::set<std::int64_t> numbers;
                for (Id v : cd->voices) {
                    const auto* vd = data_of<VoiceData>(v);
                    if (vd == nullptr) {
                        continue;
                    }
                    if (vd->number < 1 || vd->number > 8) {
                        report(INV022, v, "voice number outside 1-8");
                    }
                    if (!numbers.insert(vd->number).second) {
                        report(INV022, v, "two voices with one number in a cell");
                    }
                    voice(c, v, *vd);
                }
            }
        }
    }

    // --- Ties (INV-026 to INV-028) --------------------------------------------------------

    void ties() {
        std::map<Id, std::size_t> incoming;
        s.for_each_object([&](const Object& o) {
            const auto* n = std::get_if<NoteData>(&o.data);
            if (n == nullptr || !n->tie_target.is_valid()) {
                return;
            }
            ++incoming[n->tie_target];
            tie(o.id, *n);
        });
        for (const auto& [target, count] : incoming) {
            if (count > 1) {
                report(INV028, target, "note with more than one incoming tie");
            }
        }
    }

    // INV-026 and INV-027 for one note with a tie (T-M02-04: the body of
    // ties, shared with the scoped checks).
    void tie(Id id, const NoteData& n) {
        const auto* t = data_of<NoteData>(n.tie_target);
        if (t == nullptr) {
            return; // INV-003
        }
        // INV-026.
        bool same = n.kind == t->kind;
        if (same && n.kind == PitchKind::pitched) {
            auto a = n.pitch.semitone();
            auto b = t->pitch.semitone();
            same = a && b && *a == *b;
        } else if (same && n.kind == PitchKind::unpitched) {
            same = n.component == t->component && n.variant == t->variant;
        }
        if (!same) {
            report(INV026, id, "tie between notes of different pitch");
        }
        // INV-027.
        const EventPlace* from = index.find(index.event_of_note(id));
        const EventPlace* to = index.find(index.event_of_note(n.tie_target));
        bool adjacent = false;
        if (from != nullptr && to != nullptr && from->flow == to->flow) {
            auto end = from->flow_start.add(from->duration);
            const Object* fs = s.find(from->staff);
            const Object* ts = s.find(to->staff);
            adjacent = end && *end == to->flow_start && fs != nullptr && ts != nullptr &&
                       fs->parent == ts->parent && from->event != to->event;
        }
        if (!adjacent) {
            report(INV027, id, "tie target does not start where the source ends");
        }
    }

    Result<void> run() {
        const std::vector<Id> flows = sorted_flows();
        inv009();
        for (Id f : flows) {
            flow_time_checks(f);
        }
        for (Id f : flows) {
            cell_structure(f);
            instrument_changes(f);
            cells(f);
            ossia_cells(f); // T-M01-06d
        }
        ties();
        // T-M01-06d: attachments and spanners, with the same bar maps and
        // content index.
        JM_TRY(check_markings(s, maps, index, out));
        // T-M01-06e: structure, tempo, swing and keys, with the same bar maps
        // and content index.
        JM_TRY(check_structure(s, maps, index, out));
        // T-M01-06f: layouts and condensing data, with the same bar maps
        // and content index.
        JM_TRY(check_layouts(s, maps, index, out));
        // T-M01-06g: the Jubelle-specific records, with the same bar maps
        // and content index.
        JM_TRY(check_jubelle(s, maps, index, out));
        return {};
    }
};

Result<void> check_time_and_content(const Score& score, std::vector<Violation>& out) noexcept {
    return guarded<Result<void>>("check_time_and_content", [&]() -> Result<void> {
        std::map<Id, BarMap> maps;
        std::vector<Id> flows;
        score.for_each_object([&](const Object& o) {
            if (o.kind() == ObjectKind::flow) {
                flows.push_back(o.id);
            }
        });
        std::sort(flows.begin(), flows.end());
        for (Id f : flows) {
            auto m = BarMap::build(score, f);
            if (m) {
                maps.emplace(f, std::move(m).value());
            }
        }
        ContentIndex index;
        JM_ASSIGN(index, ContentIndex::build(score));
        Checker c{score, out, maps, index};
        return c.run();
    });
}

} // namespace

Result<void> check_content_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                 const ContentIndex& index, const ContentScope& scope,
                                 std::vector<Violation>& out) noexcept {
    return guarded<Result<void>>("check_content_scope", [&]() -> Result<void> {
        Checker c{s, out, maps, index};
        for (Id id : scope.rationals) {
            if (const Object* o = s.find(id)) {
                c.rationals_of(*o);
            }
        }
        // T-M01-12: the cell structure of timelines that gained cells
        // (R-045, INV-007, INV-008).
        for (const auto& [flow, tl] : scope.timelines) {
            const auto* fd = c.data_of<FlowData>(flow);
            const auto* td = c.data_of<StaffTimelineData>(tl);
            if (fd != nullptr && td != nullptr) {
                c.timeline_cells(*fd, flow, tl, *td);
            }
        }
        for (const IndexCell& cell : scope.cells) {
            const Object* co = s.find(cell.cell);
            const auto* td = co ? c.data_of<StaffTimelineData>(co->parent) : nullptr;
            if (td == nullptr) {
                continue;
            }
            auto mit = maps.find(cell.flow);
            c.cell_content(c.timeline_ctx(cell.flow, *td), mit == maps.end() ? nullptr : &mit->second,
                           cell.cell);
        }
        for (Id id : scope.tie_sources) {
            const auto* n = c.data_of<NoteData>(id);
            if (n != nullptr && n->tie_target.is_valid()) {
                c.tie(id, *n);
            }
        }
        // INV-028 from the reverse index: the notes whose tie names the
        // target.
        for (Id target : scope.tie_targets) {
            std::size_t count = 0;
            s.for_each_referrer(target, [&](Id r, std::uint32_t) {
                const auto* n = c.data_of<NoteData>(r);
                if (n != nullptr && n->tie_target == target) {
                    ++count;
                }
            });
            if (count > 1) {
                c.report(INV028, target, "note with more than one incoming tie");
            }
        }
        for (Id flow : scope.flows) {
            const auto* fd = c.data_of<FlowData>(flow);
            auto mit = maps.find(flow);
            if (fd == nullptr || mit == maps.end()) {
                continue;
            }
            // The changes of the players concerned (all of a player's
            // changes, in list order), or all of the flow's.
            auto listed = scope.flow_changes.find(flow);
            auto per_player = listed == scope.flow_changes.end()
                                  ? c.changes_by_player(*fd, mit->second)
                                  : c.changes_by_player(listed->second, mit->second);
            for (const EventPlace& p : index.places()) {
                if (p.flow == flow) {
                    c.active_instrument(p, per_player);
                }
            }
            for (Id change : scope.instrument_changes) {
                const auto* cd = c.data_of<InstrumentChangeData>(change);
                if (cd == nullptr) {
                    continue;
                }
                const auto& list = per_player[cd->player];
                for (std::size_t i = 1; i < list.size(); ++i) {
                    if (list[i].id == change) {
                        c.change_position(flow, list, i);
                    }
                }
            }
        }
        return {};
    });
}

std::span<const InvariantChecker> time_and_content_checkers() noexcept {
    static constexpr InvariantChecker checkers[] = {
        {"time and content (T-M01-06c)", labels, &check_time_and_content}};
    return checkers;
}

} // namespace jubelle::model::detail
