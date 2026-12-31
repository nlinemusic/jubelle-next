#include "standard14.h"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
TEST_CASE("SPEC-031-R-21 standard registry coverage and identity") {
    const auto& t = jubelle::fonts::standard14();
    REQUIRE_FALSE((&t != &jubelle::fonts::standard14()));
    REQUIRE_FALSE((t.symbols.size()!=2932 || t.inverse.size()!=2932 || t.classes.size()!=85 ||
        t.ranges.size()!=131 || !t.symbols.contains("4stringTabClef")));
    for (const auto& [name,s] : t.symbols) {
        REQUIRE_FALSE((t.inverse.at(s.standard)!=name || !t.range_of.contains(name)));
        if (auto found=t.classes_of.find(name); found!=t.classes_of.end())
            for (const auto& tag : found->second) {
                const auto& names=t.classes.at(tag);
                REQUIRE_FALSE((std::find(names.begin(),names.end(),name)==names.end()));
            }
    }
}
