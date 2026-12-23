// The metrical hierarchy (SPEC-021-R-068), single values and options
// (R-069, R-073) of the rhythm notation engine, T-M02-02.
#include "rhythm_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace rtest;

namespace {

rh::Hierarchy bar(const std::string& m, Rational len = Rational(), rh::BarShape shape = rh::BarShape::regular) {
    const Meter mt = meter(m);
    if (len.is_zero()) len = mt.open ? R(3, 2) : meter_bar_duration(mt).value();
    return rh::Hierarchy::for_bar(mt, len, shape).value();
}

} // namespace

TEST_CASE("SPEC-021-R-068 levels of a 4/4 bar: bar, half-bar, beats, subdivisions") {
    const auto h = bar("4/4");
    CHECK(h.strength(R(0)) == 0);
    CHECK(h.strength(R(1, 2)) == 1);
    CHECK(h.strength(R(1, 4)) == 2);
    CHECK(h.strength(R(3, 4)) == 2);
    CHECK(h.strength(R(1, 8)) == 3);
    CHECK(h.strength(R(1, 16)) == 4);
    CHECK(h.strength(R(3, 32)) == 5);
    CHECK(h.strength(R(1, 5)) == rh::no_point);
    CHECK(h.quadruple());
    CHECK(h.half_bar() == R(1, 2));
    CHECK(h.strongest_inside(R(0), R(1)) == R(1, 2));
    CHECK(h.strongest_inside(R(1, 4), R(1)) == R(1, 2));
    CHECK(h.strongest_inside(R(1, 8), R(1, 4)) == R(3, 16));
    CHECK(h.strongest_inside(R(1, 5), R(1, 4)) == R(7, 32));
    CHECK(!h.strongest_inside(R(1, 4), R(257, 1024)));
}

TEST_CASE("SPEC-021-R-068 triple meters have no beat groups (level 1 = level 2)") {
    const auto h = bar("3/4");
    CHECK(h.strength(R(1, 4)) == 1);
    CHECK(h.strength(R(1, 2)) == 1);
    CHECK(h.simple_triple());
    CHECK(!h.quadruple());
    const auto c = bar("9/8");
    CHECK(c.compound());
    CHECK(!c.simple_triple());
    CHECK(c.strength(R(3, 8)) == 1);
    CHECK(c.strength(R(1, 8)) == 3); // a dotted beat divides in three
    CHECK(c.strength(R(1, 16)) == 4);
}

TEST_CASE("SPEC-021-R-068 compound quadruple 12/8: two halves of two dotted beats") {
    const auto h = bar("12/8");
    CHECK(h.strength(R(3, 4)) == 1);
    CHECK(h.strength(R(3, 8)) == 2);
    CHECK(h.strength(R(9, 8)) == 2);
    CHECK(h.strength(R(1, 8)) == 3);
    CHECK(h.compound());
    CHECK(h.quadruple());
}

TEST_CASE("SPEC-021-R-068 additive meters group by the signature") {
    const auto h = bar("2+2+3/8");
    CHECK(h.strength(R(1, 4)) == 1);
    CHECK(h.strength(R(1, 2)) == 1);
    CHECK(h.strength(R(5, 8)) == 3);
    CHECK(h.strength(R(1, 8)) == 3);
    CHECK(!h.compound());
}

TEST_CASE("SPEC-021-R-068 duple meters: half-bars are the beats; cut time") {
    const auto h = bar("2/4");
    CHECK(h.strength(R(1, 4)) == 1);
    CHECK(h.strength(R(1, 8)) == 3);
    const auto c = bar("2/2");
    CHECK(c.strength(R(1, 2)) == 1);
    CHECK(c.strength(R(1, 4)) == 3);
    const auto six = bar("6/8");
    CHECK(six.strength(R(3, 8)) == 1);
    CHECK(six.compound());
}

TEST_CASE("SPEC-021-R-068 a pickup is the end of a full bar") {
    const auto h = bar("4/4", R(1, 4), rh::BarShape::pickup);
    CHECK(h.length() == R(1, 4));
    CHECK(h.strength(R(0)) == 2);      // beat 4
    CHECK(h.strength(R(1, 8)) == 3);
    const auto h2 = bar("4/4", R(1, 2), rh::BarShape::pickup);
    CHECK(h2.strength(R(0)) == 1);     // beat 3 is the half-bar
}

TEST_CASE("SPEC-021-R-068 irregular bars count beats from the start; open meters") {
    const auto h = bar("4/4", R(5, 8), rh::BarShape::irregular);
    CHECK(h.strength(R(1, 4)) == 2);
    CHECK(h.strength(R(1, 2)) == 2); // the incomplete last beat
    CHECK(!h.quadruple());
    const auto o = bar("open");
    CHECK(o.strength(R(0)) == 0);
    CHECK(o.strength(R(1, 4)) == 3);
    CHECK(o.strength(R(5, 4)) == 3);
    CHECK(o.strength(R(1, 8)) == 4);
}

TEST_CASE("SPEC-021-R-069 tuplet hierarchies group actual units conventionally") {
    auto t3 = rh::Hierarchy::for_tuplet(3, 2, NoteValue{BaseValue::eighth, 0}).value();
    CHECK(t3.length() == R(3, 8));
    CHECK(t3.strength(R(1, 8)) == 2);
    auto t5 = rh::Hierarchy::for_tuplet(5, 4, NoteValue{BaseValue::n16th, 0}).value();
    CHECK(t5.strength(R(3, 16)) == 1); // 3 + 2
    CHECK(t5.strength(R(1, 16)) == 2);
    auto t6 = rh::Hierarchy::for_tuplet(6, 4, NoteValue{BaseValue::eighth, 0}).value();
    CHECK(t6.strength(R(3, 8)) == 1); // 3 + 3
    CHECK(t6.strength(R(1, 4)) == 2);
    auto t6b = rh::Hierarchy::for_tuplet(6, 4, NoteValue{BaseValue::n16th, 0}).value();
    CHECK(t6b.strength(R(1, 8)) == 1); // 2 + 2 + 2
    auto t7 = rh::Hierarchy::for_tuplet(7, 4, NoteValue{BaseValue::n16th, 0}).value();
    CHECK(t7.strength(R(1, 8)) == 1);
    CHECK(t7.strength(R(1, 4)) == 1); // 2 + 2 + 3
}

TEST_CASE("SPEC-021-R-069 single value test with maxDots") {
    CHECK(value_text(*rh::single_value(R(3, 8), 1)) == "4.");
    CHECK(!rh::single_value(R(7, 8), 1));
    CHECK(value_text(*rh::single_value(R(7, 8), 2)) == "2..");
    CHECK(!rh::single_value(R(3, 8), 0));
    CHECK(value_text(*rh::single_value(R(1, 1024), 0)) == "1024");
    CHECK(!rh::single_value(R(1, 5), 4));
    CHECK(!rh::single_value(R(5, 8), 4));
}

TEST_CASE("SPEC-021-R-073 options are read from the preferences, defaults otherwise") {
    const auto d = rh::Options::from_preferences({});
    CHECK(d.max_dots == 1);
    CHECK(!d.central_syncopation.has_value());
    CHECK(d.split_at_half_bar);
    CHECK(d.prefer_dotted_over_tie);
    CHECK(!d.dotted_across_half_bar); // DN-30 provisional default
    CHECK(!d.secondary_fill_spaces);
    const auto o = rh::Options::from_preferences({{"rhythm.maxDots", "2"},
                                                  {"rhythm.allowCentralSyncopation", "off"},
                                                  {"rhythm.splitAtHalfBar", "false"},
                                                  {"rhythm.preferDottedOverTie", "0"},
                                                  {"rhythm.allowDottedAcrossHalfBar", "on"},
                                                  {"secondaryVoiceFill", "spaces"},
                                                  {"rhythm.unknown", "x"}});
    CHECK(o.max_dots == 2);
    CHECK(o.central_syncopation == false);
    CHECK(!o.split_at_half_bar);
    CHECK(!o.prefer_dotted_over_tie);
    CHECK(o.dotted_across_half_bar);
    CHECK(o.secondary_fill_spaces);
    CHECK(rh::Options::from_preferences({{"rhythm.maxDots", "x"}}).max_dots == 1);
}

TEST_CASE("SPEC-021-R-069 X-NOT-NOTATABLE for lengths outside any notated value") {
    const auto h = bar("4/4");
    auto r = rh::write_values(rh::SegmentKind::sound, R(0), R(1, 5), h, {});
    REQUIRE(!r);
    CHECK(r.error().reason == Reason::not_notatable);
    CHECK(message(r.error()).find("can't be written") != std::string::npos);
    auto past = rh::write_values(rh::SegmentKind::sound, R(3, 4), R(1, 2), h, {});
    CHECK(!past);
}

TEST_CASE("SPEC-021-R-072 spaces are written by the rest rules") {
    const auto h = bar("4/4");
    auto sp = rh::write_values(rh::SegmentKind::space, R(0), R(3, 4), h, {}).value();
    auto rs = rh::write_values(rh::SegmentKind::rest, R(0), R(3, 4), h, {}).value();
    CHECK(sp == rs);
}
