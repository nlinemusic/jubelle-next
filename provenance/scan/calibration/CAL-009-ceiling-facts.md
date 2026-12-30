# CAL-009: facts for the owner's decision on the L-TOK false-alarm ceiling

SPEC-906 v0.10 R-136 item 2. Written by session T-M01-04s from calibration record `tests/tools/simscan/calibration/records/CAL-009.json` (the numbers below are copied from it by `tools/simscan-dryrun/cal009.py`). **This file decides nothing.** The ceiling is the owner's to record, with these measurements, before any MILESTONE or RELEASE gate relies on CAL-009.

## What is being decided

The scanner's token lane (L-TOK) has a tripwire: if honest practice code produces more than 5.0 matches per 1,000 lines, an investigation is required, and at 15.0 (three times as many) gates are blocked until you decide. The 5.0 was set provisionally from one early, unverified measurement. The specification says it expires at the first calibration with at least 2,000 lines of honest re-implementations, and a new value must then be proposed from that calibration's data, by default the upper end of the 95 % confidence range of the honest re-implementations' rate (one-sided, Poisson). It must not be set above 5.0 unless you record a reason that is not about the work of handling false alarms.

## The measurements (matches found before any human judgement)

- **Honest re-implementations (control a):** 98 matches in 7,079 lines, which is **13.844 per 1,000 lines** (seed 1 of the calibration). With 95 % confidence the true rate is no higher than **16.374** (one-sided), and lies between 11.239 and 16.871 (two-sided).
- **Idiom code (control b):** 0 matches in 97 lines (one-sided 95 % upper bound 30.884 per 1,000; the sample is small).
- **Both together (pooled):** 98 in 7,176 lines, 13.657 per 1,000 (upper bound 16.153).

By who wrote the honest code (informational; the ceiling applies to (a), (b) and pooled only):

| Control set | Written by | Matches | Lines | Per 1,000 | One-sided 95 % upper |
|---|---|---|---|---|---|
| idioms | same-model | 0 | 97 | 0.0 | 30.884 |
| reimplementations | same-model | 5 | 497 | 10.06 | 21.153 |
| reimplementations_gpt | other-model | 25 | 1,790 | 13.966 | 19.506 |
| reimplementations_gpt2 | other-model | 6 | 846 | 7.092 | 13.998 |
| reimplementations_s3 | same-model | 62 | 3,946 | 15.712 | 19.412 |

## How stable the numbers are

- The count for control (a) varies a little with the seed, because a match can join with a planted copy of that seed: from 94 to 104 over the 8 seeds of the earlier plant draw, and from 94 to 102 over the 16 seeds of the new draw.
- Counting each distinct place once over all seeds and both draws gives 116 matches in control (a), 16.386 per 1,000 (upper bound 19.119). Blind set BS-003 holds the control items of CAL-007; the 7 control candidates at places that no earlier record lists (all lanes) are not in it and are not classified yet.
- The statistical bounds assume the matches occur independently. They do not: the honest versions were written from the same descriptions as the pseudo-foreign code and converge on the same shapes, and several sets were written by the same model family. The bounds are therefore narrower than the real uncertainty.

## What the default rule gives

- The default rule (one-sided 95 % upper bound of control (a)'s rate) gives **16.374 per 1,000 lines**.
- That is about 3.3 times the provisional 5.0. The specification forbids a value above 5.0 unless you record a reason that does not cite the work of handling false alarms.
- Against the provisional 5.0, the measured 13.844 exceeds the ceiling and stays below the hard cap (15.0) for control (a); CAL-008 measured 14.76 per 1,000 (92 in 6,233 lines). (Counted once per distinct place over all seeds, 16.386 would be above the hard cap.) Exceeding the ceiling never fails the calibration and never leads to lower sensitivity: it requires an investigation (R-136 item 3, by the operator); reaching a hard cap also needs your decision. No investigation record is committed yet.
- The 2,000-line condition of R-136 item 2 was first met by CAL-001 (4,443 lines of control (a)), whose record already proposed a re-derived value (13.993) by the same rule; R-145 D2 names the calibration that meets D2 as the one at which the provisional value expires. CAL-009 is the first record that meets D2 (lines, lines never used before and authors). No owner decision on a re-derived value is recorded in this repository.

## Other lanes (ceiling: any match at all)

- L-TXT: control (a) 0, control (b) 0, pooled 0
- L-HASH: control (a) 2, control (b) 0, pooled 2 (exceeds the zero ceiling, so it counts as reaching the hard cap)
- L-ID: control (a) 0, control (b) 0, pooled 0

## Things to know before deciding

- 846 of the 7,079 lines of honest code are new to this calibration (the gpt2 set, written by a fresh session of another model family); the other 6,233 were examined by earlier calibrations. R-145 D2 asks for at least 300 never used before: met. On its own, the new set gave 6 matches in 846 lines (7.092 per 1,000, seed 1); it is the only part of the measurement that is an independent check of the earlier ones.
- Since version 0.10 the classification share (T-CAL-6) is the gate on honest code; this raw rate is a tripwire for gross changes (a filter regression, a tokenizer fault, controls that were not independent), not a judgement of quality (R-136 reasoning).
- Whatever the ceiling, no detection setting may be changed to reduce these numbers (R-135).
