// jubelle_model (T-M01-06e): invariant checks of tempo marks, recorded tempo
// and swing (SPEC-001 section 7 and section 5.11): INV-009, INV-013,
// INV-039 (takes and points), INV-040 (swing assignments), INV-041 (swing
// markings), R-097 (relative marks), R-101 (one track per flow), R-104
// (feel names), R-105 (players and instruments of assignments), and INV-038
// (run by the complete validator, validate.h).
#include "tempo_internal.h"

#include "../organisation/score_internal.h"
#include "../structure/structure_internal.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>

namespace jubelle::model::detail {

using core::FlowInstant;
using core::Result;
using core::StaticText;

namespace {

constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV038 = "SPEC-001-INV-038";
constexpr StaticText INV039 = "SPEC-001-INV-039";
constexpr StaticText INV040 = "SPEC-001-INV-040";
constexpr StaticText INV041 = "SPEC-001-INV-041";
constexpr StaticText R097 = "SPEC-001-R-097";
constexpr StaticText R101 = "SPEC-001-R-101";
constexpr StaticText R104 = "SPEC-001-R-104";
constexpr StaticText R105 = "SPEC-001-R-105";

bool normalised(const Rational& r) {
    return r.den() > 0 && std::gcd(r.num(), r.den()) == 1;
}

struct Checker {
    const Score& s;
    const ContentIndex& index;
    std::vector<Violation>& out;

    void report(StaticText inv, Id at, StaticText what) { out.push_back({inv, at, what}); }

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }

    // INV-040: one feel; a custom one is a feel of the score library.
    void feel(const FeelRef& f, Id at) {
        bool ok = f.builtin.has_value() != f.custom.is_valid();
        if (ok && f.custom.is_valid()) {
            const Object* o = s.find(f.custom);
            ok = o != nullptr && o->kind() == ObjectKind::swing_feel && !o->parent.is_valid() &&
                 o->slot == Slot::score_swing_feels;
        }
        if (!ok) {
            report(INV040, at, "swing assignment without exactly one built-in or library feel");
        }
    }

    void tempo_marks(Id flow, const FlowData& fd, const BarMap& m) {
        std::map<Id, FlowInstant> at_of;
        std::set<FlowInstant> seen;
        for (Id t : fd.tempo_marks) {
            const auto* d = data_of<TempoMarkData>(t);
            if (d == nullptr) {
                continue;
            }
            if (!normalised(d->position.offset) || !normalised(d->bpm)) {
                report(INV009, t, "rational not normalised");
            }
            const auto at = check_point_anchor(s, m, index, flow, Id(), d->position, false, t, out);
            if (!at) {
                continue;
            }
            at_of.emplace(t, *at);
            // [confirm] At most one tempo mark per position (SPEC-001-R-211
            // reads it so).
            if (!seen.insert(*at).second) {
                report(R097, t, "two tempo marks at one position");
            }
        }
        for (Id t : fd.tempo_marks) {
            const auto* d = data_of<TempoMarkData>(t);
            if (d == nullptr || !d->relative ||
                d->relative->kind != RelativeTempoKind::earlier_mark) {
                continue;
            }
            const auto here = at_of.find(t);
            const auto there = at_of.find(d->relative->mark);
            if (here == at_of.end() || there == at_of.end() || !(there->second < here->second)) {
                report(R097, t, "relative tempo mark not naming an earlier mark of its flow");
            }
        }
    }

    void recorded(Id flow, const FlowData& fd, const BarMap& m) {
        if (fd.tempo_tracks.size() > 1) {
            report(R101, flow, "more than one recorded tempo track in a flow");
        }
        for (Id track : fd.tempo_tracks) {
            const auto* td = data_of<TempoTrackData>(track);
            if (td == nullptr) {
                continue;
            }
            std::optional<FlowInstant> previous_end;
            for (Id take : td->takes) {
                const auto* k = data_of<TempoTakeData>(take);
                if (k == nullptr) {
                    continue;
                }
                if (!normalised(k->start.offset) || !normalised(k->end.offset) ||
                    (k->smoothing && !normalised(*k->smoothing))) {
                    report(INV009, take, "rational not normalised");
                }
                const auto a = check_point_anchor(s, m, index, flow, Id(), k->start, false, take, out);
                const auto b = check_point_anchor(s, m, index, flow, Id(), k->end, true, take, out);
                if (!a || !b) {
                    continue;
                }
                if (!(*a < *b)) {
                    report(INV039, take, "take without start < end");
                }
                // Takes listed in time order do not overlap.
                if (previous_end && *a < *previous_end) {
                    report(INV039, take, "takes overlap or are not in time order");
                }
                previous_end = *b;
                std::optional<FlowInstant> previous_point;
                for (Id p : k->points) {
                    const auto* pd = data_of<TempoPointData>(p);
                    if (pd == nullptr) {
                        continue;
                    }
                    if (!normalised(pd->position.offset) || !normalised(pd->bpm) ||
                        !normalised(pd->shape)) {
                        report(INV009, p, "rational not normalised");
                    }
                    if (pd->bpm.sign() <= 0) {
                        report(INV039, p, "tempo point BPM not > 0");
                    }
                    const auto at =
                        check_point_anchor(s, m, index, flow, Id(), pd->position, false, p, out);
                    if (!at) {
                        continue;
                    }
                    if (*at < *a || !(*at < *b) || (previous_point && !(*previous_point < *at))) {
                        report(INV039, p, "tempo point outside its take or out of order");
                    }
                    previous_point = *at;
                }
            }
        }
    }

    void swing(Id flow, const FlowData& fd, const BarMap& m) {
        std::set<std::pair<FlowInstant, std::vector<Id>>> seen;
        for (Id c : fd.swing_changes) {
            const auto* d = data_of<SwingChangeData>(c);
            if (d == nullptr) {
                continue;
            }
            feel(d->feel, c);
            if (!normalised(d->position.offset)) {
                report(INV009, c, "rational not normalised");
            }
            for (Id p : d->players) {
                if (!std::binary_search(fd.players.begin(), fd.players.end(), p)) {
                    report(R105, c, "swing change restricted to a player not taking part");
                    break;
                }
            }
            const auto at = check_point_anchor(s, m, index, flow, Id(), d->position, false, c, out);
            // [confirm] At most one change per position and player set.
            if (at && !seen.insert({*at, d->players}).second) {
                report(R105, c, "two swing changes for one player set at one position");
            }
        }
        for (Id o : fd.swing_overrides) {
            const auto* d = data_of<SwingOverrideData>(o);
            if (d == nullptr) {
                continue;
            }
            feel(d->feel, o);
            const Object* inst = s.find(d->instrument);
            // [confirm] An override names an instrument of a player taking
            // part in the flow.
            if (inst == nullptr || inst->kind() != ObjectKind::instrument ||
                !std::binary_search(fd.players.begin(), fd.players.end(), inst->parent)) {
                report(R105, o, "swing override for an instrument outside the flow");
            }
            if (d->from) {
                if (!normalised(d->from->offset)) {
                    report(INV009, o, "rational not normalised");
                }
                check_point_anchor(s, m, index, flow, Id(), *d->from, false, o, out);
            }
        }
        // INV-041: a marking's source is a change of its flow (or the
        // default at the flow start); each source has at most one marking.
        std::set<Id> sources;
        for (Id k : fd.swing_markings) {
            const auto* d = data_of<SwingMarkingData>(k);
            if (d == nullptr) {
                continue;
            }
            if (!normalised(d->position.offset)) {
                report(INV009, k, "rational not normalised");
            }
            check_point_anchor(s, m, index, flow, Id(), d->position, false, k, out);
            if (d->change.is_valid()) {
                const Object* c = s.find(d->change);
                if (c == nullptr || c->parent != flow || c->slot != Slot::flow_swing_changes) {
                    report(INV041, k, "swing marking linked to a change of another flow");
                    continue;
                }
            }
            if (!sources.insert(d->change).second) {
                report(INV041, k, "two swing markings linked to one swing source in a flow");
            }
        }
    }

    void library() {
        std::set<std::string> names;
        for (Id f : s.children(Id(), Slot::score_swing_feels)) {
            const auto* d = data_of<SwingFeelData>(f);
            if (d == nullptr) {
                continue;
            }
            bool ok = !d->fixed_ratio || normalised(*d->fixed_ratio);
            if (d->tempo_ratio) {
                ok = ok && normalised(d->tempo_ratio->low_tempo) &&
                     normalised(d->tempo_ratio->low_ratio) &&
                     normalised(d->tempo_ratio->high_tempo) &&
                     normalised(d->tempo_ratio->high_ratio);
            }
            for (const RoleAdjustment& r : d->roles) {
                ok = ok && normalised(r.onset_offset) && normalised(r.length);
            }
            if (!ok) {
                report(INV009, f, "rational not normalised");
            }
            // [confirm] Custom feel names are unique in the library.
            if (!names.insert(d->name).second) {
                report(R104, f, "two custom swing feels with one name");
            }
        }
        for (Id p : s.children(Id(), Slot::score_playback_settings)) {
            if (const auto* d = data_of<PlaybackSettingsData>(p)) {
                feel(d->default_feel, p);
            }
        }
    }
};

} // namespace

Result<void> check_tempo(const Score& s, const std::map<Id, BarMap>& maps,
                         const ContentIndex& index, std::vector<Violation>& out) {
    Checker c{s, index, out};
    for (const auto& [flow, m] : maps) {
        if (const auto* fd = c.data_of<FlowData>(flow)) {
            c.tempo_marks(flow, *fd, m);
            c.recorded(flow, *fd, m);
            c.swing(flow, *fd, m);
        }
    }
    c.library();
    return {};
}

Result<void> check_tempo_presence(const Score& s, std::vector<Violation>& out) {
    std::vector<Id> flows;
    s.for_each_object([&](const Object& o) {
        if (o.kind() == ObjectKind::flow) {
            flows.push_back(o.id);
        }
    });
    std::sort(flows.begin(), flows.end());
    for (Id flow : flows) {
        const auto& fd = std::get<FlowData>(s.find(flow)->data);
        if (fd.bars.empty()) {
            continue; // SPEC-001-R-012 (the time checks)
        }
        const bool found = std::any_of(fd.tempo_marks.begin(), fd.tempo_marks.end(), [&](Id t) {
            const Object* o = s.find(t);
            const auto* d = o ? std::get_if<TempoMarkData>(&o->data) : nullptr;
            return d != nullptr && d->position.bar == fd.bars.front() &&
                   d->position.offset.is_zero() && d->position.grace_slot == 0;
        });
        if (!found) {
            out.push_back({INV038, flow, "flow without a tempo mark at its start"});
        }
    }
    return {};
}

} // namespace jubelle::model::detail
