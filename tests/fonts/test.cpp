#include "jubelle/fonts/fonts.h"
#include <catch2/catch_test_macros.hpp>
using namespace jubelle::fonts;
namespace {
Rational rat(int n,int d=1) { return Rational::make(n,d).value(); }

// SPEC-031 R-51: an in-memory synthetic face generated from invented metrics.
// No platform font discovery, real outlines or third-party font files.
Face make_face(std::uint8_t seed) {
    Face f;
    f.key.sha256.fill(seed);
    f.metadata.family = "Fixture";
    for (unsigned i=1;i<=6;++i) f.cmap.emplace(0xe000u+i,100*seed+i);
    return f;
}
struct FixedText final : TextMeasurer {
    std::optional<TextMetrics> measure(const TextStyle& style, std::u32string_view text) const override {
        if (style.face.family.empty() || style.points.sign() <= 0 ||
            (style.face.weight && (*style.face.weight < 1 || *style.face.weight > 1000))) return {};
        Rational width;
        for (auto c : text) {
            if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) return {};
            auto sum = width.add(c == U' ' ? rat(1,4) : rat(1,2));
            if (!sum) return {};
            width = *sum;
        }
        auto w = width.multiply(style.points);
        auto a = rat(3,4).multiply(style.points);
        auto d = rat(1,4).multiply(style.points);
        if (!w || !a || !d) return {};
        return TextMetrics{*w,*a,*d};
    }
};
TEST_CASE("SPEC-031-R-20 isolate invalid metadata entries") {
    // SPEC-031 R-16..20
    const auto parsed = read_metadata(R"({
        "fontName":"Fix\u0074ure","fontVersion":1.2,
        "engravingDefaults":{"beamThickness":0.125,"stemThickness":0,
            "legerLineExtension":0,"textFontFamily":["A","\uD834\uDD1E"]},
        "glyphBBoxes":{"testHead":{"bBoxSW":[-0.1,-1.25],"bBoxNE":[1,2]},
            "bad":{"bBoxSW":[2,2],"bBoxNE":[1,1]}},
        "glyphAdvanceWidths":{"testHead":1.23e-1,"bad":65,"4stringTabClef":0},
        "glyphsWithAnchors":{"testHead":{"future":[0.005,64],"bad":[0,-65]}},
        "optionalGlyphs":{"extra":{"codepoint":"U+E003","classes":["test"]}},
        "ligatures":{"combo":{"codepoint":"U+E004","componentGlyphs":["testHead","extra"]}},
        "glyphsWithAlternates":{"testHead":{"alternates":[{"name":"alt","codepoint":"U+1D100"}]}},
        "sets":{"ss01":{"type":"small","glyphs":[{"name":"tiny","alternateFor":"testHead","codepoint":"U+E005"}]}},
        "future":[null,false,true,{"x":"é"}]})","Fixture","1.2");
    REQUIRE((std::holds_alternative<Metadata>(parsed)));
    const auto& m = std::get<Metadata>(parsed);
    REQUIRE((m.issues.size()==4));
    REQUIRE((m.defaults.at("beamThickness")==rat(1,8)));
    REQUIRE((m.defaults.at("legerLineExtension").is_zero()));
    REQUIRE((m.text_families.at(1)=="\xF0\x9D\x84\x9E"));
    const auto& g = m.metrics.at("testHead");
    REQUIRE((g.box->sw.page_offset().y==rat(5,4)));
    REQUIRE((g.advance==rat(123,1000)));
    REQUIRE((g.anchors.at("future").x==rat(1,200)));
    REQUIRE((m.metrics.contains("4stringTabClef") && !m.metrics.contains("bad")));
    REQUIRE((m.components.at("combo").at(1)=="extra"));
    REQUIRE((m.classes.at("extra").front()=="test"));
    REQUIRE((m.alternates.at("alt")==0x1d100));
    REQUIRE((m.sets.at("ss01").variants.at("testHead").code==0xe005));
    REQUIRE((std::get<Error>(read_metadata(R"({"fontName":"X"})","Y"))==Error::name));
    REQUIRE((std::get<Error>(read_metadata(R"({"fontName":"X","fontVersion":"2"})","X","1"))==Error::version));
    const auto mixed = read_metadata(R"({"fontName":"X","fontVersion":1.20,
        "glyphBBoxes":[],"glyphAdvanceWidths":{"good":1},"engravingDefaults":{"bad":"wrong"},
        "sets":{"ss01":{"glyphs":[{"alternateFor":"base","name":"first","codepoint":"U+E001"},
        {"alternateFor":"base","name":"second","codepoint":"U+E002"},
        {"alternateFor":"other","name":"first","codepoint":"U+E003"}]}}})","X","1.2");
    REQUIRE((std::holds_alternative<Metadata>(mixed)));
    const auto& kept = std::get<Metadata>(mixed);
    REQUIRE((kept.metrics.at("good").advance==rat(1)));
    REQUIRE((kept.issues.size()==4));
    REQUIRE((kept.sets.at("ss01").variants.size()==1));
    REQUIRE((kept.alternates.size()==1));
    REQUIRE((kept.alternates.at("first")==0xe001));
    auto parse = [](const std::string& part) {
        return read_metadata("{\"fontName\":\"A\",\"x\":"+part+"}","A");
    };
    for (const char* bad : {"01","-","1.","1e","NaN","{}[]","[1,]","{\"a\":0,\"a\":1}",
                           R"("\uD800")",R"("\uDC00")","\"\xC0\x80\"","\"\xED\xA0\x80\"","\"\n\""})
        REQUIRE((std::get<Error>(parse(bad))==Error::syntax));
    REQUIRE((std::holds_alternative<Metadata>(parse(std::string(15,'[')+"0"+std::string(15,']')))));
    REQUIRE((std::get<Error>(parse(std::string(16,'[')+"0"+std::string(16,']')))==Error::limit));
    REQUIRE((std::holds_alternative<Metadata>(parse("\""+std::string(4096,'a')+"\""))));
    REQUIRE((std::get<Error>(parse("\""+std::string(4097,'a')+"\""))==Error::limit));
    REQUIRE((std::get<Error>(parse(std::string(16*1024*1024,' ')))==Error::limit));
    std::string many="{";
    for (int i=0;i<65536;++i) many+="\""+std::to_string(i)+"\":0,";
    REQUIRE((std::get<Error>(parse(many+"\"last\":0}"))==Error::limit));
}
TEST_CASE("SPEC-031-R-21 glyph resolution and drawing face metrics") {
    // SPEC-031 R-21..28, R-38
    auto a=make_face(1), b=make_face(2), c=make_face(3);
    Registry r;
    r.symbols["head"]={0xe001,0xe002};
    r.symbols["similar"]={0xe006,0};
    a.metadata.optional["head"]=0xe003;
    a.metadata.ligatures["head"]=0xe004;
    a.metadata.sets["ss01"]={"small","",{{"head",{"tiny",0xe005}}}};
    a.metadata.alternates["named"]=0xe001;
    a.metadata.sets["ss01"].variants["named"]={"tiny",0xe005};
    REQUIRE((r.lookup("named",a,&b,&c,"small").glyph==101));
    r.equivalents["head"]={"similar"};
    REQUIRE((r.lookup("head",a,&b,&c,"small").glyph==105));
    for (unsigned i=4;i>0;--i) {
        const auto cp=i==2?1u:i==1?2u:i;
        REQUIRE((r.lookup("head",a).glyph==100+cp));
        a.cmap[0xe000+cp]=0;
    }
    REQUIRE((r.lookup("head",a,&b).equivalent));
    a.cmap.clear();
    REQUIRE((r.lookup("head",a,&b,&c).face==b.key));
    REQUIRE((r.lookup("head",a,nullptr,&c).source==Source::reference));
    REQUIRE((r.lookup("head",a).source==Source::missing));
    REQUIRE((r.lookup("Head",b).source==Source::missing));
    REQUIRE((a.metadata.optional.at("head")==0xe003));
    // SPEC-031 R-31: the drawing face owns every individual metric.
    const auto hit = r.lookup("head",a,&b);
    b.metadata.metrics["head"].advance = rat(1,3);
    Metrics outline, defaults;
    outline.box = Box{};
    outline.advance = rat(2);
    defaults.anchors["stem"] = Point{};
    REQUIRE((!resolve_metrics(hit,a,outline,defaults)));
    const auto result = resolve_metrics(hit,b,outline,defaults);
    REQUIRE((result && result->values.advance == rat(1,3)));
    REQUIRE((result->advance == MetricSource::metadata));
    REQUIRE((result->box == MetricSource::outline));
    REQUIRE((result->anchors.at("stem") == MetricSource::defaults));
    REQUIRE((!resolve_metrics(r.lookup("missing",a),a,outline,defaults)));
}
} // namespace
TEST_CASE("SPEC-031-R-24 explicit combinations prefer complete same-face placements") {
    auto a = make_face(1), b = make_face(2);
    Registry r;
    r.symbols["left"] = {0xe001,0};
    r.symbols["right"] = {0xe002,0};
    b.metadata.ligatures["pair"] = 0xe003;
    b.metadata.components["pair"] = {"left","right","left"};
    a.metadata.metrics["left"].advance = rat(1,3);
    a.metadata.metrics["right"].advance = rat(1,2);
    b.metadata.metrics["left"].advance = rat(9);
    const auto run = r.lookup("pair",a,&b);
    REQUIRE(run.face == a.key);
    REQUIRE(run.glyph == 0);
    REQUIRE(run.components.size() == 3);
    REQUIRE(run.components[0].glyph == 101);
    REQUIRE(run.components[1].glyph == 102);
    REQUIRE(run.components[0].x == rat(0));
    REQUIRE(run.components[1].x == rat(1,3));
    REQUIRE(run.components[2].x == rat(5,6));
    REQUIRE(run.total_advance == rat(7,6));
    REQUIRE(!resolve_metrics(run,a,{},{}));
    REQUIRE(r.lookup("left",a,&b).components.empty());
    a.metadata.ligatures["pair"] = 0xe004;
    REQUIRE(r.lookup("pair",a,&b).glyph == 104);
    a.cmap.erase(0xe004);
    r.components["pair"] = {"left","right"};
    REQUIRE(r.lookup("pair",a).components.size() == 2);
    a.metadata.metrics.erase("right");
    REQUIRE(r.lookup("pair",a,&b).glyph == 203);
    a.metadata.metrics["right"].advance = rat(1);
    a.cmap.erase(0xe002);
    REQUIRE(r.lookup("pair",a,&b).components.empty());
    REQUIRE(r.lookup("pair",a).source == Source::missing);
    r.components["pair"] = {"pair","left"};
    REQUIRE(r.lookup("pair",a).source == Source::missing);
}
TEST_CASE("SPEC-031-R-51 deterministic synthetic measurements") {
    TextStyle style{};
    style.face.family="Fixture";
    style.points=rat(12);
    const FixedText text;
    REQUIRE((text.measure(style,U"B♭ A")->advance==rat(21)));
    REQUIRE((text.measure(style,U"")->ascent==rat(9)));
    REQUIRE((!text.measure(style,std::u32string(1,0xd800))));
}
