// jubelle_model (T-M01-06e): the derived playback order of a flow
// (SPEC-001-R-096), as documented in jubelle/model/structure.h.
#include "jubelle/model/structure.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/time.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <tuple>

namespace jubelle::model {

using core::Result;

namespace {

constexpr std::size_t max_steps = 1000000;

struct VoltaInfo {
    std::size_t first = 0; // first bar index
    std::size_t last = 0;  // last bar index
    const Volta* volta = nullptr;
    std::optional<std::size_t> section_end; // the end-repeat bar of its group
};

struct Order {
    const Score& s;
    const FlowData& fd;
    BarMap map;
    std::vector<const BarData*> bars;
    std::vector<std::size_t> section_start; // per bar with an end repeat
    std::map<std::size_t, VoltaInfo> voltas; // by first bar
    std::map<std::size_t, std::vector<Id>> jumps; // bar index -> jumps, in order

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }

    // The bar index where playback continues at a marker (its bar; the next
    // bar for an end-of-bar marker).
    std::optional<std::size_t> continue_index(Id marker) const {
        const auto* m = data_of<MarkerData>(marker);
        if (m == nullptr) {
            return std::nullopt;
        }
        const auto i = map.index_of(m->position.bar);
        if (!i) {
            return std::nullopt;
        }
        if (!m->position.offset.is_zero() && m->position.offset == map.duration_of(*i)) {
            return *i + 1;
        }
        return *i;
    }

    // The last bar index played before stopping at a marker: its bar when
    // the marker stands inside or at the end of the bar, the bar before when
    // it stands at the bar's start (-1: nothing).
    std::optional<std::int64_t> until_index(Id marker) const {
        const auto* m = data_of<MarkerData>(marker);
        if (m == nullptr) {
            return std::nullopt;
        }
        const auto i = map.index_of(m->position.bar);
        if (!i) {
            return std::nullopt;
        }
        const bool at_start = m->position.offset.is_zero() && m->position.grace_slot == 0;
        return static_cast<std::int64_t>(*i) - (at_start ? 1 : 0);
    }

    void prepare() {
        const std::size_t n = map.size();
        bars.resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            bars[i] = data_of<BarData>(map.bar_at(i));
        }
        // Repeated sections (rule 2).
        section_start.assign(n, 0);
        std::optional<std::size_t> previous_end;
        for (std::size_t e = 0; e < n; ++e) {
            if (bars[e] == nullptr || !bars[e]->end_repeat) {
                continue;
            }
            const std::size_t from = previous_end ? *previous_end + 1 : 0;
            std::optional<std::size_t> explicit_start;
            std::optional<std::size_t> section;
            for (std::size_t k = from; k <= e; ++k) {
                if (bars[k] != nullptr && bars[k]->start_repeat) {
                    explicit_start = k;
                }
                if (bars[k] != nullptr && bars[k]->section_start) {
                    section = k;
                }
            }
            section_start[e] = explicit_start ? *explicit_start : section ? *section : from;
            previous_end = e;
        }
        // Voltas and their groups (rule 3).
        std::vector<VoltaInfo> list;
        for (Id sp : fd.spanners) {
            const auto* d = data_of<SpannerData>(sp);
            const auto* v = d ? std::get_if<Volta>(&d->content) : nullptr;
            if (v == nullptr || d->ends.kind != AnchorKind::time) {
                continue;
            }
            const auto a = map.index_of(d->ends.start.position.bar);
            const auto b = map.index_of(d->ends.end.position.bar);
            if (!a || !b) {
                continue;
            }
            std::size_t last = *b;
            if (d->ends.end.position.offset.is_zero()) {
                if (*b == 0) {
                    continue;
                }
                last = *b - 1;
            }
            if (last < *a) {
                continue;
            }
            list.push_back(VoltaInfo{*a, last, v, std::nullopt});
        }
        std::sort(list.begin(), list.end(),
                  [](const VoltaInfo& x, const VoltaInfo& y) { return x.first < y.first; });
        std::optional<std::size_t> group_end;
        for (std::size_t k = 0; k < list.size(); ++k) {
            const bool continues = k > 0 && list[k].first == list[k - 1].last + 1;
            if (!continues) {
                group_end.reset();
                for (std::size_t b = list[k].first; b <= list[k].last; ++b) {
                    if (bars[b] != nullptr && bars[b]->end_repeat) {
                        group_end = b;
                        break;
                    }
                }
            }
            list[k].section_end = group_end;
            voltas.emplace(list[k].first, list[k]);
        }
        // Jumps (rule 4), in position order.
        std::vector<std::tuple<std::size_t, core::FlowInstant, Id>> js;
        for (Id j : fd.jumps) {
            const auto* jd = data_of<JumpData>(j);
            if (jd == nullptr) {
                continue;
            }
            const auto i = map.index_of(jd->position.bar);
            auto at = map.instant(jd->position);
            if (!i || !at) {
                continue;
            }
            js.emplace_back(*i, *at, j);
        }
        std::sort(js.begin(), js.end());
        for (const auto& [i, at, j] : js) {
            jumps[i].push_back(j);
        }
    }

    Result<std::vector<PlaybackStep>> run() {
        prepare();
        const std::size_t n = map.size();
        std::vector<PlaybackStep> out;
        std::vector<std::int64_t> visits(n, 0);
        std::vector<std::int64_t> taken(n, 0); // repeats taken per end-repeat bar
        bool repeats = true;
        std::set<Id> jumps_taken;
        std::optional<std::int64_t> stop_after; // al Fine, al Segno
        std::optional<std::int64_t> coda_from;  // al Coda: the To Coda bar
        std::optional<std::size_t> coda_to;
        std::size_t i = 0;
        while (i < n) {
            if (auto v = voltas.find(i); v != voltas.end()) {
                std::int64_t pass = 1;
                if (v->second.section_end) {
                    const std::size_t e = *v->second.section_end;
                    pass = repeats ? taken[e] + 1 : bars[e]->end_repeat->play_count;
                }
                const auto& endings = v->second.volta->endings;
                if (!v->second.volta->play ||
                    std::find(endings.begin(), endings.end(), pass) == endings.end()) {
                    i = v->second.last + 1;
                    continue;
                }
            }
            out.push_back(PlaybackStep{map.bar_at(i), ++visits[i]});
            if (out.size() > max_steps) {
                return core::fail(detail::overflow("playback_order: too many bars"));
            }
            const auto here = static_cast<std::int64_t>(i);
            if (stop_after && here == *stop_after) {
                break;
            }
            if (coda_from && here == *coda_from) {
                coda_from.reset();
                if (!coda_to) {
                    break;
                }
                i = *coda_to;
                continue;
            }
            if (bars[i] != nullptr && bars[i]->end_repeat) {
                const EndRepeat& er = *bars[i]->end_repeat;
                if (er.play && repeats && taken[i] + 1 < er.play_count) {
                    ++taken[i];
                    i = section_start[i];
                    continue;
                }
                taken[i] = 0;
            }
            bool jumped = false;
            if (auto js = jumps.find(i); js != jumps.end()) {
                for (Id j : js->second) {
                    const auto* jd = data_of<JumpData>(j);
                    if (jd == nullptr || !jd->play || jumps_taken.count(j) != 0) {
                        continue;
                    }
                    std::size_t target = 0;
                    if (jd->target.is_valid()) {
                        const auto t = continue_index(jd->target);
                        if (!t) {
                            continue; // unresolved (SPEC-001-INV-037 is the validator's)
                        }
                        target = *t;
                    }
                    jumps_taken.insert(j);
                    repeats = jd->play_repeats;
                    std::fill(taken.begin(), taken.end(), 0);
                    stop_after.reset();
                    coda_from.reset();
                    coda_to.reset();
                    if ((jd->ending == JumpEnding::al_fine || jd->ending == JumpEnding::al_segno) &&
                        jd->play_until.is_valid()) {
                        stop_after = until_index(jd->play_until);
                    } else if (jd->ending == JumpEnding::al_coda && jd->play_until.is_valid()) {
                        coda_from = until_index(jd->play_until);
                        if (jd->continue_at.is_valid()) {
                            coda_to = continue_index(jd->continue_at);
                        }
                    }
                    i = target;
                    jumped = true;
                    break;
                }
            }
            if (jumped) {
                continue;
            }
            ++i;
        }
        return out;
    }
};

} // namespace

Result<std::vector<PlaybackStep>> playback_order(const Score& score, Id flow) noexcept {
    const Object* fo = score.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    if (fd == nullptr) {
        return core::fail(detail::precondition_at("playback_order", flow));
    }
    return detail::guarded<Result<std::vector<PlaybackStep>>>(
        "playback_order", [&]() -> Result<std::vector<PlaybackStep>> {
            Order o{score, *fd, BarMap(), {}, {}, {}, {}};
            JM_ASSIGN(o.map, BarMap::build(score, flow));
            return o.run();
        });
}

} // namespace jubelle::model
