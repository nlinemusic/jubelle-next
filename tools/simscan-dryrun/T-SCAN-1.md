# T-SCAN-1 synthetic timing, 31 December 2026

Run each size in a fresh Python 3.12.16 Linux process with
`python3 tools/simscan-dryrun/bench_gate.py 1000000` (also 10000, 100000).
The first sweep ran smallest to largest and the repeat ran in reverse order.
Includes calibration index setup, integrity, self-recall, required lanes,
ordinary and split canaries, measurement and candidate extraction. Excludes
subject generation and independent human work. RSS includes generation.

| Subject lines | Seconds first / repeat | Peak KiB first / repeat | Candidates | Output SHA-256 both runs |
|---:|---:|---:|---:|---|
| 10000 | 1.632 / 1.265 | 28544 / 28672 | 10 | `568fa2c31231af76cd032e8b26a7ab442deae6cbce33b947580eaeea6b75f3df` |
| 100000 | 4.202 / 4.342 | 99328 / 99200 | 100 | `fad0b0130f2a7bf2ea7666cf11e9be8d796a690d65baed5507b3b162f2566837` |
| 1000000 | 37.596 / 34.719 | 806400 / 806400 | 1000 | `bfb611cee0a0a3019deff3e46c3494aec9d7022bcd11e7bbead81efe4271d94f` |

Tool SHA-256 `454fae0af8c2a0cc5255fdf69a0b4e69c100a7eb2489df324f3ae7253c3f1af2`. No optimization was indicated on this input.
The output fingerprint includes candidates, coverage, checks, split details and errors.
The subject consists of C++ numeric tables (1,000 lines per file) against the
invented calibration corpus. This does not predict a full-size external index,
candidate-heavy text or VE hardware performance. C-906-14 remains for confirmation.
