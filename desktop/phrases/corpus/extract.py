#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Melodic material from MIDI files, in the phrase bank's own terms (desktop/phrases/FORMAT.md).

    extract.py <out.tsv> <list of MIDI paths | directory> [--source NAME] [--jobs N] [--loose]

The sources (PDMX, Lakh, the folk collections) stay outside the repository; this writes what the style models
learn from: every line of every usable file cut into phrases, each phrase written as the bank writes a form
(degrees over the chord root under it, lengths in sixteenths, marks), one per line:

    source  file  part  meter  bpm  minor  chord  tokens...

- part: lead (a single line above the bass, or a tune's only line), bass (the lowest line), accomp (an inner or broken-chord figure),
  drums (General MIDI percussion read as the Skin drums' hits: B the low boom (kicks), h the high stroke (snares,
  high hand drums), g a ghost or mid stroke (side stick, claves), t the talking stroke (toms, low hand drums); the
  hi-hats, cymbals, shakers and bells left out).
- A phrase ends at a rest of an eighth or more, at the part's size (FORMAT.md, rule 1), or, in a line without
  rests, after a long note that closes a run of shorter ones (a quarter or more, twice the note before it).
- Only duple metres (2/4, 4/4, 2/2) and files on a sixteenth grid; a key from the notes (Krumhansl-Schmuckler,
  major or minor); a note outside the key's scale is read as its neighbour step when it is a minor key's raised
  sixth or seventh (harmonic and melodic minor), and a phrase with any other chromatic note is let go.
- The chord under each half bar: the triad on a scale step that best covers the sounding notes, the lowest note
  counting double. A phrase's degrees are over the chord at its start, in the octave that centres it.
"""
import os
import sys
import multiprocessing as mp

import mido

MAJ = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88]
MIN = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17]
SCALE = {0: [0, 2, 4, 5, 7, 9, 11], 1: [0, 2, 3, 5, 7, 8, 10]}
DRUM = {35: "B", 36: "B", 41: "t", 43: "t", 45: "t", 47: "t", 48: "t", 50: "t", 38: "h", 40: "h", 39: "h", 37: "g",
        60: "h", 61: "t", 62: "h", 63: "h", 64: "t", 65: "t", 66: "t", 75: "g", 76: "h", 77: "g", 78: "t", 79: "t"}
# (the kit's kicks, snares, toms and hand percussion; its hi-hats, cymbals, shakers and bells left out: the Skin
#  drums are hand drums, and a ride or a hat's steady sixteenths would read as a drum roll)
MAX_ENTRIES = {"lead": 16, "bass": 32, "accomp": 32, "drums": 32}
MAX_LEN = {"lead": 64, "bass": 64, "accomp": 64, "drums": 32}


def corr(a, b):
    ma, mb = sum(a) / 12, sum(b) / 12
    num = sum((x - ma) * (y - mb) for x, y in zip(a, b))
    da = sum((x - ma) ** 2 for x in a) ** 0.5
    db = sum((y - mb) ** 2 for y in b) ** 0.5
    return num / (da * db) if da and db else 0


def key_of(hist):
    best = (-2, 0, 0)
    for t in range(12):
        rot = [hist[(t + i) % 12] for i in range(12)]
        for minor, prof in ((0, MAJ), (1, MIN)):
            c = corr(rot, prof)
            if c > best[0]:
                best = (c, t, minor)
    return best


def read(path):
    """notes (start16, end16, pitch, vel, line) with line = (track, channel); the metre; the first tempo"""
    m = mido.MidiFile(path, clip=True)
    tpb = m.ticks_per_beat
    notes, meters, bpm = [], set(), None
    offgrid = total = 0
    for ti, tr in enumerate(m.tracks):
        t, on = 0, {}
        for msg in tr:
            t += msg.time
            if msg.type == "time_signature":
                meters.add((msg.numerator, msg.denominator))
            elif msg.type == "set_tempo" and bpm is None:
                bpm = round(mido.tempo2bpm(msg.tempo))
            elif msg.type == "note_on" and msg.velocity > 0:
                on[(msg.channel, msg.note)] = (t, msg.velocity)
            elif msg.type in ("note_off", "note_on"):
                k = (msg.channel, msg.note)
                if k in on:
                    s, v = on.pop(k)
                    q = s * 4 / tpb
                    total += 1
                    if abs(q - round(q)) > 0.12:
                        offgrid += 1
                    a = round(q)
                    b = max(a + 1, round(t * 4 / tpb))
                    notes.append((a, b, msg.note, v, (ti, msg.channel)))
    return notes, meters, bpm or 120, (offgrid / total if total else 1)


def lines_of(notes):
    by = {}
    for n in notes:
        by.setdefault(n[4], []).append(n)
    return by


def mono(ns):
    """the line's top voice (one note per onset, each cut at the next onset) and how polyphonic it was"""
    ns = sorted(ns, key=lambda n: (n[0], -n[2]))
    out, poly = [], 0
    for n in ns:
        if out and out[-1][0] == n[0]:
            poly += 1
            continue
        out.append(list(n))
    for i in range(len(out) - 1):
        out[i][1] = min(out[i][1], out[i + 1][0])
    return [tuple(x) for x in out], poly / max(1, len(ns))


def bottom(ns):
    ns = sorted(ns, key=lambda n: (n[0], n[2]))
    out = []
    for n in ns:
        if out and out[-1][0] == n[0]:
            continue
        out.append(list(n))
    for i in range(len(out) - 1):
        out[i][1] = min(out[i][1], out[i + 1][0])
    return [tuple(x) for x in out]


def chords(pitched, tonic, minor, length):
    """the chord root's scale step (0..6) under each half bar (8 sixteenths)"""
    sc = SCALE[minor]
    nwin = length // 8 + 1
    w = [[0.0] * 12 for _ in range(nwin)]
    low = [None] * nwin
    for s, e, p, v, _ in pitched:
        for k in range(s // 8, min(nwin, (e - 1) // 8 + 1)):
            ov = min(e, (k + 1) * 8) - max(s, k * 8)
            if ov > 0:
                w[k][(p - tonic) % 12] += ov
                if low[k] is None or p < low[k][0]:
                    low[k] = (p, (p - tonic) % 12)
    out = []
    for k in range(nwin):
        if low[k]:
            w[k][low[k][1]] += 8
        best, bs = 0, -1
        for r in range(7):
            tri = [sc[r], sc[(r + 2) % 7], sc[(r + 4) % 7]]
            s_ = w[k][tri[0]] * 1.2 + w[k][tri[1]] + w[k][tri[2]] * 0.8
            if s_ > bs:
                best, bs = r, s_
        out.append(best if bs > 0 else (out[-1] if out else 0))
    return out


def step_of(p, tonic, minor):
    """the absolute scale step (octave * 7 + step) of pitch p, None if outside the scale"""
    pc, octv = (p - tonic) % 12, (p - tonic) // 12
    sc = SCALE[minor]
    if pc in sc:
        return octv * 7 + sc.index(pc)
    if minor and pc in (9, 11):            # (the raised sixth and seventh)
        return octv * 7 + (5 if pc == 9 else 6)
    return None


def phrases(line, part, tonic, minor, chs, bar=16):
    """cut a line into phrases at rests of an eighth or more and at four bars; each as tokens"""
    out, cur = [], []

    def flush():
        if len(cur) >= 3:
            out.append(list(cur))
        cur.clear()

    for i, n in enumerate(line):
        if cur:
            gap = n[0] - cur[-1][1]
            span = n[1] - cur[0][0]
            # a phrase ends at a rest, at its size, or (a line without rests) after a long note closing a run of
            # shorter ones: a quarter or more, at least twice the note before it, a bar or more into the phrase
            ioi = n[0] - cur[-1][0]
            prev_ioi = cur[-1][0] - cur[-2][0] if len(cur) > 1 else ioi
            long_end = part != "drums" and ioi >= 4 and ioi >= 2 * prev_ioi and n[0] - cur[0][0] >= 16
            if gap >= 2 or span > MAX_LEN[part] or len(cur) >= MAX_ENTRIES[part] or long_end:
                flush()
        cur.append(n)
    flush()
    res = []
    for ph in out:
        s0 = ph[0][0]
        if part != "drums" and s0 % 4:           # (phrases start on a beat: the engine places them there)
            continue
        if part == "drums":
            if s0 % 16:
                continue
            toks, t = [], s0
            for k, n in enumerate(ph):
                end = ph[k + 1][0] if k + 1 < len(ph) else n[1]
                ln = max(1, end - n[0])
                if ln > 32:
                    ln = 32
                toks.append(f"{n[2]}/{ln}{'>' if n[3] >= 100 else ''}")
            res.append((s0, toks))
            continue
        steps = [step_of(n[2], tonic, minor) for n in ph]
        if any(s is None for s in steps):
            continue
        root = chs[min(len(chs) - 1, s0 // 8)]
        mid = (max(steps) + min(steps)) // 2
        base = root + 7 * round((mid - root - 2) / 7)
        degs = [s - base for s in steps]
        if max(degs) > 14 or min(degs) < -14:
            continue
        vels = sorted(n[3] for n in ph)
        vmed = vels[len(vels) // 2]
        toks = []
        for k, n in enumerate(ph):
            nxt = ph[k + 1][0] if k + 1 < len(ph) else None
            ioi = (nxt - n[0]) if nxt is not None else (n[1] - n[0])
            if ioi > 32:
                ioi = 32
            if part in ("bass", "accomp"):
                ioi = max(2, ioi + (ioi % 2))
            mk = ""
            if nxt is not None and n[1] - n[0] <= ioi // 2 and ioi >= 2:
                mk += "."
            if n[3] >= vmed + 18:
                mk += ">"
            toks.append(f"{degs[k]}/{ioi}{mk}")
        res.append((s0, toks))
    return res


def one(args):
    path, source, loose = args
    try:
        notes, meters, bpm, off = read(path)
    except Exception:
        return []
    if (off > 0.05 and not loose) or not notes or (meters and not meters <= {(4, 4), (2, 4), (2, 2)}):
        return []
    meter = "/".join(map(str, sorted(meters)[0])) if meters else "4/4"
    return analyse(notes, meter, bpm, source, os.path.basename(path))


def analyse(notes, meter, bpm, source, rel):
    """a file's notes (start16, end16, pitch, vel, (track, channel); channel 9 the drums) as corpus lines"""
    pitched = [n for n in notes if n[4][1] != 9]
    drums = [n for n in notes if n[4][1] == 9]
    out = []
    if pitched:
        hist = [0.0] * 12
        for s, e, p, v, _ in pitched:
            hist[p % 12] += e - s
        conf, tonic, minor = key_of(hist)
        if conf < 0.6:
            pitched = []
        else:
            length = max(n[1] for n in pitched)
            chs = chords(pitched, tonic, minor, length)
            lines = lines_of(pitched)
            means = {k: sum(n[2] for n in v) / len(v) for k, v in lines.items() if len(v) >= 16}
            if means:
                lowest = min(means, key=means.get)
                for k, mean in means.items():
                    line, poly = mono(lines[k])
                    if len(means) == 1 and poly < 0.15:       # (a tune alone: its melody, whatever its register)
                        part = "lead"
                    elif k == lowest and mean < 55:
                        part, line = "bass", bottom(lines[k])
                    elif poly < 0.15 and mean >= 60:
                        part = "lead"
                    elif mean >= 48:
                        part = "accomp"
                    else:
                        continue
                    for s0, toks in phrases(line, part, tonic, minor, chs):
                        out.append(f"{source}\t{rel}\t{part}\t{meter}\t{bpm}\t{minor}\t{chs[min(len(chs) - 1, s0 // 8)]}\t{' '.join(toks)}")
    if drums:
        hits = []
        for s, e, p, v, ln in sorted(drums):
            if p in DRUM:
                if hits and hits[-1][0] == s:
                    if "Bhtg".find(DRUM[p]) < "Bhtg".find(hits[-1][2]):
                        hits[-1] = (s, e, DRUM[p], max(v, hits[-1][3]), ln)
                    continue
                hits.append((s, e, DRUM[p], v, ln))
        for i in range(len(hits) - 1):
            hits[i] = (hits[i][0], hits[i + 1][0]) + hits[i][2:]
        for s0, toks in phrases(hits, "drums", 0, 0, [0]):
            out.append(f"{source}\t{rel}\tdrums\t{meter}\t{bpm}\t0\t0\t{' '.join(toks)}")
    return out


def main(argv):
    if len(argv) < 2:
        sys.stderr.write(__doc__)
        return 2
    out, src = argv[0], argv[1]
    source = "src"
    jobs = os.cpu_count() or 1
    rest = argv[2:]
    if "--source" in rest:
        source = rest[rest.index("--source") + 1]
    loose = "--loose" in rest              # (performed takes, e.g. the Groove MIDI Dataset: every onset to its nearest
    if "--jobs" in rest:                   #  sixteenth)
        jobs = int(rest[rest.index("--jobs") + 1])
    if os.path.isdir(src):
        paths = [os.path.join(d, f) for d, _, fs in os.walk(src) for f in fs if f.lower().endswith((".mid", ".midi"))]
    else:
        paths = [ln.strip() for ln in open(src) if ln.strip()]
    paths.sort()
    n = files = 0
    with open(out, "w") as f, mp.Pool(jobs) as pool:
        for k, res in enumerate(pool.imap_unordered(one, [(p, source, loose) for p in paths], chunksize=16)):
            if res:
                files += 1
            for line in res:
                f.write(line + "\n")
                n += 1
            if k % 5000 == 0:
                sys.stderr.write(f"{k}/{len(paths)} files, {files} usable, {n} phrases\n")
    print(f"{len(paths)} files, {files} usable, {n} phrases -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
