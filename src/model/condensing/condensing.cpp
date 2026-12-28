// jubelle_model (T-M01-06f): the compatibility rule of custom condensing
// groups (SPEC-001-R-127, INV-044), jubelle/model/condensing.h.
#include "jubelle/model/condensing.h"

#include "../organisation/score_internal.h"

#include <algorithm>
#include <new>

namespace jubelle::model {

namespace {

// The staff kinds of an instrument's staves, in order.
std::vector<StaffKind> staff_kinds(const Score& s, const InstrumentData& inst) {
    std::vector<StaffKind> kinds;
    for (Id st : inst.staves) {
        ObjectRef o = s.find(st);
        if (const auto* sd = o ? o->get_if<StaffData>() : nullptr) {
            kinds.push_back(sd->type.kind);
        }
    }
    return kinds;
}

} // namespace

bool condensing_group_compatible(const Score& score, Id layout,
                                 std::span<const Id> players) noexcept {
    // Allocation failure (memory.E-NOMEM) reads as "not compatible": the
    // function returns a plain answer and never throws (SPEC-002-R-78).
    auto check = [&]() -> bool {
        if (players.size() < 2 || players.size() > 4) {
            return false;
        }
        ObjectRef lo = score.find(layout);
        const auto* ld = lo ? lo->get_if<LayoutData>() : nullptr;
        if (ld == nullptr) {
            return false;
        }
        CondensingOptions options;
        if (ld->condensing_settings.size() == 1) {
            ObjectRef so = score.find(ld->condensing_settings.front());
            if (const auto* sd = so ? so->get_if<CondensingSettingsData>() : nullptr) {
                options = sd->options;
            }
        }
        const bool mix = options.mix_transpositions && ld->concert_pitch;
        const InstrumentData* first = nullptr;
        std::vector<StaffKind> first_kinds;
        std::vector<Id> seen;
        for (Id p : players) {
            if (std::find(seen.begin(), seen.end(), p) != seen.end()) {
                return false;
            }
            seen.push_back(p);
            ObjectRef po = score.find(p);
            const auto* pd = po ? po->get_if<PlayerData>() : nullptr;
            if (pd == nullptr || pd->instruments.empty()) {
                return false;
            }
            ObjectRef io = score.find(pd->instruments.front());
            const auto* inst = io ? io->get_if<InstrumentData>() : nullptr;
            if (inst == nullptr) {
                return false;
            }
            if (first == nullptr) {
                first = inst;
                first_kinds = staff_kinds(score, *inst);
                continue;
            }
            if (inst->type_id != first->type_id || staff_kinds(score, *inst) != first_kinds ||
                (!mix && !(inst->transposition == first->transposition))) {
                return false;
            }
        }
        return true;
    };
    try {
        return check();
    } catch (const std::bad_alloc&) {
        return false;
    }
}

} // namespace jubelle::model
