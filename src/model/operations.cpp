#include "jubelle/model/operations.h"

#include <algorithm>
#include <array>
#include <limits>
#include <vector>

namespace jubelle::model {
namespace {

core::Error precondition(const char* operation) noexcept {
    core::Error error(core::ErrorCode::model_precondition);
    error.add_context(core::ContextKind::operation, operation);
    return error;
}

core::Error invariant(const char* operation, Id id = {}) noexcept {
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

core::Result<void> validate_score_structure(const Score& score) noexcept {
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
                for (const auto& staff : instrument.staves) {
                    if (!add(staff.id) || !valid_line_count(staff))
                        return core::fail(invariant("model.staff.identity_or_line_count", staff.id));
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

        for (const auto& flow : score.flows) {
            if (!add(flow.id) || flow.bars.empty())
                return core::fail(invariant("model.flow.identity_or_bars", flow.id));
            for (const auto& bar : flow.bars) {
                if (!add(bar.id) || bar.actual_duration <= Rational{})
                    return core::fail(invariant("model.bar.identity_or_duration", bar.id));
            }

            for (const auto player_id : flow.participating_players) {
                const bool exists = std::any_of(score.players.begin(), score.players.end(),
                    [&](const Player& p) { return p.id == player_id; });
                if (!exists) return core::fail(invariant("model.flow.unknown_player", flow.id));
            }

            for (const auto& cell : flow.cells) {
                const bool bar_exists = std::any_of(flow.bars.begin(), flow.bars.end(),
                    [&](const Bar& b) { return b.id == cell.bar_id; });
                if (!bar_exists) return core::fail(invariant("model.cell.unknown_bar", cell.bar_id));

                const Staff* owner_staff = nullptr;
                for (const auto& player : score.players) {
                    for (const auto& instrument : player.instruments) {
                        for (const auto& staff : instrument.staves) {
                            if (staff.id == cell.staff_id) owner_staff = &staff;
                        }
                    }
                }
                if (!owner_staff) return core::fail(invariant("model.cell.unknown_staff", cell.staff_id));
                if (owner_staff->mirror)
                    return core::fail(invariant("model.mirror_staff_has_cell", cell.staff_id));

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
                        if (event.irregular_notation && event.explicit_logical_duration <= Rational{})
                            return core::fail(invariant("model.irregular_event.duration", event.id));
                        if (event.is_bar_rest && (voice.items.size() != 1 || event.kind != EventKind::rest))
                            return core::fail(invariant("model.bar_rest.exclusive", event.id));

                        for (std::size_t note_index = 0; note_index < event.notes.size(); ++note_index) {
                            const auto& note = event.notes[note_index];
                            if (!note.id.is_valid() || !add(note.id))
                                return core::fail(invariant("model.note.identity", note.id));
                            if (note.pitch_kind == PitchKind::pitched) {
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
}

core::Result<Score> make_score(DocumentId document_id) noexcept {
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

    auto flows = score.flows.push_back(flow);
    if (!flows) return core::fail(flows.error());
    score.flows = std::move(flows).value();
    return score;
}

core::Result<Score> add_player(const Score& score, Player player) noexcept {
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
        auto instrument_id = updated.id_allocator.allocate();
        if (!instrument_id) return core::fail(instrument_id.error());
        instrument.id = instrument_id.value();
        if (instrument.staves.empty())
            return core::fail(precondition("model.add_player.instrument_requires_staff"));

        for (std::size_t j = 0; j < instrument.staves.size(); ++j) {
            Staff staff = instrument.staves[j];
            auto staff_id = updated.id_allocator.allocate();
            if (!staff_id) return core::fail(staff_id.error());
            staff.id = staff_id.value();
            auto staves = instrument.staves.set(j, staff);
            if (!staves) return core::fail(staves.error());
            instrument.staves = std::move(staves).value();
        }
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
}

core::Result<Score> append_bar(const Score& score, Id flow_id,
                               Rational actual_duration, bool irregular) noexcept {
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
}

} // namespace jubelle::model
