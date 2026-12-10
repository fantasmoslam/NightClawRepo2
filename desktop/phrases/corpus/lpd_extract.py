#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The Lakh MIDI Dataset's songs, from its pianoroll edition (the Lakh Pianoroll Dataset, LPD-17: every song's
parts merged into seventeen instrument families, 24 steps a beat), read as extract.py reads a MIDI file.

    lpd_extract.py <out.tsv> <directory of .npz> [--jobs N]

Notes are the pianoroll's runs (a pitch held over consecutive steps; a repeated note with no gap between reads as
one long note, the edition's limit). Only songs whose bars (the downbeats) are two or four beats and whose notes
start on a sixteenth (within a step). The Drums track is read as the General MIDI drums. The edition keeps no
velocities, so no accents.
"""
import os
import sys
import multiprocessing as mp

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import extract as X   # noqa: E402

STEP = 6     # (24 steps a beat: a sixteenth is 6)


def notes_of(roll, track, drum):
    """a pianoroll (T x 128) as notes (start16, end16, pitch, velocity, (track, channel)); None off the grid"""
    out = []
    on = roll > 0
    if not on.any():
        return out, 0, 0
    pad = np.zeros((1, 128), dtype=bool)
    d = np.diff(np.vstack([pad, on, pad]).astype(np.int8), axis=0)
    starts = np.argwhere(d == 1)
    ends = np.argwhere(d == -1)
    starts = starts[np.lexsort((starts[:, 0], starts[:, 1]))]
    ends = ends[np.lexsort((ends[:, 0], ends[:, 1]))]
    off = 0
    for (s, p), (e, _) in zip(starts, ends):
        r = s % STEP
        if r not in (0, 1, STEP - 1):
            off += 1
        a = int(round(s / STEP))
        b = max(a + 1, int(round(e / STEP)))
        out.append((a, b, int(p), 80 if roll.dtype == bool else int(roll[s, p]), (track, 9 if drum else track % 9 + (track >= 9))))
    return out, off, len(starts)


def one(path):
    import json
    import scipy.sparse as sp
    try:
        with np.load(path, allow_pickle=True) as z:
            info = json.loads(z["info.json"])
            if int(info.get("beat_resolution", 24)) != 24:
                return []
            down = z["downbeat"]
            tempo = z["tempo"]
            tracks = []
            for k, v in info.items():
                if not k.isdigit():
                    continue
                shape = tuple(int(x) for x in z[f"pianoroll_{k}_csc_shape"])
                if not shape[0]:
                    continue
                m = sp.csc_matrix((z[f"pianoroll_{k}_csc_data"], z[f"pianoroll_{k}_csc_indices"],
                                   z[f"pianoroll_{k}_csc_indptr"]), shape=shape).toarray()
                tracks.append((int(k), bool(v.get("is_drum")), m))
    except Exception:
        return []
    db = np.flatnonzero(down)
    if len(db) > 1 and not set((np.diff(db) // 24).tolist()) <= {2, 4}:
        return []                                # (a song's downbeats, where it has more than its first: two or
                                                 #  four beats a bar; with only the first, taken as four)
    bpm = int(round(float(np.median(tempo)))) if len(tempo) else 120
    notes, off, total = [], 0, 0
    for i, drum, m in tracks:
        ns, o, t = notes_of(m, i, drum)
        notes += ns
        off += o
        total += t
    if not total or off / total > 0.05:
        return []
    return X.analyse(notes, "4/4", bpm, "lakh", os.path.basename(path))


def main(argv):
    if len(argv) < 2:
        sys.stderr.write(__doc__)
        return 2
    out, src = argv[0], argv[1]
    jobs = int(argv[argv.index("--jobs") + 1]) if "--jobs" in argv else (os.cpu_count() or 1)
    paths = sorted(os.path.join(d, f) for d, _, fs in os.walk(src) for f in fs if f.endswith(".npz"))
    n = files = 0
    with open(out, "w") as f, mp.Pool(jobs) as pool:
        for k, res in enumerate(pool.imap_unordered(one, paths, chunksize=8)):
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
