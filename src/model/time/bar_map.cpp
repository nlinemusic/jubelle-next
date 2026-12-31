// jubelle_model (T-M01-06c): meter arithmetic (SPEC-001-R-032) and the
// derived bar map (SPEC-001-R-029, R-030, R-039, R-040).
#include "jubelle/model/time.h"

#include "../organisation/errors.h"
#include "../organisation/score_internal.h"

#include <algorithm>
#include <limits>

namespace jubelle::model {

using core::Result;

namespace {

Result<Rational> integer(std::int64_t v) {
    return Rational::from_integer(v);
}

// floor(r) for r >= 0.
std::int64_t floor_nonnegative(Rational r) noexcept {
    return r.num() / r.den();
}

// The index of a bar in a sorted (bar ID, index) list.
std::optional<std::size_t> index_in(const std::vector<std::pair<Id, std::size_t>>& ids, Id bar) noexcept {
    auto it = std::lower_bound(ids.begin(), ids.end(), std::make_pair(bar, std::size_t{0}),
                               [](const auto& a, const auto& b) { return a.first < b.first; });
    if (it == ids.end() || it->first != bar) {
        return std::nullopt;
    }
    return it->second;
}

// The meter in force at a bar index of a sorted (bar index, meter) list.
const Meter* meter_in(const std::vector<std::pair<std::size_t, Meter>>& meters, std::size_t index) noexcept {
    auto it = std::upper_bound(meters.begin(), meters.end(), index,
                               [](std::size_t i, const auto& e) { return i < e.first; });
    if (it == meters.begin()) {
        return nullptr;
    }
    // The first listed among several at the same bar.
    auto first = std::prev(it);
    while (first != meters.begin() && std::prev(first)->first == first->first) {
        --first;
    }
    return &first->second;
}

} // namespace

// --- Meters -------------------------------------------------------------------------

Result<Rational> meter_bar_duration(const Meter& meter) noexcept {
    if (meter.groups.empty() || meter.groups.front().numerators.empty() ||
        meter.groups.front().denominator < 1) {
        return core::fail(detail::precondition("meter_bar_duration"));
    }
    const MeterGroup& g = meter.groups.front();
    std::int64_t sum = 0;
    for (std::int64_t n : g.numerators) {
        if (!detail::checked_add(sum, n, sum)) {
            return core::fail(detail::overflow("meter_bar_duration"));
        }
    }
    return Rational::make(sum, g.denominator);
}

Result<std::vector<Rational>> meter_beats(const Meter& meter) noexcept {
    return detail::guarded<Result<std::vector<Rational>>>(
        "meter_beats", [&]() -> Result<std::vector<Rational>> {
            Rational bar;
            JM_ASSIGN(bar, meter_bar_duration(meter));
            if (!meter.beats.empty()) {
                return std::vector<Rational>(meter.beats);
            }
            if (meter.open) {
                return std::vector<Rational>{bar};
            }
            const MeterGroup& g = meter.groups.front();
            std::vector<Rational> out;
            if (g.numerators.size() > 1) {
                for (std::int64_t n : g.numerators) {
                    Rational b;
                    JM_ASSIGN(b, Rational::make(n, g.denominator));
                    out.push_back(b);
                }
                return out;
            }
            const std::int64_t n = g.numerators.front();
            const bool compound = n > 3 && n % 3 == 0;
            Rational unit;
            JM_ASSIGN(unit, Rational::make(compound ? 3 : 1, g.denominator));
            const std::int64_t count = compound ? n / 3 : n;
            // A pathological numerator would make a huge list; the bar
            // duration is exact, so cap the list and let the last beat
            // absorb the rest.
            constexpr std::int64_t cap = 4096;
            if (count > cap) {
                return core::fail(detail::overflow("meter_beats: too many beats"));
            }
            out.assign(static_cast<std::size_t>(count), unit);
            return out;
        });
}

// --- Bar map ----------------------------------------------------------------------------

const BarMap::Data& BarMap::empty_data() noexcept {
    static const Data empty;
    return empty;
}

bool BarMap::reads(Id id) const noexcept {
    const Data& m = d();
    if (!data_ || id == m.flow) {
        return data_ != nullptr;
    }
    auto it = std::lower_bound(m.ids.begin(), m.ids.end(), std::make_pair(id, std::size_t{0}),
                               [](const auto& a, const auto& b) { return a.first < b.first; });
    return (it != m.ids.end() && it->first == id) ||
           std::binary_search(m.meter_entries.begin(), m.meter_entries.end(), id);
}

Result<BarMap> BarMap::build(const Score& score, Id flow) noexcept {
    // T-M01-15: the map kept with the Score, if any (detail::ScoreAccess).
    if (const BarMap* kept = detail::ScoreAccess::kept_bar_map(score, flow)) {
        return *kept;
    }
    return compute(score, flow);
}

Result<BarMap> BarMap::compute(const Score& score, Id flow) noexcept {
    return detail::guarded<Result<BarMap>>("bar_map.build", [&]() -> Result<BarMap> {
        ObjectRef fo = score.find(flow);
        const auto* fd = fo ? fo->get_if<FlowData>() : nullptr;
        if (fd == nullptr) {
            return core::fail(detail::precondition_at("bar_map: not a flow", flow));
        }
        auto built = std::make_shared<Data>();
        Data& m = *built;
        m.flow = flow;
        m.starts.push_back(Rational());
        std::vector<const BarData*> data;
        for (Id b : fd->bars) {
            ObjectRef bo = score.find(b);
            const auto* bd = bo ? bo->get_if<BarData>() : nullptr;
            if (bd == nullptr) {
                return core::fail(detail::precondition_at("bar_map: missing bar", b));
            }
            Rational end;
            JM_ASSIGN(end, m.starts.back().add(bd->actual_duration));
            m.ids.emplace_back(b, m.bars.size());
            m.bars.push_back(b);
            m.starts.push_back(end);
            data.push_back(bd);
        }
        std::sort(m.ids.begin(), m.ids.end());
        m.meter_entries = fd->meter_changes;
        std::sort(m.meter_entries.begin(), m.meter_entries.end());
        for (Id c : fd->meter_changes) {
            ObjectRef co = score.find(c);
            const auto* cd = co ? co->get_if<MeterChangeData>() : nullptr;
            if (cd == nullptr) {
                continue;
            }
            if (auto at = index_in(m.ids, cd->position.bar)) {
                m.meters.emplace_back(*at, cd->meter);
            }
        }
        // By bar index; for two changes at one bar (SPEC-001-INV-012
        // violated) the first listed is in force.
        std::stable_sort(m.meters.begin(), m.meters.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        std::int64_t counter = 1;
        for (std::size_t i = 0; i < data.size(); ++i) {
            if (data[i]->numbering_restart) {
                counter = *data[i]->numbering_restart;
            }
            if (data[i]->counts_for_numbering) {
                m.numbers.emplace_back(counter);
                if (counter < std::numeric_limits<std::int64_t>::max()) {
                    ++counter;
                }
            } else {
                m.numbers.emplace_back(std::nullopt);
            }
            m.texts.push_back(data[i]->display_text);
            bool pickup = false;
            if (i == 0 && data[i]->irregular && !data[i]->counts_for_numbering) {
                if (const Meter* meter = meter_in(m.meters, 0); meter != nullptr && !meter->open) {
                    auto nominal = meter_bar_duration(*meter);
                    pickup = nominal && data[i]->actual_duration < *nominal;
                }
            }
            m.pickup.push_back(pickup);
        }
        BarMap out;
        out.data_ = std::move(built);
        return out;
    });
}

std::optional<std::size_t> BarMap::index_of(Id bar) const noexcept {
    return index_in(d().ids, bar);
}

Rational BarMap::duration_of(std::size_t index) const noexcept {
    // Cannot overflow: the difference of two prefix sums is a stored duration.
    const Data& m = d();
    return m.starts[index + 1].subtract(m.starts[index]).value();
}

const Meter* BarMap::meter_at(std::size_t index) const noexcept {
    return meter_in(d().meters, index);
}

Result<Rational> BarMap::flow_time(const Anchor& position) const noexcept {
    const auto index = index_of(position.bar);
    if (!index) {
        return core::fail(detail::precondition_at("flow_time: bar not in the flow", position.bar));
    }
    if (position.offset.sign() < 0 || position.offset > duration_of(*index)) {
        return core::fail(detail::precondition_at("flow_time: offset outside the bar", position.bar));
    }
    return d().starts[*index].add(position.offset);
}

Result<core::FlowInstant> BarMap::instant(const Anchor& position) const noexcept {
    Rational t;
    JM_ASSIGN(t, flow_time(position));
    return core::FlowInstant{t, position.grace_slot};
}

Result<Anchor> BarMap::position_at(Rational time) const noexcept {
    if (d().bars.empty() || time.sign() < 0 || time > length()) {
        return core::fail(detail::precondition("position_at: outside the flow"));
    }
    if (time == length()) {
        const std::size_t last = d().bars.size() - 1;
        return Anchor{d().bars[last], duration_of(last), 0};
    }
    // The bar whose half-open interval [start, end) contains the time.
    auto it = std::upper_bound(d().starts.begin(), d().starts.end() - 1, time);
    const auto index = static_cast<std::size_t>(std::distance(d().starts.begin(), it)) - 1;
    Rational offset;
    JM_ASSIGN(offset, time.subtract(d().starts[index]));
    return Anchor{d().bars[index], offset, 0};
}

Result<BarBeat> BarMap::bar_and_beat(const Anchor& position) const noexcept {
    return detail::guarded<Result<BarBeat>>("bar_and_beat", [&]() -> Result<BarBeat> {
        JM_TRY(flow_time(position));
        const std::size_t index = *index_of(position.bar);
        BarBeat out{d().numbers[index], d().texts[index], 1, position.offset};
        const Meter* meter = meter_at(index);
        if (meter == nullptr || meter->open) {
            return out;
        }
        std::vector<Rational> beats;
        JM_ASSIGN(beats, meter_beats(*meter));
        Rational total;
        JM_ASSIGN(total, meter_bar_duration(*meter));
        Rational pos = position.offset;
        if (d().pickup[index]) {
            // Counted from the bar's end: shift by the missing part.
            Rational missing;
            JM_ASSIGN(missing, total.subtract(duration_of(index)));
            JM_ASSIGN(pos, pos.add(missing));
        }
        // Whole cycles of the grouping (an irregular bar longer than its
        // meter repeats the grouping).
        std::int64_t beat = 1;
        if (pos >= total) {
            Rational cycles_r;
            JM_ASSIGN(cycles_r, pos.divide(total));
            const std::int64_t cycles = floor_nonnegative(cycles_r);
            Rational skip;
            JM_ASSIGN(skip, integer(cycles));
            JM_ASSIGN(skip, skip.multiply(total));
            JM_ASSIGN(pos, pos.subtract(skip));
            const auto per = static_cast<std::int64_t>(beats.size());
            if (cycles > (std::numeric_limits<std::int64_t>::max() - 1) / per) {
                return core::fail(detail::overflow("bar_and_beat"));
            }
            beat += cycles * per;
        }
        for (const Rational& b : beats) {
            if (pos < b) {
                break;
            }
            JM_ASSIGN(pos, pos.subtract(b));
            ++beat;
        }
        out.beat = beat;
        out.beat_offset = pos;
        return out;
    });
}

// --- The bar maps kept with a Score (T-M01-15) ------------------------------------------

const BarMap* detail::ScoreAccess::kept_bar_map(const Score& s, Id flow) noexcept {
    if (!s.bar_maps_) {
        return nullptr;
    }
    for (const auto& [id, map] : s.bar_maps_->maps) {
        if (id == flow) {
            return &map;
        }
    }
    return nullptr;
}

void detail::ScoreAccess::forget_bar_maps(Score& s, Id id) noexcept {
    if (!s.bar_maps_) {
        return;
    }
    const auto& maps = s.bar_maps_->maps;
    if (std::none_of(maps.begin(), maps.end(), [&](const auto& e) { return e.second.reads(id); })) {
        return;
    }
    try {
        auto kept = std::make_shared<BarMapCache>();
        for (const auto& e : maps) {
            if (!e.second.reads(id)) {
                kept->maps.push_back(e);
            }
        }
        if (kept->maps.empty()) {
            s.bar_maps_.reset();
        } else {
            s.bar_maps_ = std::move(kept);
        }
    } catch (...) {
        s.bar_maps_.reset(); // nothing kept: every map is built again
    }
}

void detail::ScoreAccess::keep_bar_maps(Score& s) noexcept {
    try {
        std::shared_ptr<BarMapCache> next;
        for (Id flow : s.children(Id(), Slot::score_flows)) {
            if (kept_bar_map(s, flow) != nullptr) {
                continue;
            }
            auto map = BarMap::compute(s, flow);
            if (!map) {
                continue;
            }
            if (!next) {
                next = std::make_shared<BarMapCache>();
                if (s.bar_maps_) {
                    next->maps = s.bar_maps_->maps;
                }
            }
            next->maps.emplace_back(flow, std::move(map).value());
        }
        if (next) {
            s.bar_maps_ = std::move(next);
        }
    } catch (...) {
        // Keeping is an optimisation only: the maps stay as they were.
    }
}

Result<bool> has_pickup(const Score& score, Id flow) noexcept {
    BarMap m;
    JM_ASSIGN(m, BarMap::build(score, flow));
    return m.size() > 0 && m.is_pickup(0);
}

} // namespace jubelle::model
