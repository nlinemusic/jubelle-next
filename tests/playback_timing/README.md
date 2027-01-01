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
