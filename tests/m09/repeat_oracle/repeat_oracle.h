#pragma once

// Test-only, independently written SPEC-060 v0.2 R-06, R-08..R-12, R-16
// oracle for whole-bar, sequential (non-nested) repeat sections.
// No production interfaces, source or storage types enter this helper.
#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <vector>

namespace repeat_oracle {

struct Bar {
    bool start{};
    bool section_start{};
    std::optional<unsigned> end_count;
    bool repeat_on{true};
};
struct Ending {
    std::size_t first{}, last{}; // inclusive
    std::vector<unsigned> numbers;
    bool play{true};
};
struct Group {
    std::vector<Ending> endings; // consecutive physical ranges; disjoint pass numbers
};
struct Visit {
    std::size_t bar{};
    unsigned pass{1};
    friend bool operator==(const Visit&, const Visit&) = default;
};
struct Track {
    std::vector<Bar> bars;
    std::vector<Group> groups;
};
struct Section {
    std::size_t first{}, last{};
    const Group* group{};
    std::vector<unsigned> passes;
};

inline const Ending* ending_for(const Group& g, unsigned pass) {
    for (const auto& e : g.endings)
        if (std::find(e.numbers.begin(), e.numbers.end(), pass) != e.numbers.end())
            return &e;
    return nullptr;
}

inline std::vector<unsigned> performed_passes(const Track& t, const Group& g) {
    unsigned maximum=0;
    for (const auto& e : g.endings)
        for (unsigned n : e.numbers) maximum=std::max(maximum,n);
    if (maximum==0 || maximum>1000) throw std::invalid_argument("bounded ending numbers");
    // First missing number terminates the section, even if later numbers exist.
    unsigned n=1;
    while(n<=maximum && ending_for(g,n)) ++n;
    if(n>maximum && !t.bars.at(ending_for(g,maximum)->last).end_count) --n;
    std::vector<unsigned> p;
    for(unsigned i=1;i<=n;++i) {
        const auto* e=ending_for(g,i);
        if(e && (!e->play || (t.bars.at(e->last).end_count && !t.bars.at(e->last).repeat_on)))
            continue;
        p.push_back(i);
    }
    return p;
}

inline std::vector<Section> sections(const Track& t) {
    std::vector<Section> out;
    std::size_t start=0;
    for(std::size_t i=0;i<t.bars.size();++i) {
        const auto& bar=t.bars[i];
        if(bar.start || bar.section_start) start=i;
        auto group=std::find_if(t.groups.begin(),t.groups.end(),[&](const Group& g) {
            return !g.endings.empty() && g.endings.front().first==i;
        });
        if(group!=t.groups.end()) {
            const auto last=group->endings.back().last;
            if(last<i || last>=t.bars.size()) throw std::invalid_argument("invalid ending range");
            out.push_back({start,last,&*group,performed_passes(t,*group)});
            i=last;
            start=last+1;
        } else if(bar.end_count) {
            const unsigned count=bar.repeat_on?*bar.end_count:1;
            if(count==0 || count>1000) throw std::invalid_argument("bounded repeat count");
            Section s{start,i,nullptr,{}};
            for(unsigned n=1;n<=count;++n) s.passes.push_back(n);
            out.push_back(std::move(s));
            start=i+1;
        }
    }
    return out;
}

// Moves a program counter one sounding bar at a time; jumps back to the
// start at a repeat/ending boundary. P is calculated before visits, so a
// disabled ending never causes an accidental extra body traversal.
// An empty P plays the body once (pass 1, provisional label for adapter).
inline std::optional<std::vector<Visit>> simulate(const Track& t, std::size_t cap=200000) {
    const auto rules=sections(t);
    std::vector<Visit> visits;
    std::size_t at=0, section=0, pass_index=0;
    while(at<t.bars.size()) {
        if(section==rules.size() || at<rules[section].first) {
            if(visits.size()==cap) return std::nullopt;
            visits.push_back({at++,1});
            continue;
        }
        const auto& s=rules[section];
        const unsigned pass=s.passes.empty()?1:s.passes.at(pass_index);
        if(s.group && at>=s.group->endings.front().first) {
            const auto* ending=s.passes.empty()?nullptr:ending_for(*s.group,pass);
            if(!ending) at=s.last+1;
            else if(at<ending->first) at=ending->first;
            else if(at>ending->last) at=s.last+1;
        }
        if(at<=s.last) {
            if(visits.size()==cap) return std::nullopt;
            const auto played=at;
            visits.push_back({at++,pass});
            if(s.group && played>=s.group->endings.front().first) {
                const auto* ending=s.passes.empty()?nullptr:ending_for(*s.group,pass);
                if(ending && at==ending->last+1) at=s.last+1;
            }
        }
        if(at>s.last) {
            if(pass_index+1<s.passes.size()) { ++pass_index; at=s.first; }
            else { ++section; pass_index=0; }
        }
    }
    return visits;
}

} // namespace repeat_oracle
