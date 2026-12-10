#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A human whistle, synthesised: the "recordings" the Whistler model is measured from (Dylan, 18 November 2026: no
CC0 recordings of a whistler exist in the sources, so it is built from how a whistle behaves). Our own work, no
recording of anyone; written to build/sources/whistle (not committed), then measured by model/analyze.py like the
others. Deterministic: every file from its own fixed seed.

How a whistle behaves, and what each file has:
  - the tone: an almost pure sine (the lips' jet driving the mouth's resonance), the 2nd harmonic 30 dB under and
    the 3rd 44 dB under (loud: 26 and 40), so it is dark for what it is;
  - breath: the jet's turbulence, mostly through the same resonance (noise in a band about the note, 24 dB under the
    tone; soft: 18 dB under, a soft whistle is airier), and a little hiss above it (42 dB under; soft 36);
  - the start: the air first (15 ms), then the tone swelling in over 45 ms (soft 70 ms), at its pitch (a whistler's
    pitching in from below is the phrase bank's scoop mark and the Lead's glide: the model keeps no onset pitch, and
    a scoop here would read as vibrato from the start);
  - held: a slow vibrato after 0.45 s (5 Hz, 14 cents; loud 18), a small drift of the pitch (3 cents) and of the
    level (0.6 dB), as a person's breath and lips move;
  - the end: let go at 2.8 s, gone in 80 ms.
  - range: C4 to C6 every three semitones (the lowest octave lower than most people whistle: a low, breathy whistle,
    so the Lead can sit low); two layers, soft (p) and loud (f), 10 dB apart.
  python3 -I desktop/sound-library/synth/whistle.py [out dir]"""
import sys
import zlib
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt

SR = 44100
DUR, OFF, FALL = 3.2, 2.8, 0.08
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
LAYERS = {   # level (dB), 2nd and 3rd harmonics (dB under), band breath, hiss (dB under), swell (s), vibrato (cents)
    "p": dict(level=-10.0, h2=-30.0, h3=-44.0, breath=-18.0, hiss=-36.0, swell=0.070, vib=14.0),
    "f": dict(level=0.0, h2=-26.0, h3=-40.0, breath=-24.0, hiss=-42.0, swell=0.045, vib=18.0),
}


def lowpassed(rng, n, hz, depth):
    """slow random drift: white noise low-passed at hz, scaled to an RMS of depth"""
    x = sosfilt(butter(2, hz, fs=SR, output="sos"), rng.standard_normal(n + SR))[SR:]
    return x / (np.sqrt(np.mean(x * x)) + 1e-12) * depth


def note(midi, L, seed):
    rng = np.random.default_rng(seed)
    n = int(DUR * SR)
    t = np.arange(n) / SR
    f0 = 440.0 * 2 ** ((midi - 69) / 12)
    t_tone = 0.015                                     # (the air first)
    # pitch: the vibrato from 0.45 s (in over 0.4 s); the drift
    cents = np.zeros(n)
    vr = 5.0 * (1.0 + 0.05 * rng.uniform(-1, 1))
    ramp = np.clip((t - 0.45) / 0.4, 0.0, 1.0)
    cents += L["vib"] * ramp * np.sin(2 * np.pi * vr * t + rng.uniform(0, 2 * np.pi))
    cents += lowpassed(rng, n, 1.5, 3.0)
    f = f0 * 2 ** (cents / 1200)
    ph = 2 * np.pi * np.cumsum(f) / SR
    tone = np.sin(ph) + 10 ** (L["h2"] / 20) * np.sin(2 * ph + 0.7) + 10 ** (L["h3"] / 20) * np.sin(3 * ph + 1.9)
    # level: the swell in (raised cosine), held with a little drift, the let-go
    x = np.clip((t - t_tone) / L["swell"], 0.0, 1.0)
    env = 0.5 - 0.5 * np.cos(np.pi * x)
    env *= np.clip(1.0 - (t - OFF) / FALL, 0.0, 1.0)
    env *= 10 ** (lowpassed(rng, n, 4.0, 0.6) / 20)
    # breath: a band about the note (the mouth's resonance) and a little hiss; the air leads the tone
    w = rng.standard_normal(n)
    lo, hi = f0 * 2 ** (-0.35), min(f0 * 2 ** 0.35, SR * 0.45)
    band = sosfilt(butter(2, [lo, hi], btype="band", fs=SR, output="sos"), w)
    hiss = sosfilt(butter(2, [min(2.5 * f0, 6000.0), 9000.0], btype="band", fs=SR, output="sos"), rng.standard_normal(n))
    band /= np.sqrt(np.mean(band * band)) + 1e-12
    hiss /= np.sqrt(np.mean(hiss * hiss)) + 1e-12
    air = np.clip(t / 0.015, 0.0, 1.0) * np.clip(1.0 - (t - OFF) / FALL, 0.0, 1.0)
    air *= np.maximum(env, 0.3 * np.clip(1.0 - (t - t_tone) / 0.08, 0.0, 1.0))   # (the air alone, then with the tone)
    tone_rms = np.sqrt(0.5)
    y = env * tone + air * tone_rms * (10 ** (L["breath"] / 20) * band + 10 ** (L["hiss"] / 20) * hiss)
    return y * 10 ** ((L["level"] - 12.0) / 20)        # (-12 dB: headroom, as a recording)


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[3] / "build/sources/whistle")
    out.mkdir(parents=True, exist_ok=True)
    for midi in range(60, 85, 3):
        for lname, L in LAYERS.items():
            name = f"whistle_{lname}_{NAMES[midi % 12]}{midi // 12 - 1}.wav"
            y = note(midi, L, zlib.crc32(name.encode()))
            sf.write(out / name, y.astype(np.float32), SR, subtype="FLOAT")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
