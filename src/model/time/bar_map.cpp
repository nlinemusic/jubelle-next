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

Result<BarMap> BarMap::build(const Score& score, Id flow) noexcept {
    return detail::guarded<Result<BarMap>>("bar_map.build", [&]() -> Result<BarMap> {
        const Object* fo = score.find(flow);
        const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
        if (fd == nullptr) {
            return core::fail(detail::precondition_at("bar_map: not a flow", flow));
        }
        BarMap m;
        m.flow_ = flow;
        m.starts_.push_back(Rational());
        std::vector<const BarData*> data;
        for (Id b : fd->bars) {
            const Object* bo = score.find(b);
            const auto* bd = bo ? std::get_if<BarData>(&bo->data) : nullptr;
            if (bd == nullptr) {
                return core::fail(detail::precondition_at("bar_map: missing bar", b));
            }
            Rational end;
            JM_ASSIGN(end, m.starts_.back().add(bd->actual_duration));
            m.ids_.emplace_back(b, m.bars_.size());
            m.bars_.push_back(b);
            m.starts_.push_back(end);
            data.push_back(bd);
        }
        std::sort(m.ids_.begin(), m.ids_.end());
        for (Id c : fd->meter_changes) {
            const Object* co = score.find(c);
            const auto* cd = co ? std::get_if<MeterChangeData>(&co->data) : nullptr;
            if (cd == nullptr) {
                continue;
            }
            if (auto at = m.index_of(cd->position.bar)) {
                m.meters_.emplace_back(*at, cd->meter);
            }
        }
        // By bar index; for two changes at one bar (SPEC-001-INV-012
        // violated) the first listed is in force.
        std::stable_sort(m.meters_.begin(), m.meters_.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        std::int64_t counter = 1;
        for (std::size_t i = 0; i < data.size(); ++i) {
            if (data[i]->numbering_restart) {
                counter = *data[i]->numbering_restart;
            }
            if (data[i]->counts_for_numbering) {
                m.numbers_.emplace_back(counter);
                if (counter < std::numeric_limits<std::int64_t>::max()) {
                    ++counter;
                }
            } else {
                m.numbers_.emplace_back(std::nullopt);
            }
            m.texts_.push_back(data[i]->display_text);
            bool pickup = false;
            if (i == 0 && data[i]->irregular && !data[i]->counts_for_numbering) {
                if (const Meter* meter = m.meter_at(0); meter != nullptr && !meter->open) {
                    auto nominal = meter_bar_duration(*meter);
                    pickup = nominal && data[i]->actual_duration < *nominal;
                }
            }
            m.pickup_.push_back(pickup);
        }
        return m;
    });
}

std::optional<std::size_t> BarMap::index_of(Id bar) const noexcept {
    auto it = std::lower_bound(ids_.begin(), ids_.end(), std::make_pair(bar, std::size_t{0}),
                               [](const auto& a, const auto& b) { return a.first < b.first; });
    if (it == ids_.end() || it->first != bar) {
        return std::nullopt;
    }
    return it->second;
}

Rational BarMap::duration_of(std::size_t index) const noexcept {
    // Cannot overflow: the difference of two prefix sums is a stored duration.
    return starts_[index + 1].subtract(starts_[index]).value();
}

const Meter* BarMap::meter_at(std::size_t index) const noexcept {
    auto it = std::upper_bound(meters_.begin(), meters_.end(), index,
                               [](std::size_t i, const auto& e) { return i < e.first; });
    if (it == meters_.begin()) {
        return nullptr;
    }
    // The first listed among several at the same bar.
    auto first = std::prev(it);
    while (first != meters_.begin() && std::prev(first)->first == first->first) {
        --first;
    }
    return &first->second;
}

Result<Rational> BarMap::flow_time(const Anchor& position) const noexcept {
    const auto index = index_of(position.bar);
    if (!index) {
        return core::fail(detail::precondition_at("flow_time: bar not in the flow", position.bar));
    }
    if (position.offset.sign() < 0 || position.offset > duration_of(*index)) {
        return core::fail(detail::precondition_at("flow_time: offset outside the bar", position.bar));
    }
    return starts_[*index].add(position.offset);
}

Result<core::FlowInstant> BarMap::instant(const Anchor& position) const noexcept {
    Rational t;
    JM_ASSIGN(t, flow_time(position));
    return core::FlowInstant{t, position.grace_slot};
}

Result<Anchor> BarMap::position_at(Rational time) const noexcept {
    if (bars_.empty() || time.sign() < 0 || time > length()) {
        return core::fail(detail::precondition("position_at: outside the flow"));
    }
    if (time == length()) {
        const std::size_t last = bars_.size() - 1;
        return Anchor{bars_[last], duration_of(last), 0};
    }
    // The bar whose half-open interval [start, end) contains the time.
    auto it = std::upper_bound(starts_.begin(), starts_.end() - 1, time);
    const auto index = static_cast<std::size_t>(std::distance(starts_.begin(), it)) - 1;
    Rational offset;
    JM_ASSIGN(offset, time.subtract(starts_[index]));
    return Anchor{bars_[index], offset, 0};
}

Result<BarBeat> BarMap::bar_and_beat(const Anchor& position) const noexcept {
    return detail::guarded<Result<BarBeat>>("bar_and_beat", [&]() -> Result<BarBeat> {
        JM_TRY(flow_time(position));
        const std::size_t index = *index_of(position.bar);
        BarBeat out{numbers_[index], texts_[index], 1, position.offset};
        const Meter* meter = meter_at(index);
        if (meter == nullptr || meter->open) {
            return out;
        }
        std::vector<Rational> beats;
        JM_ASSIGN(beats, meter_beats(*meter));
        Rational total;
        JM_ASSIGN(total, meter_bar_duration(*meter));
        Rational pos = position.offset;
        if (pickup_[index]) {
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

Result<bool> has_pickup(const Score& score, Id flow) noexcept {
    BarMap m;
    JM_ASSIGN(m, BarMap::build(score, flow));
    return m.size() > 0 && m.is_pickup(0);
}

} // namespace jubelle::model
