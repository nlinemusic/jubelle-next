// jubelle_model (T-M01-06e): invariant checks of global and local key
// changes (SPEC-001 section 7 and section 5.12): INV-009, INV-013, the
// positions of R-109 and R-110, the written-key overrides of R-111, and the
// key part of INV-011 (run by the complete validator, validate.h).
#include "keys_internal.h"

#include "../organisation/score_internal.h"
#include "../structure/structure_internal.h"

#include <algorithm>
#include <numeric>
#include <set>

namespace jubelle::model::detail {

using core::FlowInstant;
using core::Result;
using core::StaticText;

namespace {

constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV011 = "SPEC-001-INV-011";
constexpr StaticText R109 = "SPEC-001-R-109";
constexpr StaticText R110 = "SPEC-001-R-110";
constexpr StaticText R111 = "SPEC-001-R-111";

bool normalised(const Rational& r) {
    return r.den() > 0 && std::gcd(r.num(), r.den()) == 1;
}

bool key_normalised(const KeySignature& k) {
    return std::all_of(k.accidentals.begin(), k.accidentals.end(),
                       [](const KeyAccidental& a) { return normalised(a.alteration); });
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

    // R-109, R-110: a key change at a bar start, or mid-bar at the start of
    // an event (of the staff for a local change; of any staff for a global
    // one) [confirm].
    bool at_event(Id flow, Id staff, const Anchor& a, const FlowInstant& at) const {
        if (a.offset.is_zero()) {
            return true;
        }
        for (const EventPlace& p : index.places()) {
            if (p.flow == flow && (!staff.is_valid() || p.staff == staff) &&
                p.flow_start == at.flow_time) {
                return true;
            }
        }
        return false;
    }

    void flow(Id flow, const FlowData& fd, const BarMap& m) {
        std::set<FlowInstant> seen;
        for (Id k : fd.key_changes) {
            const auto* d = data_of<KeyChangeData>(k);
            if (d == nullptr) {
                continue;
            }
            bool ok = normalised(d->position.offset) && key_normalised(d->key);
            for (const WrittenKeyOverride& w : d->written) {
                ok = ok && key_normalised(w.key);
                const Object* inst = s.find(w.instrument);
                // [confirm] An override names an instrument of a player
                // taking part in the flow.
                if (inst == nullptr || inst->kind() != ObjectKind::instrument ||
                    !std::binary_search(fd.players.begin(), fd.players.end(), inst->parent)) {
                    report(R111, k, "written-key override for an instrument outside the flow");
                }
            }
            if (!ok) {
                report(INV009, k, "rational not normalised");
            }
            const auto at = check_point_anchor(s, m, index, flow, Id(), d->position, false, k, out);
            if (!at) {
                continue;
            }
            if (!at_event(flow, Id(), d->position, *at)) {
                report(R109, k, "mid-bar key change not at an event position");
            }
            // [confirm] At most one global key change per position.
            if (!seen.insert(*at).second) {
                report(R109, k, "two global key changes at one position");
            }
        }
        for (Id tl : fd.staff_timelines) {
            const auto* td = data_of<StaffTimelineData>(tl);
            if (td == nullptr) {
                continue;
            }
            std::set<FlowInstant> local_seen;
            for (Id k : td->local_keys) {
                const auto* d = data_of<LocalKeyChangeData>(k);
                if (d == nullptr) {
                    continue;
                }
                if (!normalised(d->position.offset) || !key_normalised(d->key) ||
                    (d->written && !key_normalised(*d->written))) {
                    report(INV009, k, "rational not normalised");
                }
                const auto at =
                    check_point_anchor(s, m, index, flow, td->staff, d->position, false, k, out);
                if (!at) {
                    continue;
                }
                if (!at_event(flow, td->staff, d->position, *at)) {
                    report(R110, k, "mid-bar local key change not at an event position");
                }
                if (!local_seen.insert(*at).second) {
                    report(R110, k, "two local key changes of one staff at one position");
                }
            }
        }
    }
};

} // namespace

Result<void> check_keys(const Score& s, const std::map<Id, BarMap>& maps, const ContentIndex& index,
                        std::vector<Violation>& out) {
    Checker c{s, index, out};
    for (const auto& [flow, m] : maps) {
        if (const auto* fd = c.data_of<FlowData>(flow)) {
            c.flow(flow, *fd, m);
        }
    }
    return {};
}

Result<void> check_key_positions_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                       const ContentIndex& index, std::span<const Id> key_changes,
                                       std::vector<Violation>& out) {
    return guarded<Result<void>>("check_key_positions_scope", [&]() -> Result<void> {
        Checker c{s, index, out};
        for (Id k : key_changes) {
            const Object* o = s.find(k);
            if (o == nullptr) {
                continue;
            }
            if (const auto* d = std::get_if<KeyChangeData>(&o->data)) {
                auto mit = maps.find(o->parent);
                if (mit == maps.end()) {
                    continue;
                }
                const auto at = check_point_anchor(s, mit->second, index, o->parent, Id(),
                                                   d->position, false, k, out);
                if (at && !c.at_event(o->parent, Id(), d->position, *at)) {
                    out.push_back({R109, k, "mid-bar key change not at an event position"});
                }
            } else if (const auto* d = std::get_if<LocalKeyChangeData>(&o->data)) {
                const Object* tl = s.find(o->parent);
                const auto* td = tl ? std::get_if<StaffTimelineData>(&tl->data) : nullptr;
                auto mit = maps.find(tl ? tl->parent : Id());
                if (td == nullptr || mit == maps.end()) {
                    continue;
                }
                const auto at = check_point_anchor(s, mit->second, index, tl->parent, td->staff,
                                                   d->position, false, k, out);
                if (at && !c.at_event(tl->parent, td->staff, d->position, *at)) {
                    out.push_back({R110, k, "mid-bar local key change not at an event position"});
                }
            }
        }
        return {};
    });
}

Result<void> check_key_presence(const Score& s, std::vector<Violation>& out) {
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
        const bool found = std::any_of(fd.key_changes.begin(), fd.key_changes.end(), [&](Id k) {
            const Object* o = s.find(k);
            const auto* d = o ? std::get_if<KeyChangeData>(&o->data) : nullptr;
            return d != nullptr && d->position.bar == fd.bars.front() &&
                   d->position.offset.is_zero() && d->position.grace_slot == 0;
        });
        if (!found) {
            out.push_back({INV011, flow, "first bar without a global key"});
        }
    }
    return {};
}

} // namespace jubelle::model::detail
