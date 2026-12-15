#include "jubelle/model/operations.h"

#include <algorithm>
#include <array>
#include <limits>
#include <new>
#include <vector>
#include <utility>

namespace jubelle::model {
namespace {

core::Error precondition(core::StaticText operation) noexcept {
    core::Error error(core::ErrorCode::model_precondition);
    error.add_context(core::ContextKind::operation, operation);
    return error;
}

core::Error invariant(core::StaticText operation, Id id = {}) noexcept {
    core::Error error(core::ErrorCode::model_invariant);
    error.add_context(core::ContextKind::operation, operation);
    if (id.is_valid()) error.add_context(core::ContextKind::object, id.value());
    return error;
}

bool insert_unique(std::vector<std::uint64_t>& ids, Id id) {
    if (!id.is_valid()) return false;
    if (std::find(ids.begin(), ids.end(), id.value()) != ids.end()) return false;
    ids.push_back(id.value());
    return true;
}

core::Result<Rational> meter_bar_duration_impl(const Meter& meter) noexcept try {
    if (meter.open) return Rational{};
    if (meter.groups.empty() || meter.groups[0].numerators.empty())
        return core::fail(precondition("model.meter.invalid_signature"));
    for (const auto& group : meter.groups) {
        if (group.numerators.empty() || group.denominator == 0)
            return core::fail(precondition("model.meter.invalid_signature"));
        for (const auto numerator : group.numerators)
            if (numerator == 0)
                return core::fail(precondition("model.meter.zero_numerator"));
    }
    if (meter.display_style == MeterDisplayStyle::custom_glyphs &&
        meter.custom_glyphs.empty())
        return core::fail(precondition("model.meter.custom_glyphs_empty"));
    Rational total{};
    for (const auto numerator : meter.groups[0].numerators) {
        const auto value = Rational::make(numerator, meter.groups[0].denominator);
        if (!value) return core::fail(value.error());
        const auto sum = total.add(value.value());
        if (!sum) return core::fail(sum.error());
        total = sum.value();
    }
    if (!meter.beat_grouping.empty()) {
        Rational beat_total{};
        for (const auto beat : meter.beat_grouping) {
            if (beat <= Rational{})
                return core::fail(precondition("model.meter.invalid_beat_group"));
            const auto sum = beat_total.add(beat);
            if (!sum) return core::fail(sum.error());
            beat_total = sum.value();
        }
        if (beat_total != total)
            return core::fail(precondition("model.meter.beat_grouping_sum"));
    }
    return total;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<void> assign_instrument_identity(Score& score, Instrument& instrument) noexcept try {
    if (instrument.staves.empty())
        return core::fail(precondition("model.assign_instrument_identity.requires_staff"));
    auto instrument_id = score.id_allocator.allocate();
    if (!instrument_id) return core::fail(instrument_id.error());
    instrument.id = instrument_id.value();

    const auto original_staves = instrument.staves;
    for (std::size_t i = 0; i < original_staves.size(); ++i) {
        Staff staff = original_staves[i];
        auto staff_id = score.id_allocator.allocate();
        if (!staff_id) return core::fail(staff_id.error());
        staff.id = staff_id.value();
        auto staves = instrument.staves.set(i, staff);
        if (!staves) return core::fail(staves.error());
        instrument.staves = std::move(staves).value();
    }

    for (std::size_t i = 0; i < original_staves.size(); ++i) {
        Staff staff = instrument.staves[i];
        if (staff.mirror && staff.mirror_source_staff.is_valid()) {
            bool remapped = false;
            for (std::size_t j = 0; j < original_staves.size(); ++j) {
                if (original_staves[j].id != staff.mirror_source_staff) continue;
                staff.mirror_source_staff = instrument.staves[j].id;
                remapped = true;
                break;
            }
            if (!remapped)
                return core::fail(precondition("model.assign_instrument_identity.mirror_source_outside_subtree"));
            auto staves = instrument.staves.set(i, staff);
            if (!staves) return core::fail(staves.error());
            instrument.staves = std::move(staves).value();
        }
    }
    return {};
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

bool valid_line_count(const Staff& staff) noexcept {
    switch (staff.kind) {
    case StaffKind::standard: return staff.line_count >= 1 && staff.line_count <= 12;
    case StaffKind::percussion: return staff.line_count >= 1 && staff.line_count <= 5;
    case StaffKind::tablature: return staff.line_count >= 1 && staff.line_count <= 12;
    case StaffKind::slash: return staff.line_count >= 1 && staff.line_count <= 12;
    }
    return false;
}

} // namespace


core::Result<IdReservation> allocate_ids(const Score& score,
                                          std::uint32_t count) noexcept try {
    if (!score.document_id.is_valid())
        return core::fail(precondition("model.allocate_ids.document_id"));
    IdReservation reservation;
    reservation.score = score;
    for (std::uint32_t i = 0; i < count; ++i) {
        auto id = reservation.score.id_allocator.allocate();
        if (!id) return core::fail(id.error());
        auto ids = reservation.ids.push_back(id.value());
        if (!ids) return core::fail(ids.error());
        reservation.ids = std::move(ids).value();
    }
    return reservation;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Rational> meter_bar_duration(const Meter& meter) noexcept try {
    return meter_bar_duration_impl(meter);
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<void> validate_score_structure(const Score& score) noexcept try {
    if (!score.document_id.is_valid() || score.schema_version == 0 || score.flows.empty())
        return core::fail(precondition("model.validate_score_structure.root"));

    try {
        std::vector<std::uint64_t> ids;
        std::uint64_t largest_id = 0;
        auto add = [&](Id id) {
            if (!insert_unique(ids, id)) return false;
            largest_id = std::max(largest_id, id.value());
            return true;
        };

        for (const auto& player : score.players) {
            if (!add(player.id) || player.instruments.empty())
                return core::fail(invariant("model.player.identity_or_instruments", player.id));
            for (const auto& instrument : player.instruments) {
                if (!add(instrument.id) || instrument.staves.empty())
                    return core::fail(invariant("model.instrument.identity_or_staves", instrument.id));
                const DrumKit* kit = nullptr;
                const TablatureTuning* tuning = nullptr;
                for (const auto& candidate : score.drum_kits)
                    if (candidate.id == instrument.drum_kit_id) kit = &candidate;
                for (const auto& candidate : score.tablature_tunings)
                    if (candidate.id == instrument.tablature_tuning_id) tuning = &candidate;
                if (instrument.drum_kit_id.is_valid() && !kit)
                    return core::fail(invariant("model.instrument.unknown_drum_kit", instrument.id));
                if (instrument.tablature_tuning_id.is_valid() && !tuning)
                    return core::fail(invariant("model.instrument.unknown_tuning", instrument.id));
                if (instrument.has_professional_range_override) {
                    const auto low = instrument.professional_range_low.semitone_pitch();
                    const auto high = instrument.professional_range_high.semitone_pitch();
                    if (!low || !high || low.value() > high.value())
                        return core::fail(invariant("model.instrument.professional_range", instrument.id));
                }
                if (instrument.has_comfortable_range_override) {
                    const auto low = instrument.comfortable_range_low.semitone_pitch();
                    const auto high = instrument.comfortable_range_high.semitone_pitch();
                    if (!low || !high || low.value() > high.value())
                        return core::fail(invariant("model.instrument.comfortable_range", instrument.id));
                }
                for (const auto& staff : instrument.staves) {
                    if (staff.kind == StaffKind::percussion && !kit)
                        return core::fail(invariant("model.instrument.percussion_requires_kit", instrument.id));
                    if (staff.kind == StaffKind::tablature &&
                        (!tuning || staff.line_count != tuning->strings.size()))
                        return core::fail(invariant("model.staff.tablature_tuning_or_string_count", staff.id));
                    if (!add(staff.id) || !valid_line_count(staff) ||
                        staff.default_size_factor <= Rational{})
                        return core::fail(invariant("model.staff.identity_line_count_or_size", staff.id));
                    if (staff.mirror) {
                        if (!staff.mirror_source_staff.is_valid())
                            return core::fail(invariant("model.staff.mirror_source", staff.id));
                        const bool valid_source = std::any_of(
                            instrument.staves.begin(), instrument.staves.end(),
                            [&](const Staff& candidate) {
                                return candidate.id == staff.mirror_source_staff &&
                                       !candidate.mirror;
                            });
                        if (!valid_source)
                            return core::fail(invariant("model.staff.mirror_source_same_instrument", staff.id));
                    } else if (staff.mirror_source_staff.is_valid()) {
                        return core::fail(invariant("model.staff.unexpected_mirror_source", staff.id));
                    }
                }
            }
        }

        for (const auto& kit : score.drum_kits) {
            if (!add(kit.id) || kit.components.empty())
                return core::fail(invariant("model.drum_kit.identity_or_empty", kit.id));
            for (const auto& component : kit.components) {
                if (!add(component.id) || component.default_voice < 1 || component.default_voice > 8 ||
                    component.midi_note_number > 127)
                    return core::fail(invariant("model.drum_component.identity_voice_or_midi", component.id));
                for (const auto& variant : component.variants)
                    if (variant.midi_note_number > 127)
                        return core::fail(invariant("model.drum_variant.midi_range", component.id));
            }
        }
        for (const auto& tuning : score.tablature_tunings) {
            if (!add(tuning.id) || tuning.strings.empty() || tuning.fret_count == 0 ||
                (tuning.has_capo && tuning.capo_fret > tuning.fret_count))
                return core::fail(invariant("model.tablature_tuning.identity_or_shape", tuning.id));
            for (const auto& string : tuning.strings)
                if (string.first_fret_offset < 0 ||
                    string.first_fret_offset > static_cast<std::int32_t>(tuning.fret_count))
                    return core::fail(invariant("model.tablature_tuning.string_offset", tuning.id));
        }

        for (const auto& flow : score.flows) {
            if (!add(flow.id) || flow.bars.empty())
                return core::fail(invariant("model.flow.identity_or_bars", flow.id));
            for (const auto& bar : flow.bars) {
                if (!add(bar.id) || bar.actual_duration <= Rational{})
                    return core::fail(invariant("model.bar.identity_or_duration", bar.id));
            }
            if (flow.meter_map.empty() || flow.meter_map[0].bar_id != flow.bars[0].id)
                return core::fail(invariant("model.flow.first_meter", flow.id));
            std::size_t previous_meter_bar = 0;
            for (std::size_t mi = 0; mi < flow.meter_map.size(); ++mi) {
                const auto& change = flow.meter_map[mi];
                std::size_t bar_index = flow.bars.size();
                for (std::size_t bi = 0; bi < flow.bars.size(); ++bi)
                    if (flow.bars[bi].id == change.bar_id) { bar_index = bi; break; }
                if (bar_index == flow.bars.size() || (mi > 0 && bar_index <= previous_meter_bar))
                    return core::fail(invariant("model.meter.change_bar_or_order", change.bar_id));
                const auto duration = meter_bar_duration_impl(change.meter);
                if (!duration) return core::fail(invariant("model.meter.invalid", change.bar_id));
                previous_meter_bar = bar_index;
            }
            std::size_t meter_index = 0;
            for (std::size_t bi = 0; bi < flow.bars.size(); ++bi) {
                while (meter_index + 1 < flow.meter_map.size()) {
                    std::size_t next_bar = flow.bars.size();
                    for (std::size_t j = 0; j < flow.bars.size(); ++j)
                        if (flow.bars[j].id == flow.meter_map[meter_index + 1].bar_id) next_bar = j;
                    if (next_bar > bi) break;
                    ++meter_index;
                }
                const auto& bar = flow.bars[bi];
                const auto duration = meter_bar_duration_impl(flow.meter_map[meter_index].meter);
                if (!duration) return core::fail(duration.error());
                if (!flow.meter_map[meter_index].meter.open && !bar.irregular &&
                    bar.actual_duration != duration.value())
                    return core::fail(invariant("model.bar.duration_matches_meter", bar.id));
            }

            std::vector<std::uint64_t> participating_ids;
            for (const auto player_id : flow.participating_players) {
                if (!insert_unique(participating_ids, player_id))
                    return core::fail(invariant("model.flow.duplicate_participant", flow.id));
                const bool exists = std::any_of(score.players.begin(), score.players.end(),
                    [&](const Player& p) { return p.id == player_id; });
                if (!exists) return core::fail(invariant("model.flow.unknown_player", flow.id));
            }

            std::vector<std::pair<std::uint64_t, std::uint64_t>> cell_keys;
            for (const auto& cell : flow.cells) {
                if (!cell.staff_id.is_valid() || !cell.bar_id.is_valid())
                    return core::fail(invariant("model.cell.invalid_reference"));
                const auto key = std::pair{cell.staff_id.value(), cell.bar_id.value()};
                if (std::find(cell_keys.begin(), cell_keys.end(), key) != cell_keys.end())
                    return core::fail(invariant("model.cell.duplicate_staff_bar", cell.staff_id));
                cell_keys.push_back(key);
                const bool bar_exists = std::any_of(flow.bars.begin(), flow.bars.end(),
                    [&](const Bar& b) { return b.id == cell.bar_id; });
                if (!bar_exists) return core::fail(invariant("model.cell.unknown_bar", cell.bar_id));

                const Staff* owner_staff = nullptr;
                const Instrument* owner_instrument = nullptr;
                std::size_t owner_staff_index = 0;
                for (const auto& player : score.players) {
                    for (const auto& instrument : player.instruments) {
                        for (std::size_t si = 0; si < instrument.staves.size(); ++si) {
                            const auto& staff = instrument.staves[si];
                            if (staff.id == cell.staff_id) {
                                owner_staff = &staff;
                                owner_instrument = &instrument;
                                owner_staff_index = si;
                            }
                        }
                    }
                }
                if (!owner_staff || !owner_instrument)
                    return core::fail(invariant("model.cell.unknown_staff", cell.staff_id));
                if (!cell.staff_id.is_valid() || !cell.bar_id.is_valid())
                    return core::fail(invariant("model.cell.invalid_reference"));
                if (owner_staff->mirror)
                    return core::fail(invariant("model.mirror_staff_has_cell", cell.staff_id));
                bool participates = false;
                for (const auto player_id : flow.participating_players) {
                    for (const auto& player : score.players) {
                        if (player.id != player_id) continue;
                        for (const auto& instrument : player.instruments)
                            for (const auto& staff : instrument.staves)
                                if (staff.id == cell.staff_id) participates = true;
                    }
                }
                if (!participates)
                    return core::fail(invariant("model.cell.player_not_participating", cell.staff_id));

                const auto bar_it = std::find_if(flow.bars.begin(), flow.bars.end(),
                    [&](const Bar& b) { return b.id == cell.bar_id; });
                std::array<bool, 9> voice_numbers{};
                for (const auto& voice : cell.voices) {
                    if (voice.number < 1 || voice.number > 8 || voice_numbers[voice.number])
                        return core::fail(invariant("model.voice.number_or_duplicate", cell.bar_id));
                    voice_numbers[voice.number] = true;
                    Rational sum{};
                    if (voice.items.empty())
                        return core::fail(invariant("model.voice.empty", cell.bar_id));
                    for (std::size_t i = 0; i < voice.items.size(); ++i) {
                        const auto& event = voice.items[i];
                        if (!event.id.is_valid() || !add(event.id))
                            return core::fail(invariant("model.event.identity", event.id));
                        if (event.kind == EventKind::chord && event.notes.empty())
                            return core::fail(invariant("model.chord.empty", event.id));
                        if (event.kind != EventKind::chord && !event.notes.empty())
                            return core::fail(invariant("model.non_chord.has_notes", event.id));
                        if (event.kind == EventKind::rest && !event.notes.empty())
                            return core::fail(invariant("model.rest.has_notes", event.id));
                        if (event.kind == EventKind::space && event.visible)
                            return core::fail(invariant("model.space.properties", event.id));
                        if (event.staff_shift != 0) {
                            const auto target = static_cast<std::int64_t>(owner_staff_index) +
                                                static_cast<std::int64_t>(event.staff_shift);
                            if (target < 0 || target >= static_cast<std::int64_t>(owner_instrument->staves.size()))
                                return core::fail(invariant("model.event.staff_shift_target", event.id));
                        }
                        if (event.irregular_notation && event.explicit_logical_duration <= Rational{})
                            return core::fail(invariant("model.irregular_event.duration", event.id));
                        if (event.is_bar_rest && (voice.items.size() != 1 || event.kind != EventKind::rest))
                            return core::fail(invariant("model.bar_rest.exclusive", event.id));

                        for (std::size_t note_index = 0; note_index < event.notes.size(); ++note_index) {
                            const auto& note = event.notes[note_index];
                            if (!note.id.is_valid() || !add(note.id))
                                return core::fail(invariant("model.note.identity", note.id));
                            if (note.tuning_offset_cents < Rational::integer(-100) ||
                                note.tuning_offset_cents > Rational::integer(100))
                                return core::fail(invariant("model.note.tuning_offset", note.id));
                            if (note.pitch_kind == PitchKind::pitched) {
                                if (note.has_written_spelling_override) {
                                    const auto written_concert = transpose(
                                        note.written_spelling_override, owner_instrument->written_to_concert);
                                    if (!written_concert)
                                        return core::fail(invariant("model.note.written_spelling_override", note.id));
                                    const auto expected = written_concert->semitone_pitch();
                                    const auto actual = note.concert_pitch.semitone_pitch();
                                    if (!expected || !actual || expected.value() != actual.value())
                                        return core::fail(invariant("model.note.written_spelling_override", note.id));
                                }
                                if (owner_staff->kind != StaffKind::standard &&
                                    owner_staff->kind != StaffKind::tablature)
                                    return core::fail(invariant("model.note.pitched_staff_kind", note.id));
                                if (note.concert_pitch.alteration() < Rational::integer(-3) ||
                                    note.concert_pitch.alteration() > Rational::integer(3))
                                    return core::fail(invariant("model.note.alteration_range", note.id));
                                const auto pitch = note.concert_pitch.semitone_pitch();
                                if (!pitch || pitch.value() < Rational::integer(0) ||
                                    pitch.value() > Rational::integer(127))
                                    return core::fail(invariant("model.note.pitch_range", note.id));
                                for (std::size_t prior = 0; prior < note_index; ++prior) {
                                    const auto& other = event.notes[prior];
                                    if (other.pitch_kind == PitchKind::pitched &&
                                        other.concert_pitch == note.concert_pitch)
                                        return core::fail(invariant("model.chord.duplicate_pitch", note.id));
                                }
                            } else if (note.pitch_kind == PitchKind::unpitched) {
                                if (owner_staff->kind != StaffKind::percussion ||
                                    !owner_instrument->drum_kit_id.is_valid() ||
                                    !note.percussion_component.is_valid())
                                    return core::fail(invariant("model.note.unpitched_staff_or_component", note.id));
                                const DrumKit* note_kit = nullptr;
                                for (const auto& candidate : score.drum_kits)
                                    if (candidate.id == owner_instrument->drum_kit_id) note_kit = &candidate;
                                const DrumKitComponent* component = nullptr;
                                if (note_kit) {
                                    for (const auto& candidate : note_kit->components)
                                        if (candidate.id == note.percussion_component) component = &candidate;
                                }
                                if (!component)
                                    return core::fail(invariant("model.note.unknown_drum_component", note.id));
                                if (!note.percussion_variant.empty()) {
                                    bool variant_exists = false;
                                    for (const auto& variant : component->variants)
                                        if (variant.name == note.percussion_variant) variant_exists = true;
                                    if (!variant_exists)
                                        return core::fail(invariant("model.note.unknown_drum_variant", note.id));
                                }
                                for (std::size_t prior = 0; prior < note_index; ++prior) {
                                    const auto& other = event.notes[prior];
                                    if (other.pitch_kind == PitchKind::unpitched &&
                                        other.percussion_component == note.percussion_component &&
                                        other.percussion_variant == note.percussion_variant)
                                        return core::fail(invariant("model.chord.duplicate_percussion_component", note.id));
                                }
                            }
                        }

                        Rational duration = event.is_bar_rest ? bar_it->actual_duration
                            : event.irregular_notation ? event.explicit_logical_duration
                            : event.notated_value.plain_duration();
                        const auto next = sum.add(duration);
                        if (!next) return core::fail(next.error());
                        sum = next.value();
                    }
                    if (sum != bar_it->actual_duration)
                        return core::fail(invariant("model.voice.duration_sum", cell.bar_id));
                }
            }
        }

        if (largest_id >= score.id_allocator.next_value())
            return core::fail(invariant("model.id_allocator.behind"));
        return {};
    } catch (const std::bad_alloc&) {
        return core::fail(core::Error(core::ErrorCode::memory_nomem));
    } catch (...) {
        return core::fail(core::Error(core::ErrorCode::internal_contract));
    }
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}


core::Result<void> validate_position(const Flow& flow, Position position,
                                     bool allow_end_of_bar) noexcept try {
    if (!position.bar().is_valid() || position.grace_slot() > 0)
        return core::fail(precondition("model.position.arguments"));
    const Bar* bar = nullptr;
    for (const auto& candidate : flow.bars)
        if (candidate.id == position.bar()) { bar = &candidate; break; }
    if (!bar || position.offset() < Rational{} ||
        position.offset() > bar->actual_duration ||
        (position.offset() == bar->actual_duration && !allow_end_of_bar))
        return core::fail(precondition("model.position.out_of_bounds"));
    return {};
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> make_score(DocumentId document_id) noexcept try {
    if (!document_id.is_valid()) return core::fail(precondition("model.make_score.document_id"));
    Score score;
    score.document_id = document_id;
    score.schema_version = 1;

    // A newly created score starts with one usable flow and one whole-note
    // bar. Meter/key/tempo state is added by the timeline task; this minimal
    // structural seed is deliberately independent of those later objects.
    auto flow_id = score.id_allocator.allocate();
    if (!flow_id) return core::fail(flow_id.error());
    auto bar_id = score.id_allocator.allocate();
    if (!bar_id) return core::fail(bar_id.error());

    Flow flow;
    flow.id = flow_id.value();
    Bar first_bar;
    first_bar.id = bar_id.value();
    auto bars = flow.bars.push_back(first_bar);
    if (!bars) return core::fail(bars.error());
    flow.bars = std::move(bars).value();

    Meter meter;
    MeterGroup common;
    auto numerator = common.numerators.push_back(4);
    if (!numerator) return core::fail(numerator.error());
    common.numerators = std::move(numerator).value();
    auto groups = meter.groups.push_back(common);
    if (!groups) return core::fail(groups.error());
    meter.groups = std::move(groups).value();
    for (int beat_index = 0; beat_index < 4; ++beat_index) {
        auto beat = meter.beat_grouping.push_back(Rational::make(1, 4).value());
        if (!beat) return core::fail(beat.error());
        meter.beat_grouping = std::move(beat).value();
    }
    MeterChange initial_meter;
    initial_meter.bar_id = first_bar.id;
    initial_meter.meter = meter;
    auto meter_map = flow.meter_map.push_back(initial_meter);
    if (!meter_map) return core::fail(meter_map.error());
    flow.meter_map = std::move(meter_map).value();

    auto flows = score.flows.push_back(flow);
    if (!flows) return core::fail(flows.error());
    score.flows = std::move(flows).value();
    return score;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> add_player(const Score& score, Player player) noexcept try {
    if (!score.document_id.is_valid())
        return core::fail(precondition("model.add_player.document_id"));
    if (player.instruments.empty())
        return core::fail(precondition("model.add_player.requires_instrument"));

    Score updated = score;
    auto player_id = updated.id_allocator.allocate();
    if (!player_id) return core::fail(player_id.error());
    player.id = player_id.value();

    for (std::size_t i = 0; i < player.instruments.size(); ++i) {
        Instrument instrument = player.instruments[i];
        const auto assigned = assign_instrument_identity(updated, instrument);
        if (!assigned) return core::fail(assigned.error());
        auto instruments = player.instruments.set(i, instrument);
        if (!instruments) return core::fail(instruments.error());
        player.instruments = std::move(instruments).value();
    }

    auto players = updated.players.push_back(player);
    if (!players) return core::fail(players.error());
    updated.players = std::move(players).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}


core::Result<Score> add_instrument(const Score& score, Id player_id,
                                   Instrument instrument) noexcept try {
    if (!player_id.is_valid() || instrument.staves.empty())
        return core::fail(precondition("model.add_instrument.arguments"));
    Score updated = score;
    std::size_t player_index = updated.players.size();
    for (std::size_t i = 0; i < updated.players.size(); ++i)
        if (updated.players[i].id == player_id) { player_index = i; break; }
    if (player_index == updated.players.size())
        return core::fail(precondition("model.add_instrument.player_not_found"));

    const auto assigned = assign_instrument_identity(updated, instrument);
    if (!assigned) return core::fail(assigned.error());
    Player player = updated.players[player_index];
    auto instruments = player.instruments.push_back(instrument);
    if (!instruments) return core::fail(instruments.error());
    player.instruments = std::move(instruments).value();
    auto players = updated.players.set(player_index, player);
    if (!players) return core::fail(players.error());
    updated.players = std::move(players).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> add_staff(const Score& score, Id player_id,
                              Id instrument_id, Staff staff) noexcept try {
    if (!player_id.is_valid() || !instrument_id.is_valid())
        return core::fail(precondition("model.add_staff.arguments"));
    Score updated = score;
    std::size_t player_index = updated.players.size();
    std::size_t instrument_index = 0;
    for (std::size_t i = 0; i < updated.players.size(); ++i) {
        if (updated.players[i].id != player_id) continue;
        player_index = i;
        for (std::size_t j = 0; j < updated.players[i].instruments.size(); ++j)
            if (updated.players[i].instruments[j].id == instrument_id) instrument_index = j + 1;
        break;
    }
    if (player_index == updated.players.size() || instrument_index == 0)
        return core::fail(precondition("model.add_staff.owner_not_found"));
    auto id = updated.id_allocator.allocate();
    if (!id) return core::fail(id.error());
    staff.id = id.value();
    Player player = updated.players[player_index];
    Instrument instrument = player.instruments[instrument_index - 1];
    auto staves = instrument.staves.push_back(staff);
    if (!staves) return core::fail(staves.error());
    instrument.staves = std::move(staves).value();
    auto instruments = player.instruments.set(instrument_index - 1, instrument);
    if (!instruments) return core::fail(instruments.error());
    player.instruments = std::move(instruments).value();
    auto players = updated.players.set(player_index, player);
    if (!players) return core::fail(players.error());
    updated.players = std::move(players).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> add_cell(const Score& score, Id flow_id, Cell cell) noexcept try {
    if (!flow_id.is_valid() || !cell.staff_id.is_valid() || !cell.bar_id.is_valid() ||
        cell.voices.empty())
        return core::fail(precondition("model.add_cell.arguments"));
    Score updated = score;
    std::size_t flow_index = updated.flows.size();
    for (std::size_t i = 0; i < updated.flows.size(); ++i)
        if (updated.flows[i].id == flow_id) { flow_index = i; break; }
    if (flow_index == updated.flows.size())
        return core::fail(precondition("model.add_cell.flow_not_found"));

    for (std::size_t i = 0; i < cell.voices.size(); ++i) {
        Voice voice = cell.voices[i];
        if (voice.number < 1 || voice.number > 8 || voice.items.empty())
            return core::fail(precondition("model.add_cell.invalid_voice"));
        for (std::size_t j = 0; j < voice.items.size(); ++j) {
            Event event = voice.items[j];
            auto event_id = updated.id_allocator.allocate();
            if (!event_id) return core::fail(event_id.error());
            event.id = event_id.value();
            for (std::size_t k = 0; k < event.notes.size(); ++k) {
                Note note = event.notes[k];
                auto note_id = updated.id_allocator.allocate();
                if (!note_id) return core::fail(note_id.error());
                note.id = note_id.value();
                auto notes = event.notes.set(k, note);
                if (!notes) return core::fail(notes.error());
                event.notes = std::move(notes).value();
            }
            auto items = voice.items.set(j, event);
            if (!items) return core::fail(items.error());
            voice.items = std::move(items).value();
        }
        auto voices = cell.voices.set(i, voice);
        if (!voices) return core::fail(voices.error());
        cell.voices = std::move(voices).value();
    }
    Flow flow = updated.flows[flow_index];
    auto cells = flow.cells.push_back(cell);
    if (!cells) return core::fail(cells.error());
    flow.cells = std::move(cells).value();
    auto flows = updated.flows.set(flow_index, flow);
    if (!flows) return core::fail(flows.error());
    updated.flows = std::move(flows).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> replace_voice_items(const Score& score, Id flow_id, Id staff_id,
                                        Id bar_id, std::uint8_t voice_number,
                                        PersistentVector<Event> items) noexcept try {
    if (!flow_id.is_valid() || !staff_id.is_valid() || !bar_id.is_valid() ||
        voice_number < 1 || voice_number > 8 || items.empty())
        return core::fail(precondition("model.replace_voice_items.arguments"));
    Score updated = score;
    std::size_t flow_index = updated.flows.size();
    for (std::size_t i = 0; i < updated.flows.size(); ++i)
        if (updated.flows[i].id == flow_id) { flow_index = i; break; }
    if (flow_index == updated.flows.size())
        return core::fail(precondition("model.replace_voice_items.flow_not_found"));
    Flow flow = updated.flows[flow_index];
    std::size_t cell_index = flow.cells.size(), voice_index = 0;
    for (std::size_t i = 0; i < flow.cells.size(); ++i) {
        if (flow.cells[i].staff_id == staff_id && flow.cells[i].bar_id == bar_id) {
            cell_index = i;
            break;
        }
    }
    if (cell_index == flow.cells.size())
        return core::fail(precondition("model.replace_voice_items.cell_not_found"));
    Cell cell = flow.cells[cell_index];
    for (std::size_t i = 0; i < cell.voices.size(); ++i)
        if (cell.voices[i].number == voice_number) { voice_index = i + 1; break; }
    if (voice_index == 0)
        return core::fail(precondition("model.replace_voice_items.voice_not_found"));
    Voice voice = cell.voices[voice_index - 1];
    voice.items = std::move(items);
    auto voices = cell.voices.set(voice_index - 1, voice);
    if (!voices) return core::fail(voices.error());
    cell.voices = std::move(voices).value();
    auto cells = flow.cells.set(cell_index, cell);
    if (!cells) return core::fail(cells.error());
    flow.cells = std::move(cells).value();
    auto flows = updated.flows.set(flow_index, flow);
    if (!flows) return core::fail(flows.error());
    updated.flows = std::move(flows).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> remove_player(const Score& score, Id player_id) noexcept try {
    if (!player_id.is_valid())
        return core::fail(precondition("model.remove_player.player_id"));
    Score updated = score;
    std::size_t player_index = updated.players.size();
    std::vector<std::uint64_t> staff_ids;
    for (std::size_t i = 0; i < updated.players.size(); ++i) {
        if (updated.players[i].id != player_id) continue;
        player_index = i;
        for (const auto& instrument : updated.players[i].instruments)
            for (const auto& staff : instrument.staves)
                staff_ids.push_back(staff.id.value());
        break;
    }
    if (player_index == updated.players.size())
        return core::fail(precondition("model.remove_player.not_found"));
    auto players = updated.players;
    for (std::size_t i = player_index + 1; i < players.size(); ++i) {
        auto next = players.set(i - 1, players[i]);
        if (!next) return core::fail(next.error());
        players = std::move(next).value();
    }
    auto shortened = players.pop_back();
    if (!shortened) return core::fail(shortened.error());
    updated.players = std::move(shortened).value();

    for (std::size_t f = 0; f < updated.flows.size(); ++f) {
        Flow flow = updated.flows[f];
        PersistentVector<Id> participants;
        for (const auto id : flow.participating_players) {
            if (id == player_id) continue;
            auto next = participants.push_back(id);
            if (!next) return core::fail(next.error());
            participants = std::move(next).value();
        }
        flow.participating_players = std::move(participants);
        PersistentVector<Cell> cells;
        for (const auto& cell : flow.cells) {
            if (std::find(staff_ids.begin(), staff_ids.end(), cell.staff_id.value()) != staff_ids.end())
                continue;
            auto next = cells.push_back(cell);
            if (!next) return core::fail(next.error());
            cells = std::move(next).value();
        }
        flow.cells = std::move(cells);
        auto flows = updated.flows.set(f, flow);
        if (!flows) return core::fail(flows.error());
        updated.flows = std::move(flows).value();
    }
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}



core::Result<Score> set_flow_participation(
    const Score& score, Id flow_id, PersistentVector<Id> player_ids) noexcept try {
    if (!flow_id.is_valid())
        return core::fail(precondition("model.set_flow_participation.flow_id"));
    Score updated = score;
    std::size_t flow_index = updated.flows.size();
    for (std::size_t i = 0; i < updated.flows.size(); ++i)
        if (updated.flows[i].id == flow_id) { flow_index = i; break; }
    if (flow_index == updated.flows.size())
        return core::fail(precondition("model.set_flow_participation.flow_not_found"));
    std::vector<std::uint64_t> seen;
    for (const auto id : player_ids) {
        if (!id.is_valid() || !insert_unique(seen, id))
            return core::fail(precondition("model.set_flow_participation.invalid_or_duplicate_player"));
        bool exists = false;
        for (const auto& player : updated.players)
            if (player.id == id) exists = true;
        if (!exists)
            return core::fail(precondition("model.set_flow_participation.unknown_player"));
    }
    Flow flow = updated.flows[flow_index];
    flow.participating_players = std::move(player_ids);
    for (const auto& cell : flow.cells) {
        bool participates = false;
        for (const auto id : flow.participating_players) {
            for (const auto& player : updated.players) {
                if (player.id != id) continue;
                for (const auto& instrument : player.instruments)
                    for (const auto& staff : instrument.staves)
                        if (staff.id == cell.staff_id) participates = true;
            }
        }
        if (!participates)
            return core::fail(invariant("model.set_flow_participation.would_orphan_cell", cell.staff_id));
    }
    auto flows = updated.flows.set(flow_index, flow);
    if (!flows) return core::fail(flows.error());
    updated.flows = std::move(flows).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}


core::Result<Score> set_meter_at_bar(const Score& score, Id flow_id,
                                     Id bar_id, Meter meter) noexcept try {
    if (!flow_id.is_valid() || !bar_id.is_valid())
        return core::fail(precondition("model.set_meter_at_bar.arguments"));
    const auto duration = meter_bar_duration_impl(meter);
    if (!duration) return core::fail(duration.error());
    Score updated = score;
    std::size_t flow_index = updated.flows.size(), target_bar_index = 0;
    for (std::size_t i = 0; i < updated.flows.size(); ++i)
        if (updated.flows[i].id == flow_id) { flow_index = i; break; }
    if (flow_index == updated.flows.size())
        return core::fail(precondition("model.set_meter_at_bar.flow_not_found"));
    Flow flow = updated.flows[flow_index];
    bool bar_found = false;
    for (std::size_t i = 0; i < flow.bars.size(); ++i) {
        if (flow.bars[i].id == bar_id) { target_bar_index = i; bar_found = true; break; }
    }
    if (!bar_found)
        return core::fail(precondition("model.set_meter_at_bar.bar_not_found"));
    std::size_t next_change_index = flow.bars.size();
    for (const auto& change : flow.meter_map) {
        if (change.bar_id == bar_id) continue;
        for (std::size_t i = target_bar_index + 1; i < flow.bars.size(); ++i)
            if (flow.bars[i].id == change.bar_id) next_change_index = std::min(next_change_index, i);
    }
    if (!meter.open) {
        for (std::size_t i = target_bar_index; i < next_change_index; ++i) {
            if (!flow.bars[i].irregular && flow.bars[i].actual_duration != duration.value())
                return core::fail(invariant("model.set_meter_at_bar.duration_change_requires_rebar", flow.bars[i].id));
        }
    }

    PersistentVector<MeterChange> rebuilt;
    bool inserted = false;
    for (std::size_t i = 0; i < flow.meter_map.size(); ++i) {
        const auto& existing = flow.meter_map[i];
        if (existing.bar_id == bar_id) {
            MeterChange replacement; replacement.bar_id = bar_id; replacement.meter = meter;
            auto next = rebuilt.push_back(replacement);
            if (!next) return core::fail(next.error());
            rebuilt = std::move(next).value();
            inserted = true;
            continue;
        }
        std::size_t existing_index = flow.bars.size();
        for (std::size_t j = 0; j < flow.bars.size(); ++j)
            if (flow.bars[j].id == existing.bar_id) { existing_index = j; break; }
        if (!inserted && existing_index > target_bar_index) {
            MeterChange change; change.bar_id = bar_id; change.meter = meter;
            auto next = rebuilt.push_back(change);
            if (!next) return core::fail(next.error());
            rebuilt = std::move(next).value();
            inserted = true;
        }
        auto next = rebuilt.push_back(existing);
        if (!next) return core::fail(next.error());
        rebuilt = std::move(next).value();
    }
    if (!inserted) {
        MeterChange change; change.bar_id = bar_id; change.meter = meter;
        auto next = rebuilt.push_back(change);
        if (!next) return core::fail(next.error());
        rebuilt = std::move(next).value();
    }
    flow.meter_map = std::move(rebuilt);
    auto flows = updated.flows.set(flow_index, flow);
    if (!flows) return core::fail(flows.error());
    updated.flows = std::move(flows).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}


core::Result<Score> add_drum_kit(const Score& score, DrumKit kit) noexcept try {
    if (!score.document_id.is_valid() || kit.components.empty())
        return core::fail(precondition("model.add_drum_kit.arguments"));
    Score updated = score;
    auto kit_id = updated.id_allocator.allocate();
    if (!kit_id) return core::fail(kit_id.error());
    kit.id = kit_id.value();
    for (std::size_t i = 0; i < kit.components.size(); ++i) {
        DrumKitComponent component = kit.components[i];
        auto component_id = updated.id_allocator.allocate();
        if (!component_id) return core::fail(component_id.error());
        component.id = component_id.value();
        auto components = kit.components.set(i, component);
        if (!components) return core::fail(components.error());
        kit.components = std::move(components).value();
    }
    auto kits = updated.drum_kits.push_back(kit);
    if (!kits) return core::fail(kits.error());
    updated.drum_kits = std::move(kits).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> add_tablature_tuning(const Score& score,
                                         TablatureTuning tuning) noexcept try {
    if (!score.document_id.is_valid() || tuning.strings.empty())
        return core::fail(precondition("model.add_tablature_tuning.arguments"));
    Score updated = score;
    auto id = updated.id_allocator.allocate();
    if (!id) return core::fail(id.error());
    tuning.id = id.value();
    auto tunings = updated.tablature_tunings.push_back(tuning);
    if (!tunings) return core::fail(tunings.error());
    updated.tablature_tunings = std::move(tunings).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> remove_drum_kit(const Score& score, Id kit_id) noexcept try {
    if (!kit_id.is_valid())
        return core::fail(precondition("model.remove_drum_kit.id"));
    Score updated = score;
    std::size_t index = updated.drum_kits.size();
    for (std::size_t i = 0; i < updated.drum_kits.size(); ++i)
        if (updated.drum_kits[i].id == kit_id) { index = i; break; }
    if (index == updated.drum_kits.size())
        return core::fail(precondition("model.remove_drum_kit.not_found"));
    for (const auto& player : updated.players)
        for (const auto& instrument : player.instruments)
            if (instrument.drum_kit_id == kit_id)
                return core::fail(precondition("model.remove_drum_kit.in_use"));
    auto kits = updated.drum_kits;
    for (std::size_t i = index + 1; i < kits.size(); ++i) {
        auto next = kits.set(i - 1, kits[i]);
        if (!next) return core::fail(next.error());
        kits = std::move(next).value();
    }
    auto shortened = kits.pop_back();
    if (!shortened) return core::fail(shortened.error());
    updated.drum_kits = std::move(shortened).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> remove_tablature_tuning(const Score& score, Id tuning_id) noexcept try {
    if (!tuning_id.is_valid())
        return core::fail(precondition("model.remove_tablature_tuning.id"));
    Score updated = score;
    std::size_t index = updated.tablature_tunings.size();
    for (std::size_t i = 0; i < updated.tablature_tunings.size(); ++i)
        if (updated.tablature_tunings[i].id == tuning_id) { index = i; break; }
    if (index == updated.tablature_tunings.size())
        return core::fail(precondition("model.remove_tablature_tuning.not_found"));
    for (const auto& player : updated.players)
        for (const auto& instrument : player.instruments)
            if (instrument.tablature_tuning_id == tuning_id)
                return core::fail(precondition("model.remove_tablature_tuning.in_use"));
    auto tunings = updated.tablature_tunings;
    for (std::size_t i = index + 1; i < tunings.size(); ++i) {
        auto next = tunings.set(i - 1, tunings[i]);
        if (!next) return core::fail(next.error());
        tunings = std::move(next).value();
    }
    auto shortened = tunings.pop_back();
    if (!shortened) return core::fail(shortened.error());
    updated.tablature_tunings = std::move(shortened).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> add_flow(const Score& score, FlowHeader header) noexcept try {
    if (!score.document_id.is_valid())
        return core::fail(precondition("model.add_flow.document_id"));
    Score updated = score;
    auto flow_id = updated.id_allocator.allocate();
    if (!flow_id) return core::fail(flow_id.error());
    auto bar_id = updated.id_allocator.allocate();
    if (!bar_id) return core::fail(bar_id.error());
    Flow flow;
    flow.id = flow_id.value();
    flow.header = std::move(header);
    Bar bar;
    bar.id = bar_id.value();
    auto bars = flow.bars.push_back(bar);
    if (!bars) return core::fail(bars.error());
    flow.bars = std::move(bars).value();
    Meter meter;
    MeterGroup group;
    auto numerator = group.numerators.push_back(4);
    if (!numerator) return core::fail(numerator.error());
    group.numerators = std::move(numerator).value();
    auto groups = meter.groups.push_back(group);
    if (!groups) return core::fail(groups.error());
    meter.groups = std::move(groups).value();
    for (int beat_index = 0; beat_index < 4; ++beat_index) {
        auto beat = meter.beat_grouping.push_back(Rational::make(1, 4).value());
        if (!beat) return core::fail(beat.error());
        meter.beat_grouping = std::move(beat).value();
    }
    MeterChange change; change.bar_id = bar.id; change.meter = meter;
    auto meter_map = flow.meter_map.push_back(change);
    if (!meter_map) return core::fail(meter_map.error());
    flow.meter_map = std::move(meter_map).value();
    auto flows = updated.flows.push_back(flow);
    if (!flows) return core::fail(flows.error());
    updated.flows = std::move(flows).value();
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> remove_instrument(const Score& score, Id player_id,
                                      Id instrument_id) noexcept try {
    if (!player_id.is_valid() || !instrument_id.is_valid())
        return core::fail(precondition("model.remove_instrument.arguments"));
    Score updated = score;
    std::size_t player_index = updated.players.size(), instrument_index = 0;
    std::vector<std::uint64_t> staff_ids;
    for (std::size_t i = 0; i < updated.players.size(); ++i) {
        if (updated.players[i].id != player_id) continue;
        player_index = i;
        const auto& instruments = updated.players[i].instruments;
        for (std::size_t j = 0; j < instruments.size(); ++j) {
            if (instruments[j].id != instrument_id) continue;
            instrument_index = j + 1;
            for (const auto& staff : instruments[j].staves)
                staff_ids.push_back(staff.id.value());
        }
        break;
    }
    if (player_index == updated.players.size() || instrument_index == 0)
        return core::fail(precondition("model.remove_instrument.not_found"));
    Player player = updated.players[player_index];
    if (player.instruments.size() <= 1)
        return core::fail(precondition("model.remove_instrument.last_instrument"));
    auto instruments = player.instruments;
    for (std::size_t i = instrument_index; i < instruments.size(); ++i) {
        auto next = instruments.set(i - 1, instruments[i]);
        if (!next) return core::fail(next.error());
        instruments = std::move(next).value();
    }
    auto shortened = instruments.pop_back();
    if (!shortened) return core::fail(shortened.error());
    player.instruments = std::move(shortened).value();
    auto players = updated.players.set(player_index, player);
    if (!players) return core::fail(players.error());
    updated.players = std::move(players).value();
    for (std::size_t f = 0; f < updated.flows.size(); ++f) {
        Flow flow = updated.flows[f];
        PersistentVector<Cell> cells;
        for (const auto& cell : flow.cells) {
            if (std::find(staff_ids.begin(), staff_ids.end(), cell.staff_id.value()) != staff_ids.end())
                continue;
            auto next = cells.push_back(cell);
            if (!next) return core::fail(next.error());
            cells = std::move(next).value();
        }
        flow.cells = std::move(cells);
        auto flows = updated.flows.set(f, flow);
        if (!flows) return core::fail(flows.error());
        updated.flows = std::move(flows).value();
    }
    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

core::Result<Score> append_bar(const Score& score, Id flow_id,
                               Rational actual_duration, bool irregular) noexcept try {
    if (!flow_id.is_valid() || actual_duration <= Rational{})
        return core::fail(precondition("model.append_bar.arguments"));

    Score updated = score;
    std::size_t flow_index = updated.flows.size();
    for (std::size_t i = 0; i < updated.flows.size(); ++i) {
        if (updated.flows[i].id == flow_id) { flow_index = i; break; }
    }
    if (flow_index == updated.flows.size())
        return core::fail(precondition("model.append_bar.flow_not_found"));

    auto id = updated.id_allocator.allocate();
    if (!id) return core::fail(id.error());
    Bar bar;
    bar.id = id.value();
    bar.actual_duration = actual_duration;
    bar.irregular = irregular;
    Flow flow = updated.flows[flow_index];
    auto bars = flow.bars.push_back(bar);
    if (!bars) return core::fail(bars.error());
    flow.bars = std::move(bars).value();
    auto flows = updated.flows.set(flow_index, flow);
    if (!flows) return core::fail(flows.error());
    updated.flows = std::move(flows).value();

    const auto valid = validate_score_structure(updated);
    if (!valid) return core::fail(valid.error());
    return updated;
} catch (const std::bad_alloc&) {
    return core::fail(core::Error(core::ErrorCode::memory_nomem));
} catch (...) {
    return core::fail(core::Error(core::ErrorCode::internal_contract));
}

} // namespace jubelle::model
