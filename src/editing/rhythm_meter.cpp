// The metrical hierarchy (SPEC-021-R-068) and the writing of one segment as
// notated values (R-069 to R-072), T-M02-02. Pure functions of exact
// rationals: no model access.
#include "jubelle/editing/rhythm.h"

#include "rhythm_internal.h"

#include <algorithm>

namespace jubelle::editing::rhythm {

using namespace detail;
using core::BaseValue;

namespace {

// The shortest notated value (SPEC-001-R-035): no level is finer.
Rational min_unit() { return rat(1, 1024); }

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
            return h;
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
            return h;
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
        return h;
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
        return h;
    } catch (const ArithmeticError& e) {
        return core::fail(e.code);
    } catch (const std::bad_alloc&) {
        return core::fail(core::ErrorCode::memory_nomem);
    }
}

int Hierarchy::strength(Rational offset) const {
    const Rational y = add(offset, shift_);
    if (y.is_zero() || y == full_) return 0;
    if (std::binary_search(level1_.begin(), level1_.end(), y)) return 1;
    auto it = std::upper_bound(beats_.begin(), beats_.end(), y,
                               [](Rational v, const Beat& b) { return v < b.start; });
    if (it == beats_.begin()) return no_point;
    const Beat& beat = *(it - 1);
    if (y == beat.start) return 2;
    if (y > add(beat.start, beat.length)) return no_point;
    const Rational r = sub(y, beat.start);
    int k = 3;
    for (Rational u = beat.unit3; u >= min_unit(); u = div(u, rat(2)), ++k)
        if (multiple_of(r, u)) return k;
    return no_point;
}

std::optional<Rational> Hierarchy::strongest_inside(Rational from, Rational to) const {
    const Rational y0 = add(from, shift_), y1 = add(to, shift_);
    for (Rational p : level1_)
        if (p > y0 && p < y1) return sub(p, shift_);
    for (const Beat& b : beats_)
        if (b.start > y0 && b.start < y1) return sub(b.start, shift_);
    auto it = std::upper_bound(beats_.begin(), beats_.end(), y0,
                               [](Rational v, const Beat& b) { return v < b.start; });
    if (it == beats_.begin()) return std::nullopt;
    const Beat& beat = *(it - 1);
    const Rational r = sub(y0, beat.start);
    for (Rational u = beat.unit3; u >= min_unit(); u = div(u, rat(2))) {
        const Rational p = add(beat.start, times(u, floor_div(r, u) + 1));
        if (p < y1) return sub(p, shift_);
    }
    return std::nullopt;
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

bool rule_a(const Hierarchy& h, Rational s, Rational e) {
    const int ks = h.strength(s);
    if (ks == no_point) return false;
    auto p = h.strongest_inside(s, e);
    return !p || h.strength(*p) > ks;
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
bool rule_b(const Hierarchy& h, const Options& o, Rational s, NotatedValue v) {
    if (v.dots() == 0 || !o.prefer_dotted_over_tie) return false;
    const int ks = h.strength(s);
    if (ks == no_point) return false;
    const int level = std::max(ks, 2);
    const Rational u = add(s, v.base_duration());
    if (u > h.length() || h.strength(u) > level) return false;
    const Rational e = add(s, v.plain_duration());
    auto p = h.strongest_inside(s, e);
    if (p && h.strength(*p) < ks) {
        auto half = h.half_bar();
        const bool exception = half && *p == *half && ks == 2 &&
                               (!o.split_at_half_bar || o.dotted_across_half_bar);
        if (!exception) return false;
    }
    return true;
}

bool rule_c(const Hierarchy& h, const Options& o, Rational s, Rational len) {
    if (h.in_tuplet() || !o.central_syncopation.value_or(!h.compound())) return false;
    for (const auto& [g, gl] : h.two_part_groups()) {
        if (len == div(gl, rat(2)) && s == add(g, div(gl, rat(4)))) return true;
    }
    return false;
}

bool rule_d(const Hierarchy& h, Rational s, Rational len) {
    if (!h.compound() || h.in_tuplet()) return false;
    const auto [bs, bl] = h.beat_at(s);
    if (bl.is_zero() || times(len, 3) != times(bl, 2)) return false;
    return s == bs || add(s, len) == add(bs, bl);
}

bool rule_e(const Hierarchy& h, Rational s, Rational len) {
    auto b = h.second_beat();
    return b && s == b->first && len == times(b->second, 2);
}

} // namespace

bool permitted(SegmentKind kind, Rational s, NotatedValue v, const Hierarchy& h, const Options& o) {
    const Rational len = v.plain_duration();
    const Rational e = add(s, len);
    if (s.sign() < 0 || e > h.length()) return false;
    if (kind == SegmentKind::sound) {
        // preferDottedOverTie off disables rule (b) only.
        return rule_a(h, s, e) || rule_b(h, o, s, v) || rule_c(h, o, s, len) || rule_d(h, s, len) ||
               rule_e(h, s, len);
    }
    // Rests and spaces (R-071, R-072).
    if (!rule_a(h, s, e)) return false;
    const bool whole_bar = s.is_zero() && e == h.length();
    if (auto half = h.half_bar(); half && *half > s && *half < e && !whole_bar) return false;
    if (v.dots() > 0) {
        const auto [bs, bl] = h.beat_at(s);
        const bool dotted_beat = h.compound() && !h.in_tuplet() && s == bs && len == bl;
        const bool triple_bar = h.simple_triple() && whole_bar; // [confirm] R-071
        if (!dotted_beat && !triple_bar) return false;
    }
    return true;
}

namespace {

void write_rec(SegmentKind kind, Rational s, Rational e, const Hierarchy& h, const Options& o,
               std::vector<WrittenValue>& out, bool& failed) {
    if (failed) return;
    if (auto v = single_value(sub(e, s), o.max_dots); v && permitted(kind, s, *v, h, o)) {
        out.push_back(WrittenValue{s, *v, false});
        return;
    }
    auto p = h.strongest_inside(s, e);
    if (!p) {
        failed = true;
        return;
    }
    write_rec(kind, s, *p, h, o, out, failed);
    write_rec(kind, *p, e, h, o, out, failed);
}

} // namespace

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
        const SegmentKind as = kind == SegmentKind::space ? SegmentKind::rest : kind; // R-072
        std::vector<WrittenValue> out;
        bool failed = false;
        write_rec(as, offset, end, h, o, out, failed);
        if (failed) return core::Unexpected<CommandFailure>(not_notatable());
        return out;
    });
}

} // namespace jubelle::editing::rhythm
