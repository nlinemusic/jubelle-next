// jubelle_model (T-M01-06e): invariant checks of structure objects (SPEC-001
// section 7): INV-035 (end repeats), INV-036 (voltas), INV-037 (jumps),
// INV-048 (playback passages), INV-051 (bar repeats), INV-013 and INV-009
// for markers, jumps and the spanner kinds of this task;
// the uniqueness rules of the libraries (R-073, R-078, R-215) and of the
// playback settings (R-006); and the entry point check_structure, which also
// runs the tempo and key checks (src/model/tempo, src/model/keys). It is
// called from the registered checker of T-M01-06c
// (src/model/events/checks.cpp) with its bar maps and content index.
#include "structure_internal.h"

#include "../keys/keys_internal.h"
#include "../organisation/score_internal.h"
#include "../tempo/tempo_internal.h"
#include "jubelle/model/events.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>
#include <tuple>

namespace jubelle::model::detail {

using core::FlowInstant;
using core::Result;
using core::StaticText;

namespace {

constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV013 = "SPEC-001-INV-013";
constexpr StaticText INV035 = "SPEC-001-INV-035";
constexpr StaticText INV036 = "SPEC-001-INV-036";
constexpr StaticText INV037 = "SPEC-001-INV-037";
constexpr StaticText INV048 = "SPEC-001-INV-048";
constexpr StaticText INV051 = "SPEC-001-INV-051";
constexpr StaticText R006 = "SPEC-001-R-006";
constexpr StaticText R073 = "SPEC-001-R-073";
constexpr StaticText R078 = "SPEC-001-R-078";
constexpr StaticText R215 = "SPEC-001-R-215";

bool normalised(const Rational& r) {
    return r.den() > 0 && std::gcd(r.num(), r.den()) == 1;
}

struct Checker {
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

    // The bar indices covered by a bar-aligned time range [first, last], or
    // nullopt.
    std::optional<std::pair<std::size_t, std::size_t>> covered(const BarMap& m,
                                                                const SpannerEnds& e) const {
        const auto a = m.index_of(e.start.position.bar);
        const auto b = m.index_of(e.end.position.bar);
        if (!a || !b) {
            return std::nullopt;
        }
        std::size_t last = *b;
        if (e.end.position.offset.is_zero()) {
            if (*b == 0) {
                return std::nullopt;
            }
            last = *b - 1;
        }
        if (last < *a) {
            return std::nullopt;
        }
        return std::make_pair(*a, last);
    }

    void rationals() {
        s.for_each_object([&](const Object& o) {
            bool ok = true;
            if (const auto* m = std::get_if<MarkerData>(&o.data)) {
                ok = normalised(m->position.offset);
            } else if (const auto* j = std::get_if<JumpData>(&o.data)) {
                ok = normalised(j->position.offset);
            } else if (const auto* t = std::get_if<TextStyleData>(&o.data)) {
                ok = !t->size || normalised(*t->size);
            } else if (const auto* sp = std::get_if<SpannerData>(&o.data)) {
                if (const auto* tc = std::get_if<TempoChange>(&sp->content)) {
                    ok = normalised(tc->target.value) && normalised(tc->curve.exponent);
                } else if (const auto* pp = std::get_if<PlaybackPassage>(&sp->content)) {
                    for (const ArticulationOverrideBlock& b : pp->blocks) {
                        for (const PlaybackParam& p : b.parameters) {
                            ok = ok && normalised(p.value);
                        }
                    }
                }
            }
            if (!ok) {
                report(INV009, o.id, "rational not normalised");
            }
        });
    }

    // INV-035: play counts >= 2. (A matching start always exists: an
    // explicit start repeat, a section start, the bar after the previous end
    // repeat, or the flow start; structure.h, playback_order.)
    void end_repeats(const BarMap& m) {
        for (std::size_t i = 0; i < m.size(); ++i) {
            const auto* b = data_of<BarData>(m.bar_at(i));
            if (b != nullptr && b->end_repeat && b->end_repeat->play_count < 2) {
                report(INV035, m.bar_at(i), "end repeat with a play count below 2");
            }
        }
    }

    // INV-036: voltas do not overlap; within one group (voltas following
    // each other without a gap) their ending numbers are unique; each group
    // has an end repeat within or at its first volta. Bar alignment is
    // checked with the spanners (INV-031).
    void voltas(Id flow, const FlowData& fd, const BarMap& m) {
        struct V {
            std::size_t first;
            std::size_t last;
            Id id;
            const Volta* v;
        };
        std::vector<V> list;
        for (Id sp : fd.spanners) {
            const auto* d = data_of<SpannerData>(sp);
            const auto* v = d ? std::get_if<Volta>(&d->content) : nullptr;
            if (v == nullptr) {
                continue;
            }
            if (const auto c = covered(m, d->ends)) {
                list.push_back(V{c->first, c->second, sp, v});
            }
        }
        std::sort(list.begin(), list.end(), [](const V& a, const V& b) {
            return std::tie(a.first, a.id) < std::tie(b.first, b.id);
        });
        std::set<std::int64_t> numbers;
        for (std::size_t k = 0; k < list.size(); ++k) {
            const bool continues = k > 0 && list[k].first == list[k - 1].last + 1;
            if (k > 0 && list[k].first <= list[k - 1].last) {
                report(INV036, list[k].id, "voltas overlap");
                continue;
            }
            if (!continues) {
                numbers.clear();
                bool repeat = false;
                for (std::size_t b = list[k].first; b <= list[k].last; ++b) {
                    const auto* bd = data_of<BarData>(m.bar_at(b));
                    repeat = repeat || (bd != nullptr && bd->end_repeat.has_value());
                }
                if (!repeat) {
                    report(INV036, list[k].id, "volta group without an end repeat in its first volta");
                }
            }
            for (std::int64_t n : list[k].v->endings) {
                if (n < 1 || !numbers.insert(n).second) {
                    report(INV036, list[k].id, "ending number repeated within a volta group");
                    break;
                }
            }
        }
        (void)flow;
    }

    // INV-037: jump references resolve to markers of the jump's flow of the
    // right kind.
    void jumps(Id flow, const FlowData& fd) {
        auto marker = [&](Id id) -> const MarkerData* {
            const Object* o = s.find(id);
            if (o == nullptr || o->parent != flow || o->slot != Slot::flow_markers) {
                return nullptr;
            }
            return std::get_if<MarkerData>(&o->data);
        };
        auto is = [&](Id id, MarkerKind kind) {
            const MarkerData* m = marker(id);
            return m != nullptr && m->kind == kind;
        };
        for (Id j : fd.jumps) {
            const auto* jd = data_of<JumpData>(j);
            if (jd == nullptr) {
                continue;
            }
            bool ok = true;
            switch (jd->kind) {
            case JumpKind::da_capo:
                ok = !jd->target.is_valid();
                break;
            case JumpKind::dal_segno:
            case JumpKind::dal_segno_segno:
                ok = is(jd->target, MarkerKind::segno);
                break;
            case JumpKind::custom:
                ok = !jd->target.is_valid() || is(jd->target, MarkerKind::segno);
                break;
            }
            switch (jd->ending) {
            case JumpEnding::none:
                ok = ok && !jd->play_until.is_valid() && !jd->continue_at.is_valid();
                break;
            case JumpEnding::al_fine:
                ok = ok && is(jd->play_until, MarkerKind::fine) && !jd->continue_at.is_valid();
                break;
            case JumpEnding::al_coda:
                ok = ok && is(jd->play_until, MarkerKind::to_coda) &&
                     is(jd->continue_at, MarkerKind::coda);
                break;
            case JumpEnding::al_segno:
                // [confirm] "al Segno" plays until a Segno-type marker.
                ok = ok && is(jd->play_until, MarkerKind::segno) && !jd->continue_at.is_valid();
                break;
            }
            if (!ok) {
                report(INV037, j, "jump marker references missing, of another flow or wrong kind");
            }
        }
    }

    // INV-048: a playback passage refers to an existing instrument (of a
    // player taking part in the flow [confirm]) and has start < end.
    void passage(Id flow, const FlowData& fd, const BarMap& m, Id id, const SpannerData& d,
                 const PlaybackPassage& pp) {
        const Object* inst = s.find(pp.instrument);
        bool ok = inst != nullptr && inst->kind() == ObjectKind::instrument &&
                  std::binary_search(fd.players.begin(), fd.players.end(), inst->parent);
        if (d.ends.kind == AnchorKind::time) {
            const auto a = m.instant(d.ends.start.position);
            const auto b = m.instant(d.ends.end.position);
            ok = ok && a && b && *a < *b;
        }
        if (!ok) {
            report(INV048, id, "playback passage without its instrument or with start >= end");
        }
        (void)flow;
    }

    // INV-051: a bar repeat is bar-aligned on one staff, covers a positive
    // multiple of n bars, has at least n bars before it, and every covered
    // cell on its staff is absent or holds only a voice-1 bar rest.
    void bar_repeat(const FlowData& fd, const BarMap& m, Id id, const SpannerData& d,
                    const BarRepeat& br) {
        const auto c = covered(m, d.ends);
        const bool aligned =
            c && d.ends.start.position.offset.is_zero() && d.ends.start.position.grace_slot == 0 &&
            d.ends.end.position.grace_slot == 0 &&
            (d.ends.end.position.offset.is_zero() ||
             d.ends.end.position.offset == m.duration_of(*m.index_of(d.ends.end.position.bar)));
        if (!aligned || d.scope != SpannerScope::staff || !d.staff.is_valid()) {
            report(INV051, id, "bar repeat not bar-aligned on one staff");
            return;
        }
        const auto n = static_cast<std::size_t>(std::max<std::int64_t>(br.group_size, 1));
        const std::size_t length = c->second - c->first + 1;
        if (length % n != 0) {
            report(INV051, id, "bar repeat length not a multiple of its group size");
        }
        if (c->first < n) {
            report(INV051, id, "fewer bars than the group size before a bar repeat");
        }
        for (Id tl : fd.staff_timelines) {
            const auto* td = data_of<StaffTimelineData>(tl);
            if (td == nullptr || td->staff != d.staff) {
                continue;
            }
            for (Id cell : td->cells) {
                const auto* cd = data_of<CellData>(cell);
                const auto i = cd ? m.index_of(cd->bar) : std::nullopt;
                if (!i || *i < c->first || *i > c->second) {
                    continue;
                }
                bool only_rest = true;
                for (Id v : cd->voices) {
                    const auto* vd = data_of<VoiceData>(v);
                    if (vd == nullptr) {
                        continue;
                    }
                    if (vd->number != 1 || vd->items.size() != 1) {
                        only_rest = false;
                        break;
                    }
                    const auto* e = data_of<EventData>(vd->items.front());
                    if (e == nullptr || e->variant != EventVariant::rest || !e->bar_rest) {
                        only_rest = false;
                    }
                }
                if (!only_rest) {
                    report(INV051, cell, "cell covered by a bar repeat holds music");
                }
            }
        }
    }

    void flows() {
        for (const auto& [flow, m] : maps) {
            const auto* fd = data_of<FlowData>(flow);
            if (fd == nullptr) {
                continue;
            }
            end_repeats(m);
            for (Id id : fd->markers) {
                if (const auto* d = data_of<MarkerData>(id)) {
                    check_point_anchor(s, m, index, flow, Id(), d->position, true, id, out);
                }
            }
            for (Id id : fd->jumps) {
                if (const auto* d = data_of<JumpData>(id)) {
                    check_point_anchor(s, m, index, flow, Id(), d->position, true, id, out);
                }
            }
            voltas(flow, *fd, m);
            jumps(flow, *fd);
            for (Id id : fd->spanners) {
                const auto* d = data_of<SpannerData>(id);
                if (d == nullptr) {
                    continue;
                }
                if (const auto* pp = std::get_if<PlaybackPassage>(&d->content)) {
                    passage(flow, *fd, m, id, *d, *pp);
                } else if (const auto* br = std::get_if<BarRepeat>(&d->content)) {
                    bar_repeat(*fd, m, id, *d, *br);
                }
            }
        }
    }

    // Library names and identifiers are unique; at most one playback
    // settings object.
    void libraries() {
        auto unique = [&](Slot slot, StaticText label, auto key) {
            std::set<std::string> seen;
            for (Id id : s.children(Id(), slot)) {
                const Object* o = s.find(id);
                if (o == nullptr) {
                    continue;
                }
                const std::string k = key(o->data);
                if (!k.empty() && !seen.insert(k).second) {
                    report(label, id, "name or identifier repeated in a score library");
                }
            }
        };
        unique(Slot::score_text_styles, R073, [](const ObjectData& d) {
            const auto* x = std::get_if<TextStyleData>(&d);
            return x ? x->name : std::string();
        });
        unique(Slot::score_chord_conventions, R078, [](const ObjectData& d) {
            const auto* x = std::get_if<ChordConventionData>(&d);
            return x ? x->name : std::string();
        });
        unique(Slot::score_techniques, R215, [](const ObjectData& d) {
            const auto* x = std::get_if<TechniqueData>(&d);
            return x ? x->identifier : std::string();
        });
        const auto settings = s.children(Id(), Slot::score_playback_settings);
        if (settings.size() > 1) {
            report(R006, settings[1], "more than one playback settings object");
        }
    }
};

// True if the score holds an object of T-M01-06e or a repeat flag (the
// checks have nothing to do otherwise).
bool has_structure(const Score& s) {
    bool any = false;
    s.for_each_object([&](const Object& o) {
        if (any) {
            return;
        }
        if (is_structure(o.data)) {
            any = true;
        } else if (const auto* b = std::get_if<BarData>(&o.data)) {
            any = b->start_repeat || b->end_repeat.has_value();
        } else if (const auto* sp = std::get_if<SpannerData>(&o.data)) {
            any = kind_of(sp->content) >= SpannerKind::volta;
        }
    });
    return any;
}

} // namespace

std::optional<FlowInstant> check_point_anchor(const Score& s, const BarMap& m,
                                              const ContentIndex& index, Id flow, Id staff,
                                              const Anchor& a, bool end_of_bar, Id at,
                                              std::vector<Violation>& out) {
    const auto i = m.index_of(a.bar);
    if (!i) {
        out.push_back({INV013, at, "position's bar is not a bar of the owner's flow"});
        return std::nullopt;
    }
    const Rational duration = m.duration_of(*i);
    if (a.offset.sign() < 0 || a.offset > duration || (!end_of_bar && a.offset == duration) ||
        a.grace_slot > 0) {
        out.push_back({INV013, at, "position's offset or grace slot outside the bar"});
        return std::nullopt;
    }
    auto instant = m.instant(a);
    if (!instant) {
        out.push_back({INV013, at, "position not convertible to flow time"});
        return std::nullopt;
    }
    if (a.grace_slot < 0) {
        std::int32_t graces = 0;
        if (staff.is_valid()) {
            graces = index.grace_positions(flow, staff, instant->flow_time);
        } else if (const Object* fo = s.find(flow)) {
            if (const auto* fd = std::get_if<FlowData>(&fo->data)) {
                for (Id tl : fd->staff_timelines) {
                    const Object* t = s.find(tl);
                    if (const auto* td = t ? std::get_if<StaffTimelineData>(&t->data) : nullptr) {
                        graces = std::max(graces,
                                          index.grace_positions(flow, td->staff, instant->flow_time));
                    }
                }
            }
        }
        if (-a.grace_slot > graces) {
            out.push_back({INV013, at, "grace slot without a grace position"});
            return std::nullopt;
        }
    }
    return *instant;
}

Result<void> check_bar_repeats_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                     const ContentIndex& index, std::span<const Id> spanners,
                                     std::vector<Violation>& out) {
    return guarded<Result<void>>("check_bar_repeats_scope", [&]() -> Result<void> {
        Checker c{s, maps, index, out};
        for (Id id : spanners) {
            const Object* o = s.find(id);
            const auto* d = o ? std::get_if<SpannerData>(&o->data) : nullptr;
            const auto* br = d ? std::get_if<BarRepeat>(&d->content) : nullptr;
            const auto* fd = br ? c.data_of<FlowData>(o->parent) : nullptr;
            auto mit = maps.find(o ? o->parent : Id());
            if (fd == nullptr || mit == maps.end()) {
                continue;
            }
            c.bar_repeat(*fd, mit->second, id, *d, *br);
        }
        return {};
    });
}

Result<void> check_structure(const Score& s, const std::map<Id, BarMap>& maps,
                             const ContentIndex& index, std::vector<Violation>& out) {
    if (!has_structure(s)) {
        return {};
    }
    Checker c{s, maps, index, out};
    c.rationals();
    c.flows();
    c.libraries();
    JM_TRY(check_tempo(s, maps, index, out));
    JM_TRY(check_keys(s, maps, index, out));
    return {};
}

Result<void> check_flow_start_presence(const Score& s, std::vector<Violation>& out) {
    JM_TRY(check_key_presence(s, out));
    return check_tempo_presence(s, out);
}

} // namespace jubelle::model::detail
