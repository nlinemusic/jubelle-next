#pragma once
#include "jubelle/model/pitch.h"
#include "jubelle/core/id.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <vector>

namespace jubelle::arranging {
using core::Rational;
using model::SpelledPitch;
using Chord=std::vector<SpelledPitch>;
enum class Fewer { lowest, rest, melody };
struct Slice {
    Rational from,to;
    // Nested actual/normal ratios and group offsets in outer-to-inner order.
    std::vector<std::pair<Rational,Rational>> tuplets;
    Chord concert;
    bool sameRhythm(const Slice& b) const {
        return from==b.from && to==b.to && tuplets==b.tuplets;
    }
};
// Pure preview of one synchronised segment. Empty output chords mean rests.
inline std::optional<std::vector<Chord>> explode(std::span<const Slice> sources,
                                                 std::size_t destinations,Fewer fewer) {
    if (!destinations || sources.empty()) return {};
    std::vector<std::pair<Rational,SpelledPitch>> pitches;
    for (const auto& s:sources) {
        if (s.from>=s.to || !sources.front().sameRhythm(s)) return {};
        for (auto pitch:s.concert) {
            auto key=pitch.semitone();
            if (!key) return {};
            pitches.emplace_back(*key,pitch);
        }
    }
    std::stable_sort(pitches.begin(),pitches.end(),[](const auto& a,const auto& b) {
        return a.first>b.first;
    });
    std::vector<Chord> result(destinations);
    for (std::size_t i=0; i<pitches.size(); ++i) {
        auto& chord=result[std::min(i,destinations-1)];
        auto p=pitches[i].second;
        if (std::find(chord.begin(),chord.end(),p)==chord.end()) chord.push_back(p);
    }
    if (!pitches.empty() && fewer!=Fewer::rest) {
        auto p=fewer==Fewer::lowest ? pitches.back().second : pitches.front().second;
        for (auto i=pitches.size(); i<destinations; ++i) result[i].push_back(p);
    }
    return result;
}

inline std::optional<std::vector<Slice>> implode(std::span<const Slice> sources) {
    std::vector<Slice> voices;
    for (auto& s:sources) {
        if (s.from>=s.to) return {};
        auto match=std::find_if(voices.begin(),voices.end(),[&](const auto& v){return v.sameRhythm(s);});
        if (match==voices.end()) {
            if (voices.size()==8) return {};
            voices.push_back({s.from,s.to,s.tuplets,{}});
            match=voices.end()-1;
        }
        for (auto pitch:s.concert) {
            auto& notes=match->concert;
            if (std::find(notes.begin(),notes.end(),pitch)==notes.end()) notes.push_back(pitch);
        }
    }
    return voices;
}

// Exact conversion with the caller's effective written-to-concert interval,
// including the active key spelling adjustment. Refuse unsupported spellings.
inline std::optional<Chord> shift(std::span<const SpelledPitch> pitches,model::SpelledInterval interval) {
    Chord out;
    out.reserve(pitches.size());
    for (auto p:pitches) {
        auto moved=model::transpose(p,interval);
        if (!moved) return {};
        auto semitone=moved->semitone();
        if (!semitone || semitone->sign()<0 || *semitone>Rational::integer(127)) return {};
        out.push_back(*moved);
    }
    return out;
}

struct Passage {
    core::Id staff;
    std::vector<unsigned> voices;
    Rational from,to;
    bool valid() const {
        if (!staff.is_valid() || voices.empty() || from.sign()<0 || to<=from) return false;
        std::array<bool,9> seen{};
        for (auto v:voices) {
            if (!v || v>8 || seen[v]) return false;
            seen[v]=true;
        }
        return true;
    }
};
// Compare within a single flow, after the caller normalises anchors.
inline bool disjoint(const Passage& a,const Passage& b) {
    if (!a.valid() || !b.valid()) return false;
    if (a.staff!=b.staff || a.to<=b.from || b.to<=a.from) return true;
    for (auto v:a.voices)
        if (std::find(b.voices.begin(),b.voices.end(),v)!=b.voices.end()) return false;
    return true;
}
inline std::optional<unsigned> followerVoice(const Passage& a,const Passage& b,unsigned source) {
    if (!disjoint(a,b) || a.voices.size()!=b.voices.size()) return {};
    for (std::size_t i=0; i<a.voices.size(); ++i)
        if (a.voices[i]==source) return b.voices[i];
    return {};
}
}

namespace jubelle::arranging {
// Segment-major preview. Rows contain one slice per source in score order.
// Failure returns only the first bad row, never a partially writable edit.
enum class Operation { distribute, combine };
struct Preview {
    std::vector<std::vector<Slice>> rows;
    std::optional<std::size_t> failed;
    std::size_t reused{};
};
inline Preview planRows(std::span<const std::vector<Slice>> rows,Operation op,
                        std::size_t destinations=1,Fewer fewer=Fewer::lowest) {
    if (rows.empty() || !destinations || rows.front().empty()) return {{},0};
    Preview plan;
    plan.rows.reserve(rows.size());
    for (std::size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i];
        if (row.size()!=rows.front().size()) return {{},i};
        bool reuse=i && op==Operation::distribute;
        for (std::size_t j=0;j<row.size();++j) {
            const auto& s=row[j];
            if (s.from.sign()<0 || s.from>=s.to ||
                (i && rows[i-1][j].to!=s.from)) return {{},i};
            if (op==Operation::distribute && !s.sameRhythm(row.front())) return {{},i};
            if (reuse && s.concert!=rows[i-1][j].concert) reuse=false;
        }
        if (op==Operation::combine) {
            auto voices=implode(row);
            if (!voices) return {{},i};
            plan.rows.push_back(std::move(*voices));
            continue;
        }
        // Only the pitch distribution is reusable. Rebuild boundaries
        // and tuplet context from this row, even when the chord repeats.
        std::vector<Slice> output;
        output.reserve(destinations);
        auto append=[&](Chord notes) {
            const auto& s=row.front();
            output.push_back({s.from,s.to,s.tuplets,std::move(notes)});
        };
        if (reuse) {
            ++plan.reused;
            for (const auto& prior:plan.rows.back()) append(prior.concert);
        } else {
            auto chords=explode(row,destinations,fewer);
            if (!chords) return {{},i};
            for (auto& chord:*chords) append(std::move(chord));
        }
        plan.rows.push_back(std::move(output));
    }
    return plan;
}
}
