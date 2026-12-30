// jubelle_model (T-M01-06e): the key in force and the derived written key
// (SPEC-001-R-109 to R-111).
#include "jubelle/model/keys.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/time.h"

#include <cstdlib>
#include <limits>

namespace jubelle::model {

using core::Result;

namespace {

constexpr std::int64_t limit = std::numeric_limits<std::int64_t>::max() / 16;

// a x b for |b| <= 16, or false when |a| is too large.
bool mul(std::int64_t a, std::int64_t b, std::int64_t& out) {
    if (a > limit || a < -limit) {
        return false;
    }
    out = a * b;
    return true;
}
// a - b for operands within +-limit, or false.
bool sub(std::int64_t a, std::int64_t b, std::int64_t& out) {
    if (a > limit || a < -limit || b > limit || b < -limit) {
        return false;
    }
    out = a - b;
    return true;
}

auto pre(core::StaticText what, Id at = Id()) {
    return core::fail(detail::precondition_at(what, at));
}

// The written fifths of a standard key by the fewer-accidentals policy.
std::int64_t simplify(std::int64_t w, std::int64_t transposition_fifths) {
    std::int64_t best = w;
    for (std::int64_t c : {w - 24, w - 12, w + 12, w + 24}) {
        if (std::llabs(c) < std::llabs(best)) {
            best = c;
        }
    }
    if (std::llabs(best) == 6) {
        const std::int64_t m = ((transposition_fifths % 12) + 12) % 12;
        const bool flat_instrument = m == 10 || m == 9; // -2 (B flat), -3 (E flat)
        best = flat_instrument ? -6 : 6;
    }
    return best;
}

} // namespace

Result<std::int64_t> interval_fifths(const SpelledInterval& interval) noexcept {
    const Rational c = interval.semitones();
    if (!c.is_integer()) {
        return pre("interval_fifths: microtonal interval");
    }
    // 7c - 12s, checked.
    std::int64_t a = 0;
    std::int64_t b = 0;
    std::int64_t r = 0;
    if (!mul(c.num(), 7, a) || !mul(interval.steps(), 12, b) ||
        !sub(a, b, r)) {
        return core::fail(detail::overflow("interval_fifths"));
    }
    return r;
}

Result<KeySignature> written_key(const KeySignature& concert, const SpelledInterval& transposition,
                                 EnharmonicPolicy policy) noexcept {
    return detail::guarded<Result<KeySignature>>("written_key", [&]() -> Result<KeySignature> {
        KeySignature out = concert;
        switch (concert.form) {
        case KeyForm::open:
            return out;
        case KeyForm::standard: {
            std::int64_t f = 0;
            JM_ASSIGN(f, interval_fifths(transposition));
            std::int64_t w = 0;
            if (!sub(concert.fifths, f, w)) {
                return core::fail(detail::overflow("written_key"));
            }
            if (policy == EnharmonicPolicy::fewer_accidentals && f != 0) {
                w = simplify(w, f);
            }
            out.fifths = w;
            return out;
        }
        case KeyForm::custom: {
            SpelledInterval down;
            JM_ASSIGN(down, transposition.negated());
            for (KeyAccidental& a : out.accidentals) {
                SpelledPitch p;
                JM_ASSIGN(p, SpelledPitch::make(a.letter, a.alteration, 4));
                SpelledPitch moved;
                JM_ASSIGN(moved, transpose(p, down));
                a.letter = moved.letter();
                a.alteration = moved.alteration();
            }
            return out;
        }
        }
        return pre("written_key: form");
    });
}

namespace {

struct Found {
    core::FlowInstant at;
    Id id;
    const KeySignature* key = nullptr;
};

Result<KeyInForce> key_at_impl(const Score& score, Id flow, Id staff, const Anchor& at) {
    ObjectRef fo = score.find(flow);
    const auto* fd = fo ? fo->get_if<FlowData>() : nullptr;
    ObjectRef so = score.find(staff);
    if (fd == nullptr || so == nullptr || so->kind() != ObjectKind::staff) {
        return core::fail(detail::precondition_at("key_at", flow));
    }
    BarMap map;
    JM_ASSIGN(map, BarMap::build(score, flow));
    core::FlowInstant here;
    JM_ASSIGN(here, map.instant(at));
    auto latest = [&](std::span<const Id> list, auto get) -> std::optional<Found> {
        std::optional<Found> best;
        for (Id id : list) {
            ObjectRef o = score.find(id);
            if (o == nullptr) {
                continue;
            }
            const auto [pos, key] = get(o->data);
            if (pos == nullptr) {
                continue;
            }
            auto i = map.instant(*pos);
            if (!i || here < *i) {
                continue;
            }
            if (!best || best->at < *i || (best->at == *i && best->id < id)) {
                best = Found{*i, id, key};
            }
        }
        return best;
    };
    const auto global = latest(fd->key_changes, [](const DataRef& d) {
        const auto* k = data_if<KeyChangeData>(d);
        return std::pair<const Anchor*, const KeySignature*>(k ? &k->position : nullptr,
                                                             k ? &k->key : nullptr);
    });
    std::optional<Found> local;
    bool yields = true;
    for (Id tl : fd->staff_timelines) {
        ObjectRef t = score.find(tl);
        const auto* td = t ? t->get_if<StaffTimelineData>() : nullptr;
        if (td == nullptr || td->staff != staff) {
            continue;
        }
        local = latest(td->local_keys, [](const DataRef& d) {
            const auto* k = data_if<LocalKeyChangeData>(d);
            return std::pair<const Anchor*, const KeySignature*>(k ? &k->position : nullptr,
                                                                 k ? &k->key : nullptr);
        });
        if (local) {
            yields = score.find(local->id)->get<LocalKeyChangeData>().yields_to_global;
        }
    }
    KeyInForce out;
    out.key.form = KeyForm::open;
    const bool use_local = local && (!global || !yields || !(local->at < global->at));
    if (use_local) {
        out.key = *local->key;
        out.source = local->id;
        out.local = true;
    } else if (global) {
        out.key = *global->key;
        out.source = global->id;
    }
    return out;
}

} // namespace

Result<KeyInForce> key_at(const Score& score, Id flow, Id staff, const Anchor& at) noexcept {
    return detail::guarded<Result<KeyInForce>>(
        "key_at", [&]() { return key_at_impl(score, flow, staff, at); });
}

Result<KeySignature> written_key_at(const Score& score, Id flow, Id staff, const Anchor& at,
                                    EnharmonicPolicy policy) noexcept {
    return detail::guarded<Result<KeySignature>>("written_key_at", [&]() -> Result<KeySignature> {
        KeyInForce k;
        JM_ASSIGN(k, key_at_impl(score, flow, staff, at));
        ObjectRef so = score.find(staff);
        ObjectRef io = so ? score.find(so->parent) : nullptr;
        const auto* inst = io ? io->get_if<InstrumentData>() : nullptr;
        if (inst == nullptr) {
            return pre("written_key_at: instrument", staff);
        }
        if (inst->key_signature_policy == KeySignaturePolicy::none) {
            KeySignature open;
            open.form = KeyForm::open;
            return open;
        }
        if (k.source.is_valid()) {
            // T-M01-14: the ObjectRef is kept, as d refers into it (a
            // reference to the data of a temporary ObjectRef dangled; MSVC
            // ASan stack-use-after-scope, manual run 52701935376).
            const ObjectRef source = score.find(k.source);
            const DataRef& d = source->data;
            if (const auto* g = data_if<KeyChangeData>(d)) {
                for (const WrittenKeyOverride& w : g->written) {
                    if (w.instrument == io->id) {
                        return KeySignature(w.key);
                    }
                }
            } else if (const auto* l = data_if<LocalKeyChangeData>(d); l && l->written) {
                return KeySignature(*l->written);
            }
        }
        return written_key(k.key, inst->transposition, policy);
    });
}

} // namespace jubelle::model
