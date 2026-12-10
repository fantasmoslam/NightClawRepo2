#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""phrasec.py pack: the scenes' own families as the desktop engine loads them (en_pb_bank).

- every packed family reads back as written: its part, job, moods, tempos, answers, flags, scene and every form's
  notes; the records in scene order, each 40 bytes; the header's counts the file's;
- a family without a scene (the hand-written bank's) is not packed; a scene out of range is refused by the checker;
- the same families pack to the same bytes.
"""
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import phrasec as P   # noqa: E402

FAMS = """
family lead.opening.s05-0000-00
  part     lead
  job      opening
  scene    5
  mood     still searching
  tempo    mid
  answers  statement
  idea        0/4 1/4 2/8 4/16
  answer      0/4 1/4 2/8 0/16
  restrained  0/8 2/8 4/16
  intense     0/4 1/4 2/4 4/4 5/4 4/12

family bass.arrival.s02-0000-00
  part     bass
  job      arrival
  scene    2
  mood     dark
  tempo    slow
  scales   7
  idea        0/8 -3/8 0/16
  answer      0/8 -3/4 -1/4 0/16
  restrained  0/16 0/16
  intense     0/4 0/4 -3/4 -1/4 0/16

family drums.statement.s02-0001-00
  part     drums
  job      statement
  scene    2
  mood     dark
  tempo    any
  idea        B/4 h/4 B/4 h/4
  answer      B/4 h/4 B/2 B/2 h/4
  restrained  B/8 h/8
  intense     B/2 B/2 h/4 B/2 g/2 h/4

family lead.statement.plain-01
  part     lead
  job      statement
  mood     dark
  tempo    any
  idea        4/4 2/4 1/4 2/8 4/8
  answer      4/4 2/4 1/4 0/16
  restrained  4/8 2/8
  intense     4/4 2/4 1/4 2/4 4/4 7/8
"""

fails = 0


def ok(c, msg):
    global fails
    print(("ok   " if c else "FAIL ") + msg)
    fails += not c


def main():
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, "f.txt")
        open(src, "w").write(FAMS)
        out = os.path.join(d, "f.bin")
        r = subprocess.run([sys.executable, os.path.join(os.path.dirname(HERE), "phrasec.py"), "pack", src, "--out", out],
                           capture_output=True, text=True)
        ok(r.returncode == 0, f"pack: {r.stdout.strip()} {r.stderr.strip()}")
        b = open(out, "rb").read()
        magic, ver, nf, nn = b[:4], *struct.unpack("<III", b[4:16])
        ok(magic == b"NCPB" and ver == 1, "the header: NCPB, version 1")
        ok(nf == 3, f"the scenes' families only: {nf} packed (the hand-written one left out)")
        ok(len(b) == 16 + 40 * nf + 3 * nn, f"the size: 16 + 40 x {nf} + 3 x {nn} = {len(b)}")
        fams, errs = P.parse([src])
        P.check(fams)
        want = sorted([f for f in fams if f.get("scene") is not None],
                      key=lambda f: (int(f["scene"]), P.PARTS.index(f["part"]), P.JOBS.index(f["job"])))
        notes = [struct.unpack("<bBB", b[16 + 40 * nf + 3 * i:16 + 40 * nf + 3 * i + 3]) for i in range(nn)]
        good = True
        scenes = []
        for i, f in enumerate(want):
            rec = struct.unpack("<8B6I6B2x", b[16 + 40 * i:16 + 40 * (i + 1)])
            part, job, moods, tempos, ans, flags, scene, _ = rec[:8]
            first, n = rec[8:14], rec[14:20]
            scenes.append(scene)
            good &= (part, job, scene) == (P.PARTS.index(f["part"]), P.JOBS.index(f["job"]), int(f["scene"]))
            good &= moods == P.mask(f["moods"], P.MOODS) and ans == P.mask(f["answers"], P.JOBS)
            good &= tempos == (7 if f["tempos"] == ["any"] else P.mask(f["tempos"], P.TEMPOS))
            good &= flags == (1 if f["scales"] == "7" else 0)
            for k, form in enumerate(P.FORMS):
                t = f["ts"].get(form, [])
                good &= n[k] == len(t) and (not t or notes[first[k]:first[k] + n[k]] == [tuple(x) for x in t])
        ok(good, "every family reads back as written, its every form's notes")
        ok(scenes == sorted(scenes), f"in scene order ({scenes})")
        out2 = os.path.join(d, "g.bin")
        subprocess.run([sys.executable, os.path.join(os.path.dirname(HERE), "phrasec.py"), "pack", src, "--out", out2],
                       capture_output=True)
        ok(open(out2, "rb").read() == b, "the same families pack to the same bytes")
        bad = os.path.join(d, "bad.txt")
        open(bad, "w").write(FAMS.replace("scene    5", "scene    42"))
        r = subprocess.run([sys.executable, os.path.join(os.path.dirname(HERE), "phrasec.py"), "pack", bad, "--out", out2],
                           capture_output=True, text=True)
        ok(r.returncode == 1 and "scene must be" in r.stderr, "a scene past the last refused")
    print("all passed" if not fails else f"{fails} failed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
