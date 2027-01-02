# FS-1 timing reference

Run `python3 -m unittest discover -s tests/playback_timing` from the repository root.
This standalone provisional test unit leaves FS-0 interfaces untouched.
Use exact written distances and BPM values, including rational beat units.
The Python Fraction helper takes quarter BPM and positive integer powers only.
Compare ordered (event ID, sample) pairs with check_frames after arranging
simultaneous events in the same documented order. Compare planned events
before humanization, plugin latency or device buffering. A one-frame difference,
lost attack or duplicate must fail. FS-1 still needs a production adapter.
The reference does not test audio quality or benchmark any other program.

Future comparison should use identical original test scores, device, buffer,
sample rate and instrument patches. Record startup latency, dropouts, peak
memory and offline render time separately. For brass, check unison holds,
independent articulations and releases across four routed trumpet parts.
Evaluate realism separately by blind listening at matched loudness.

## C++ clock comparison

On a Linux checkout, run from the repository root

```sh
g++ -std=c++20 -ffp-contract=off -fno-fast-math -Isrc/core/include -Isrc/performance_clock -O2 -fsanitize=undefined -fno-sanitize-recover=all src/core/result.cpp src/core/rational.cpp src/performance_clock/clock.cpp tests/playback_timing/probe.cpp -o /tmp/clock-test
python3 tests/playback_timing/check_clock.py /tmp/clock-test
```

The probe checks signed sample positions, exact seconds rounded to binary64
and checked rational segment offsets against independent Python arithmetic.
The clock is a provisional FS-1 component. It has no device, mixer or
score dependencies. The planner should map overflow to E-OVERFLOW with
the bar location and use a fresh segment origin at every visit, tempo
change and pause. Interface integration awaits FS-0 review. This standalone
test runs separately from the normal project build.

## Written accelerandos and ritardandos

```sh
g++ -std=c++20 -ffp-contract=off -fno-fast-math -Isrc/core/include -Isrc/performance_clock -O2 -fsanitize=undefined -fno-sanitize-recover=all src/core/result.cpp src/core/rational.cpp src/performance_clock/clock.cpp src/performance_clock/tempo.cpp tests/playback_timing/ramp_probe.cpp -o /tmp/ramps
python3 tests/playback_timing/check_ramp.py /tmp/ramps
```

The probe expresses offsets in 192nds of a whole note to test entries between
64th-note boundaries. Each visit samples the original written curve, including
the last partial step. Supply both rates in quarter BPM. Positive integral
powers use exact arithmetic. Intermediate values outside core Rational range return
overflow. For positive fractional powers the clock uses successive square
roots selected by the binary expansion of the exponent, then rounds to
the BPM grid. Compile without contraction or fast math. check_ramp.py
uses an independent 70-digit Decimal calculation for these cases.
Use this evaluator offline on bounded score spans. Runtime grows with the
number of steps visited. The planner should cache segment origins before
real-time playback. Tap capture and the editor are separate features.

## Run the complete offline suite

From the repository root run `bash tests/playback_timing/run_checks.sh` on
Linux with GCC and Python 3.10+. The script builds in a temporary directory
with strict warnings and undefined behavior checks, then runs all probes.

### Integration checklist for FS-1

- In written order, feed each flow's numeric marks (including hidden marks)
  to WrittenTempo. Skip text alone. Resolve explicit references by ID before
  calling restore. Supply the next numeric mark in quarter BPM for until_mark.
  The 3/4 and 4/3 fallbacks are provisional listening defaults.
- Store resolved ramps and rates by written position. On each visit, clip
  the original curve to the played range. Compute note boundaries and event
  durations in plan ticks before introducing any waits.
- Gather fermatas from notes and rests, omitting graces. Use extra_hold
  for a total factor, or scaled_ticks(frequency, seconds) for an absolute
  addition. A stored zero is distinct from a missing override. Supply
  section, caesura and explicit breath pauses as point waits. For a breath
  without a stored pause, subtract breath_shortening from the release on
  the affected staff only. The provisional cap is 150 ms.
- Build one WaitIndex over the performance. Touching events stay separate.
  Overlap chains use the latest end, longest hold and longest attached
  pause. This last convention treats attached pauses as following the
  combined hold. Independent point pauses remain at their own anchors.
- Query at(t) for arrival, release of a held note, and departure of the
  next attack. Use bare_time before inverse segment lookup. The index
  assumes nonnegative event anchors and allows negative pickup queries.
  Construction is O(n log n) with caller-owned storage. Lookups are O(log n).
- Outstanding work includes the shared score adapter,
  recorded tempo source and device tests. No listening defaults are certified here.

### Repeated queries in a gradual tempo change

For multiple events use index_ramp once per visit and RampIndex::at for
each offset. The caller retains one TempoStep per intersected written
step. Failure publishes no partial index. Construction is linear in
the step count, each subsequent lookup logarithmic. Test locally with

```sh
g++ -std=c++20 -O3 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -ffp-contract=off -fno-fast-math -Isrc/core/include -Isrc/performance_clock src/core/result.cpp src/core/rational.cpp src/performance_clock/clock.cpp src/performance_clock/tempo.cpp tests/playback_timing/bench_ramp.cpp -o /tmp/bench_ramp
/tmp/bench_ramp
```

The benchmark compares 4,096 shuffled lookups across an eight-bar slowdown
against repeated direct evaluation. Indexed timing includes building the
512-step index and comparing every result. It measures one offline operation
only, with no device, renderer or plug-in.

### From a written beat to every occurrence

Supply Occurrences::build with the bar ID and exact half-open interval of
each S1 visit in performance order. Bar IDs are document-unique. No repeat
interpretation or score mutation happens here. For a written offset, find
returns matching visit indices in playback order. Pair each index with
the same offset to get a playing position. An exit excludes its beat and
a landing includes it. This distinguishes different passes through a pickup.

Build offline with two VisitChange slots per visit and a separate VisitNode
pool. Keep both buffers alive and immutable until all queries finish. Start
with a modest pool and retry on overflow, or size for the conservative
node_bound. A failed rebuild invalidates the index. An empty output span
can be used to obtain the required count before allocating output. No
indices are written on overflow.

Each group of simultaneous changes creates one searchable anchor. Unchanged
branches are shared. Queries binary-search the anchors and skip single-child
paths, taking O(log n + k) for k matches. Each visit played in a distinct
bar requires only endpoint storage. The tests compare against a linear scan
and exercise 200,000 distinct bars and 200,000 visits to the same bar.

### Visit timeline and tempo sources

Bind PrintedTempo to resolved quarter-BPM intervals sorted by document bar ID
and offset. Keep storage alive and unchanged while bound. Feed S1 visits to
Timeline::append_visit in playing order. Each visit clips the source again,
including on a return to a partial bar. Missing coverage or a capacity error
rolls back that visit. The timeline stores numeric segments only. An adapter
can later supply recorded intervals through TempoSource.

Pass sorted wait offsets for each visit to append_visit. It splits source
intervals at these anchors and combines duplicate boundaries.
Compute wait durations from the resulting unheld times, then pass the same
WaitIndex to times and locate. Use an empty successful index for no waits.
The inverse chooses the next visit at a shared boundary, preserving the
previous visit's endpoint for explicit release queries. The final endpoint
is included. Segment anchors round-trip exactly. Interior ticks map to the
center of the tick in score time. Multiple rational positions can round to
one tick, so retain original written offsets for editing. Unrepresentable
inverse results and out-of-range queries return an empty optional.

These are provisional offline types pending FS-0. The score reader, stored
tap data, repeat traversal and audio device are outside this unit.

### Grace timing and remaining work

Pass logical values in whole notes, one per rhythmic event. The group uses
the local quarter BPM. Supply the previous same-voice attack gap for a
before-beat group, omitting it at scope start. Returned shifts and limits
are relative to the principal's nominal start. Apply the principal's feel
offset to the group and its limits together. Discard scratch on failure.
A group too short to give every event a positive tick returns invalid.
The provisional after-note cap is half the principal duration. The
40–90 ms defaults still need listening review.

Work queue for the next clean-room pass, subject to checking branch ownership

1. Extend the exact grace scheduling checks to score-level fixtures with
   nested tuplets, tempo changes and very short principal notes.
2. Exercise timeline lookup at large rational offsets and across multiple
   flows. Verify rounding, wait boundaries and pause behavior together.
3. Once FS-0 is reviewed, adapt visit and tempo types to the score reader.
   Verify partial bars and the release of tied notes at jumps.
4. After FS-1 types are fixed, connect these provisional calculations to
   FS-2 attack records. Cover pitch bounds, percussion, chords, ties,
   instrument changes, dynamics and length overrides against SPEC-060.
5. Coordinate plan dumps and WAV comparisons with the tone and export
   owners. Keep recorded tempo capture pending SPEC-061.

The standalone grace probe compares every shift, duration and release limit
against Python Fraction arithmetic for 4,096 deterministic groups. Cases
include fractional BPM around both duration clamps, mixed tuplet values,
stored durations, automatic placement and gaps too short to represent.
Each group uses a local tempo. Changes within a group are outside this test.

### Continuous development checklist

- [x] Index nonempty flow timelines in score order with checked global times.
- [x] Test pickup repeats, per-visit section pauses and no final gap.
- [x] Check inverse timing at large offsets, including fractional BPM.
- [x] Verify the earlier review fixes against current editing, persistence
      and font branches. Address any outstanding independent defects.
- [x] Recheck shared interface availability and document remaining dependencies.

FlowMap takes one frozen Timeline and WaitIndex per flow. Its two-second
gap is provisional. Cursor queries inside that gap return no position.
The caller supplies section pauses at every applicable visit. Bare times
stay local while arrival, release and departure are global.

### Checklist verification and handoff

The local suite passed with multi-flow gaps, repeated section pauses and
large-offset inverse lookups. If the exact tick center overflows, the
inverse searches an origin-aligned rational grid and verifies the tick.
An empty result remains possible when that grid cannot represent a match.

The earlier review handoff was checked against the following branch heads
and successful GitHub runs. These are review evidence, not certification.

- A1, A2, selection Catch2 registration — [c3497a8](https://github.com/nlinemusic/jubelle-next/actions/runs/53041096321).
- A3 through A6 and font follow-ups — [eeb5960](https://github.com/nlinemusic/jubelle-next/actions/runs/53070878892).
  The font branch records partial coverage. Production text validation,
  last-resolved records and font reporting remain integration work.
- A7 and A8 — [399b564](https://github.com/nlinemusic/jubelle-next/actions/runs/53041237159).
  Existing tests cover permission preservation and exclusive rename failure.
  The fallback requires hard links. Volumes lacking both operations need
  a reviewed crash-safe publication strategy before claiming support.
- [FS-0](https://github.com/nlinemusic/jubelle-next/tree/impl/m09-fs0-interfaces)
  remained at 23b7776 with the specification pins. Shared visit and attack
  types and their review are still needed for score-level wiring. Coordinate
  with the existing repeat, tone and WAV owners before end-to-end work.

### Resolving repeat passes

Use resolve_passes on one resolved section. For plain repeats pass the
written count and switch. For endings, supply each ending's own repeat
switch separately. A repeat inside an ending is handled as another section.
Pass labels survive disabled endings. Entry carries the jump policy and
whether that section was previously visited. Track those facts per flow.

expand_section emits played ranges with pass numbers for sections with
no internal jumps. At an ending landing, the first emitted ending still
needs clipping to the actual target by the navigation caller. That caller
must also enforce the flow-wide visit budget, map signs to sections, track
one-shot jumps and handle active Fine and Coda markers. Feed the ranges
into Timeline::append_visit and retain the original pass for note planning.
These calculations do not implement instrument-level muting (PLY-184).

### Navigation and playback ranges

navigate takes one flow of chronological SignBars plus resolved, ordered
Jump positions. It uses the actual duration of pickups, keeps each jump
single-use, and reports unused starts and the largest repeat on overflow.
Only consume visits on success. The caller owns output, flags and scratch.
An active stop wins a simultaneous jump. For alternate endings supply
nonoverlapping groups in written order, with contiguous half-open bar
ranges per group. Provide scratch for the largest group's ending count
and its number of labels plus one pass. An inner section keeps the outer
pass separately. The owner of the sign and group arrays retains them
through diagnostics. SectionState flags unused start signs, ignored ends
and counts superseded by volta labels.

PlaybackRange::select clips in performed order, retaining the original
visit number and local passes. Keep the successful route alive. Supply
the same full timeline and wait index to duration. The provisional range
runs from the first departure through the final release. It includes
internal pauses but excludes any silence following that release.

### Provisional note interpretation

Use already resolved concert pitch and the model's logical duration.
Filter ineligible notes before planning. Keep a separate attack per
eligible note even for equal pitches. Use the played range and source
note ID separately under bar repeats. The caller resolves drum mappings,
reports absent keys and provides the applicable passage per mark.
Resolve sparse overrides per parameter before combining marks. Keep
nominal and sounding ends separate, passing any grace or instrument
limit as a hard stop. These helpers do not yet read score objects or
produce the shared FS-2 record. Listening defaults remain provisional.

### Chords and tie chains

Supply one Chord per played event, with its written logical duration,
active instrument, occurrence and projected source notes. Resolve bar
repeat signs before calling assemble. Assign the same nonzero copy_run
only to bars copied in sequence. Instrument change limits are local plan
ticks. The builder orders notes by instrument, time, pitch and attack ID.
Each chain starts at a non-continuation and retains all its note IDs via
next. Explicit links take priority over tie-from-elsewhere. The caller
still owns the score projection and the later shared attack record.

### Dynamics

Query dynamics in written coordinates so repeated bars and direct seeks
share the same mark resolution. Supply a per-instrument mark list, with
numeric overrides in millibels. Apply explicit velocity last in the
adapter, bypassing both level and accent. attack_level evaluates an
accented attack and the fp-family transition, not a general envelope.
For hairpins supply the first applicable following level and the actual
duration of the ending bar. Pass clipped temporal boundaries in increasing
time order, repeating the same written coordinate on either side of a hold.
Discard output on curve failure. The controller stream, model translation
and listening review are separate from these offline calculations.

### Per-staff event projection

resolve_sources takes ordered, nonoverlapping signs on one staff and one
output slot per written bar in the flow. project takes that mapping and
resolved visits. Each projected chord retains borrowed source tones but
uses the played bar's occurrence, timeline and active instrument. Keep
input and output arrays disjoint. Repeat the projection for each staff.
The caller still supplies score-model bindings, including event marks.

place_graces translates relative slices to absolute plan ticks after tie
assembly. Supply the principal's feel offset once. Apply the resulting
previous and principal limits to sounding ends. Discard scratch on failure.
apply_passage chooses a matching override per instrument and articulation
at the played written coordinate. Equal starts use the larger ID as a
provisional tie break. The passage layer can be disabled independently.

SPEC-060-R-60 to R-62. Chunks keeps attack times relative to a visit origin.
A caller may reuse a dependency revision only if all input dependencies are
unchanged, including sustained attacks, ties, slurs, grace groups, written
tempo and dynamic state, and earlier ramps with changed targets. Without
such a tracker pass nullopt for every visit. Mark navigation edits with
changedOrder. The test changes velocities without changing hold lengths,
and moves a repeated section in time. It compares all emitted fields to
forced rebuilds. The shared FS-0 adapter and model change tracker are pending.

Run all five standalone suites from this checkout with
`sh tests/playback_timing/check_components.sh GEOMETRY_ROOT MIDI_ROOT ARRANGING_ROOT`.
Supply trusted local checkout paths. Omit them once the modules coexist.
The pipeline uses projected tied eighths, three visits and six synthetic
parts, then checks separate binary amplitude contributions in every frame
after the master delay. Pass choices are a PLY-184 test fixture only.
The test does not implement stored selection rules or device playback.

written.cpp is an offline listening fixture with three synthetic parts
and two written bars, using the clock, note windows, articulation rules,
hairpins, router and master. It tests PLY-184 locally. The optional first
argument to the test executable is a destination for signed little-endian
stereo 16-bit PCM at 48 kHz. A sibling .events file records part, start
frame, exclusive end, key, start and end velocity, and mark enum.
Playback range tests restore phase inside a note and use 5 ms fades.
Only this fixed-tempo example is supported. No project reader, plug-in,
audio device or shipping sound library is involved.

test_phrase exercises ramp visits in both directions, a sustained fermata,
voice-specific slur ends, grace placements and a latency-corrected cursor.
phrase.h consumes resolved played visits. Grace offsets are relative to
the original attack. The caller retains deferred ornament IDs and owns
their storage. Cursor frames are relative to playback start. Supply the
latency once and reset the delivered counter on a seek. This standalone
path introduces no new score fields or device dependencies.
