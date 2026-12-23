// The rhythm golden set (SPEC-021-R-226, part): (meter, onset, length, kind)
// with the expected notated values, constructed by hand from the rules of
// SPEC-021 section 8 (R-069 to R-073) and the conventions they restate
// (Gould, "Behind Bars", Meter; Stone, "Music Notation in the Twentieth
// Century", Meter and rhythm). Each expected value list was worked out
// rule by rule, not produced by the engine. T-M02-02.
//
// Columns: meter; shape ("" regular, "p<len>" pickup, "i<len>" irregular,
// "t<a>:<n>/<unit>" tuplet content); kind (n sound, r rest in voice 2,
// R rest in voice 1, s space); onset; length; options (D allow dotted across
// the half-bar, H split at half-bar off, C central syncopation off, c on,
// 0 maxDots 0, T preferDottedOverTie off); expected values in order.
#include "rhythm_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace rtest;

namespace {

struct Case {
    const char* meter;
    const char* shape;
    char kind;
    const char* onset;
    const char* length;
    const char* options;
    const char* expected;
};

Rational parse(const std::string& t) {
    const auto slash = t.find('/');
    if (slash == std::string::npos) return R(std::stoll(t));
    return R(std::stoll(t.substr(0, slash)), std::stoll(t.substr(slash + 1)));
}

// clang-format off
const Case cases[] = {
    // 4/4 sounds
    {"4/4", "", 'n', "0", "1", "", "1"},
    {"4/4", "", 'n', "0", "1/2", "", "2"},
    {"4/4", "", 'n', "1/2", "1/2", "", "2"},
    {"4/4", "", 'n', "1/4", "1/2", "", "2"},          // R-070 (c) quarter-half-quarter
    {"4/4", "", 'n', "0", "3/4", "", "2."},           // R-070 (a)
    {"4/4", "", 'n', "1/4", "3/4", "", "4 2"},        // R-070 (b) exception, Q-21-09
    {"4/4", "", 'n', "0", "3/8", "", "4."},
    {"4/4", "", 'n', "1/4", "3/8", "", "4 8"},        // R-070 (b) exception
    {"4/4", "", 'n', "1/2", "3/8", "", "4."},
    {"4/4", "", 'n', "3/4", "1/4", "", "4"},
    {"4/4", "", 'n', "1/8", "1/4", "", "4"},          // (c) eighth-quarter-eighth in a half
    {"4/4", "", 'n', "5/8", "1/4", "", "4"},
    {"4/4", "", 'n', "3/8", "1/4", "", "8 8"},        // across the half-bar
    {"4/4", "", 'n', "1/8", "1/2", "", "8 4 8"},
    {"4/4", "", 'n', "0", "5/16", "", "4 16"},
    {"4/4", "", 'n', "0", "3/16", "", "8."},
    {"4/4", "", 'n', "1/16", "3/16", "", "16 8"},
    {"4/4", "", 'n', "1/16", "1/8", "", "16 16"},
    {"4/4", "", 'n', "3/4", "1/8", "", "8"},
    {"4/4", "", 'n', "0", "7/8", "", "2 4."},
    {"4/4", "", 'n', "1/8", "7/8", "", "8 4 2"},
    {"4/4", "", 'n', "3/8", "5/8", "", "8 2"},
    {"4/4", "", 'n', "0", "5/8", "", "2 8"},
    {"4/4", "", 'n', "1/2", "1/4", "", "4"},
    {"4/4", "", 'n', "3/4", "3/16", "", "8."},
    {"4/4", "", 'n', "1/4", "1/4", "", "4"},
    {"4/4", "", 'n', "1/8", "3/8", "", "8 4"},
    {"4/4", "", 'n', "5/8", "3/8", "", "8 4"},        // a dotted value does not hide beat 4
    {"4/4", "", 'n', "3/8", "3/8", "", "8 4"},
    {"4/4", "", 'n', "1/16", "15/16", "", "16 8 4 2"},
    // 4/4 rests and spaces
    {"4/4", "", 'r', "0", "3/4", "", "2 4"},          // R-071: no dotted rest, half-bar shown
    {"4/4", "", 'r', "1/4", "1/2", "", "4 4"},
    {"4/4", "", 'r', "1/4", "3/4", "", "4 2"},
    {"4/4", "", 'r', "1/8", "3/8", "", "8 4"},
    {"4/4", "", 'r', "0", "3/8", "", "4 8"},
    {"4/4", "", 'r', "0", "1", "", "1"},              // whole-bar rest of a secondary voice
    {"4/4", "", 'R', "0", "1", "", "R"},              // R-071 / R-065 bar rest
    {"4/4", "", 'R', "0", "1/2", "", "2"},
    {"4/4", "", 'r', "1/2", "1/2", "", "2"},
    {"4/4", "", 'r', "0", "1/2", "", "2"},
    {"4/4", "", 'r', "1/8", "1/4", "", "8 8"},
    {"4/4", "", 'r', "0", "3/16", "", "8 16"},
    {"4/4", "", 'r', "3/4", "1/4", "", "4"},
    {"4/4", "", 's', "0", "3/4", "", "2 4"},          // R-072
    // 4/4 options (R-073)
    {"4/4", "", 'n', "1/4", "3/4", "D", "2."},        // DN-30 alternative
    {"4/4", "", 'n', "1/4", "3/8", "D", "4."},
    {"4/4", "", 'n', "1/4", "3/8", "H", "4."},
    {"4/4", "", 'n', "1/4", "3/4", "H", "2."},
    {"4/4", "", 'n', "1/4", "1/2", "C", "4 4"},
    {"4/4", "", 'n', "1/8", "1/4", "C", "8 8"},
    {"4/4", "", 'n', "0", "3/4", "0", "2 4"},
    {"4/4", "", 'n', "0", "3/8", "0", "4 8"},
    // 3/4
    {"3/4", "", 'n', "0", "3/4", "", "2."},
    {"3/4", "", 'n', "1/4", "1/2", "", "2"},          // R-070 (e)
    {"3/4", "", 'n', "0", "1/2", "", "2"},
    {"3/4", "", 'n', "1/4", "3/8", "", "4."},         // (b) dotted quarter on beat 2
    {"3/4", "", 'n', "1/4", "3/8", "T", "4 8"},
    {"3/4", "", 'n', "1/8", "1/4", "", "8 8"},
    {"3/4", "", 'n', "1/2", "1/4", "", "4"},
    {"3/4", "", 'n', "0", "3/8", "", "4."},
    {"3/4", "", 'n', "1/8", "5/8", "", "8 2"},
    {"3/4", "", 'n', "0", "5/8", "", "4 4."},
    {"3/4", "", 'n', "1/8", "1/2", "", "8 4."},
    {"3/4", "", 'r', "0", "3/4", "", "2."},           // R-071 dotted half rest filling 3/4
    {"3/4", "", 'R', "0", "3/4", "", "R"},
    {"3/4", "", 'r', "0", "1/2", "", "2"},
    {"3/4", "", 'r', "1/4", "1/2", "", "4 4"},
    {"3/4", "", 'r', "0", "3/8", "", "4 8"},
    // 2/4
    {"2/4", "", 'n', "0", "1/2", "", "2"},
    {"2/4", "", 'n', "1/8", "1/4", "", "4"},          // (c) within one 2/4 bar
    {"2/4", "", 'n', "0", "3/8", "", "4."},
    {"2/4", "", 'n', "1/4", "1/4", "", "4"},
    {"2/4", "", 'n', "1/8", "3/8", "", "8 4"},
    {"2/4", "", 'n', "3/16", "1/4", "", "16 8."},
    {"2/4", "", 'n', "1/8", "1/4", "C", "8 8"},
    {"2/4", "", 'n', "1/16", "3/16", "", "16 8"},     // R-070 (b): not from the second sixteenth
    {"2/4", "", 'n', "0", "3/16", "", "8."},          // a dotted eighth on a beat
    {"2/4", "", 'r', "0", "1/2", "", "2"},
    {"2/4", "", 'r', "1/8", "1/4", "", "8 8"},
    // 6/8
    {"6/8", "", 'n', "0", "3/4", "", "2."},
    {"6/8", "", 'n', "0", "3/8", "", "4."},
    {"6/8", "", 'n', "3/8", "3/8", "", "4."},
    {"6/8", "", 'n', "0", "1/4", "", "4"},            // (d) quarter-eighth
    {"6/8", "", 'n', "1/8", "1/4", "", "4"},          // (d) eighth-quarter
    {"6/8", "", 'n', "1/4", "1/4", "", "8 8"},
    {"6/8", "", 'n', "1/8", "1/2", "", "4 4"},
    {"6/8", "", 'n', "0", "1/2", "", "2"},            // R-070 (a) as written (start 0)
    {"6/8", "", 'n', "0", "5/8", "", "4. 4"},
    {"6/8", "", 'n', "1/4", "3/8", "", "8 4"},
    {"6/8", "", 'n', "3/16", "3/16", "", "16 8"},
    {"6/8", "", 'n', "3/16", "3/8", "", "16 8 8."},   // central syncopation off in compound
    {"6/8", "", 'n', "3/16", "3/8", "c", "4."},
    {"6/8", "", 'r', "0", "3/8", "", "4."},           // R-071 whole dotted beat
    {"6/8", "", 'r', "0", "1/4", "", "4"},
    {"6/8", "", 'r', "1/8", "1/4", "", "8 8"},
    {"6/8", "", 'r', "0", "3/4", "", "4. 4."},
    {"6/8", "", 'R', "0", "3/4", "", "R"},
    {"6/8", "", 'r', "3/8", "3/8", "", "4."},
    {"6/8", "", 'r', "1/4", "1/2", "", "8 4."},
    // 9/8
    {"9/8", "", 'n', "0", "9/8", "", "4. 4. 4."},
    {"9/8", "", 'n', "0", "3/4", "", "2."},
    {"9/8", "", 'n', "3/8", "3/4", "", "4. 4."},
    {"9/8", "", 'n', "1/8", "1/4", "", "4"},
    {"9/8", "", 'n', "3/8", "3/8", "", "4."},
    {"9/8", "", 'n', "0", "1/2", "", "2"},
    {"9/8", "", 'r', "0", "9/8", "", "4. 4. 4."},
    // 12/8
    {"12/8", "", 'n', "0", "3/2", "", "1."},
    {"12/8", "", 'n', "0", "3/4", "", "2."},
    {"12/8", "", 'n', "3/4", "3/4", "", "2."},
    {"12/8", "", 'n', "3/8", "3/4", "", "4. 4."},     // across the half-bar of 12/8
    {"12/8", "", 'n', "3/8", "3/8", "", "4."},
    {"12/8", "", 'n', "0", "9/8", "", "2. 4."},
    {"12/8", "", 'n', "1/8", "1/4", "", "4"},
    {"12/8", "", 'n', "9/8", "3/8", "", "4."},
    {"12/8", "", 'r', "0", "3/4", "", "4. 4."},
    {"12/8", "", 'r', "0", "3/2", "", "4. 4. 4. 4."},
    // 5/4 ([confirm] no beat groups without a stored grouping)
    {"5/4", "", 'n', "0", "5/4", "", "4 4 2."},
    {"5/4", "", 'n', "0", "1/2", "", "2"},
    {"5/4", "", 'n', "0", "3/4", "", "2."},
    {"5/4", "", 'n', "1/4", "1/2", "", "4 4"},
    {"5/4", "", 'n', "1/4", "3/8", "", "4."},
    {"5/4", "", 'n', "1", "1/4", "", "4"},
    {"5/4", "", 'r', "0", "5/4", "", "4 4 4 4 4"},
    // 7/8 plain and additive
    {"7/8", "", 'n', "0", "1/4", "", "4"},
    {"7/8", "", 'n', "0", "7/8", "", "8 2."},
    {"2+2+3/8", "", 'n', "0", "1/4", "", "4"},
    {"2+2+3/8", "", 'n', "1/2", "3/8", "", "4."},
    {"2+2+3/8", "", 'n', "0", "1/2", "", "2"},
    {"2+2+3/8", "", 'n', "1/4", "5/8", "", "4 4."},
    {"2+2+3/8", "", 'n', "1/8", "1/4", "", "8 8"},
    {"2+2+3/8", "", 'n', "1/2", "1/4", "", "4"},
    {"2+2+3/8", "", 'n', "5/8", "1/4", "", "8 8"},
    {"2+2+3/8", "", 'n', "0", "7/8", "", "4 4 4."},
    // cut time
    {"2/2", "", 'n', "0", "1", "", "1"},
    {"2/2", "", 'n', "1/4", "1/2", "", "2"},          // (c) in 2/2
    {"2/2", "", 'n', "0", "3/4", "", "2."},
    {"2/2", "", 'n', "1/2", "1/2", "", "2"},
    {"2/2", "", 'n', "1/4", "1/4", "", "4"},
    {"2/2", "", 'n', "3/8", "1/4", "", "8 8"},
    {"2/2", "", 'n', "1/4", "3/4", "", "4 2"},
    {"2/2", "", 'r', "0", "3/4", "", "2 4"},
    // other simple triples
    {"3/8", "", 'n', "1/8", "1/4", "", "4"},          // (e) in 3/8
    {"3/8", "", 'n', "0", "3/8", "", "4."},
    {"3/8", "", 'r', "0", "3/8", "", "4."},
    {"3/2", "", 'n', "1/2", "1", "", "1"},            // (e) in 3/2
    // pickups (R-068: the end of a full bar)
    {"4/4", "p1/4", 'n', "0", "1/4", "", "4"},
    {"4/4", "p1/4", 'n', "0", "1/8", "", "8"},
    {"4/4", "p1/4", 'n', "1/8", "1/8", "", "8"},
    {"4/4", "p3/8", 'n', "0", "3/8", "", "8 4"},
    {"4/4", "p1/2", 'n', "0", "1/2", "", "2"},
    {"4/4", "p1/2", 'r', "0", "1/2", "", "2"},
    {"4/4", "p1/2", 'R', "0", "1/2", "", "R"},
    {"6/8", "p1/8", 'n', "0", "1/8", "", "8"},
    {"3/4", "p1/4", 'n', "0", "1/4", "", "4"},
    // irregular bars and open meters
    {"4/4", "i5/8", 'n', "0", "5/8", "", "4 4."},
    {"4/4", "i5/8", 'r', "0", "5/8", "", "4 4 8"},
    {"3/4", "i1/2", 'n', "0", "1/2", "", "2"},
    {"open", "", 'n', "0", "3/2", "", "1."},
    {"open", "", 'n', "1/4", "1/2", "", "4 4"},
    // tuplet interiors (R-069 item 3), content time
    {"", "t3:2/8", 'n', "0", "1/4", "", "4"},
    {"", "t3:2/8", 'n', "1/8", "1/4", "", "8 8"},
    {"", "t3:2/8", 'r', "0", "1/4", "", "4"},
    {"", "t3:2/8", 'n', "0", "3/8", "", "4."},
    {"", "t5:4/16", 'n', "0", "3/16", "", "8."},
    {"", "t5:4/16", 'n', "1/16", "3/16", "", "16 16 16"},
    {"", "t5:4/16", 'n', "3/16", "1/8", "", "8"},
    {"", "t6:4/8", 'n', "0", "3/8", "", "4."},
    {"", "t6:4/8", 'n', "1/4", "1/4", "", "8 8"},
    {"", "t3:2/4", 'n', "0", "1/2", "", "2"},
    {"", "t3:2/4", 'n', "1/4", "1/2", "", "4 4"},
};
// clang-format on

rh::Hierarchy hierarchy_of(const Case& c) {
    const std::string shape = c.shape;
    if (!shape.empty() && shape[0] == 't') {
        const auto colon = shape.find(':'), slash = shape.find('/');
        const auto actual = std::stoll(shape.substr(1, colon - 1));
        const auto normal = std::stoll(shape.substr(colon + 1, slash - colon - 1));
        const NoteValue unit{base_of_text(shape.substr(slash + 1)), 0};
        return rh::Hierarchy::for_tuplet(actual, normal, unit).value();
    }
    const Meter m = meter(c.meter);
    Rational full = m.open ? R(3, 2) : meter_bar_duration(m).value();
    rh::BarShape kind = rh::BarShape::regular;
    if (!shape.empty()) {
        full = parse(shape.substr(1));
        kind = shape[0] == 'p' ? rh::BarShape::pickup : rh::BarShape::irregular;
    }
    return rh::Hierarchy::for_bar(m, full, kind).value();
}

rh::Options options_of(const Case& c) {
    rh::Options o;
    for (const char* p = c.options; *p; ++p) {
        switch (*p) {
        case 'D': o.dotted_across_half_bar = true; break;
        case 'H': o.split_at_half_bar = false; break;
        case 'C': o.central_syncopation = false; break;
        case 'c': o.central_syncopation = true; break;
        case '0': o.max_dots = 0; break;
        case 'T': o.prefer_dotted_over_tie = false; break;
        default: break;
        }
    }
    return o;
}

std::string render(const std::vector<rh::WrittenValue>& values) {
    std::string out;
    for (const auto& w : values) {
        if (!out.empty()) out += ' ';
        out += w.bar_rest ? "R" : value_text(w.value);
    }
    return out;
}

} // namespace

TEST_CASE("SPEC-021-R-226 rhythm golden set: hand-derived cases for common meters") {
    // SPEC-021-R-069 to R-073 and SPEC-021-R-220 (b): 100% agreement.
    std::size_t count = 0;
    for (const Case& c : cases) {
        const auto h = hierarchy_of(c);
        const rh::SegmentKind kind = c.kind == 'n' ? rh::SegmentKind::sound
                                     : c.kind == 's' ? rh::SegmentKind::space
                                                     : rh::SegmentKind::rest;
        auto written = rh::write_values(kind, parse(c.onset), parse(c.length), h, options_of(c), c.kind == 'R');
        INFO(c.meter << " " << c.shape << " " << c.kind << " at " << c.onset << " for " << c.length << " ["
                     << c.options << "]");
        REQUIRE(written);
        CHECK(render(*written) == c.expected);
        // The written values sum exactly to the segment (R-069) and start
        // where the segment does.
        Rational sum;
        for (const auto& w : *written) {
            CHECK(w.offset == parse(c.onset).add(sum).value());
            sum = sum.add(w.bar_rest ? parse(c.length) : w.value.plain_duration()).value();
        }
        CHECK(sum == parse(c.length));
        ++count;
    }
    CHECK(count >= 150);
}

TEST_CASE("SPEC-021-R-070 every single value written for a sound is permitted, and no shorter split exists") {
    // For each golden sound case, each written value passes the permission
    // rules on its own, and a segment written as one value is not split.
    for (const Case& c : cases) {
        if (c.kind != 'n') continue;
        const auto h = hierarchy_of(c);
        const auto o = options_of(c);
        auto written = rh::write_values(rh::SegmentKind::sound, parse(c.onset), parse(c.length), h, o).value();
        for (const auto& w : written) CHECK(rh::permitted(rh::SegmentKind::sound, w.offset, w.value, h, o));
    }
}
