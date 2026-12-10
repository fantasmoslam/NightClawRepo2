#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""How close the modelled voices come to the recordings they were measured from.

For each instrument, a few of its recorded notes (lowest, middle, highest; loudest layer and softest) are played
through the engine (test_models --render, the Lead's or the Sequence's list, no Tone) and measured again the same
way as the recording; the report gives, per note, the mean difference of the partials' levels over the time line
(those within 40 dB of the loudest, from 10 ms on, where within 60 dB of it) and of the noise bands (where within 60 dB), in dB.
  python3 -I desktop/sound-library/model/verify.py BUILD/test_models [ids...]
Appends its table to desktop/sound-library/model/report.md (all of them; some ids: printed only)."""
import json
import math
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import soundfile as sf

sys.path.insert(0, str(Path(__file__).resolve().parent))
import analyze  # noqa: E402
from manifest import MODELS  # noqa: E402

ROOT = Path(__file__).resolve().parents[3]
BASE = {0: 30, 1: 26, 2: 22}
# the lists as pt.c has them (index within the modelled ones)
LISTS = {
    0: ["cellos", "cellos_trem", "cello", "harmonica", "special20", "super64", "timpani_roll", "gong"],
    2: ["trumpet", "trumpet_vib", "trumpet_straight", "trumpet_harmon", "trumpet_stac", "harmonica", "special20",
        "special20_vib", "super64", "super64_vib", "cellos", "cellos_trem", "cello", "cello_stac", "cello_pizz", "guitar",
        "bass6", "bass6_flat", "whistle"],
    1: ["cellos_pizz", "cellos_spic", "cello_stac", "cello_pizz", "guitar", "bass6", "bass6_flat", "bass6_mute",
        "bass6_finger", "trumpet_stac", "timpani", "bass_drum", "frame_drum", "tom", "slit_drum", "anvil", "gong",
        "slapstick"],
}


def where(mid):
    for l in (1, 0, 2):   # (poly first: the Lead's are mono, the same sound)
        if mid in LISTS[l]:
            return l, BASE[l] + LISTS[l].index(mid)
    raise KeyError(mid)


def compare(a, b, kind):
    pa = {p["k"]: np.array(p["db"]) for p in a["partials"]}
    pb = {p["k"]: np.array(p["db"]) for p in b["partials"]}
    top = max(float(np.max(v)) for v in pa.values())
    ti = [i for i, t in enumerate(analyze.MD_T) if t >= 10]
    errs = []
    for k, v in pa.items():
        if float(np.max(v)) < top - 40 or k not in pb:
            continue
        w = pb[k]
        errs += [abs(v[i] - w[i]) for i in ti if v[i] > top - 60]
    na, nb = np.array(a["noise_raw"]), np.array(b["noise_raw"])   # (as measured, both: the same spill in each)
    # (the noise where the recording's is within 60 dB of the loudest partial, as the partials: below that is its floor)
    sel = na[:, ti] > top - 60 if na.size else None
    nerr = float(np.mean(np.abs(na[:, ti] - nb[:, ti])[sel])) if na.size and sel.any() else 0.0
    return (float(np.mean(errs)) if errs else float("nan")), nerr


def main():
    exe, only = sys.argv[1], set(sys.argv[2:])
    cache = ROOT / "build/model-cache"
    rows = ["", "## How close the models come (verify.py)", "",
            "Each recorded note played through the engine and measured again: the mean difference of its partials over",
            "the time line, and of its noise bands (dB). The partials' levels are what the ear hears as the tone and its",
            "shape in time; the noise is breath, bow, hammer and rattle.", "",
            "| voice | note | layer | partials (dB) | noise (dB) |", "| --- | --- | --- | --- | --- |"]
    for m in MODELS:
        if only and m["id"] not in only:
            continue
        data = json.loads((cache / (m["id"] + ".json")).read_text())
        l, k = where(m["id"])
        zs = data["zones"]
        picks = sorted({0, len(zs) // 2, len(zs) - 1})
        for zi in picks:
            z = zs[zi]
            for L in sorted({0, len(z["layers"]) - 1}):
                lay = z["layers"][L]
                note = int(round(z["root"]))
                vel = max(1, min(127, int(round(lay["dyn"] * 127))))
                secs = min(lay["dur"], 6.0)
                out = subprocess.run([exe, "--render", str(l), str(k), str(note + (12 if l == 0 and m.get("drone_down") else 0)),
                                      str(vel), str(secs), str(secs * 0.9)], capture_output=True, check=True).stdout
                x = np.frombuffer(out, dtype=np.float32).astype(np.float64)
                with tempfile.NamedTemporaryFile(suffix=".wav") as f:
                    sf.write(f.name, x / max(1e-9, np.max(np.abs(x))) * 0.5, 44100)
                    if m["kind"] in ("sustain", "pluck"):
                        b = analyze.analyse_harmonic(f.name, m, note)
                    else:
                        freqs = [lay["f0"] * p["ratio"] for p in lay["partials"]]
                        b = analyze.analyse_modal(f.name, m, freqs, lay["f0"])
                # both against their own loudest partial
                def norm(r):
                    top = max(max(p["db"]) for p in r["partials"])
                    for p in r["partials"]:
                        p["db"] = [v - top for v in p["db"]]
                    r["noise_raw"] = [[v - top for v in band] for band in r["noise_raw"]]
                    return r
                a = norm(json.loads(json.dumps(lay)))
                b = norm(b)
                pe, ne = compare(a, b, m["kind"])
                rows.append(f"| {m['name']} | {note} | {lay['layer']} | {pe:.1f} | {ne:.1f} |")
                print(rows[-1], flush=True)
    if not only:
        with open(ROOT / "desktop/sound-library/model/report.md", "a", encoding="utf-8") as f:
            f.write("\n".join(rows) + "\n")


if __name__ == "__main__":
    main()
