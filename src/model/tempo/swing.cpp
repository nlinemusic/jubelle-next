// jubelle_model (T-M01-06e): the resolved swing feel of an instrument at a
// position, with its source (SPEC-001-R-105, R-106), as documented in
// jubelle/model/tempo.h.
#include "jubelle/model/tempo.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/time.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <tuple>

namespace jubelle::model {

using core::FlowInstant;
using core::Result;

Result<ResolvedFeel> resolve_swing(const Score& score, Id flow, Id instrument,
                                   const Anchor& at) noexcept {
    const Object* fo = score.find(flow);
    const auto* fd = fo ? std::get_if<FlowData>(&fo->data) : nullptr;
    const Object* io = score.find(instrument);
    if (fd == nullptr || io == nullptr || io->kind() != ObjectKind::instrument) {
        return core::fail(detail::precondition_at("resolve_swing", flow));
    }
    return detail::guarded<Result<ResolvedFeel>>("resolve_swing", [&]() -> Result<ResolvedFeel> {
        BarMap map;
        JM_ASSIGN(map, BarMap::build(score, flow));
        FlowInstant here;
        JM_ASSIGN(here, map.instant(at));
        const Id player = io->parent;
        // The latest candidate at or before the position; ties to the
        // higher ID.
        using Key = std::tuple<FlowInstant, Id>;
        auto better = [](const std::optional<Key>& best, const Key& k) {
            return !best || *best < k;
        };

        // (a) The per-instrument override in force (a whole-flow override
        // counts as starting at the flow start).
        std::optional<Key> best_override;
        const SwingOverrideData* override_data = nullptr;
        for (Id o : fd->swing_overrides) {
            const Object* oo = score.find(o);
            const auto* d = oo ? std::get_if<SwingOverrideData>(&oo->data) : nullptr;
            if (d == nullptr || d->instrument != instrument) {
                continue;
            }
            FlowInstant from{Rational(), std::numeric_limits<std::int32_t>::min()};
            if (d->from) {
                JM_ASSIGN(from, map.instant(*d->from));
            }
            if (here < from) {
                continue;
            }
            const Key k{from, o};
            if (better(best_override, k)) {
                best_override = k;
                override_data = d;
            }
        }
        if (override_data != nullptr) {
            return ResolvedFeel{override_data->feel, FeelSource::instrument_override,
                                std::get<1>(*best_override)};
        }

        // (b) The latest positional change including the instrument's
        // player.
        std::optional<Key> best_change;
        const SwingChangeData* change_data = nullptr;
        for (Id c : fd->swing_changes) {
            const Object* co = score.find(c);
            const auto* d = co ? std::get_if<SwingChangeData>(&co->data) : nullptr;
            if (d == nullptr ||
                (!d->players.empty() &&
                 !std::binary_search(d->players.begin(), d->players.end(), player))) {
                continue;
            }
            FlowInstant from;
            JM_ASSIGN(from, map.instant(d->position));
            if (here < from) {
                continue;
            }
            const Key k{from, c};
            if (better(best_change, k)) {
                best_change = k;
                change_data = d;
            }
        }
        if (change_data != nullptr) {
            return ResolvedFeel{change_data->feel, FeelSource::positional_change,
                                std::get<1>(*best_change)};
        }

        // (c) The score default.
        const auto settings = score.children(Id(), Slot::score_playback_settings);
        if (!settings.empty()) {
            const Object* so = score.find(settings.front());
            if (const auto* d = so ? std::get_if<PlaybackSettingsData>(&so->data) : nullptr) {
                return ResolvedFeel{d->default_feel, FeelSource::score_default, so->id};
            }
        }
        return ResolvedFeel{FeelRef{}, FeelSource::score_default, Id()};
    });
}

} // namespace jubelle::model
