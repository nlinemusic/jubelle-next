// The metrical hierarchy (SPEC-021-R-068) and the writing of one segment as
// notated values (R-069 to R-072), T-M02-02. Pure functions of exact
// rationals: no model access.
#include "jubelle/editing/rhythm.h"

#include "rhythm_internal.h"

#include <algorithm>
#include <limits>

namespace jubelle::editing::rhythm {

using namespace detail;
using core::BaseValue;

namespace {

// The level-3 subdivision of a beat: two halves of a plain value, three
// thirds of a dotted one (R-068 level 3); any other length is divided into
// its denominator units. [confirm] R-068 names only the two- and
// three-part cases; the third rule keeps stored beat groupings such as 5/8
// subdividable.
Rational level3(Rational beat) {
    if (power_of_two(beat.num())) return div(beat, rat(2));
    if (beat.num() % 3 == 0 && power_of_two(beat.num() / 3)) return div(beat, rat(3));
    return rat(1, beat.den());
}

std::optional<BaseValue> base_of(Rational duration) {
    static constexpr BaseValue order[] = {BaseValue::maxima, BaseValue::longa,  BaseValue::breve,
                                          BaseValue::whole,  BaseValue::half,   BaseValue::quarter,
                                          BaseValue::eighth, BaseValue::n16th,  BaseValue::n32nd,
                                          BaseValue::n64th,  BaseValue::n128th, BaseValue::n256th,
                                          BaseValue::n512th, BaseValue::n1024th};
    Rational d = rat(8);
    for (BaseValue b : order) {
        if (d == duration) return b;
        d = div(d, rat(2));
    }
    return std::nullopt;
}

// The conventional grouping of a tuplet's `actual` units (R-069 item 3).
std::vector<std::int64_t> tuplet_grouping(std::int64_t actual, std::int64_t normal, model::NoteValue unit) {
    if (actual == 6 && normal == 4 && unit.base == BaseValue::eighth && unit.dots == 0) return {3, 3};
    if (actual == 3) return {3};
    if (actual == 5) return {3, 2};
    if (actual == 7) return {2, 2, 3}; // [confirm] R-069 item 3
    std::vector<std::int64_t> g;
    if (actual % 2 == 0) {
        for (std::int64_t i = 0; i < actual; i += 2) g.push_back(2);
        return g;
    }
    // [confirm] other odd counts: threes if divisible by three, otherwise
    // twos ending with a three.
    if (actual % 3 == 0) {
        for (std::int64_t i = 0; i < actual; i += 3) g.push_back(3);
        return g;
    }
    for (std::int64_t i = 0; i + 3 < actual; i += 2) g.push_back(2);
    g.push_back(3);
    return g;
}

} // namespace

// --- Options --------------------------------------------------------------------

Options Options::from_preferences(const std::map<std::string, std::string>& p) {
    Options o;
    auto flag = [&](const char* key, auto apply) {
        auto it = p.find(key);
        if (it == p.end()) return;
        if (it->second == "on" || it->second == "true" || it->second == "1") apply(true);
        else if (it->second == "off" || it->second == "false" || it->second == "0") apply(false);
    };
    if (auto it = p.find("rhythm.maxDots"); it != p.end() && it->second.size() == 1 &&
                                            it->second[0] >= '0' && it->second[0] <= '4')
        o.max_dots = it->second[0] - '0';
    flag("rhythm.allowCentralSyncopation", [&](bool v) { o.central_syncopation = v; });
    flag("rhythm.splitAtHalfBar", [&](bool v) { o.split_at_half_bar = v; });
    flag("rhythm.preferDottedOverTie", [&](bool v) { o.prefer_dotted_over_tie = v; });
    flag("rhythm.allowDottedAcrossHalfBar", [&](bool v) { o.dotted_across_half_bar = v; });
    if (auto it = p.find("secondaryVoiceFill"); it != p.end()) o.secondary_fill_spaces = it->second == "spaces";
    return o;
}

// --- Hierarchy --------------------------------------------------------------------

namespace {

std::int64_t gcd64(std::int64_t a, std::int64_t b) {
    while (b != 0) {
        const std::int64_t t = a % b;
        a = b;
        b = t;
    }
    return a < 0 ? -a : a;
}

} // namespace

// Integer ticks: D = lcm of every denominator x 8192, so that every level
// down to the shortest notated value is a whole number of ticks.
core::Result<void> Hierarchy::make_ticks() noexcept {
    std::int64_t l = 1;
    bool overflow = false;
    auto take = [&](Rational x) {
        const std::int64_t g = gcd64(l, x.den());
        const std::int64_t f = x.den() / g;
        if (l > (std::int64_t{1} << 30) / f) overflow = true;
        else l *= f;
    };
    take(length_);
    take(full_);
    take(shift_);
    for (Rational p : level1_) take(p);
    for (const Beat& b : beats_) {
        take(b.start);
        take(b.length);
        take(b.unit3);
    }
    for (const auto& [a, len] : pairs_) {
        take(a);
        take(len);
    }
    if (overflow) return core::fail(core::ErrorCode::model_overflow);
    d_ = l * 8192;
    min_t_ = d_ / 1024;
    auto t = [&](Rational x) { return x.num() * (d_ / x.den()); };
    if (full_ > Rational::integer(64)) return core::fail(core::ErrorCode::model_overflow);
    length_t_ = t(length_);
    full_t_ = t(full_);
    shift_t_ = t(shift_);
    level1_t_.clear();
    for (Rational p : level1_) level1_t_.push_back(t(p));
    beats_t_.clear();
    for (const Beat& b : beats_) beats_t_.push_back(BeatTicks{t(b.start), t(b.length), t(b.unit3)});
    pairs_t_.clear();
    for (const auto& [a, len] : pairs_) {
        const std::int64_t at = t(a) - shift_t_;
        if (at >= 0 && at + t(len) <= length_t_) pairs_t_.push_back({at, t(len)});
    }
    return {};
}

core::Result<Hierarchy> Hierarchy::for_bar(const model::Meter& meter, Rational length,
                                           BarShape shape) noexcept {
    try {
        if (length.sign() <= 0) return core::fail(core::ErrorCode::model_precondition);
        Hierarchy h;
        h.length_ = length;
        if (meter.open) {
            // R-068: only level 0 and level-3 subdivisions of a quarter.
            h.full_ = length;
            h.beats_.push_back(Beat{Rational(), length, rat(1, 4)});
            h.regular_ = false;
            {
            auto made = h.make_ticks();
            if (!made) return core::fail(made.error());
            return h;
        }
        }
        auto full = model::meter_bar_duration(meter);
        if (!full) return core::fail(full.error());
        auto beats = model::meter_beats(meter);
        if (!beats) return core::fail(beats.error());
        if (beats->empty() || meter.groups.empty()) return core::fail(core::ErrorCode::model_precondition);
        const bool equal = std::all_of(beats->begin(), beats->end(),
                                       [&](Rational b) { return b == beats->front(); });
        if (!(shape == BarShape::pickup && length < *full) && (shape != BarShape::regular || length != *full)) {
            // R-068: an irregular bar counts beats of the meter's beat unit
            // from its start; an incomplete last beat is a weak group of its
            // own. [confirm] the beat unit of a meter with unequal beats is
            // one denominator unit.
            h.full_ = length;
            h.regular_ = false;
            const Rational unit = equal ? beats->front() : rat(1, meter.groups.front().denominator);
            h.compound_ = equal && unit.num() % 3 == 0;
            for (Rational at; at < length; at = add(at, unit)) {
                const Rational len = std::min(unit, sub(length, at));
                h.beats_.push_back(Beat{at, len, level3(len)});
            }
            {
            auto made = h.make_ticks();
            if (!made) return core::fail(made.error());
            return h;
        }
        }
        h.full_ = *full;
        if (length < *full) h.shift_ = sub(*full, length); // a pickup: the end of a full bar
        Rational at;
        for (Rational b : *beats) {
            h.beats_.push_back(Beat{at, b, level3(b)});
            at = add(at, b);
        }
        if (at != *full) return core::fail(core::ErrorCode::model_precondition);
        const model::MeterGroup& group = meter.groups.front();
        const std::size_t n = beats->size();
        h.compound_ = equal && beats->front().num() % 3 == 0;
        if (group.numerators.size() > 1) {
            // Additive: level 1 = the groups of the signature.
            Rational g;
            for (std::size_t i = 0; i + 1 < group.numerators.size(); ++i) {
                g = add(g, rat(group.numerators[i], group.denominator));
                h.level1_.push_back(g);
            }
        } else if (equal && (n == 2 || n == 4)) {
            const Rational half = div(*full, rat(2));
            h.level1_.push_back(half);
            h.quadruple_ = n == 4;
            h.pairs_.push_back({Rational(), *full});
            if (n == 4) {
                h.pairs_.push_back({Rational(), half});
                h.pairs_.push_back({half, half});
            }
        } else {
            // Triple and other counts: level 1 = level 2. [confirm] R-068
            // names triple meters; five and seven beats (5/4, 7/8 without a
            // stored grouping) are treated the same way.
            for (std::size_t i = 1; i < n; ++i) h.level1_.push_back(h.beats_[i].start);
            h.simple_triple_ = n == 3 && equal && !h.compound_;
        }
        {
            auto made = h.make_ticks();
            if (!made) return core::fail(made.error());
            return h;
        }
    } catch (const ArithmeticError& e) {
        return core::fail(e.code);
    } catch (const std::bad_alloc&) {
        return core::fail(core::ErrorCode::memory_nomem);
    }
}

core::Result<Hierarchy> Hierarchy::for_tuplet(std::int64_t actual, std::int64_t normal,
                                              model::NoteValue unit) noexcept {
    try {
        if (actual < 1 || normal < 1) return core::fail(core::ErrorCode::model_precondition);
        auto u = model::plain_duration(unit);
        if (!u) return core::fail(u.error());
        Hierarchy h;
        h.in_tuplet_ = true;
        h.regular_ = false;
        h.length_ = h.full_ = times(*u, actual);
        for (std::int64_t i = 0; i < actual; ++i) h.beats_.push_back(Beat{times(*u, i), *u, level3(*u)});
        std::int64_t at = 0;
        const auto groups = tuplet_grouping(actual, normal, unit);
        for (std::size_t i = 0; i + 1 < groups.size(); ++i) {
            at += groups[i];
            h.level1_.push_back(times(*u, at));
        }
        {
            auto made = h.make_ticks();
            if (!made) return core::fail(made.error());
            return h;
        }
    } catch (const ArithmeticError& e) {
        return core::fail(e.code);
    } catch (const std::bad_alloc&) {
        return core::fail(core::ErrorCode::memory_nomem);
    }
}

std::int64_t Hierarchy::ticks(Rational x) const noexcept {
    if (x.sign() < 0 || d_ % x.den() != 0) return -1;
    const std::int64_t f = d_ / x.den();
    if (x.num() > std::numeric_limits<std::int64_t>::max() / f) return -1;
    return x.num() * f;
}

int Hierarchy::strength_ticks(std::int64_t offset) const noexcept {
    const std::int64_t y = offset + shift_t_;
    if (y == 0 || y == full_t_) return 0;
    if (std::binary_search(level1_t_.begin(), level1_t_.end(), y)) return 1;
    auto it = std::upper_bound(beats_t_.begin(), beats_t_.end(), y,
                               [](std::int64_t v, const BeatTicks& b) { return v < b.start; });
    if (it == beats_t_.begin()) return no_point;
    const BeatTicks& beat = *(it - 1);
    if (y == beat.start) return 2;
    if (y > beat.start + beat.length) return no_point;
    const std::int64_t r = y - beat.start;
    int k = 3;
    for (std::int64_t u = beat.unit3; u >= min_t_ && u > 0; ++k) {
        if (r % u == 0) return k;
        if (u % 2 != 0) break;
        u /= 2;
    }
    return no_point;
}

std::int64_t Hierarchy::strongest_inside_ticks(std::int64_t from, std::int64_t to) const noexcept {
    const std::int64_t y0 = from + shift_t_, y1 = to + shift_t_;
    for (std::int64_t p : level1_t_)
        if (p > y0 && p < y1) return p - shift_t_;
    for (const BeatTicks& b : beats_t_)
        if (b.start > y0 && b.start < y1) return b.start - shift_t_;
    auto it = std::upper_bound(beats_t_.begin(), beats_t_.end(), y0,
                               [](std::int64_t v, const BeatTicks& b) { return v < b.start; });
    if (it == beats_t_.begin()) return -1;
    const BeatTicks& beat = *(it - 1);
    const std::int64_t r = y0 - beat.start;
    for (std::int64_t u = beat.unit3; u >= min_t_ && u > 0;) {
        const std::int64_t p = beat.start + (r / u + 1) * u;
        if (p < y1) return p - shift_t_;
        if (u % 2 != 0) break;
        u /= 2;
    }
    return -1;
}

std::int64_t Hierarchy::half_bar_ticks() const noexcept {
    if (!quadruple_) return -1;
    const std::int64_t h = full_t_ / 2 - shift_t_;
    return h < 0 || h >= length_t_ ? -1 : h;
}

std::pair<std::int64_t, std::int64_t> Hierarchy::beat_at_ticks(std::int64_t offset) const noexcept {
    const std::int64_t y = offset + shift_t_;
    auto it = std::upper_bound(beats_t_.begin(), beats_t_.end(), y,
                               [](std::int64_t v, const BeatTicks& b) { return v < b.start; });
    if (it == beats_t_.begin()) return {0, 0};
    return {(it - 1)->start - shift_t_, (it - 1)->length};
}

std::pair<std::int64_t, std::int64_t> Hierarchy::second_beat_ticks() const noexcept {
    if (!simple_triple_ || beats_t_.size() != 3) return {-1, 0};
    return {beats_t_[1].start - shift_t_, beats_t_[1].length};
}

int Hierarchy::strength(Rational offset) const {
    const std::int64_t t = ticks(offset);
    return t < 0 ? no_point : strength_ticks(t);
}

std::optional<Rational> Hierarchy::strongest_inside(Rational from, Rational to) const {
    // Grid points strictly inside (from, to): from rounded down, to rounded up.
    const Rational a = mul(from, rat(d_)), b = mul(to, rat(d_));
    const std::int64_t a_t = floor_div(a, rat(1));
    std::int64_t b_t = floor_div(b, rat(1));
    if (!b.is_integer()) ++b_t;
    const std::int64_t p = strongest_inside_ticks(a_t, b_t);
    if (p < 0) return std::nullopt;
    return rat(p, d_);
}

std::optional<Rational> Hierarchy::half_bar() const {
    if (!quadruple_) return std::nullopt;
    const Rational h = sub(div(full_, rat(2)), shift_);
    if (h.sign() < 0 || h >= length_) return std::nullopt;
    return h;
}

std::pair<Rational, Rational> Hierarchy::beat_at(Rational offset) const {
    const Rational y = add(offset, shift_);
    auto it = std::upper_bound(beats_.begin(), beats_.end(), y,
                               [](Rational v, const Beat& b) { return v < b.start; });
    if (it == beats_.begin()) return {Rational(), Rational()};
    return {sub((it - 1)->start, shift_), (it - 1)->length};
}

std::optional<std::pair<Rational, Rational>> Hierarchy::second_beat() const {
    if (!simple_triple_ || beats_.size() != 3) return std::nullopt;
    return std::pair{sub(beats_[1].start, shift_), beats_[1].length};
}

// --- Single values and the permission rules -----------------------------------------

std::optional<NotatedValue> single_value(Rational length, int max_dots) {
    if (length.sign() <= 0) return std::nullopt;
    max_dots = std::clamp(max_dots, 0, NotatedValue::max_dots);
    for (int d = 0; d <= max_dots; ++d) {
        // length = base x (2^(d+1) - 1) / 2^d
        const std::int64_t p = std::int64_t{1} << d;
        const Rational base = div(times(length, p), rat(2 * p - 1));
        if (auto b = base_of(base)) {
            auto v = NotatedValue::make(*b, d);
            if (v) return *v;
        }
    }
    return std::nullopt;
}

namespace {

// A candidate value in ticks.
struct TickValue {
    std::int64_t length = 0, base = 0;
    NotatedValue value = NotatedValue::make(BaseValue::quarter, 0).value();
};

int log2_exact(std::int64_t q) {
    int k = 0;
    while (q > 1) {
        q >>= 1;
        ++k;
    }
    return k;
}

// The single value of `len` ticks with at most max_dots dots (R-069 item 1).
std::optional<TickValue> single_ticks(const Hierarchy& h, std::int64_t len, int max_dots) {
    const std::int64_t d = h.ticks_per_whole();
    max_dots = std::clamp(max_dots, 0, NotatedValue::max_dots);
    for (int dots = 0; dots <= max_dots; ++dots) {
        const std::int64_t p = std::int64_t{1} << dots;
        const std::int64_t num = len * p, den = 2 * p - 1;
        if (num % den != 0) continue;
        const std::int64_t base = num / den;
        if ((base * 1024) % d != 0) continue;
        const std::int64_t q = base * 1024 / d; // 1 = a 1024th ... 8192 = a maxima
        if (!power_of_two(q) || q > 8192) continue;
        auto v = NotatedValue::make(static_cast<BaseValue>(13 - log2_exact(q)), dots);
        if (v) return TickValue{len, base, *v};
    }
    return std::nullopt;
}

bool rule_a(const Hierarchy& h, std::int64_t s, std::int64_t e) {
    const int ks = h.strength_ticks(s);
    if (ks == no_point) return false;
    const std::int64_t p = h.strongest_inside_ticks(s, e);
    return p < 0 || h.strength_ticks(p) > ks;
}

// R-070 (b), read as: a dotted value starting on a point of strength k (a
// beat or stronger counts as the beat level) whose undotted part ends on a
// point of that level, and which crosses no point stronger than its start,
// except the half-bar of a quadruple meter from beat 2 when the options
// allow it. [confirm] R-070 (b) says the undotted part ends on the *next*
// beat; a dotted half on beat 2 of 4/4, which R-070 (b) permits with
// allowDottedAcrossHalfBar on, ends its undotted part on beat 4, so any beat
// is accepted. "One level down" is read so that a dotted value never hides
// a beat (a dotted eighth on the "and" of a beat is written tied).
bool rule_b(const Hierarchy& h, const Options& o, std::int64_t s, const TickValue& v) {
    if (v.value.dots() == 0 || !o.prefer_dotted_over_tie) return false;
    const int ks = h.strength_ticks(s);
    if (ks == no_point) return false;
    const int level = std::max(ks, 2);
    const std::int64_t u = s + v.base;
    if (u > h.length_ticks() || h.strength_ticks(u) > level) return false;
    const std::int64_t p = h.strongest_inside_ticks(s, s + v.length);
    if (p >= 0 && h.strength_ticks(p) < ks) {
        const bool exception = p == h.half_bar_ticks() && ks == 2 &&
                               (!o.split_at_half_bar || o.dotted_across_half_bar);
        if (!exception) return false;
    }
    return true;
}

bool rule_c(const Hierarchy& h, const Options& o, std::int64_t s, std::int64_t len) {
    if (h.in_tuplet() || !o.central_syncopation.value_or(!h.compound())) return false;
    for (const auto& [g, gl] : h.pairs_ticks())
        if (len * 2 == gl && s * 4 == g * 4 + gl) return true;
    return false;
}

bool rule_d(const Hierarchy& h, std::int64_t s, std::int64_t len) {
    if (!h.compound() || h.in_tuplet()) return false;
    const auto [bs, bl] = h.beat_at_ticks(s);
    if (bl == 0 || len * 3 != bl * 2) return false;
    return s == bs || s + len == bs + bl;
}

bool rule_e(const Hierarchy& h, std::int64_t s, std::int64_t len) {
    const auto [b, bl] = h.second_beat_ticks();
    return b >= 0 && s == b && len == 2 * bl;
}

bool permitted_ticks(SegmentKind kind, std::int64_t s, const TickValue& v, const Hierarchy& h, const Options& o) {
    const std::int64_t len = v.length, e = s + len;
    if (s < 0 || e > h.length_ticks()) return false;
    if (kind == SegmentKind::sound) {
        // preferDottedOverTie off disables rule (b) only.
        return rule_a(h, s, e) || rule_b(h, o, s, v) || rule_c(h, o, s, len) || rule_d(h, s, len) ||
               rule_e(h, s, len);
    }
    // Rests and spaces (R-071, R-072).
    if (!rule_a(h, s, e)) return false;
    const bool whole_bar = s == 0 && e == h.length_ticks();
    const std::int64_t half = h.half_bar_ticks();
    if (half >= 0 && half > s && half < e && !whole_bar) return false;
    if (v.value.dots() > 0) {
        const auto [bs, bl] = h.beat_at_ticks(s);
        const bool dotted_beat = h.compound() && !h.in_tuplet() && s == bs && len == bl;
        const bool triple_bar = h.simple_triple() && whole_bar; // [confirm] R-071
        if (!dotted_beat && !triple_bar) return false;
    }
    return true;
}

void write_rec(SegmentKind kind, std::int64_t s, std::int64_t e, const Hierarchy& h, const Options& o,
               std::vector<WrittenValue>& out, bool& failed) {
    if (failed) return;
    if (auto v = single_ticks(h, e - s, o.max_dots); v && permitted_ticks(kind, s, *v, h, o)) {
        out.push_back(WrittenValue{rat(s, h.ticks_per_whole()), v->value, false});
        return;
    }
    const std::int64_t p = h.strongest_inside_ticks(s, e);
    if (p < 0) {
        failed = true;
        return;
    }
    write_rec(kind, s, p, h, o, out, failed);
    write_rec(kind, p, e, h, o, out, failed);
}

} // namespace

bool permitted(SegmentKind kind, Rational s, NotatedValue v, const Hierarchy& h, const Options& o) {
    const std::int64_t st = h.ticks(s), len = h.ticks(v.plain_duration()), base = h.ticks(v.base_duration());
    if (st < 0 || len <= 0 || base <= 0) return false;
    return permitted_ticks(kind, st, TickValue{len, base, v}, h, o);
}

core::Result<std::vector<WrittenValue>, CommandFailure>
write_values(SegmentKind kind, Rational offset, Rational length, const Hierarchy& h, const Options& o,
             bool voice1_bar) {
    return guarded<std::vector<WrittenValue>>([&]() -> core::Result<std::vector<WrittenValue>, CommandFailure> {
        const Rational end = add(offset, length);
        if (length.sign() <= 0 || offset.sign() < 0 || end > h.length())
            return core::Unexpected<CommandFailure>(not_notatable());
        if (kind == SegmentKind::rest && voice1_bar && offset.is_zero() && end == h.length()) {
            return std::vector<WrittenValue>{
                WrittenValue{Rational(), NotatedValue::make(BaseValue::whole, 0).value(), true}};
        }
        const std::int64_t s_t = h.ticks(offset), e_t = h.ticks(end);
        if (s_t < 0 || e_t < 0) return core::Unexpected<CommandFailure>(not_notatable());
        const SegmentKind as = kind == SegmentKind::space ? SegmentKind::rest : kind; // R-072
        std::vector<WrittenValue> out;
        bool failed = false;
        write_rec(as, s_t, e_t, h, o, out, failed);
        if (failed) return core::Unexpected<CommandFailure>(not_notatable());
        return out;
    });
}

} // namespace jubelle::editing::rhythm
