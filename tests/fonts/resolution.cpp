#include "jubelle/fonts/resolution.h"
#ifdef JUBELLE_FONT_STANDALONE
#include <cassert>
#define VERIFY(...) assert((__VA_ARGS__))
int main() {
#else
#include <catch2/catch_test_macros.hpp>
#define VERIFY(...) REQUIRE((__VA_ARGS__))
TEST_CASE("SPEC-031-R-08 R-26 R-73 R-96 R-116 R-118 synthetic resolution") {
#endif
    using namespace jubelle::fonts;
    const std::u32string malformed={U'x',0xdfff,0xfdd1,0x1ffff,0x110000,0x2029,0x10fffd};
    VERIFY(!check_text(malformed,false));
    auto clean=check_text(malformed,true);
    VERIFY(clean && clean->content[5]==U'\n' && clean->content[6]==0x10fffd);
    VERIFY(clean->replacements==std::vector<std::size_t>({1,2,3,4}));
    struct Synthetic final:TextMeasurer {
        std::optional<TextMetrics> measure(const TextStyle&,std::u32string_view t) const override {
            return TextMetrics{Rational::integer(static_cast<int>(t.size())),{},{}};
        }
    } service;
    TextStyle style{};
    style.face.family="Test";
    style.points=Rational::integer(12);
    auto lines=measure_lines(service,style,U"One\u2028\nT\u2029");
    VERIFY(lines && lines->size()==4 && lines->at(1).length==0 && lines->at(2).begin==5);
    VERIFY(lines->at(0).metrics.advance==Rational::integer(3));
    VERIFY(!measure_lines(service,style,malformed));
    auto line=align_line(U" a b\u00a0c ",17,10,Align::justified,false,false);
    VERIFY(line && line->extra==std::vector<std::int64_t>({0,0,4,0,3,0,0}));
    VERIFY(align_line(U"a b",17,10,Align::justified,true,true)->origin==7);
    VERIFY(align_line(U"a b",17,10,Align::centre,false,true)->origin==4);
    VERIFY(align_line(U"a b",15,10,Align::centre,false,true)->origin==2);
    Face a{},b{};
    a.key.sha256.fill(0x0a);
    b.key.sha256.fill(0xab);
    FaceInfo info{"Test","Normal","TestNormal","1","2","partial",true};
    auto saved=record(style.face,{"music"},"music","jazz",std::pair{a.key,info},"",nullptr);
    VERIFY(saved.save.hashPrefix=="0a0a0a0a0a0a0a0a");
    auto missing=record(style.face,{},"","",{},"Other",&saved.save);
    VERIFY(missing.missing && missing.save==saved.save && missing.standIn=="Other");
    VERIFY(record(style.face,{},"","",std::pair{b.key,info},"",&saved.save).changed);
    Reference unrelated{};
    unrelated.family="Other";
    VERIFY(!record(unrelated,{},"","",{},"StandIn",&saved.save).save.resolved);
    Registry reg;
    a.metadata.optional={{"one",0xe001},{"two",0xe002}};
    a.cmap={{0xe001,10},{0xe002,11}};
    a.metadata.metrics["one"].advance=Rational::integer(1);
    a.metadata.metrics["two"].advance=Rational::integer(2);
    reg.components["both"]={"one","two"};
    b.metadata.optional["other"]=0xe003;
    b.cmap[0xe003]=12;
    DrawingFace p{a,{},{}}, f{b,{},{}};
    f.outlines[12].advance=Rational::integer(9);
    const std::string names[]={"one","other","both","unknown","other"};
    Catalogue cache(reg,p,&f,nullptr,"",names);
    f.outlines.clear();
    VERIFY(cache.find("other")->metrics->values.advance==Rational::integer(9));
    VERIFY(cache.find("both")->components.size()==2);
    VERIFY(cache.find("both")->hit.total_advance==Rational::integer(3));
    VERIFY(cache.find("unknown")->hit.source==Source::missing);
    VERIFY(!cache.find("unrequested"));
    Use uses[]={{"one",{"Tpt",1}},{"other",{"Tpt",2}},{"unknown",{"Bass",1}},{"other",{"Tpt",4}}};
    auto issues=cache.report(uses);
    VERIFY(issues && issues->size()==2 && issues->at(0).locations.size()==2);
    VERIFY(issues->at(0).source==Source::fallback && issues->at(1).source==Source::missing);
    uses[0].name="unrequested";
    VERIFY(!cache.report(uses));
}
