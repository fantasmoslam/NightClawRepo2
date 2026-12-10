#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Measures the recordings in manifest.py and writes the modelled voices' data (firmware/src/pt/model_data.h).

Nothing of a recording is kept, only what was measured from it:
  - its pitch (from the audio, the file's note name only as a hint) and the string's stiffness (inharmonicity);
  - each partial's level along a fixed time line from the note's start (MD_T: 0 .. 1.8 s), and how fast it keeps
    dying after that (dB a second; 0 for a held note, whose last point is its level while it is held);
  - the noise left between the partials (breath, bow, hammer, rattle) in 16 bands along the same time line;
  - the vibrato (rate, depth, how late it starts), the small wander of the pitch, the flutter of the level and the
    partials' own shimmer while the note is held;
  - the body: how the instrument colours each frequency, across all its notes (used to keep the colour in place
    when a note is played between or beyond the recorded ones, and to make vibrato move the partials through it).
Each dynamic layer is placed by its measured loudness; levels are normalised (velocity and the envelope set the
level in the synth).
  python3 -I desktop/sound-library/model/analyze.py [build/sources] [model ids... | --cached]
Writes firmware/src/pt/model_data.h and desktop/sound-library/model/report.md."""
import glob
import json
import math
import os
import sys
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.optimize import nnls
from scipy.signal import butter, fftconvolve, sosfiltfilt, stft

sys.path.insert(0, str(Path(__file__).resolve().parent))
from manifest import MODELS  # noqa: E402

ROOT = Path(__file__).resolve().parents[3]
MD_T = [0, 3, 6, 10, 15, 22, 32, 45, 62, 85, 115, 155, 210, 285, 385, 520, 700, 950, 1300, 1800]   # ms
NT = len(MD_T)
NB = 16
BAND_EDGES = 40.0 * (16000.0 / 40.0) ** (np.arange(NB + 1) / NB)    # Hz: 16 log bands, 40 Hz .. 16 kHz
NBODY = 96
BODY_F = 30.0 * (16000.0 / 30.0) ** (np.arange(NBODY) / (NBODY - 1))   # Hz
MAXP = 128            # partials at most
FMAX = 15000.0        # Hz: none above
FLOOR_DB = -96.0


def db(a):
    return 20.0 * np.log10(np.maximum(a, 1e-12))


def load(path):
    x, sr = sf.read(path, always_2d=True, dtype="float64")
    return x.mean(axis=1), sr


def onset_of(x, sr):
    a = np.abs(x)
    w = max(1, int(sr * 0.001))
    env = np.maximum.reduceat(a, np.arange(0, len(a), w))
    pk = env.max()
    i = int(np.argmax(env > pk * 10 ** (-40 / 20)))
    return max(0, i * w - int(0.002 * sr))


def spectrum(x, sr, t0, t1, pad=4):
    seg = x[int(t0 * sr):int(t1 * sr)]
    if len(seg) < 256:
        seg = x[int(t0 * sr):int(t0 * sr) + 4096]
    n = 1 << int(math.ceil(math.log2(len(seg) * pad)))
    w = np.hanning(len(seg))
    X = np.abs(np.fft.rfft(seg * w, n)) / (w.sum() / 2)
    return X, sr / n


def peak_near(X, df, f, rel=0.012):
    lo, hi = int(f * (1 - rel) / df), int(f * (1 + rel) / df) + 1
    if hi >= len(X) - 1 or lo < 1:
        return 0.0, f
    i = lo + int(np.argmax(X[lo:hi]))
    if 0 < i < len(X) - 1:   # parabolic interpolation (dB)
        a, b, c = db(X[i - 1]), db(X[i]), db(X[i + 1])
        p = 0.5 * (a - c) / (a - 2 * b + c) if (a - 2 * b + c) != 0 else 0.0
        return X[i], (i + max(-0.5, min(0.5, p))) * df
    return X[i], i * df


def find_f0(x, sr, t0, hint_note, kind):
    t1 = t0 + (1.2 if kind == "sustain" else 0.6)
    a = t0 + (0.25 if kind == "sustain" else 0.04)
    X, df = spectrum(x, sr, a, min(t1, len(x) / sr))
    floor = np.median(X) + 1e-12
    def score(f):
        s, n = 0.0, 0
        for k in range(1, 13):
            if k * f > sr * 0.45:
                break
            m, _ = peak_near(X, df, k * f, 0.01)
            h, _ = peak_near(X, df, (k + 0.5) * f, 0.01)
            s += (db(m) - db(h)) / k ** 0.3
            n += 1
        return s / max(n, 1) + 0.0 * floor
    cands = []
    for o in (-12, 0, 12):
        base = 440.0 * 2 ** ((hint_note + o - 69) / 12)
        for c in range(-150, 151, 3):
            f = base * 2 ** (c / 1200)
            if 25 < f < 4500:
                cands.append((score(f), f, o))
    s, f, o = max(cands)
    # refine on the low harmonics
    est, wsum = [], 0.0
    for k in range(1, 7):
        m, fk = peak_near(X, df, k * f, 0.02)
        if m > floor * 30:
            est.append((m, fk / k))
    if est:
        f = sum(m * v for m, v in est) / sum(m for m, _ in est)
    return f, o


def inharmonicity(X, df, f0, kmax):
    ks, ys = [], []
    for k in range(2, kmax + 1):
        m, fk = peak_near(X, df, k * f0 * math.sqrt(1 + 0.0), 0.03)
        if m <= 0 or fk <= 0:
            continue
        r = fk / (k * f0)
        if 0.97 < r < 1.08:
            ks.append(k * k)
            ys.append(r * r - 1)
    if len(ks) < 6:
        return 0.0
    ks, ys = np.array(ks, float), np.array(ys, float)
    B = float(np.sum(ks * ys) / np.sum(ks * ks))
    return max(0.0, min(B, 0.002))


def track_f0(x, sr, t0, f0, B, dur):
    """f0 against time (1 ms grid from t0), from the strongest of the low partials (Hz)."""
    hop = int(sr * 0.001)
    n = int(dur * sr)
    seg = x[t0:t0 + n]
    X, df = spectrum(x, sr, t0 / sr + 0.1, t0 / sr + min(dur, 1.0))
    best, kb = 0, 1
    for k in range(1, 7):
        m, _ = peak_near(X, df, k * f0 * math.sqrt(1 + B * k * k))
        if m > best:
            best, kb = m, k
    fk = kb * f0 * math.sqrt(1 + B * kb * kb)
    win = int(max(4.0 / f0, 0.03) * sr)
    win += win & 1
    nfft = 1 << int(math.ceil(math.log2(win * 4)))
    w = np.hanning(win)
    times, freqs, amps = [], [], []
    for c in range(0, max(1, len(seg) - win), hop * 5):
        fr = seg[c:c + win] * w
        S = np.abs(np.fft.rfft(fr, nfft))
        m, f = peak_near(S, sr / nfft, fk, 0.035)
        times.append((c + win / 2) / sr)
        freqs.append(f)
        amps.append(m)
    times, freqs, amps = np.array(times), np.array(freqs), np.array(amps)
    good = amps > amps.max() * 10 ** (-45 / 20)
    if good.sum() < 2:
        return np.full(int(dur * 1000), f0)
    grid = np.arange(int(dur * 1000)) / 1000.0
    f = np.interp(grid, times[good], freqs[good]) / (kb * math.sqrt(1 + B * kb * kb))
    lo, hi = f0 * 2 ** (-0.6), f0 * 2 ** 0.6
    return np.clip(f, lo, hi)


def heterodyne(seg, sr, fcurve, L, signal=False):
    """A partial's amplitude (1 ms grid) along its frequency curve (Hz, 1 ms grid); signal: and the partial itself
    as measured (its amplitude and phase), to take out of the recording for the noise between."""
    n = len(seg)
    t = np.arange(n) / sr
    f = np.interp(t, np.arange(len(fcurve)) / 1000.0, fcurve)
    ph = 2 * np.pi * np.cumsum(f) / sr
    z = seg * np.exp(-1j * ph)
    w = np.hanning(L)
    y = fftconvolve(z, w, mode="same") * (2.0 / w.sum())
    hop = sr / 1000.0
    idx = (np.arange(int(n / hop)) * hop).astype(int)
    if signal:
        return np.abs(y[idx]), np.real(y * np.exp(1j * ph))
    return np.abs(y[idx])


def points(env_ms, sustain, tail_from=1.0):
    """The envelope (1 ms grid, linear) at MD_T (dB), and the slope after it (dB/s)."""
    out = []
    n = len(env_ms)
    for t in MD_T:
        a, b = int(t * 0.85) - 1, int(t * 1.15) + 2
        a, b = max(0, a), min(n, max(b, a + 1))
        out.append(float(np.mean(env_ms[a:b])) if a < n else 0.0)
    out = db(np.array(out))
    tail = 0.0
    out = out.copy()
    if sustain:
        a, b = 800, min(n - 400, 4000)
        if b > a + 200:
            out[-1] = float(np.median(db(env_ms[a:b])))
    else:
        a = int(tail_from * 1000)
        e = db(env_ms[a:])
        if len(e) > 300:
            fl = np.min(e) + 10
            stop = np.argmax(e < fl) if np.any(e < fl) else len(e)
            stop = max(stop, 300)
            tt = np.arange(stop) / 1000.0
            p = np.polyfit(tt, e[:stop], 1)
            tail = float(min(0.0, max(-120.0, p[0])))
        else:
            tail = -60.0
    return [float(v) for v in out], tail


def band_leak(fs=44100.0):
    """How much of each noise band's power (the engine's: two state-variable band-passes, eng_model.c md_init) lands
    in each band as measured here: L[i, j], band j's into band i, as fractions of its power."""
    r = (BAND_EDGES[-1] / BAND_EDGES[0]) ** (1.0 / NB)
    k = (r - 1) / math.sqrt(r) / math.sqrt(math.sqrt(2) - 1)
    f = np.exp(np.linspace(0, math.log(fs / 2), 16384, endpoint=False) + math.log(fs / 2) / 32768)
    df = f * (math.log(fs / 2) / 16384)
    L = np.zeros((NB, NB))
    for j in range(NB):
        g = math.tan(math.pi * BAND_EDGES[0] * r ** (j + 0.5) / fs)
        w = np.tan(np.pi * f / fs) / g
        h2 = (k * w) ** 2 / ((1 - w * w) ** 2 + (k * w) ** 2)
        p = h2 * h2 * df
        for i in range(NB):
            sel = (f >= BAND_EDGES[i]) & (f < BAND_EDGES[i + 1])
            L[i, j] = p[sel].sum() / p.sum()
    return L


LEAK = None


def noise_bands(resid, sr, f0, partial_fs, dur, sustain, sub):
    """Band RMS of what is left between the partials (resid: the recording from its onset, each partial as
    measured taken out), at MD_T (dB), and its slope after (dB/s): the levels the engine's bands are driven at to give
    it (their spill into each other taken out), and as measured. What the partials leave (their measure is not
    perfect: a vibrato, an onset) is kept out too, 0.2 of the note's spacing either side, at least two bins (the
    window long enough under a low note to leave most of the spectrum between). sub: each partial taken out, its
    frequency and its measure's window (samples): what it took of the noise near it (the window's response there,
    (1 - their sum)^2 of the power) given back."""
    global LEAK
    nper = 2048 if f0 > 120 else 4096 if f0 > 70 else 8192
    hop = int(sr * 0.002)
    seg = resid[:int(dur * sr)]
    if len(seg) < nper:
        seg = np.pad(seg, (0, nper))
    fr, tt, Z = stft(seg, sr, window="hann", nperseg=nper, noverlap=nper - hop, boundary=None, padded=True)
    w = np.hanning(nper)
    P = (np.abs(Z) * w.sum()) ** 2   # scipy scales by 1/sum(w): back to the raw |X|^2
    mask = np.ones(len(fr), bool)
    half = max(0.2 * f0, 2 * sr / nper)
    for f in partial_fs:
        mask &= np.abs(fr - f) > half
    took = np.zeros(len(fr))
    for f, L in sub:
        xb = (fr - f) * L / sr
        near = np.abs(xb) < 8
        xn = xb[near]
        with np.errstate(divide="ignore", invalid="ignore"):
            h = np.where(np.abs(np.abs(xn) - 1) < 1e-9, 0.5, np.sinc(xn) / (1 - xn * xn))
        took[near] += h
    keep_gain = (1 - took) ** 2
    mask &= keep_gain > 0.25
    bands = np.zeros((NB, len(tt)))
    for b in range(NB):
        sel = (fr >= BAND_EDGES[b]) & (fr < BAND_EDGES[b + 1])
        m = sel & mask
        if not np.any(sel):
            continue
        if not np.any(m):
            bands[b] = np.nan
            continue
        dens = np.mean(P[m] / keep_gain[m][:, None], axis=0) / np.sum(w ** 2)   # E|X|^2 / sum w^2: the variance per bin
        B = BAND_EDGES[b + 1] - BAND_EDGES[b]
        bands[b] = np.sqrt(np.maximum(dens * 2 * B / sr, 0))     # band RMS
    for i in range(len(tt)):   # a band all under partials: its neighbours'
        col = bands[:, i]
        bad = np.isnan(col)
        if bad.all():
            bands[:, i] = 0
        elif bad.any():
            idx = np.arange(NB)
            bands[bad, i] = np.interp(idx[bad], idx[~bad], col[~bad])
    if LEAK is None:
        LEAK = band_leak()
    drive = np.zeros_like(bands)
    for i in range(bands.shape[1]):   # the powers each band is driven at: the measured, its neighbours' spill out
        drive[:, i] = np.sqrt(np.maximum(nnls(LEAK, bands[:, i] ** 2)[0], 0))
    tms = (tt - nper / 2 / sr) * 1000.0
    grid = np.arange(int(dur * 1000))
    res = []
    for src in (drive, bands):
        out = np.zeros((NB, NT))
        tails = np.zeros(NB)
        for b in range(NB):
            env = np.interp(grid, tms, src[b])
            pts, tail = points(env, sustain)
            out[b] = pts
            tails[b] = tail
        res.append((out, tails))
    return res[0][0], res[0][1], res[1][0]


def vibrato(fcurve, f0, sustain, dur):
    """rate (Hz), depth (cents, peak), onset (s), wander (cents rms) from the f0 curve (1 ms grid). The wander is the
    slow drift the engine plays (below 3.5 Hz, under the vibrato band): what is left of the pitch over that, a
    vibrato's own unevenness among it, is not counted as drift."""
    a, b = 300, min(len(fcurve) - 300, 4000)
    if not sustain or b - a < 1200:
        return 0.0, 0.0, 0.0, 0.0
    c = 1200 * np.log2(fcurve[a:b] / f0)
    k = 1000
    trend = np.convolve(c, np.ones(k) / k, mode="same")
    r = (c - trend)[k // 2:-k // 2] if len(c) > 2 * k else c - trend
    slow = butter(2, 3.5, fs=1000.0, output="sos")
    if len(r) < 600:
        return 0.0, 0.0, 0.0, float(np.std(sosfiltfilt(slow, c - np.mean(c)))) if len(c) > 30 else float(np.std(c))
    n = 1 << int(math.ceil(math.log2(len(r) * 4)))
    w = np.hanning(len(r))
    S = np.abs(np.fft.rfft(r * w, n)) / (w.sum() / 2)
    fr = np.fft.rfftfreq(n, 0.001)
    sel = (fr > 4.0) & (fr < 8.5)   # (a player's vibrato; slower is a bow change or a beat)
    i = np.argmax(np.where(sel, S, 0))
    rate, depth = float(fr[i]), float(S[i])
    ph = 2 * np.pi * rate * np.arange(len(r)) / 1000.0
    fit = np.linalg.lstsq(np.stack([np.sin(ph), np.cos(ph)], 1), r, rcond=None)[0]
    resid = r - np.stack([np.sin(ph), np.cos(ph)], 1) @ fit
    wander = float(np.std(sosfiltfilt(slow, resid)))
    if depth < 2.0 * float(np.std(resid)) / math.sqrt(len(r) / 200) or depth < 3.0:   # no clear vibrato
        return 0.0, 0.0, 0.0, wander
    # its onset: where the vibrato band reaches half its depth
    full = 1200 * np.log2(fcurve / f0)
    tr = np.convolve(full, np.ones(k) / k, mode="same")
    band = full - tr
    env = np.sqrt(2) * np.sqrt(np.convolve(band ** 2, np.ones(250) / 250, mode="same"))
    on = int(np.argmax(env > depth * 0.5)) / 1000.0
    return rate, depth, min(on, 1.5), wander


def flutter(total_env, sustain):
    """level flutter while held: rate (Hz), depth (dB peak)."""
    a, b = 300, min(len(total_env) - 300, 4000)
    if not sustain or b - a < 1200:
        return 0.0, 0.0
    e = db(total_env[a:b])
    k = 400
    r = e - np.convolve(e, np.ones(k) / k, mode="same")
    r = r[k:-k]
    if len(r) < 400:
        return 0.0, 0.0
    n = 1 << int(math.ceil(math.log2(len(r) * 4)))
    w = np.hanning(len(r))
    S = np.abs(np.fft.rfft(r * w, n)) / (w.sum() / 2)
    fr = np.fft.rfftfreq(n, 0.001)
    sel = (fr > 3.0) & (fr < 18.0)
    i = np.argmax(np.where(sel, S, 0))
    return float(fr[i]), float(S[i])


def shimmer(envs, sustain, vib_hz=0.0):
    """the partials' own wander while held: dB rms, and its rate (Hz, from the correlation time). Only the partials
    within 30 dB of the strongest (held): below that the breath and bow noise in their bins is the wander measured,
    and the noise bands carry that already; and a vibrato's own swing (at its rate) taken out, the body curve's."""
    if not sustain:
        return 0.0, 0.0
    held = []
    for e in envs[:16]:
        a, b = 400, min(len(e) - 300, 4000)
        if b - a < 1000:
            continue
        held.append((float(np.median(db(e[a:b]))), db(e[a:b])))
    if not held:
        return 0.0, 0.0
    top = max(h[0] for h in held)
    vals, rates = [], []
    for lvl, d in held:
        if lvl < top - 30:
            continue
        r = d - np.convolve(d, np.ones(300) / 300, mode="same")
        r = r[300:-300]
        if len(r) < 300:
            continue
        if vib_hz > 0:
            ph = 2 * np.pi * vib_hz * np.arange(len(r)) / 1000.0
            M = np.stack([np.sin(ph), np.cos(ph)], 1)
            r = r - M @ np.linalg.lstsq(M, r, rcond=None)[0]
        vals.append(np.std(r))
        ac = np.correlate(r - r.mean(), r - r.mean(), "full")[len(r) - 1:]
        ac /= ac[0] if ac[0] else 1
        tau = int(np.argmax(ac < 1 / math.e)) / 1000.0
        rates.append(1 / (2 * math.pi * max(tau, 0.002)))
    if not vals:
        return 0.0, 0.0
    return float(np.median(vals)), float(np.median(rates))


def analyse_harmonic(path, model, hint):
    x, sr = load(path)
    kind = model["kind"]
    sustain = kind == "sustain"
    t0 = onset_of(x, sr)
    f0, octave = find_f0(x, sr, t0 / sr, hint, kind)
    dur = min((len(x) - t0) / sr, 4.6 if sustain else 8.0)
    X, df = spectrum(x, sr, t0 / sr + (0.3 if sustain else 0.05), t0 / sr + min(dur, 1.3))
    kmax = int(min(MAXP, FMAX / f0, sr * 0.45 / f0))
    B = inharmonicity(X, df, f0, min(kmax, 40)) if kind == "pluck" else 0.0
    fcurve = track_f0(x, sr, t0, f0, B, dur)
    seg = x[t0:t0 + int(dur * sr)]
    L = int(max(3.0 / f0, 0.004) * sr) | 1
    envs, ratios, fl = [], [], []
    floor_ref = None
    resid = seg.copy()
    for k in range(1, kmax + 1):
        s = math.sqrt(1 + B * k * k)
        e, sig = heterodyne(seg, sr, fcurve * k * s, L, signal=True)
        resid -= sig
        envs.append(e)
        ratios.append(k * s)
    envs_db_peak = [float(np.max(db(e))) for e in envs]
    top = max(envs_db_peak)
    # the residual floor near each partial: from the band noise later; here drop what never rises 60 dB above silence
    keep = [i for i, p in enumerate(envs_db_peak) if p > top - 70]
    total = np.sqrt(np.sum(np.array([envs[i] ** 2 for i in keep]), axis=0) / 2)
    pts, tails = [], []
    for i in keep:
        p, t = points(envs[i], sustain)
        pts.append(p)
        tails.append(t)
    nb, nt, nraw = noise_bands(resid, sr, f0, [f0 * r for r in ratios], dur, sustain, [(f0 * r, L) for r in ratios])
    vib = vibrato(fcurve, f0, sustain, dur)
    flu = flutter(total, sustain)
    shi = shimmer([envs[i] for i in keep], sustain, vib[0])
    # loudness reference: the held level (sustain) or the strongest moment (pluck)
    tot_db = db(total)
    ref = float(np.median(tot_db[800:min(len(tot_db), 4000)])) if sustain and len(tot_db) > 1500 else float(np.max(tot_db))
    return dict(f0=f0, octave=octave, B=B, partials=[dict(k=keep[j] + 1, ratio=ratios[keep[j]], db=pts[j], tail=tails[j])
                                                    for j in range(len(keep))],
                noise=nb.tolist(), noise_tail=nt.tolist(), noise_raw=nraw.tolist(), vib=vib, flutter=flu, shimmer=shi, ref=ref,
                dur=dur, file=path)


def find_modes(path, model):
    """the drum's or bar's modes, from its loudest recording: (frequencies, the nominal pitch)"""
    x, sr = load(path)
    sustain = model["kind"] == "roll"
    t0 = onset_of(x, sr)
    dur = min((len(x) - t0) / sr, 4.6 if sustain else 12.0)
    X, df = spectrum(x, sr, t0 / sr + 0.005, t0 / sr + min(dur, 1.0 if not sustain else 2.0), pad=2)
    fr = np.arange(len(X)) * df
    sm = np.convolve(db(X), np.ones(201) / 201, mode="same")
    peaks = []
    for i in range(2, len(X) - 2):
        if X[i] > X[i - 1] and X[i] >= X[i + 1] and 25 < fr[i] < FMAX and db(X[i]) > sm[i] + 10:
            peaks.append((X[i], fr[i]))
    peaks.sort(reverse=True)
    modes = []
    for m, f in peaks:
        if all(abs(f / g - 1) > 0.015 for _, g in modes):
            modes.append((m, f))
        if len(modes) >= 48:
            break
    if not modes:
        modes = [(X.max(), fr[int(np.argmax(X))])]
    nominal = min(f for m, f in modes if m > max(modes)[0] * 10 ** (-12 / 20))   # the lowest strong mode
    return sorted(f for _, f in modes), nominal


def analyse_modal(path, model, freqs, nominal):
    """each of the zone's modes measured in this recording (the same modes in every layer, so they morph)"""
    x, sr = load(path)
    sustain = model["kind"] == "roll"
    t0 = onset_of(x, sr)
    dur = min((len(x) - t0) / sr, 4.6 if sustain else 12.0)
    seg = x[t0:t0 + int(dur * sr)]
    envs, ratios, sub = [], [], []
    resid = seg.copy()
    for f in freqs:
        L = int(max(3.0 / f, 0.02) * sr) | 1
        e, sig = heterodyne(seg, sr, np.full(int(dur * 1000), f), L, signal=True)
        resid -= sig
        sub.append((f, L))
        envs.append(e)
        ratios.append(f / nominal)
    keep = list(range(len(envs)))
    pts, tails = [], []
    for i in keep:
        p, t = points(envs[i], sustain, tail_from=0.6)
        pts.append(p)
        tails.append(t)
    nb, nt, nraw = noise_bands(resid, sr, nominal, [nominal * ratios[i] for i in keep], dur, sustain, sub)
    total = np.sqrt(np.sum(np.array([envs[i] ** 2 for i in keep]), axis=0) / 2)
    flu = flutter(total, sustain)
    tot_db = db(total)
    ref = float(np.median(tot_db[800:min(len(tot_db), 4000)])) if sustain and len(tot_db) > 1500 else float(np.max(tot_db))
    return dict(f0=nominal, octave=0, B=0.0, partials=[dict(k=j + 1, ratio=ratios[keep[j]], db=pts[j], tail=tails[j])
                                                      for j in range(len(keep))],
                noise=nb.tolist(), noise_tail=nt.tolist(), noise_raw=nraw.tolist(), vib=(0.0, 0.0, 0.0, 0.0), flutter=flu, shimmer=(0.0, 0.0),
                ref=ref, dur=dur, file=path)


def midi_of(f):
    return 69 + 12 * math.log2(f / 440.0)


def body_curve(layers):
    """dB against BODY_F: each loud layer's held partials less its own mean, smoothed over 1/6 octave."""
    acc, cnt = np.zeros(NBODY), np.zeros(NBODY)
    lb = np.log2(BODY_F)
    for L in layers:
        fs = np.array([L["f0"] * p["ratio"] for p in L["partials"]])
        ds = np.array([p["db"][-1] for p in L["partials"]])
        ok = ds > max(ds) - 60
        if ok.sum() < 3:
            continue
        fs, ds = fs[ok], ds[ok] - np.mean(ds[ok])
        for f, d in zip(fs, ds):
            w = np.exp(-0.5 * ((lb - math.log2(f)) / (1 / 12)) ** 2)
            acc += w * d
            cnt += w
    with np.errstate(invalid="ignore"):
        b = np.where(cnt > 0.05, acc / np.maximum(cnt, 1e-9), np.nan)
    idx = np.arange(NBODY)
    if np.all(np.isnan(b)):
        return np.zeros(NBODY)
    good = ~np.isnan(b)
    b = np.interp(idx, idx[good], b[good])
    return b - b.max()


def q_db(v, ref):
    """dB re ref, to the stored byte: 0 silent, else 2 * (dB + 100), dB in -99.5 .. 27"""
    d = v - ref
    if d < -99.0 or not math.isfinite(d):
        return 0
    return int(max(1, min(254, round(2 * (d + 100)))))


def build(model, src):
    files = []
    for g in model["files"]:
        files += sorted(glob.glob(os.path.join(src, g)))
    files = [f for f in files if model["keep"](os.path.basename(f)) or model["keep"](f)]
    if not files:
        raise SystemExit(f"{model['id']}: no recordings found under {src} (fetch.sh)")
    layers = []
    modes = {}
    if model["kind"] in ("strike", "roll"):
        byzone = {}
        for f in files:
            byzone.setdefault(model["zone"](f), []).append(f)
        for z, fs in byzone.items():
            loud = max(fs, key=lambda f: float(np.sqrt(np.mean(load(f)[0] ** 2))))
            modes[z] = find_modes(loud, model)
    for f in files:
        base = os.path.basename(f)
        lname = model["layer"](f if "Sustains/" in f else base) or "one"
        if model["kind"] in ("sustain", "pluck"):
            hint = model["note"](base) if model["note"] else None
            if hint is None:
                print(f"  skip {base}: no note in its name")
                continue
            r = analyse_harmonic(f, model, hint)
            r["zone"] = None
            r["name_note"] = hint
        else:
            r = analyse_modal(f, model, *modes[model["zone"](f)])
            r["zone"] = model["zone"](f)
        r["layer"] = lname
        layers.append(r)
        print(f"  {base}: {r['f0']:.2f} Hz ({midi_of(r['f0']):.2f}){'' if not r['octave'] else ' name ' + format(r['octave'], '+d')}"
              f", {len(r['partials'])} partials, layer {lname}", flush=True)
    # zones: harmonic ones by measured note; modal ones by their zone name
    zones = {}
    for L in layers:
        key = round(midi_of(L["f0"])) if L["zone"] is None else L["zone"]
        zones.setdefault(key, []).append(L)
    zl = []
    for key, ls in zones.items():
        ls.sort(key=lambda L: L["ref"])
        root = float(np.mean([midi_of(L["f0"]) for L in ls]))
        zl.append(dict(root=root, layers=ls))
    zl.sort(key=lambda z: z["root"])
    # dynamics: each layer by its loudness against the zone's loudest (40 dB = all the way)
    for z in zl:
        top = z["layers"][-1]["ref"]
        for L in z["layers"]:
            L["dyn"] = max(0.15, min(1.0, 1.0 + (L["ref"] - top) / 40.0))
    loud = [z["layers"][-1] for z in zl]
    body = body_curve(loud) if model["kind"] in ("sustain", "pluck") else np.zeros(NBODY)
    sus = [L for L in layers if model["kind"] in ("sustain", "roll")]
    def med(key, i):
        v = [L[key][i] for L in sus if L[key][i] > 0]
        return float(np.median(v)) if v else 0.0
    vib = (med("vib", 0), med("vib", 1), med("vib", 2), float(np.median([L["vib"][3] for L in sus])) if sus else 0.0)
    flu = (med("flutter", 0), med("flutter", 1))
    shi = (med("shimmer", 0), med("shimmer", 1))
    return dict(id=model["id"], name=model["name"], kind=model["kind"], section=bool(model.get("section")),
                drone_down=int(model.get("drone_down", 0)),
                lists=model["lists"], zones=zl, body=body.tolist(), vib=vib, flutter=flu, shimmer=shi)


def layer_gain(L):
    """the linear gain that brings the layer's reference moment (held level, or its loudest point) to RMS 1"""
    pk = 0.0
    for t in range(NT):   # (its loudest moment, any kind: a held note's hold, a short note's peak)
        p = sum((10 ** (p["db"][t] / 20)) ** 2 / 2 for p in L["partials"])
        p += sum((10 ** (L["noise"][b][t] / 20)) ** 2 for b in range(NB))
        pk = max(pk, p)
    return 1.0 / math.sqrt(pk) if pk > 0 else 1.0


KIND = {"sustain": 0, "pluck": 1, "strike": 2, "roll": 3}


def write_header(models, path):
    out = []
    out.append("/* SPDX-License-Identifier: GPL-3.0-only */")
    out.append("/* GENERATED by desktop/sound-library/model/analyze.py from the recordings in manifest.py (their sources and")
    out.append(" * licences: desktop/sound-library/acquisition/PROVENANCE.md). Measurements only, no audio. Do not edit. */")
    out.append(f"#define MD_NT {NT}\n#define MD_NB {NB}\n#define MD_NBODY {NBODY}")
    out.append("static const uint16_t MD_T_MS[MD_NT] = {" + ", ".join(map(str, MD_T)) + "};")
    out.append("static const float MD_BAND_LO = 40.0f, MD_BAND_HI = 16000.0f, MD_BODY_LO = 30.0f, MD_BODY_HI = 16000.0f;")
    pr, ly, zn, md = [], [], [], []
    for m in models:
        z0 = len(zn)
        for z in m["zones"]:
            l0 = len(ly)
            for L in z["layers"]:
                L["sustain"] = m["kind"] in ("sustain", "roll")
                g = layer_gain(L)
                gd = 20 * math.log10(g)
                p0 = len(pr)
                for p in L["partials"]:
                    pr.append("{%.6ff, %.2ff, %du, {%s}}" % (p["ratio"], p["tail"], p["k"], ", ".join(str(q_db(v + gd, 0)) for v in p["db"])))
                noise = ", ".join("{" + ", ".join(str(q_db(v + gd, 0)) for v in L["noise"][b]) + "}" for b in range(NB))
                ntail = ", ".join("%.2ff" % v for v in L["noise_tail"])
                ly.append("{%.4ff, %.3ff, %du, %du, {%s}, {%s}}" % (L["f0"], L["dyn"], p0, len(L["partials"]), noise, ntail))
            zn.append("{%.3ff, %du, %du}" % (z["root"], l0, len(z["layers"])))
        body = ", ".join(str(int(round(max(-127, min(127, 2 * v))))) for v in m["body"])
        md.append('{"%s", %d, %d, %du, %du, %.3ff, %.2ff, %.3ff, %.2ff, %.3ff, %.2ff, %.3ff, %.2ff, {%s}}' % (
            m["name"], KIND[m["kind"]], int(m["section"]), z0, len(m["zones"]), m["vib"][0], m["vib"][1], m["vib"][2],
            m["vib"][3], m["flutter"][0], m["flutter"][1], m["shimmer"][0], m["shimmer"][1], body))
    out.append("/* a partial: its frequency's ratio to the note, its fall after the last point (dB/s), its harmonic number (a mode's")
    out.append(" * index for the struck kinds), its level at each MD_T (0: none, else 2 x (dB + 100)) */")
    out.append("typedef struct { float ratio, tail; uint8_t k; uint8_t db[MD_NT]; } md_partial_t;")
    out.append("typedef struct { float f0, dyn; uint32_t p0, np; uint8_t noise[MD_NB][MD_NT]; float ntail[MD_NB]; } md_layer_t;")
    out.append("typedef struct { float root; uint32_t l0, nl; } md_zone_t;   /* root: MIDI note (measured); layers soft to loud */")
    out.append("typedef struct { const char *name; int kind, section; uint32_t z0, nz; float vib_hz, vib_ct, vib_on, wander_ct,")
    out.append("                 flutter_hz, flutter_db, shimmer_db, shimmer_hz; int8_t body[MD_NBODY]; } md_model_t;")
    out.append("enum { MD_SUSTAIN, MD_PLUCK, MD_STRIKE, MD_ROLL };")
    out.append(f"#define MD_NMODEL {len(models)}")
    out.append("static const md_partial_t MD_PARTIAL[] = {\n" + ",\n".join(pr) + "\n};")
    out.append("static const md_layer_t MD_LAYER[] = {\n" + ",\n".join(ly) + "\n};")
    out.append("static const md_zone_t MD_ZONE[] = {\n" + ",\n".join(zn) + "\n};")
    out.append("static const md_model_t MD_MODEL[MD_NMODEL] = {\n" + ",\n".join(md) + "\n};")
    out.append("static const int8_t MD_DRONE_DOWN[MD_NMODEL] = {" + ", ".join(str(m.get("drone_down", 0)) for m in models) + "};")
    out.append("#define MD_MODEL_NAMES {" + ", ".join('"%s"' % m["name"] for m in models) + "}")
    ids = ", ".join("MD_" + m["id"].upper() for m in models)
    out.append("enum { " + ids + " };")
    for lst in ("drone", "seq", "lead"):
        names = [m for m in models if lst in m["lists"]]
        out.append(f"#define MD_N_{lst.upper()} {len(names)}")
        out.append(f"static const uint8_t MD_LIST_{lst.upper()}[] = {{" + ", ".join("MD_" + m["id"].upper() for m in names) + "};")
    Path(path).write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")
    write_presets(models, Path(path).with_name("model_presets.h"))


# each kind's ADSR (voice.c's values: TIME_MS_X10): the measured attack and decay are in the partials, so the
# envelope opens at once and holds; its release is the instrument's own let-go
ENVS = {"sustain": (0, 90, 127, 70), "pluck": (0, 90, 127, 88), "strike": (0, 90, 127, 110), "roll": (0, 90, 127, 95)}
RELEASE = {"cellos": 80, "cellos_trem": 80, "cello": 76, "cellos_pizz": 82, "cello_pizz": 84, "gong": 122,
           "trumpet_stac": 64, "cellos_spic": 70, "cello_stac": 70, "slapstick": 90, "bass_drum": 112}


def write_presets(models, path):
    """MODEL's presets: each voice poly (Drone, Sequences), and mono (Lead: legato) where the Lead lists it"""
    rows = []
    for i, m in enumerate(models):
        a, dcy, su, r = ENVS[m["kind"]]
        r = RELEASE.get(m["id"], r)
        for mono in (0, 1):
            if mono and "lead" not in m["lists"]:
                continue
            nm = "MD " + m["id"].upper().replace("_", " ") + (" L" if mono else "")
            rows.append('    {"%s", {%d, 0, 64, 0, 64, 64, 0, 0}, {%d, %d, %d, %d}, 0, %d, FX(0, 0, 0, 0), PAT(0)},' % (
                nm, i, a, dcy, su, r, mono))
    text = ["/* SPDX-License-Identifier: GPL-3.0-only */",
            "/* GENERATED by desktop/sound-library/model/analyze.py: MODEL's presets (eng_model.c). Do not edit. */",
            "/* name, {MODEL, BRIGHT, NOISE, -, SHIMMER, DYN, OCT, -}, {A D S R}, fenv, mono */",
            "static const preset_t MODEL_PRESETS[] = {"] + rows + ["};"]
    path.write_text("\n".join(text) + "\n", encoding="utf-8", newline="\n")


def report(models, path):
    lines = ["# Modelled voices: what was measured", "",
             "Generated by `analyze.py`. Pitch is measured from the audio; *name* shows where a file's note name was an",
             "octave off. Levels are dB against the loudest partial.", ""]
    for m in models:
        lines.append(f"## {m['name']} ({m['id']}, {m['kind']}{', section' if m['section'] else ''})")
        lines.append("")
        lines.append(f"Vibrato {m['vib'][0]:.2f} Hz, {m['vib'][1]:.1f} cents, from {m['vib'][2]:.2f} s; pitch wander "
                     f"{m['vib'][3]:.1f} cents; flutter {m['flutter'][0]:.1f} Hz {m['flutter'][1]:.2f} dB; shimmer "
                     f"{m['shimmer'][0]:.2f} dB at {m['shimmer'][1]:.1f} Hz. Lists: {', '.join(m['lists'])}.")
        lines.append("")
        lines.append("| zone | f0 (Hz) | layers (dyn) | partials | B |")
        lines.append("| --- | --- | --- | --- | --- |")
        for z in m["zones"]:
            ls = z["layers"]
            lines.append(f"| {z['root']:.2f} | {ls[-1]['f0']:.2f} | " + ", ".join(f"{L['layer']} ({L['dyn']:.2f})" for L in ls)
                         + f" | {max(len(L['partials']) for L in ls)} | {ls[-1]['B']:.6f} |")
        lines.append("")
    Path(path).write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / "build/sources")
    only = set(sys.argv[2:])   # (some ids: those measured again, the rest from the cache; "--cached": none again)
    cached = "--cached" in only
    cache = ROOT / "build/model-cache"
    cache.mkdir(parents=True, exist_ok=True)
    models = []
    for m in MODELS:
        cf = cache / (m["id"] + ".json")
        if (only or cached) and m["id"] not in only and cf.exists():
            r = json.loads(cf.read_text())
            if r.get("kind") == m["kind"]:   # (the measurements stand; what the manifest says of the voice is current)
                r.update(name=m["name"], lists=m["lists"], section=bool(m.get("section")),
                         drone_down=int(m.get("drone_down", 0)))
                models.append(r)
                continue
        print(m["id"], flush=True)
        r = build(m, src)
        cf.write_text(json.dumps(r))
        models.append(r)
    write_header(models, ROOT / "firmware/src/pt/model_data.h")
    report(models, ROOT / "desktop/sound-library/model/report.md")
    print("wrote firmware/src/pt/model_data.h")


if __name__ == "__main__":
    main()
