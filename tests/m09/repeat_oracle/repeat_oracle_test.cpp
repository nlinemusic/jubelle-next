#include "repeat_oracle.h"
#include "../../model/structure/structure_support.h"

#include <catch2/catch_test_macros.hpp>
#include <random>

namespace {
using namespace repeat_oracle;

std::vector<Visit> run(const Track& track) {
    auto result=simulate(track);
    REQUIRE(result.has_value());
    return *result;
}
Track two_endings() {
    Track t;
    t.bars.resize(4);
    t.bars[1].end_count=2;
    t.groups.push_back({{{1,1,{1},true},{2,2,{2},true}}});
    return t;
}
}

TEST_CASE("SPEC-060-R-09 R-10 R-11 R-12 independent repeat and ending goldens") {
    Track t;
    t.bars.resize(7);
    t.bars[1].section_start=true;
    t.bars[2].end_count=3;
    t.bars[4].end_count=2;
    CHECK(run(t)==std::vector<Visit>{{0,1},{1,1},{2,1},{1,2},{2,2},{1,3},{2,3},{3,1},{4,1},{3,2},{4,2},{5,1},{6,1}});
    t.bars[4].repeat_on=false;
    CHECK(run(t)==std::vector<Visit>{{0,1},{1,1},{2,1},{1,2},{2,2},{1,3},{2,3},{3,1},{4,1},{5,1},{6,1}});
    t=two_endings();
    CHECK(run(t)==std::vector<Visit>{{0,1},{1,1},{0,2},{2,2},{3,1}});
    t.bars[1].repeat_on=false;
    CHECK(run(t)==std::vector<Visit>{{0,2},{2,2},{3,1}}); // owner OD-951
    t.groups[0].endings[1].play=false;
    CHECK(run(t)==std::vector<Visit>{{0,1},{3,1}});
    t=two_endings();
    t.bars[2].end_count=2;
    CHECK(run(t)==std::vector<Visit>{{0,1},{1,1},{0,2},{2,2},{0,3},{3,1}});
    t.groups[0].endings[1].numbers={3};
    CHECK(run(t)==std::vector<Visit>{{0,1},{1,1},{0,2},{3,1}});
    t=two_endings();
    t.groups[0].endings[0].numbers={1,2};
    t.groups[0].endings[1].numbers={3};
    CHECK(run(t)==std::vector<Visit>{{0,1},{1,1},{0,2},{1,2},{0,3},{2,3},{3,1}});
}

TEST_CASE("SPEC-060-R-06 R-09 R-10 R-11 R-12 R-16 generated disjoint repeat grammar") {
    std::mt19937 rng(0x4a617a7au);
    for(unsigned trial=0;trial<5000;++trial) {
        Track t;
        std::vector<Visit> expected;
        const auto count=1u+rng()%8u;
        for(unsigned group=0;group<count;++group) {
            const std::size_t first=t.bars.size();
            const auto body=1u+rng()%4u;
            t.bars.resize(first+body);
            t.bars[first].start=true;
            if(rng()%2==0) {
                const auto passes=1u+static_cast<unsigned>(rng()%5u);
                const bool enabled=rng()%2==0;
                t.bars.back().end_count=passes;
                t.bars.back().repeat_on=enabled;
                for(unsigned p=1;p<=(enabled?passes:1);++p)
                    for(std::size_t bar=first;bar<t.bars.size();++bar) expected.push_back({bar,p});
            } else {
                const std::size_t ending=t.bars.size();
                const bool a=rng()%2==0, b=rng()%2==0, end_on=rng()%2==0;
                t.bars.resize(ending+2);
                t.bars[ending].end_count=2;
                t.bars[ending].repeat_on=end_on;
                t.groups.push_back({{{ending,ending,{1},a},{ending+1,ending+1,{2},b}}});
                if(a && end_on) {
                    for(std::size_t j=first;j<=ending;++j) expected.push_back({j,1});
                }
                if(b) {
                    for(std::size_t j=first;j<ending;++j) expected.push_back({j,2});
                    expected.push_back({ending+1,2});
                }
                if(!(a && end_on) && !b)
                    for(std::size_t j=first;j<ending;++j) expected.push_back({j,1});
            }
        }
        INFO("trial " << trial);
        auto got=simulate(t);
        REQUIRE(got.has_value());
        CHECK(*got==expected);
        CHECK(simulate(t,expected.size())==got);
        CHECK_FALSE(simulate(t,expected.size()-1).has_value());
    }
}

TEST_CASE("SPEC-060-R-09 R-10 shared whole-bar repeat behavior against SPEC-001-R-096 model") {
    // Every mask of start and end signs across four bars. No endings or jumps:
    // their older model semantics intentionally differ from SPEC-060.
    for(unsigned ends=0;ends<16;++ends) {
        for(unsigned starts=0;starts<16;++starts) {
            jm_test::StructFixture fx;
            Track track;
            track.bars.resize(4);
            for(unsigned i=0;i<4;++i) {
                if(starts&(1u<<i)) {
                    track.bars[i].start=true;
                    fx.d.start_repeat(fx.bar(i));
                }
                if(ends&(1u<<i)) {
                    const unsigned count=2u+(i%2u);
                    const bool on=(i!=2);
                    track.bars[i].end_count=count;
                    track.bars[i].repeat_on=on;
                    fx.d.end_repeat(fx.bar(i),count,on);
                }
            }
            // Restrict to valid model docs; unused start flags are permitted.
            REQUIRE(jm_test::valid_complete(fx.d.score));
            const auto expected=run(track);
            const auto actual=jubelle::model::playback_order(fx.d.score,fx.flow);
            REQUIRE(actual.has_value());
            REQUIRE(actual->size()==expected.size());
            for(std::size_t i=0;i<expected.size();++i) {
                CHECK((*actual)[i].bar==fx.bar(expected[i].bar));
                CHECK((*actual)[i].pass==static_cast<std::int64_t>(expected[i].pass));
            }
        }
    }
}


TEST_CASE("SPEC-060-R-16 default 200000 visit bound is inclusive") {
    Track t;
    t.bars.resize(200);
    t.bars.back().end_count=1000;
    auto exact=simulate(t);
    REQUIRE(exact.has_value());
    CHECK(exact->size()==200000);
    CHECK(exact->front()==Visit{0,1});
    CHECK(exact->back()==Visit{199,1000});
    t.bars.emplace_back();
    CHECK_FALSE(simulate(t).has_value());
}
