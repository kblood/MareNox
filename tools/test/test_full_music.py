"""Tests of tools/full_music.py with made-up signals whose loop is known. Writes only to a temp folder.

    python tools/test/test_full_music.py
"""

import json
import os
import shutil
import sys
import tempfile
import unittest

import numpy as np
import soundfile as sf
from scipy import signal as sps

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import full_music as fm  # noqa: E402

FS_IN = 48000
P = 2.0           # loop length of the made-up tune, seconds (a whole number of samples at both rates)
LEAD = 1.0        # where the periodic music starts, in the lead-in tests


def periodic_music(seconds):
    """Music exactly periodic with period P: sines on multiples of 1/P and a low burst per loop."""
    t = np.arange(int(round(seconds * FS_IN))) / FS_IN
    rng = np.random.default_rng(1)
    sig = np.zeros_like(t)
    for k, amp in [(400, 0.10), (480, 0.08), (600, 0.06), (720, 0.05), (900, 0.04)]:
        sig += amp * np.sin(2 * np.pi * (k / P) * t + rng.uniform(0, 2 * np.pi))
    phase = np.mod(t, P)
    sig += np.exp(-phase / 0.08) * np.sin(2 * np.pi * 60 * phase) * 0.3
    return sig


def stereo(mono, right_gain=0.8):
    return np.stack([mono, mono * right_gain], axis=1)


def write_signal(path, sig48):
    sf.write(path, sig48, FS_IN, subtype="PCM_24")


def read_entry(folder, name):
    with open(os.path.join(folder, "music.json"), encoding="utf-8") as f:
        return json.load(f)[name]


class KWeightTest(unittest.TestCase):
    def test_coefficients_match_bs1770_at_48k(self):
        b1, a1, b2, a2 = fm.k_weight_coeffs(48000)
        np.testing.assert_allclose(b1, [1.53512485958697, -2.69169618940638, 1.19839281085285], atol=1e-7)
        np.testing.assert_allclose(a1, [1.0, -1.69065929318241, 0.73248077421585], atol=1e-7)
        np.testing.assert_allclose(b2, [1.0, -2.0, 1.0], atol=1e-12)
        np.testing.assert_allclose(a2, [1.0, -1.99004745483398, 0.99007225036621], atol=1e-7)

    def test_loudness_is_linear_in_level(self):
        rng = np.random.default_rng(3)
        x = sps.lfilter(*sps.butter(4, 800 / 22050), rng.standard_normal((44100 * 3, 2)), axis=0)
        self.assertAlmostEqual(fm.loudness(2 * x) - fm.loudness(x), 6.0206, places=3)


class SeamTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="fm-test-")

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def wav(self, mono48, name="p.wav"):
        path = os.path.join(self.tmp, name)
        write_signal(path, stereo(np.concatenate([mono48, np.zeros(FS_IN)])))
        return path

    def test_recipe_12_ms_off_gives_a_seam_in_reach_with_full_score(self):
        # periodic from the first sample: any seam in reach is perfect, the search must not leave it
        wav = self.wav(periodic_music(LEAD + 4 * P))
        rep = fm.make_tune("t", {"start": LEAD + 0.012, "length": P}, out_dir=self.tmp, wav=wav)
        self.assertLessEqual(abs(rep["seam_shift_ms"]), 40.0)
        self.assertGreater(rep["seam_score"], 0.999)
        self.assertEqual(rep["loop"], P)

    def test_seam_moves_to_the_first_periodic_sample(self):
        # noise before LEAD, periodic music after it; the recipe is 20 ms early
        rng = np.random.default_rng(7)
        music = periodic_music(LEAD + 4 * P)
        lead_n = int(LEAD * FS_IN)
        music[:lead_n] = sps.lfilter(*sps.butter(2, 900 / 24000), rng.standard_normal(lead_n)) * 0.2
        wav = self.wav(music)
        rep = fm.make_tune("t", {"start": LEAD - 0.020, "length": P}, out_dir=self.tmp, wav=wav)
        # the filter of the resampler smears the switch by about a millisecond
        self.assertAlmostEqual(rep["seam_shift_ms"], 20.0, delta=2.0)
        self.assertAlmostEqual(rep["start_in"], LEAD, delta=0.002)
        self.assertGreater(rep["seam_score"], 0.99)

    def test_free_length_finds_the_period_and_keeps_it_exact(self):
        wav = self.wav(periodic_music(LEAD + 4 * P))
        rep = fm.make_tune("t", {"start": LEAD, "length": P + 0.020, "free": True},
                           out_dir=self.tmp, wav=wav)
        self.assertAlmostEqual(rep["loop"], P, delta=1e-4)
        self.assertAlmostEqual(rep["seam_shift_ms"], -20.0, delta=0.3)

    def test_fixed_length_stays_exact(self):
        wav = self.wav(periodic_music(LEAD + 4 * P))
        rep = fm.make_tune("t", {"start": LEAD, "length": 1.5}, out_dir=self.tmp, wav=wav)
        self.assertEqual(rep["loop"], 1.5)


class MakeCheckTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="fm-test-")

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_loop_is_seamless_loud_enough_and_passes_check(self):
        rng = np.random.default_rng(11)
        # low-passed noise: a splice without a cross-fade clicks, and a smooth signal shows the click
        sig = sps.lfilter(*sps.butter(4, 200 / 24000), rng.standard_normal(FS_IN * 8)) * 0.3
        wav = os.path.join(self.tmp, "n.wav")
        write_signal(wav, stereo(sig))
        out = os.path.join(self.tmp, "out")
        rep = fm.make_tune("noise", {"start": 1.0, "length": 2.0, "xfade_ms": 40}, out_dir=out, wav=wav)
        self.assertFalse(rep["limited"])
        entry = read_entry(out, "noise")
        res, faults = fm.check_file(os.path.join(out, "noise.mp3"), entry)
        self.assertEqual(faults, [])
        self.assertLess(res["click_db"], 6.0)
        self.assertLessEqual(res["tp_db"], -1.0)
        self.assertAlmostEqual(res["lufs"], -16.0, delta=0.05)
        # S is the intro (the recipe start less the 0.5 s before it) plus the 0.5 s of loop end
        self.assertAlmostEqual(entry["start"], rep["start_in"], places=5)
        self.assertAlmostEqual(entry["loop"], 2.0, places=6)
        self.assertAlmostEqual(entry["start"] + entry["loop"] + 0.5, entry["seconds"], places=5)

    def test_once_tune_is_cut_to_its_length(self):
        rng = np.random.default_rng(5)
        sig = sps.lfilter(*sps.butter(4, 2000 / 24000), rng.standard_normal(FS_IN * 3)) * 0.2
        wav = os.path.join(self.tmp, "o.wav")
        write_signal(wav, stereo(sig))
        out = os.path.join(self.tmp, "out")
        fm.make_tune("victory", {"mode": "once", "start": 0.5, "length": 1.0}, out_dir=out, wav=wav)
        self.assertEqual(read_entry(out, "victory"), {"start": 0.0, "loop": 0.0, "seconds": 1.0})

    def test_silence_is_a_fault(self):
        dec = np.zeros((44100 * 2, 2))
        dec[-44100 // 4:] = 0.1
        _, faults = fm.measure(dec, 44100, {"start": 0.0, "loop": 0.0, "seconds": 2.0})
        self.assertTrue(any("silence" in f for f in faults))

    def test_beat_grid_finds_the_downbeat(self):
        bpm = 125.0
        per = 60.0 / bpm
        bar = 4 * per
        t0 = 0.3
        n = int(44100 * (t0 + 8 * bar + 1.0))
        m = np.zeros(n)
        t = np.arange(int(0.12 * 44100)) / 44100
        click = np.exp(-t / 0.03) * np.sin(2 * np.pi * 70 * t)
        k = 0
        while t0 + k * per < n / 44100 - 0.2:
            amp = 0.9 if k % 4 == 0 else 0.35
            pos = int(round((t0 + k * per) * 44100))
            m[pos:pos + len(click)] += amp * click[: n - pos]
            k += 1
        beat, down, got_bar = fm.beat_grid(m, bpm)
        self.assertAlmostEqual(got_bar, bar, places=3)
        self.assertAlmostEqual(beat, t0 % per, delta=0.02)
        self.assertAlmostEqual(down, t0 % bar, delta=0.02)


if __name__ == "__main__":
    unittest.main(verbosity=2)
