Run `sh tests/mix_kernel/run.sh` with a C++20 compiler and UBSan. Provisional
SPEC-070 v0.2 standalone kernels for FS-6. No audio device, actual instrument,
score, or shared FS-0 interface is used. The caller supplies a solo mask,
duplicates mono samples, and computes targets outside the callback. Use
rate / 100 frames per live change at standard rates. The master accepts
ordered post-fader stereo contributions. Reset off-thread before every start.
The limiter reports linear gain reduction. Ballistics and user-facing
meter display remain separate. No shipping dependency or build change.

The quantum scheduler consumes one pinned, preordered synthetic timeline.
The worker submits a range with a start index computed outside RT. For the
test stream the command burst limit is eight, and the reader can miss eight
callback reports before overflow. Production capacity depends on device
period and message rate. A full incoming ring returns false for later retry.
Compare 8192 frames across fixed and irregular callback sizes. The test
guards ordinary C++ new/delete and checks the floating-point environment.
The injected clock models a 50 microsecond callback, not measured CPU speed.
Source release tails, locate fades, rolling plan replacement, epoch reclamation
and actual device notifications still need shared interface integration.

Routing tests cover every directed four-channel send graph (65,536),
including muted sends at negative infinity. An independent transitive
closure checks the verdict. Each witness is checked against the input edges.
The graph is worker-prepared for a stopped stream. Main is implicit at
index N. Incoming feeds retain list order. Only leaves can declare source
latency, already incurred before entry. The caller supplies zeroes on buses
and runs the final sum through Master. Keep a Router on one stream and
document. Never run prepare concurrently with process. Live graph exchange,
node reclamation, plug-in paths and full SPEC-077 policy await integration.

The stress runner uses 18 × 200 and 40 × 300 synthetic channel/bar grids
compressed to 1024 frames per bar. It verifies every stereo sample across
4096-frame, variable and 256-frame pulls, with no hardware, voices or real
score. It also transfers 250000 ordered records between two threads.
Wall and CPU seconds, deadline counts, maximum and mean load and limiter
latency are observations only. Scheduling noise and one-frame requests
can exceed the nominal period. These are not SPEC-900 reference benchmarks.

Device tests exercise refusal, loss and format change at the synthetic
driver boundary. No system device is opened. NullDevice paces against
absolute deadlines on a worker and accepts a caller stop check. The
injected wait checks one second of deadlines exactly per rate, followed
by a 10 ms real clock smoke test. A public AudioDevice adapter and CLI
registration depend on FS-0.

Requests are collected at callback entry and held until the first new
quantum. Device loss wins over pending seeks. Report.buffered counts
rendered frames still awaiting delivery. Disconnected routes remain in
cycle checks, but do not consume delay storage or process samples.

Run `sh tests/mix_kernel/audition.sh demo.wav` with Python 3 and a
C++20 compiler on Linux. The fixture synthesizes original stems at 48 kHz
for a left lead, right response and both together. The arrangement and
gestures are scripted, independent of the production score model, plug-ins
and FS-0. The actual Router and Master process the stems. The Python wave
writer is test-only. Paused means a running plan is frozen between quanta.
Rendering resumes without reinitializing its source. Loss supersedes pause.
