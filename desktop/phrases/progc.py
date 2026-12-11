#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The chord progression bank's checker and compiler (PROGRESSIONS.md).

  progc.py check [files]          check every progression; exit 1 on any error (every error listed)
  progc.py build --out FILE       check, then write the engine's table (firmware/src/dsp/prog_bank.h)
  progc.py stats                  how many progressions each mode, mood and tempo has
"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BANK = sorted((HERE / "progressions").glob("*.txt"))
# the seven-note modes, as the engine numbers them (EN_MODE_POOL; the pentatonics, 6 and 7, never play the bank)
MODES = {"ionian": (0, [0, 2, 4, 5, 7, 9, 11]), "dorian": (1, [0, 2, 3, 5, 7, 9, 10]),
         "phrygian": (2, [0, 1, 3, 5, 7, 8, 10]), "lydian": (3, [0, 2, 4, 6, 7, 9, 11]),
         "mixolydian": (4, [0, 2, 4, 5, 7, 9, 10]), "aeolian": (5, [0, 2, 3, 5, 7, 8, 10]),
         "harmonic": (8, [0, 2, 3, 5, 7, 8, 11]), "phrygdom": (9, [0, 1, 4, 5, 7, 8, 10])}
GROUPS = {"major": ["ionian", "lydian", "mixolydian"],
          "minor": ["dorian", "phrygian", "aeolian", "harmonic", "phrygdom"],
          "any": list(MODES)}
MOODS = ["still", "dark", "tense", "searching", "grand", "wild", "western"]   # (PB_M_*: bit i)
TEMPOS = ["slow", "mid", "fast"]                                              # (PB_T_*)
MAXCH, MAXCHANGES = 8, 12
FIELDS = {"modes", "mood", "tempo", "chords", "note"}
TOKEN = re.compile(r"^([0-6])(?:/([1-4]))?(p?)$")


def parse(paths):
    progs, errors, cur = [], [], None
    for path in paths:
        for ln, raw in enumerate(Path(path).read_text().splitlines(), 1):
            line = raw.split("#", 1)[0].rstrip()
            if not line.strip():
                continue
            where = f"{Path(path).name}:{ln}"
            if not line[0].isspace():
                w = line.split()
                if w[0] != "progression" or len(w) != 2:
                    errors.append(f"{where}: expected 'progression <id>'")
                    cur = None
                    continue
                cur = {"id": w[1], "where": where}
                progs.append(cur)
                continue
            if cur is None:
                errors.append(f"{where}: an indented line outside a progression")
                continue
            w = line.split()
            if w[0] not in FIELDS:
                errors.append(f"{where}: {cur['id']}: unknown field '{w[0]}'")
            elif w[0] in cur:
                errors.append(f"{where}: {cur['id']}: '{w[0]}' twice")
            else:
                cur[w[0]] = w[1:]
    return progs, errors


def triad_odd(steps, d):
    """the scale's triad on degree d is diminished or augmented (the walk never plays those, nor does the bank)"""
    r, f = steps[d], steps[(d + 4) % 7]
    return (f - r) % 12 in (6, 8)


def check_one(p):
    e, pid = [], p["id"]
    if not re.fullmatch(r"[a-z]+\.[a-z0-9]+(?:-[a-z0-9]+)*-\d\d", pid):
        e.append("id must be <group>.<name>-<nn>: letters, digits and '-'")
    for f in ("modes", "mood", "tempo", "chords"):
        if f not in p:
            e.append(f"'{f}' is missing")
    if e:
        return e, None
    moods = 0
    for m in p["mood"]:
        if m not in MOODS:
            e.append(f"unknown mood '{m}'")
        else:
            moods |= 1 << MOODS.index(m)
    tempos = 0
    if p["tempo"] == ["any"]:
        tempos = 7
    else:
        for t in p["tempo"]:
            if t not in TEMPOS:
                e.append(f"unknown tempo '{t}'")
            else:
                tempos |= 1 << TEMPOS.index(t)
    names = []
    for m in p["modes"]:
        if m in GROUPS:
            names += GROUPS[m]
        elif m in MODES:
            names.append(m)
        else:
            e.append(f"unknown mode '{m}'")
    chords = []
    for t in p["chords"]:
        mt = TOKEN.match(t)
        if not mt:
            e.append(f"chord '{t}': a degree 0-6, then /1 to /4 (changes held), then p (pedal) if any")
            continue
        chords.append((int(mt.group(1)), int(mt.group(2) or 1), mt.group(3) == "p"))
    if e:
        return e, None
    # Rule 1: size
    if not 3 <= len(chords) <= MAXCH:
        e.append(f"rule 1: 3 to {MAXCH} chords, not {len(chords)}")
    if sum(c[1] for c in chords) > MAXCHANGES:
        e.append(f"rule 1: at most {MAXCHANGES} changes in all")
    # Rule 2: it lands home, from a chord that leads there (not the III: no cadence)
    if chords and chords[-1][0] != 0:
        e.append("rule 2: the last chord must be home (0)")
    if len(chords) >= 2 and chords[-2][0] == 2:
        e.append("rule 2: the chord before home can't be the III (it doesn't lead home)")
    # Rule 3: no chord twice in a row (a held chord is written /n)
    for a, b in zip(chords, chords[1:]):
        if a[0] == b[0]:
            e.append(f"rule 3: degree {a[0]} twice in a row (hold it with /n)")
    # Rule 4: a pedal holds the home note under another chord
    for d, _, ped in chords:
        if ped and d == 0:
            e.append("rule 4: a pedal under home is home itself (drop the p)")
    # Rule 5: playable: no diminished or augmented triad, in every mode it is kept for
    mask, dropped = 0, []
    for n in dict.fromkeys(names):
        idx, steps = MODES[n]
        bad = [d for d, _, _ in chords if triad_odd(steps, d)]
        if bad:
            dropped.append(f"{n} ({', '.join(map(str, sorted(set(bad))))})")
        else:
            mask |= 1 << idx
    if not mask:
        e.append("rule 5: a diminished or augmented chord in every mode it names: " + "; ".join(dropped))
    if e:
        return e, None
    return [], {"id": pid, "modes": mask, "moods": moods, "tempos": tempos, "chords": chords,
                "dropped": dropped}


def check(progs):
    errors, out, seen = [], [], set()
    for p in progs:
        if p["id"] in seen:
            errors.append(f"{p['where']}: {p['id']}: the id is used twice")
        seen.add(p["id"])
        e, c = check_one(p)
        errors += [f"{p['where']}: {p['id']}: {x}" for x in e]
        if c:
            out.append(c)
    return errors, out


def emit(progs, out):
    lines = ["/* SPDX-License-Identifier: GPL-3.0-only */",
             "/* The chord progression bank, written by desktop/phrases/progc.py from the .txt files in desktop/phrases/progressions;",
             " * don't edit by hand. Desktop builds only (PROGRESSIONS.md) */",
             "#pragma once", "#include <stdint.h>",
             f"#define PG_N {len(progs)}", f"#define PG_MAXCH {MAXCH}",
             "typedef struct {",
             "    const char *id;",
             "    uint16_t modes;                             /* (bit m: mode m, EN_MODE_*; no diminished or augmented chord there) */",
             "    uint8_t moods, tempos, n;                   /* (PB_M_*, PB_T_*; its chords) */",
             "    int8_t deg[PG_MAXCH];                       /* (each chord's degree, 0 home .. 6) */",
             "    uint8_t len[PG_MAXCH];                      /* (the chord changes it holds, 1 .. 4) */",
             "    uint8_t pedal;                              /* (bit i: chord i over the home note in Sequence 2) */",
             "} pg_prog_t;",
             "static const pg_prog_t PG_BANK[PG_N] = {"]
    for p in progs:
        ch = p["chords"]
        deg = ", ".join(str(c[0]) for c in ch) + "".join(", 0" for _ in range(MAXCH - len(ch)))
        ln = ", ".join(str(c[1]) for c in ch) + "".join(", 0" for _ in range(MAXCH - len(ch)))
        ped = sum(1 << i for i, c in enumerate(ch) if c[2])
        lines.append(f'    {{"{p["id"]}", 0x{p["modes"]:03x}u, {p["moods"]}u, {p["tempos"]}u, {len(ch)}u, '
                     f'{{{deg}}}, {{{ln}}}, 0x{ped:02x}u}},')
    lines.append("};")
    Path(out).write_text("\n".join(lines) + "\n")


def stats(progs):
    by = lambda bit, key: sum(1 for p in progs if p[key] >> bit & 1)
    print(f"{len(progs)} progressions")
    for n, (i, _) in MODES.items():
        print(f"  {n:11} {by(i, 'modes'):3}")
    for i, m in enumerate(MOODS):
        print(f"  {m:11} {by(i, 'moods'):3}")
    for i, t in enumerate(TEMPOS):
        print(f"  {t:11} {by(i, 'tempos'):3}")


def main(argv):
    if not argv or argv[0] not in ("check", "build", "stats"):
        print(__doc__)
        return 2
    cmd, rest = argv[0], argv[1:]
    out = None
    if "--out" in rest:
        i = rest.index("--out")
        out = rest[i + 1]
        rest = rest[:i] + rest[i + 2:]
    progs, errors = parse(rest or BANK)
    e2, good = check(progs)
    errors += e2
    for e in errors:
        print(e)
    if errors:
        print(f"{len(errors)} problem(s)")
        return 1
    if cmd == "build":
        emit(good, out or str(HERE.parents[1] / "firmware/src/dsp/prog_bank.h"))
    elif cmd == "stats":
        stats(good)
    else:
        print(f"{len(good)} progressions, all good")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
