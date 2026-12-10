#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The western phrase families' originality check (19 November 2026).

The western scenes take their idioms from the recordings of Dylan's spaghetti western list (fifths and octave calls,
the leap that falls back by step, singing sixths, stepwise whistled lines), never their tunes. This keeps that true:

  prints.py make LEAD.json > prints.txt
      From the lead lines transcribed from the recordings (Basic Pitch, the top sounding note; not in the repository),
      each phrase is read as scale steps in its recording's scale (a note outside the scale taken to the nearest step,
      the lower on a tie), repeated notes merged, and every run of RUN steps (RUN + 1 notes) written as a salted hash.
      Only the hashes are kept: the file holds no tune.
  prints.py check BANK_DIR prints.txt
      Every form of every western family (mood western) in BANK_DIR (its .txt and .txt.gz files: the hand-written
      bank, or the scenes' own in desktop/phrases/gen) read the same way: none may share a run with a recording.
      Exit 1 if one does. Also says, for the record, how many share a run one note shorter.

Scale steps hold whatever the key and the chord, so a run matches in any transposition, on any chord and in any
seven-note mode, as the engine would play it. Runs that every tune shares and no one owns are left out: a straight
scale run (every step one degree the same way) and a plain back-and-forth between two notes.
"""
import hashlib, json, os, sys

RUN = 6
SALT = b"nightclaw-western-2026-11-19"
# each recording's pitch set as a scale: its tonic's pitch class and mode (analysis.md). Scale steps depend only on
# the pitch set, so where the analysis gives two readings of one set (D minor over an A pedal) either is the same
POOL = {
    "harm_min": (0, 2, 3, 5, 7, 8, 11), "phryg_dom": (0, 1, 4, 5, 7, 8, 10), "ionian": (0, 2, 4, 5, 7, 9, 11),
    "aeolian": (0, 2, 3, 5, 7, 8, 10), "phrygian": (0, 1, 3, 5, 7, 8, 10), "dorian": (0, 2, 3, 5, 7, 9, 10),
}
SCALE = {
    "01_ecstasy_gold": (9, "harm_min"), "02_trio": (2, "harm_min"), "03_west_main": (2, "ionian"),
    "04_day_of_anger": (5, "aeolian"), "05_mercenario_arena": (9, "phryg_dom"), "06_long_days": (4, "phrygian"),
    "07_navajo_after_end": (9, "aeolian"), "08_navajo_main": (9, "harm_min"), "09_death_rides_main": (4, "harm_min"),
    "11_face_to_face": (0, "aeolian"), "13_gbu_main": (2, "harm_min"), "15_hellbenders_finale": (0, "aeolian"),
    "17_resa_dei_conti": (2, "aeolian"), "18_duck_main_COVER": (5, "ionian"), "19_addio_cheyenne": (9, "dorian"),
    "20_fistful": (9, "phryg_dom"), "21_march_beggars": (9, "harm_min"), "22_tepepa": (2, "ionian"),
    "23_companeros": (4, "aeolian"),
}


def degree(midi, tonic, pool):
    """midi note as scale steps over the tonic (octave * 7 + step), a note outside the scale to the nearest step"""
    rel = midi - tonic
    octv, pc = divmod(rel, 12)
    best = min(range(8), key=lambda i: (abs((pool + (12,))[i] - pc), (pool + (12,))[i] > pc))
    return octv * 7 + best


def merged(degs):
    out = []
    for d in degs:
        if not out or out[-1] != d:
            out.append(d)
    return out


def runs(degs, n):
    """every run of n steps (n + 1 notes) in a merged line, the generic ones left out"""
    steps = [b - a for a, b in zip(degs, degs[1:])]
    for i in range(len(steps) - n + 1):
        r = tuple(steps[i:i + n])
        if all(s == r[0] and abs(s) == 1 for s in r):
            continue                              # (a straight scale run)
        if len(set(degs[i:i + n + 1])) <= 2:
            continue                              # (back and forth between two notes)
        yield r


def key(r):
    return hashlib.sha256(SALT + ",".join(map(str, r)).encode()).hexdigest()[:16]


def make(path):
    lead = json.load(open(path))
    out = {RUN: set(), RUN - 1: set()}
    for track, (tonic, mode) in SCALE.items():
        if track not in lead:
            continue
        for ph in lead[track]["phrases"]:
            d = merged([degree(int(round(m)), tonic, POOL[mode]) for _, _, m in ph])
            for n in out:
                out[n].update(key(r) for r in runs(d, n))
    print(f"# NightClaw western families' originality prints: salted hashes of the recordings' lead lines' runs of")
    print(f"# scale steps (desktop/phrases/western/prints.py; no tune is kept). {len(SCALE)} recordings.")
    for n in sorted(out):
        for h in sorted(out[n]):
            print(f"{n} {h}")


def family_forms(bank):
    """(family id, form name, degrees) of every western family's pitched forms, as phrasec reads them"""
    import glob
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    import phrasec
    fams, errs = phrasec.parse(sorted(glob.glob(os.path.join(bank, "*.txt")) + glob.glob(os.path.join(bank, "*.txt.gz"))))
    if errs:
        sys.exit("\n".join(errs))
    for f in fams:
        if "western" not in f["moods"] or f["part"] == "drums":
            continue
        for form in f["forms"]:
            yield f["id"], form, [d for d, _, _ in phrasec.tokens(f, form) if d != phrasec.REST]


def check(bank, prints):
    have = {}
    for line in open(prints):
        if line.startswith("#") or not line.strip():
            continue
        n, h = line.split()
        have.setdefault(int(n), set()).add(h)
    bad, near, forms = [], 0, 0
    for fid, form, degs in family_forms(bank):
        forms += 1
        d = merged(degs)
        if any(key(r) in have.get(RUN, ()) for r in runs(d, RUN)):
            bad.append(f"{fid} {form}")
        near += any(key(r) in have.get(RUN - 1, ()) for r in runs(d, RUN - 1))
    for b in bad:
        print(f"FAIL: {b} shares a run of {RUN + 1} notes with a recording's lead")
    print(f"western originality: {forms} forms, {len(bad)} share a run of {RUN + 1} notes with a recording "
          f"({near} a run of {RUN})")
    return 1 if bad else 0


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "make":
        make(sys.argv[2])
    elif len(sys.argv) == 4 and sys.argv[1] == "check":
        sys.exit(check(sys.argv[2], sys.argv[3]))
    else:
        sys.exit(__doc__)
