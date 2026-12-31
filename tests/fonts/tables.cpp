#include "standard14.h"
#include <algorithm>
int main() {
    const auto t = jubelle::fonts::standard14();
    if (t.symbols.size()!=2932 || t.inverse.size()!=2932 || t.classes.size()!=85 ||
        t.ranges.size()!=131 || !t.symbols.contains("4stringTabClef")) return 1;
    for (const auto& [name,s] : t.symbols) {
        if (t.inverse.at(s.standard)!=name || !t.range_of.contains(name)) return 2;
        if (auto found=t.classes_of.find(name); found!=t.classes_of.end())
            for (const auto& tag : found->second) {
                const auto& names=t.classes.at(tag);
                if (std::find(names.begin(),names.end(),name)==names.end()) return 3;
            }
    }
}
