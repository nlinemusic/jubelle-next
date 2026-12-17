// jubelle_model: structure and navigation (SPEC-001 section 5.10): the
// derived playback order of a flow (R-096) from its repeats (R-090), voltas
// (R-091), navigation markers (R-092) and jumps (R-093) with their playback
// switches. T-M01-06e.
//
// The stored objects (markers, jumps; voltas and bar repeats as spanner
// kinds; the repeat flags as bar properties) are listed in
// jubelle/model/organisation.h (structure_data.h, time_data.h). The playback
// order is derived, never stored (SPEC-001-R-187).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"

#include <cstdint>
#include <vector>

namespace jubelle::model {

// One bar visited by playback: the bar and its pass number (1 for the first
// time the bar is played, 2 for the second, ...).
struct PlaybackStep {
    Id bar;
    std::int64_t pass = 1;
    friend bool operator==(const PlaybackStep&, const PlaybackStep&) = default;
};

// The playback order of a flow (SPEC-001-R-096): the sequence of (bar, pass)
// visited, computed from the repeat flags, voltas, jumps, markers and their
// playback switches, as follows (Gould, "Behind Bars", repeats and endings;
// the details SPEC-001 leaves open are marked [confirm]):
// 1. Bars are played in order from the first bar.
// 2. Repeats. A bar with an end repeat closes a repeated section that starts
//    at the latest bar with a start-repeat flag after the previous end
//    repeat, else at the latest section start (SPEC-001-R-031, R-095) after
//    it, else at the bar after the previous end repeat, else at the flow's
//    first bar (SPEC-001-INV-035). At the end of that bar, if the end
//    repeat's playRepeat switch is on, repeats are being taken, and the
//    section has been played fewer times than its play count, playback goes
//    back to the section's start. Otherwise it goes on, and the section's
//    pass counter is reset [confirm].
// 3. Voltas. Arriving at the first bar of a volta, the volta is played if
//    its `play` switch is on and its ending numbers contain the current pass
//    of its repeat section (the section closed by the end repeat within the
//    first volta of its group, SPEC-001-INV-036); otherwise playback skips
//    to the bar after the volta. While repeats are not taken (after a jump
//    without "play repeats"), the current pass is the section's play count,
//    so the last ending is played [confirm]. A volta whose `play` switch is
//    off is skipped [confirm].
// 4. Jumps. At the end of the bar holding a jump whose `play` switch is on,
//    once the bar's repeats are done, playback jumps (each jump is taken
//    once [confirm]) to its target: the start of the flow (D.C.) or the bar
//    of its Segno-type marker; repeats are taken after the jump only if its
//    "play repeats" flag is set (SPEC-001-R-093). After an al Fine or al
//    Segno jump, playback ends at the play-until marker: after its bar if
//    the marker stands inside or at the end of the bar, before it if it
//    stands at the bar's start [confirm]; after an al Coda jump, playback
//    goes on at the Coda marker's bar from the same point at the To Coda
//    marker.
// 5. Playback ends after the last bar of the flow, or at a Fine as above.
// A structure that would make playback visit more than 1 000 000 bars is
// reported as model.E-OVERFLOW. model.E-PRECONDITION if the flow does not
// exist or its bar map cannot be built. Invalid structures (SPEC-001-INV-037)
// are the validator's; a jump whose marker does not resolve is ignored here.
[[nodiscard]] core::Result<std::vector<PlaybackStep>> playback_order(const Score& score,
                                                                     Id flow) noexcept;

} // namespace jubelle::model
