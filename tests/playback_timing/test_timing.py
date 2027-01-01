import unittest
from fractions import Fraction as Q
from timing_reference import UNITS, STEP, GRID, at, sample, visit, ramp, check_frames


class Timing(unittest.TestCase):
    def test_R17_grace_and_limits(self):
        self.assertEqual(at(-UNITS//8, Q(1, 16), 120), 0)
        for t in (-(1 << 63), (1 << 63)-1):
            self.assertEqual(at(t, 0, 60), t)
        with self.assertRaises(OverflowError):
            at((1 << 63)-1, 1, 60)

    def test_R18_signed_half_sample(self):
        for rate in (44100, 48000, 88200, 96000, 192000):
            half = UNITS // (2*rate)
            if (UNITS // rate) % 2:
                # No integer timestamp lands exactly halfway at 192 kHz.
                self.assertEqual([sample(t, rate) for t in (-half-1, -half, half, half+1)],
                                 [-1, 0, 0, 1])
                continue
            times = (-half-1, -half, -half+1, half-1, half, half+1)
            self.assertEqual([sample(t, rate) for t in times], [-1, 0, 0, 0, 1, 1])

    def test_R18_product_wider_than_64_bits(self):
        t = 365 * 86400 * UNITS
        self.assertGreater(t * 192000, 1 << 64)
        self.assertEqual(sample(t, 192000), 365 * 86400 * 192000)

    def test_R19_triplets_and_dotted_beats(self):
        self.assertEqual([sample(at(0, Q(i, 12), 120), 48000) for i in range(4)],
                         [0, 8000, 16000, 24000])
        self.assertEqual(at(0, Q(3, 8), 60, Q(3, 8)), UNITS)
        self.assertEqual(at(0, Q(1, 8*UNITS), 60), 1)

    def test_R19_simultaneous_sections_and_long_run(self):
        # 17 parts, repeated sync points at uneven tempo. No audio or pitches.
        bar = at(0, 1, 137)
        for i in (0, 1, 1023, 49999):
            frame = sample(i*bar, 48000)
            points = [(part, sample(at(i*bar, 0, 137), 48000)) for part in range(17)]
            check_frames([(part, frame) for part in range(17)], points)
        self.assertNotEqual(sample(50000*bar, 48000), 50000*sample(bar, 48000))

    def test_R20_curves(self):
        for curve, speeds in (("linear", [80, 112]), ("ease-in", [68, 100]),
                              ("ease-out", [92, 124]), ("power", [65, 91])):
            self.assertEqual([v for _, _, v in ramp(2*STEP, 64, 128, curve, 3)], speeds)

    def test_R20_partial_step_and_grid(self):
        rows = list(ramp(3*STEP/2, 120, 60))
        self.assertEqual(rows, [(0, STEP, 100), (STEP, 3*STEP/2, 70)])
        self.assertEqual(next(ramp(STEP, 60, 60+Q(1, GRID)))[2], 60+Q(1, GRID))

    def test_R20_jump_mid_step(self):
        # Speeds are 80 and 112 BPM, even when only half of each step is played.
        self.assertEqual(visit(100, 2*STEP, 64, 128, STEP/2, 3*STEP/2),
                         100 + 16537500 + 11812500)

    def test_R19_invalid_inputs(self):
        for args in ((0, -1, 60), (0, 1, 0), (0, 1, 60, 0)):
            with self.assertRaises(ValueError):
                at(*args)
        with self.assertRaises(TypeError):
            at(0, 0.1, 120)

    def test_R18_dropped_late_duplicate_and_swapped(self):
        baseline = [("a", 16), ("b", 16)]
        for bad in (baseline[:1], baseline + baseline, baseline[::-1], [("a", 16), ("b", 17)]):
            with self.assertRaises(AssertionError):
                check_frames(baseline, bad)
