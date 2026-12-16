// jubelle_model: attachments (SPEC-001 section 5.8): which hosts each kind
// allows (R-063, INV-029), the derived SMuFL glyph names of articulations
// (R-066), the written form of chord symbols (R-079) and the derived lyric
// hyphens (R-075). T-M01-06d.
//
// The stored objects are listed in jubelle/model/organisation.h
// (attachment_data.h). An attachment's host is its owner: see there.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"

#include <optional>
#include <string>

namespace jubelle::model {

// The kinds of host (SPEC-001-R-063).
enum class AttachmentHost : std::uint8_t { note, event, staff_position, system_position };

// The host kind of an owner slot (note_attachments, event_attachments,
// timeline_attachments, flow_attachments), or nullopt for other slots.
std::optional<AttachmentHost> host_of_slot(Slot slot) noexcept;
// The owner slot of a host kind.
Slot slot_of_host(AttachmentHost host) noexcept;

// Whether an attachment with this content may have this kind of host
// (SPEC-001-R-063, INV-029):
// - note: articulations (note-level, e.g. harmonics), fingerings, string
//   numbers, guitar bends, tapping;
// - event: articulations, jazz articulations, ornaments, arpeggios, lyrics;
// - staff position: dynamics, staff text and expressions, playing
//   techniques, chord symbols, fretboard diagrams, breath marks and
//   caesuras, capo changes;
// - system position: system text and rehearsal marks.
// The validator adds the rules that depend on the host's data: no
// attachment on a space (SPEC-001-INV-019); guitar bends and tapping only on
// pitched notes (R-221); capo changes only on staves of an instrument with a
// tablature tuning [confirm].
// [confirm] SPEC-001-R-063 lists articulations among event-level and
// "note-level articulations" among note-level attachments without saying
// which kinds are which; every articulation kind is accepted on both.
// [confirm] SPEC-001-R-048: SPEC-001 forbids attachments on spaces only;
// rests may carry any event-level kind (e.g. a fermata).
bool host_allowed(const AttachmentContent& content, AttachmentHost host) noexcept;

// The SMuFL glyph name of an articulation drawn above (above = true) or
// below the staff (SPEC-001-R-066: "derived from kind and placement").
// Names follow the SMuFL specification (W3C Community Group), e.g.
// staccato above = "articStaccatoAbove".
const char* articulation_glyph(ArticulationKind kind, bool above) noexcept;

// The written form of a chord symbol's harmony on a staff of an instrument
// with this transposition (concert = written + transposition): the root and
// the bass are transposed by the inverse interval (SPEC-001-R-079); a
// polychord's upper structure is transposed by a second call. model.E-PRECONDITION if a step would need an
// alteration outside [-3, +3].
// [confirm] SPEC-001-R-079: the layout's enharmonic policy (section 5.13)
// is a later task's; the spelled transposition is returned unchanged.
[[nodiscard]] core::Result<ChordHarmony> written_harmony(const ChordHarmony& concert,
                                                         const SpelledInterval& transposition) noexcept;

// Whether a hyphen follows a syllable of this syllabic type (derived,
// SPEC-001-R-075: begin and middle syllables are followed by a hyphen).
bool hyphen_after(Syllabic syllabic) noexcept;

} // namespace jubelle::model
