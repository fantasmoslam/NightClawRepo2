#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The instrument profiles: what the phrase bank needs to know about each voice on the Lead, Sequence and Sequence 2
lists, so a family is fitted to the voice it lands on.

    profile.py <profile.c's output> --md desktop/phrases/profiles.md --h firmware/src/dsp/phrase_profiles.h

Measured (profile.c, through the whole instrument at the engine's own settings): how fast a note speaks (onset), whether
it holds, fades or dies when held, how long it takes to fall 20 dB, and which octaves around the part's register sound
within 12 dB of the middle one. From the modelled instruments' data (model_data.h): the range their recordings cover.
Set by hand, for the blown and bowed models (and the Lead's plugin slots, whose sound is the plugin's), from how the instruments are played and how long the players held
the recorded notes (the median held note of each articulation's recordings): the longest note and the breath or bow
gap. Everything else plays any length, needs no gap, and can take every mark it can sound.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")

# (set by hand) longest note in ms (the recordings' median held note), the breath or bow gap in ms, and a word on why
IDIOM = {
    "Trumpet": (9000, 250, "breath; recordings held 10.9 s"),
    "Tpt Mute": (9000, 250, "breath; straight mute recordings held 9.1 s"),
    "Harmon": (9000, 250, "breath; as the open trumpet"),
    "Tpt Vib": (5500, 250, "breath; vibrato recordings held 5.5 s"),
    "Harmonica": (4500, 150, "breath; VCSL harmonicas held 4.7 s"),
    "Special20": (4500, 150, "breath; recordings held 4.7 s"),
    "Spec Vib": (4500, 150, "breath; as Special20"),
    "Super 64": (4500, 150, "breath; as Special20"),
    "Super Vib": (4500, 150, "breath; as Special20"),
    "Whistler": (6000, 300, "breath; synthesised, a whistler's comfortable held note"),
    "Cellos": (9000, 60, "bow change; section recordings held 9.6 s"),
    "Tremolo": (9000, 60, "bow change; as the section"),
    "SoloCello": (9000, 60, "bow change; as the section"),
}
PLUCKED = {"Tpt Stac", "Cello Stc", "Cello Plk", "Pizz", "Spiccato", "Nylon Gtr", "Bass VI", "VI Flat", "VI Mute",
           "VI Finger"}
CLASSES = ["holds", "fades", "short"]
# each list's first modelled voice: its own voices, then the Paleotone sounds before the models (test_models.c's BASE)
FIRST_MODEL = {"lead": 10 + 22, "seq": 17 + 26, "seq2": 18 + 38}
MARK_SHORT, MARK_ACCENT, MARK_SLUR, MARK_SCOOP, MARK_BREATH = 1, 2, 4, 8, 16


def models():
    """the modelled instruments: name -> (kind, lowest and highest recorded note)"""
    src = open(os.path.join(ROOT, "firmware", "src", "pt", "model_data.h")).read()
    zs = src[src.index("MD_ZONE[] = {"):]
    zones = [float(m[1]) for m in re.finditer(r"\{(-?[\d.]+)f, \d+u, \d+u\}", zs[:zs.index("};")])]
    ms = src[src.index("MD_MODEL[MD_NMODEL] = {"):]
    out = {}
    for m in re.finditer(r'\{"([^"]+)", (\d), (\d), (\d+)u, (\d+)u,', ms):
        z0, nz = int(m[4]), int(m[5])
        r = zones[z0:z0 + nz]
        out[m[1]] = (int(m[2]), int(round(min(r))), int(round(max(r))))
    return out


def rng(r):
    return f"{r['lo']}-{r['hi']}" if r["lo"] else ""


def main(argv):
    path, md, h = argv[0], argv[argv.index("--md") + 1], argv[argv.index("--h") + 1]
    mods = models()
    rows = {"lead": [], "seq": [], "seq2": []}
    last = {}
    for line in open(path):
        v = line.split()
        last[v[0]] = max(last.get(v[0], -1), int(v[1]))
    for line in open(path):
        v = line.split()
        part, idx, name = v[0], int(v[1]), v[2].replace("_", " ")
        onset, hold, decay, rel = int(v[3]), float(v[4]), int(v[5]), int(v[6])
        lv = [float(x) for x in v[7:12]]
        ok = [o - 2 for o in range(5) if lv[o] > -98 and abs(lv[o]) <= 12.0]
        olo = min([o for o in ok if all((k - 2) in ok for k in range(o + 2, 3))] or [0])
        ohi = max([o for o in ok if all((k - 2) in ok for k in range(2, o + 3))] or [0])
        cls = 0 if hold >= -10.0 else 1 if hold >= -40.0 else 2
        model = mods.get(name)
        is_model = model is not None and idx >= FIRST_MODEL[part]
        longest, gap, why = IDIOM.get(name, (0, 0, "")) if is_model else (0, 0, "")
        lo, hi = (model[1] - 3, model[2] + 3) if is_model else (0, 0)
        marks = MARK_SHORT | MARK_ACCENT
        if part == "lead":
            marks |= MARK_SCOOP
            if cls != 2 and name not in PLUCKED:
                marks |= MARK_SLUR
        if gap:
            marks |= MARK_BREATH
        if name == "Surge" and idx == last[part]:
            # the track's Surge (pc_plugins.c): its sound is whatever patch is loaded, so nothing measured here holds for
            # it (an empty slot is silent); set as a sound that holds, in its register; on the Lead it slurs (the patch's
            # own legato or glide decides what a slur does)
            onset, hold, decay, cls, olo, ohi = 0, 0.0, 0, 0, 0, 0
            marks = MARK_SHORT | MARK_ACCENT | (MARK_SCOOP | MARK_SLUR if part == "lead" else 0)
            why = "the track's Surge: its patch's own sound, set by hand"
        rows[part].append(dict(idx=idx, name=name, onset=max(onset, 0), hold=hold, decay=decay, rel=rel, cls=cls,
                               olo=olo, ohi=ohi, lo=lo, hi=hi, longest=longest, gap=gap, why=why, marks=marks,
                               model=is_model, odd=onset < 0))
    with open(md, "w") as f:
        w = f.write
        w("# Instrument profiles\n\nGenerated by `desktop/phrases/profile.py` from `profile.c`'s measurements; the method "
          "is in `profile.py`. Measured at the engine's own settings for each part: a track's ADSR, Decay and the "
          "other knobs change these, and the engine reads them as they are when it plays.\n\n"
          "- **Onset:** note on to within 6 dB of its peak. **Held:** its level 2 s in against its peak. "
          "**Class:** holds (within 10 dB), fades (within 40 dB) or short. **Fall:** to 20 dB under its peak while held "
          "(blank: not within 3 s).\n"
          "- **Octaves:** the octaves around the part's register that sound within 12 dB of the middle one. "
          "**Recorded:** a modelled instrument's recorded range, 3 semitones either side.\n"
          "- **Longest / gap:** set by hand for the blown and bowed models (the reason beside it); everything else plays "
          "any length with no gap.\n"
          "- **Slur:** the Lead can join notes without a new attack.\n\n")
        for part, title in (("lead", "Lead"), ("seq", "Sequence"), ("seq2", "Sequence 2")):
            w(f"## {title}\n\n| # | voice | onset ms | held dB | class | fall ms | octaves | recorded | longest ms | gap ms | slur | why |\n"
              "|---:|---|---:|---:|---|---:|---|---|---:|---:|---|---|\n")
            for r in rows[part]:
                w(f"| {r['idx']} | {r['name']}{' (model)' if r['model'] else ''} | {r['onset']}{' (sounds before its note)' if r['odd'] else ''} | "
                  f"{r['hold']:.0f} | {CLASSES[r['cls']]} | {r['decay'] or ''} | {r['olo']:+d} to {r['ohi']:+d} | "
                  f"{rng(r)} | {r['longest'] or ''} | {r['gap'] or ''} | "
                  f"{'yes' if r['marks'] & MARK_SLUR else ''} | {r['why']} |\n")
            w("\n")
    with open(h, "w") as f:
        w = f.write
        w("/* SPDX-License-Identifier: GPL-3.0-only */\n/* The instrument profiles, generated by desktop/phrases/profile.py "
          "from profile.c's measurements (desktop/phrases/profiles.md). Do not edit. */\n#pragma once\n#include <stdint.h>\n#include \"phrase_marks.h\"\n")
        w("enum { PB_HOLDS, PB_FADES, PB_SHORTS };\n")
        w("typedef struct { uint8_t cls, marks; int8_t olo, ohi; uint8_t lo, hi; uint16_t onset_ms, fall_ms, longest_ms, gap_ms; } pb_profile_t;\n"
          "/* (cls: holds, fades or short; marks: the marks it can sound (PB_SHORT ..); olo, ohi: the octaves around the part's\n"
          " * register within 12 dB; lo, hi: a modelled instrument's recorded range (0: none); fall: 20 dB under its peak, held\n"
          " * (0: not within 3 s); longest, gap: a blown or bowed model's longest note and breath or bow gap (0: none)) */\n")
        for part, arr in (("lead", "PB_PROF_LEAD"), ("seq", "PB_PROF_SEQ"), ("seq2", "PB_PROF_SEQ2")):
            w(f"#define {arr}_N {len(rows[part])}\nstatic const pb_profile_t {arr}[{arr}_N] = {{\n")
            for r in rows[part]:
                w(f"    {{{r['cls']}, {r['marks']}, {r['olo']}, {r['ohi']}, {r['lo']}, {r['hi']}, {r['onset']}, {r['decay']}, "
                  f"{r['longest']}, {r['gap']}}},   /* {r['idx']} {r['name']} */\n")
            w("};\n")
        w("#ifdef EN_HOST\n")
        for part, arr in (("lead", "PB_PROF_LEAD"), ("seq", "PB_PROF_SEQ"), ("seq2", "PB_PROF_SEQ2")):
            w(f"static const char *const {arr}_NAME[{arr}_N] = {{" + ", ".join(f'"{r["name"]}"' for r in rows[part]) + "};\n")
        w("#endif\n")
    print(f"{sum(len(v) for v in rows.values())} voices -> {md}, {h}")


if __name__ == "__main__":
    main(sys.argv[1:])
