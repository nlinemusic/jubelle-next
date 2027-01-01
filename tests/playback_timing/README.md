# FS-1 timing reference

Run `python3 -m unittest discover -s tests/playback_timing` from the repository root.
This standalone provisional test unit leaves FS-0 interfaces untouched.
Use exact written distances and BPM values, including rational beat units.
The ramp helper takes quarter BPM and positive integer powers only.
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
g++ -std=c++20 -Isrc/core/include -Isrc/performance_clock -O2 -fsanitize=undefined -fno-sanitize-recover=all src/core/result.cpp src/core/rational.cpp src/performance_clock/clock.cpp tests/playback_timing/probe.cpp -o /tmp/clock-test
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
g++ -std=c++20 -Isrc/core/include -Isrc/performance_clock -O2 -fsanitize=undefined -fno-sanitize-recover=all src/core/result.cpp src/core/rational.cpp src/performance_clock/clock.cpp src/performance_clock/tempo.cpp tests/playback_timing/ramp_probe.cpp -o /tmp/ramps
python3 tests/playback_timing/check_ramp.py /tmp/ramps
```

The probe expresses offsets in 192nds of a whole note to test entries between
64th-note boundaries. Each visit samples the original written curve, including
the last partial step. Supply both rates in quarter BPM. Only positive integral
powers are supported. Intermediate values outside core Rational range return
overflow. Fractional powers still need the specified deterministic math.
Use this evaluator offline on bounded score spans. Runtime grows with the
number of steps visited. The planner should cache segment origins before
real-time playback. Tap capture and the editor are separate features.
