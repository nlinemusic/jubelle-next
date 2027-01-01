Run `sh tests/mix_kernel/run.sh` with a C++20 compiler and UBSan. Provisional
SPEC-070 v0.2 standalone kernels for FS-6. No audio device, actual instrument,
score, or shared FS-0 interface is used. The caller supplies a solo mask,
duplicates mono samples, and computes targets outside the callback. Use
rate / 100 frames per live change at standard rates. The master accepts
ordered post-fader stereo contributions. Reset off-thread before every start.
The limiter reports linear gain reduction. Ballistics and user-facing
meter display remain separate. No shipping dependency or build change.
