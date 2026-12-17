// jubelle_model (T-M01-06e): the derived effective tempo function and the
// mapping from flow time to seconds along the playback order
// (SPEC-001-R-100, R-102, R-103), as documented in jubelle/model/tempo.h.
#include "jubelle/model/tempo.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/events.h"
#include "jubelle/model/time.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <tuple>

namespace jubelle::model {

using core::FlowInstant;
using core::Result;

namespace {

double to_double(const Rational& r) {
    return static_cast<double>(r.num()) / static_cast<double>(r.den());
}

// Quarter notes per beat of a notated value (a dotted quarter: 1.5).
Result<double> quarters_of(NoteValue unit) {
    Rational d;
    JM_ASSIGN(d, plain_duration(unit));
    return to_double(d) * 4.0;
}

struct Mark {
    FlowInstant at;
    Id id;
    const TempoMarkData* d;
};

struct Change {
    FlowInstant start;
    double s = 0;
    double e = 0;
    Id id;
    const TempoChange* c;
    double t0 = 0;
    double t1 = 0;
    bool done = false;
};

int curve_code(TempoCurveKind k) {
    switch (k) {
    case TempoCurveKind::linear:
        return 1;
    case TempoCurveKind::ease_in:
        return 2;
    case TempoCurveKind::ease_out:
        return 3;
    case TempoCurveKind::power:
        return 4;
    }
    return 1;
}

struct Builder {
    const Score& s;
    const FlowData& fd;
    const BarMap& map;
    std::vector<Mark> marks;
    std::vector<Change> changes;
    std::map<Id, double> resolved; // mark -> quarters per minute
    int depth = 0;

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }

    // The tempo of a mark (quarters per minute), relative marks resolved.
    Result<double> mark_tempo(std::size_t k) {
        const Mark& m = marks[k];
        if (auto it = resolved.find(m.id); it != resolved.end()) {
            return it->second;
        }
        double q = 0;
        JM_ASSIGN(q, quarters_of(m.d->beat_unit));
        double value = to_double(m.d->bpm) * q;
        if (m.d->relative && depth < 64) {
            ++depth;
            if (m.d->relative->kind == RelativeTempoKind::earlier_mark) {
                for (std::size_t j = 0; j < marks.size(); ++j) {
                    if (marks[j].id == m.d->relative->mark && marks[j].at < m.at) {
                        JM_ASSIGN(value, mark_tempo(j));
                    }
                }
            } else {
                // The tempo in force at the start of the last gradual change
                // starting before the mark [confirm].
                for (const Change& c : changes) {
                    if (c.start < m.at && c.done) {
                        value = c.t0;
                    }
                }
            }
            --depth;
        }
        resolved[m.id] = value;
        return value;
    }
};

double curve_value(int curve, double u, double exponent) {
    u = std::clamp(u, 0.0, 1.0);
    switch (curve) {
    case 2:
        return u * u;
    case 3:
        return 1.0 - (1.0 - u) * (1.0 - u);
    case 4:
        return std::pow(u, exponent);
    default:
        return u;
    }
}

} // namespace

double TempoMap::tempo_in(const Piece& p, double t) const noexcept {
    if (p.curve == 0 || p.ce <= p.cs) {
        return p.t0;
    }
    return p.t0 + (p.t1 - p.t0) * curve_value(p.curve, (t - p.cs) / (p.ce - p.cs), p.exponent);
}

Result<TempoMap> TempoMap::build(const Score& score, Id flow) noexcept {
    const Object* fo = score.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr) {
        return core::fail(detail::precondition_at("TempoMap::build", flow));
    }
    return detail::guarded<Result<TempoMap>>("TempoMap::build", [&]() -> Result<TempoMap> {
        BarMap map;
        JM_ASSIGN(map, BarMap::build(score, flow));
        Builder b{score, *fd, map, {}, {}, {}, 0};
        for (Id t : fd->tempo_marks) {
            const auto* d = b.data_of<TempoMarkData>(t);
            if (d == nullptr) {
                continue;
            }
            FlowInstant at;
            JM_ASSIGN(at, map.instant(d->position));
            b.marks.push_back(Mark{at, t, d});
        }
        std::sort(b.marks.begin(), b.marks.end(),
                  [](const Mark& x, const Mark& y) { return std::tie(x.at, x.id) < std::tie(y.at, y.id); });
        for (Id sp : fd->spanners) {
            const auto* d = b.data_of<SpannerData>(sp);
            const auto* c = d ? std::get_if<TempoChange>(&d->content) : nullptr;
            if (c == nullptr || d->ends.kind != AnchorKind::time) {
                continue;
            }
            FlowInstant a;
            FlowInstant e;
            JM_ASSIGN(a, map.instant(d->ends.start.position));
            JM_ASSIGN(e, map.instant(d->ends.end.position));
            b.changes.push_back(Change{a, to_double(a.flow_time), to_double(e.flow_time), sp, c, 0, 0, false});
        }
        std::sort(b.changes.begin(), b.changes.end(), [](const Change& x, const Change& y) {
            return std::tie(x.start, x.id) < std::tie(y.start, y.id);
        });

        TempoMap out;
        out.length_ = map.length();
        const double length = to_double(map.length());

        // The printed tempo map, swept in time order: marks before change
        // starts at one time; a mark ends a change in progress.
        std::vector<Piece> printed;
        double held = 120.0; // [confirm] no mark: 120 quarters per minute
        double unit_quarters = 1.0;
        std::optional<std::size_t> active;
        std::size_t next_mark = 0;
        std::size_t next_change = 0;
        double cursor = 0.0;
        auto current_piece = [&](double from) {
            Piece p;
            p.start = from;
            if (active) {
                const Change& c = b.changes[*active];
                p.curve = curve_code(c.c->curve.kind);
                p.cs = c.s;
                p.ce = c.e;
                p.t0 = c.t0;
                p.t1 = c.t1;
                p.exponent = to_double(c.c->curve.exponent);
            } else {
                p.t0 = held;
                p.t1 = held;
            }
            return p;
        };
        while (true) {
            // The next event time.
            double t = length;
            if (next_mark < b.marks.size()) {
                t = std::min(t, to_double(b.marks[next_mark].at.flow_time));
            }
            if (next_change < b.changes.size()) {
                t = std::min(t, b.changes[next_change].s);
            }
            if (active) {
                t = std::min(t, b.changes[*active].e);
            }
            if (t > cursor) {
                Piece p = current_piece(cursor);
                p.end = t;
                printed.push_back(p);
                cursor = t;
            }
            if (t >= length && next_mark >= b.marks.size() && next_change >= b.changes.size()) {
                break;
            }
            bool progressed = false;
            if (active && b.changes[*active].e <= t) {
                held = b.changes[*active].t1;
                active.reset();
                progressed = true;
            }
            while (next_mark < b.marks.size() && to_double(b.marks[next_mark].at.flow_time) <= t) {
                JM_ASSIGN(held, b.mark_tempo(next_mark));
                JM_ASSIGN(unit_quarters, quarters_of(b.marks[next_mark].d->beat_unit));
                active.reset();
                ++next_mark;
                progressed = true;
            }
            while (next_change < b.changes.size() && b.changes[next_change].s <= t) {
                Change& c = b.changes[next_change];
                const double t0 = active ? out.tempo_in(current_piece(t), t) : held;
                double t1 = t0;
                switch (c.c->target.kind) {
                case TempoTargetKind::absolute:
                    t1 = to_double(c.c->target.value) * unit_quarters;
                    break;
                case TempoTargetKind::percentage:
                    t1 = t0 * to_double(c.c->target.value) / 100.0;
                    break;
                case TempoTargetKind::next_mark:
                    c.t0 = t0;
                    c.done = true;
                    for (std::size_t k = 0; k < b.marks.size(); ++k) {
                        if (to_double(b.marks[k].at.flow_time) >= c.e) {
                            JM_ASSIGN(t1, b.mark_tempo(k));
                            break;
                        }
                    }
                    break;
                }
                c.t0 = t0;
                c.t1 = t1;
                c.done = true;
                active = next_change;
                ++next_change;
                progressed = true;
            }
            if (!progressed && t >= length) {
                break;
            }
        }

        // Recorded tempo (SPEC-001-R-102): the takes of an enabled track
        // replace the printed tempo over their ranges.
        std::vector<Piece> recorded;
        for (Id track : fd->tempo_tracks) {
            const auto* td = b.data_of<TempoTrackData>(track);
            if (td == nullptr || !td->enabled) {
                continue;
            }
            for (Id take : td->takes) {
                const auto* k = b.data_of<TempoTakeData>(take);
                if (k == nullptr) {
                    continue;
                }
                FlowInstant ka;
                FlowInstant kb;
                JM_ASSIGN(ka, map.instant(k->start));
                JM_ASSIGN(kb, map.instant(k->end));
                std::vector<std::pair<double, const TempoPointData*>> points;
                for (Id p : k->points) {
                    const auto* pd = b.data_of<TempoPointData>(p);
                    if (pd == nullptr) {
                        continue;
                    }
                    if (pd->bpm.sign() <= 0) {
                        return core::fail(detail::precondition_at("TempoMap: point BPM", p));
                    }
                    FlowInstant at;
                    JM_ASSIGN(at, map.instant(pd->position));
                    points.emplace_back(to_double(at.flow_time), pd);
                }
                std::stable_sort(points.begin(), points.end(),
                                 [](const auto& x, const auto& y) { return x.first < y.first; });
                if (points.empty()) {
                    continue; // [confirm] a take without points leaves the printed tempo
                }
                const double start = to_double(ka.flow_time);
                const double end = to_double(kb.flow_time);
                auto add = [&](double from, double to, Piece p) {
                    if (to > from) {
                        p.start = from;
                        p.end = to;
                        recorded.push_back(p);
                    }
                };
                Piece first;
                first.t0 = first.t1 = to_double(points.front().second->bpm);
                add(start, points.front().first, first);
                for (std::size_t i = 0; i < points.size(); ++i) {
                    const TempoPointData& pd = *points[i].second;
                    const double from = points[i].first;
                    const double to = i + 1 < points.size() ? points[i + 1].first : end;
                    Piece p;
                    p.t0 = to_double(pd.bpm);
                    p.t1 = p.t0;
                    if (i + 1 < points.size() && pd.transition != TempoTransition::step) {
                        p.curve = pd.transition == TempoTransition::linear ? 1 : 4;
                        p.cs = from;
                        p.ce = to;
                        p.t1 = to_double(points[i + 1].second->bpm);
                        p.exponent = to_double(pd.shape);
                    }
                    add(from, std::min(to, end), p);
                }
            }
        }
        std::sort(recorded.begin(), recorded.end(),
                  [](const Piece& x, const Piece& y) { return x.start < y.start; });

        // Merge: recorded pieces win over the printed ones they cover.
        std::vector<double> cuts{0.0, length};
        for (const auto* list : {&printed, &recorded}) {
            for (const Piece& p : *list) {
                cuts.push_back(p.start);
                cuts.push_back(p.end);
            }
        }
        std::sort(cuts.begin(), cuts.end());
        cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
        auto covering = [](const std::vector<Piece>& list, double t) -> const Piece* {
            for (const Piece& p : list) {
                if (p.start <= t && t < p.end) {
                    return &p;
                }
            }
            return nullptr;
        };
        for (std::size_t i = 0; i + 1 < cuts.size(); ++i) {
            const double a = cuts[i];
            const double z = cuts[i + 1];
            if (a >= length || z <= a) {
                continue;
            }
            const double mid = a + (z - a) / 2;
            const Piece* p = covering(recorded, mid);
            if (p == nullptr) {
                p = covering(printed, mid);
            }
            Piece piece = p != nullptr ? *p : Piece{};
            piece.start = a;
            piece.end = std::min(z, length);
            if (piece.t0 <= 0 || piece.t1 <= 0) {
                return core::fail(detail::precondition_at("TempoMap: tempo not > 0", flow));
            }
            out.pieces_.push_back(piece);
        }
        if (out.pieces_.empty()) {
            out.pieces_.push_back(Piece{0, 0, 0, 0, 0, 120, 120, 1});
        }
        return out;
    });
}

double TempoMap::quarters_per_minute(Rational flow_time) const noexcept {
    const double t = to_double(flow_time);
    for (const Piece& p : pieces_) {
        if (t < p.end) {
            return tempo_in(p, std::max(t, p.start));
        }
    }
    return tempo_in(pieces_.back(), pieces_.back().end);
}

double TempoMap::seconds_between(Rational a, Rational b) const noexcept {
    const double lo = to_double(a);
    const double hi = to_double(b);
    double total = 0;
    for (const Piece& p : pieces_) {
        const double x = std::max(lo, p.start);
        const double y = std::min(hi, p.end);
        if (y <= x) {
            continue;
        }
        // 240 seconds per whole note at 1 quarter per minute.
        if (p.curve == 0) {
            total += (y - x) * 240.0 / p.t0;
            continue;
        }
        constexpr int n = 64; // Simpson's rule, even number of intervals
        const double h = (y - x) / n;
        double sum = 0;
        for (int k = 0; k <= n; ++k) {
            const double w = (k == 0 || k == n) ? 1.0 : (k % 2 == 1 ? 4.0 : 2.0);
            sum += w * 240.0 / tempo_in(p, x + h * k);
        }
        total += sum * h / 3.0;
    }
    return total;
}

Result<std::vector<TimedStep>> playback_timing(const Score& score, Id flow) noexcept {
    std::vector<PlaybackStep> order;
    JM_ASSIGN(order, playback_order(score, flow));
    TempoMap tempo;
    JM_ASSIGN(tempo, TempoMap::build(score, flow));
    return detail::guarded<Result<std::vector<TimedStep>>>(
        "playback_timing", [&]() -> Result<std::vector<TimedStep>> {
            BarMap map;
            JM_ASSIGN(map, BarMap::build(score, flow));
            std::vector<TimedStep> out;
            out.reserve(order.size());
            double clock = 0;
            for (const PlaybackStep& step : order) {
                const auto i = map.index_of(step.bar);
                if (!i) {
                    return core::fail(detail::precondition_at("playback_timing", step.bar));
                }
                Rational end;
                JM_ASSIGN(end, map.start_of(*i).add(map.duration_of(*i)));
                const double seconds = tempo.seconds_between(map.start_of(*i), end);
                out.push_back(TimedStep{step.bar, step.pass, clock, seconds});
                clock += seconds;
            }
            return out;
        });
}

} // namespace jubelle::model
