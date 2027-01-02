#pragma once
#include "notes.h"
#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <vector>

namespace jubelle::perform::clock {
// Worker-side storage only. A dependency revision covers the full local
// input including neighbouring attacks, incoming holds and outgoing targets.
// With no complete dependency certificate the worker always regenerates.
struct ChunkKey {
    core::Id bar, instrument;
    std::uint32_t occurrence;
    auto operator<=>(const ChunkKey&) const = default;
};
struct RelativeAttack {
    AttackKey key;
    Tick begin,end;
    Pitch pitch;
    unsigned velocity;
    bool operator==(const RelativeAttack&) const = default;
};
struct VisitInput {
    ChunkKey key;
    Tick origin;
    std::optional<std::uint64_t> dependencies;
};
using Attacks=std::vector<RelativeAttack>;
class Chunks {
    struct Slot {
        VisitInput visit;
        std::shared_ptr<const Attacks> events;
    };
    std::map<ChunkKey,Slot> slots;
    std::vector<ChunkKey> order;
    static bool fits(Tick origin,Tick delta) noexcept {
        return delta<0 ? origin>=std::numeric_limits<Tick>::min()-delta
                       : origin<=std::numeric_limits<Tick>::max()-delta;
    }
public:
    // Build a candidate independently. Failure cannot expose a mixture of revisions.
    template<class Build>
    bool update(std::span<const VisitInput> inputs,bool changedOrder,Build build) {
        Chunks next;
        next.order.reserve(inputs.size());
        for (auto visit:inputs) {
            if (!visit.key.bar.is_valid() || !visit.key.instrument.is_valid() || !visit.key.occurrence)
                return false;
            const auto old=slots.find(visit.key);
            std::shared_ptr<const Attacks> events;
            if (!changedOrder && visit.dependencies && old!=slots.end() &&
                visit.dependencies==old->second.visit.dependencies) events=old->second.events;
            else {
                auto result=build(visit);
                if (!result) return false;
                events=std::make_shared<const Attacks>(std::move(*result));
            }
            for (const auto& e:*events) {
                if (e.key.played_bar!=visit.key.bar || e.key.occurrence!=visit.key.occurrence ||
                    !e.key.note.is_valid() || e.begin>=e.end || !fits(visit.origin,e.begin) ||
                    !fits(visit.origin,e.end) || !e.velocity || e.velocity>127) return false;
            }
            if (!next.slots.emplace(visit.key,Slot{visit,std::move(events)}).second) return false;
            next.order.push_back(visit.key);
        }
        *this=std::move(next);
        return true;
    }
    template<class Emit>
    void for_each(Emit emit) const {
        for (auto key:order) {
            const auto& slot=slots.at(key);
            for (const auto& e:*slot.events)
                emit(key,e,slot.visit.origin+e.begin,slot.visit.origin+e.end);
        }
    }
};
}
