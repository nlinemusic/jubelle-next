// jubelle_model (T-M01-06e): per-object value checks of key signatures and
// key changes (the rules documented in key_data.h).
#include "keys_internal.h"

#include "../organisation/score_internal.h"
#include "../structure/structure_internal.h"
#include "../time/extension_internal.h"

namespace jubelle::model::detail {

using core::Result;

namespace {

Result<void> bad(core::StaticText what) {
    return core::fail(precondition(what));
}

template <class E>
bool enum_le(E value, E last) noexcept {
    return static_cast<std::uint32_t>(value) <= static_cast<std::uint32_t>(last);
}

bool anchor_ok(const Anchor& a) {
    return a.offset.sign() >= 0 && a.grace_slot <= 0;
}

} // namespace

// SPEC-001-R-108. [confirm] The display octave of a custom accidental lies
// from -1 to 9 (the octaves of the stored pitch range, SPEC-001-INV-025).
Result<void> check_key_signature(const KeySignature& k) {
    switch (k.form) {
    case KeyForm::standard:
        if (k.fifths < -15 || k.fifths > 15 || (k.mode && !enum_le(*k.mode, KeyMode::locrian)) ||
            !k.accidentals.empty()) {
            return bad("key: standard key values");
        }
        return {};
    case KeyForm::custom:
        if (k.fifths != 0 || k.mode || k.accidentals.empty()) {
            return bad("key: custom key values");
        }
        for (const KeyAccidental& a : k.accidentals) {
            if (!enum_le(a.letter, Letter::B) || a.alteration < Rational::integer(-3) ||
                a.alteration > Rational::integer(3) ||
                (a.octave && (*a.octave < -1 || *a.octave > 9))) {
                return bad("key: custom accidental");
            }
        }
        return {};
    case KeyForm::open:
        if (k.fifths != 0 || k.mode || !k.accidentals.empty()) {
            return bad("key: open key values");
        }
        return {};
    }
    return bad("key: form");
}

Result<void> check_extended_values(const KeyChangeData& d) {
    if (!anchor_ok(d.position) || !enum_le(d.cancellation, CancellationDisplay::hide)) {
        return bad("key_change values");
    }
    JM_TRY(check_key_signature(d.key));
    for (std::size_t i = 0; i < d.written.size(); ++i) {
        if (!d.written[i].instrument.is_valid() ||
            (i > 0 && !(d.written[i - 1].instrument < d.written[i].instrument))) {
            return bad("key_change.written: instruments sorted, unique");
        }
        JM_TRY(check_key_signature(d.written[i].key));
    }
    return {};
}

Result<void> check_extended_values(const LocalKeyChangeData& d) {
    if (!anchor_ok(d.position) || !enum_le(d.cancellation, CancellationDisplay::hide)) {
        return bad("local_key_change values");
    }
    JM_TRY(check_key_signature(d.key));
    if (d.written) {
        JM_TRY(check_key_signature(*d.written));
    }
    return {};
}

} // namespace jubelle::model::detail
