#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The phrase bank's checker and compiler (the format and the rules: FORMAT.md).

    phrasec.py check [files...]            check every family; exit 1 if any breaks a rule
    phrasec.py build [files...] --out H    check, then write the engine's table (H: a C header)
    phrasec.py stats [files...]            families and forms by part, job, mood and tempo
    phrasec.py pack [files...] --out BIN   check the scenes' own families (desktop/phrases/gen, written by
                                           corpus/compose.py) with the hand-written bank, then write them as
                                           the desktop engine loads them (pack, below)

With no files, every desktop/phrases/bank/*.txt (pack: and every desktop/phrases/gen/*.txt.gz). A file ending
.gz is read through gzip.
"""
import glob
import gzip
import os
import re
import sys
from collections import Counter

PARTS = ["lead", "bass", "accomp", "drums"]
JOBS = ["opening", "statement", "answer", "suspension", "continuation", "arrival", "transition", "withdrawal"]
MOODS = ["still", "dark", "tense", "searching", "grand", "wild", "western"]
TEMPOS = ["slow", "mid", "fast"]
FORMS = ["idea", "answer", "restrained", "intense", "short", "long"]
REQUIRED = FORMS[:4]
MARKS = {".": 1, ">": 2, "~": 4, "^": 8, ",": 16}
DRUM_KINDS = {"g": 1, "B": 2, "h": 3, "t": 4}
REST = -128
SCENES = 42                  # (the desktop's scenes: a family with 'scene' is drawn only there)
MAX_ENTRIES = {"lead": 16, "bass": 32, "accomp": 32, "drums": 32}
MAX_LEN = {"lead": 64, "bass": 64, "accomp": 64, "drums": 32}
MAX_SPAN = {"lead": 10, "bass": 11, "accomp": 12}
HELD = 6
OPEN_JOBS = {"opening", "statement", "suspension", "continuation", "transition"}
CLOSED_JOBS = {"arrival", "withdrawal"}
CHORD = {0, 2, 4}

# the engine's modes (amb.c, EN_MODE_POOL), and each five-note scale's seven-note parent
MODES = {
    "Ionian": [0, 2, 4, 5, 7, 9, 11], "Dorian": [0, 2, 3, 5, 7, 9, 10], "Phrygian": [0, 1, 3, 5, 7, 8, 10],
    "Lydian": [0, 2, 4, 6, 7, 9, 11], "Mixolydian": [0, 2, 4, 5, 7, 9, 10], "Aeolian": [0, 2, 3, 5, 7, 8, 10],
    "Harmonic minor": [0, 2, 3, 5, 7, 8, 11], "Phrygian dominant": [0, 1, 4, 5, 7, 8, 10],   # (desktop only)
}
PENTS = {"Major pent.": ([0, 2, 4, 7, 9], MODES["Ionian"]), "Minor pent.": ([0, 3, 5, 7, 10], MODES["Aeolian"])}

ID_RE = re.compile(r"^(lead|bass|accomp|drums)\.[a-z]+\.[a-z0-9-]+-\d\d$")
TOKEN_RE = re.compile(r"^(r|-?\d+|[gBht])/(\d+)([.>~^,]*)$")


class Fail(Exception):
    pass


def parse(paths):
    fams, errs = [], []
    for path in paths:
        cur = None
        with (gzip.open(path, "rt") if path.endswith(".gz") else open(path)) as f:
            for ln, raw in enumerate(f, 1):
                line = raw.split("#", 1)[0].rstrip()
                if not line.strip():
                    continue
                where = f"{os.path.basename(path)}:{ln}"
                words = line.split()
                if not raw[0].isspace():
                    if words[0] != "family" or len(words) != 2:
                        errs.append(f"{where}: expected 'family <id>'")
                        cur = None
                        continue
                    cur = dict(id=words[1], where=where, forms={}, moods=[], tempos=["any"], answers=[], scales="all",
                               part=None, job=None, scene=None)
                    fams.append(cur)
                    continue
                if cur is None:
                    errs.append(f"{where}: a line outside any family")
                    continue
                key, val = words[0], words[1:]
                if key in FORMS:
                    if key in cur["forms"]:
                        errs.append(f"{where}: {cur['id']}: '{key}' given twice")
                    cur["forms"][key] = (val, where)
                elif key in ("part", "job", "scales", "scene") and len(val) == 1:
                    cur[key] = val[0]
                elif key in ("mood", "tempo", "answers"):
                    cur[{"mood": "moods", "tempo": "tempos", "answers": "answers"}[key]] = val
                elif key == "note":
                    pass
                else:
                    errs.append(f"{where}: {cur['id']}: unknown line '{key}'")
    return fams, errs


def tokens(fam, form):
    words, where = fam["forms"][form]
    drums = fam["part"] == "drums"
    out = []
    for w in words:
        m = TOKEN_RE.match(w)
        if not m:
            raise Fail(f"{where}: {fam['id']} {form}: bad token '{w}'")
        d, ln, mk = m.groups()
        ln = int(ln)
        if not 1 <= ln <= 32:
            raise Fail(f"{where}: {fam['id']} {form}: length {ln} not 1..32")
        if d == "r":
            deg = REST
            if mk:
                raise Fail(f"{where}: {fam['id']} {form}: a rest takes no marks")
        elif drums:
            if d not in DRUM_KINDS:
                raise Fail(f"{where}: {fam['id']} {form}: drums take B g h t, not '{d}'")
            deg = DRUM_KINDS[d]
            if set(mk) - {">"}:
                raise Fail(f"{where}: {fam['id']} {form}: drums take only the '>' mark")
        else:
            if d in DRUM_KINDS:
                raise Fail(f"{where}: {fam['id']} {form}: '{d}' is a drum hit in a pitched part")
            deg = int(d)
            if not -14 <= deg <= 14:
                raise Fail(f"{where}: {fam['id']} {form}: degree {deg} not -14..14")
        flags = 0
        for c in mk:
            if MARKS[c] & flags:
                raise Fail(f"{where}: {fam['id']} {form}: mark '{c}' twice")
            flags |= MARKS[c]
        out.append((deg, ln, flags))
    return out


def on_chord(d):
    return d % 7 in CHORD


def notes_of(ts):
    """(index, onset, degree, length) of each note"""
    at, out = 0, []
    for i, (d, ln, fl) in enumerate(ts):
        if d != REST:
            out.append((i, at, d, ln))
        at += ln
    return out


def pent_map(degs, scale, parent, croot):
    """the engine's five-note reading: each degree in the parent over the chord root's parent degree; a note the
    scale lacks moves to its scale neighbour the way the line goes (to the next note, else from the one before;
    down if neither), or to the other neighbour if that one keeps the line's way into and out of the note and the
    first doesn't; if neither does, the note is let go and the note before it held on through its time (a player
    skipping a passing tone the scale hasn't got). Returns semitones over the scale's root, None for a note let go"""
    p0 = parent.index(scale[croot])
    semis = [parent[(p0 + d) % 7] + 12 * ((p0 + d) // 7) for d in degs]
    out = []
    inscale = lambda x: x % 12 in scale
    for i, s in enumerate(semis):
        if inscale(s):
            out.append(s)
            continue
        if i and degs[i] == degs[i - 1] and out[-1] is not None:   # (a note repeated: where the one before went)
            out.append(out[-1])
            continue
        if i + 1 < len(semis) and semis[i + 1] != s:
            way = 1 if semis[i + 1] > s else -1
        elif i + 1 < len(semis) and any(x != s for x in semis[i + 1:]):
            way = 1 if next(x for x in semis[i + 1:] if x != s) > s else -1
        elif i > 0 and semis[i - 1] != s:
            way = 1 if s > semis[i - 1] else -1
        else:
            way = -1
        prev = next((x for x in reversed(out) if x is not None), None)
        j = next((j for j in range(i + 1, len(degs)) if degs[j] != degs[i]), None)   # (the next note not this one again)
        pick = None
        for w in (way, -way):
            c = s + w
            while not inscale(c):
                c += w
            if (prev is None or sign(c - prev) == sign(degs[i] - degs[i - 1])) and \
               (j is None or sign(semis[j] - c) == sign(degs[j] - degs[i])):
                pick = c
                break
        out.append(pick if pick is not None or i == 0 else None)
        if out[-1] is None and i == 0:
            c = s + way
            while not inscale(c):
                c += way
            out[-1] = c
    return out


def sign(x):
    return (x > 0) - (x < 0)


def check_form(fam, form, ts):
    part, job, fid = fam["part"], fam["job"], fam["id"]
    where = fam["forms"][form][1]
    err = lambda msg: Fail(f"{where}: {fid} {form}: {msg}")
    entries = len(ts) + sum(1 for t in ts if t[0] != REST and t[2] & MARKS[","] and t[1] > 1)   # (a breath is a
    if entries > MAX_ENTRIES[part]:                                                # sixteenth's rest: an entry)
        raise err(f"{entries} entries, at most {MAX_ENTRIES[part]} for {part}"
                  + (" (a ',' breath takes one)" if entries > len(ts) else ""))
    total = sum(t[1] for t in ts)
    if total > MAX_LEN[part]:
        raise err(f"{total} sixteenths long, at most {MAX_LEN[part]} for {part}")
    ns = notes_of(ts)
    if not ns:
        raise err("no notes")
    if part in ("bass", "accomp") and any(t[1] % 2 for t in ts):
        raise err("a length of an odd number of sixteenths: the sequences step in eighths, so every bass and "
                  "accompaniment length is even")
    if part == "drums":
        if job != "transition" and ns[0][1] != 0:
            raise err("the first hit is not on beat 1")
        if form == "idea" and total not in (16, 32):
            raise err(f"{total} sixteenths: a drum idea fills one bar or two (16 or 32)")
        return
    degs = [n[2] for n in ns]
    span = max(degs) - min(degs)
    if span > MAX_SPAN[part]:
        raise err(f"spans {span} degrees, at most {MAX_SPAN[part]} for {part}")
    for k, (i, at, d, ln) in enumerate(ns):
        nxt = ns[k + 1] if k + 1 < len(ns) else None
        prv = ns[k - 1] if k else None
        if ln >= HELD and not on_chord(d):
            if not (nxt and nxt[2] == d - 1 and on_chord(nxt[2])):
                raise err(f"note {k + 1} (degree {d}) is held off the chord and not resolved a step down onto it")
        if at % 8 == 0 and not on_chord(d):
            by_step = (prv and abs(d - prv[2]) == 1) or (nxt and abs(nxt[2] - d) == 1)
            if not by_step:
                raise err(f"note {k + 1} (degree {d}) is off the chord on a strong beat and not reached or left by step")
        if part == "lead" and prv and k + 1 < len(ns):
            leap = d - prv[2]
            if abs(leap) >= 3 and sign(nxt[2] - d) == sign(leap):
                raise err(f"note {k + 2} goes on the same way after the leap into note {k + 1}")
    last = ns[-1]
    if not on_chord(last[2]):
        raise err(f"ends on degree {last[2]}, not a chord tone")
    closed = form == "answer" or (form == "idea" and job in CLOSED_JOBS)
    if closed and (last[2] % 7 not in (0, 4) or last[3] < 4):
        raise err("must end closed (the root or the fifth) and held a quarter or longer")
    if form == "idea" and job in OPEN_JOBS and last[2] % 7 == 0:
        raise err(f"a {job} idea ends open (a chord tone not the root)")
    if part == "lead" and total > 32 and not any(t[0] == REST or t[2] & MARKS[","] for t in ts):
        raise err("longer than 2 bars without a rest or a ',' breath")
    if fam["scales"] != "7":
        for name, (scale, parent) in PENTS.items():
            for croot in range(5):
                semis = pent_map(degs, scale, parent, croot)
                gone = sum(x is None for x in semis)
                if semis[-1] is None or 4 * gone > len(degs):
                    raise err(f"in {name} on chord root {croot + 1} it loses {'its last note' if semis[-1] is None else f'{gone} of its {len(degs)} notes'}; "
                              "fix it or add 'scales 7'")
                kept = [(d, x) for d, x in zip(degs, semis) if x is not None]
                for k in range(1, len(kept)):
                    if sign(kept[k][1] - kept[k - 1][1]) != sign(kept[k][0] - kept[k - 1][0]):
                        raise err(f"in {name} on chord root {croot + 1} the line changes shape; fix it or add 'scales 7'")


def contour(ts):
    ns = notes_of(ts)
    return tuple(sign(ns[k][2] - ns[k - 1][2]) for k in range(1, len(ns)))


def rhythm(ts):
    return tuple((d == REST, ln) for d, ln, _ in ts)


def check(fams):
    """every family against the rules; no two with the same idea (its rhythm and contour) or sharing a form, within
    the hand-written bank and within each scene's own families together with it (scenes never draw each other's,
    so two scenes may share a figure). The hand-written families first, whatever order the files came in"""
    errs, ids, ideas, forms_seen = [], {}, {}, {}
    for fam in sorted(fams, key=lambda f: f.get("scene") is not None):
        try:
            fid, where = fam["id"], fam["where"]
            if not ID_RE.match(fid):
                raise Fail(f"{where}: id '{fid}' is not <part>.<job>.<name>-<nn>")
            if fid in ids:
                raise Fail(f"{where}: id '{fid}' also at {ids[fid]}")
            ids[fid] = where
            if fam["part"] not in PARTS:
                raise Fail(f"{where}: {fid}: part '{fam['part']}' not one of {', '.join(PARTS)}")
            if fid.split(".")[0] != fam["part"] or fid.split(".")[1] != fam["job"]:
                raise Fail(f"{where}: {fid}: the id's part and job must match its 'part' and 'job'")
            if fam["job"] not in JOBS:
                raise Fail(f"{where}: {fid}: job '{fam['job']}' not one of {', '.join(JOBS)}")
            if not fam["moods"] or set(fam["moods"]) - set(MOODS):
                raise Fail(f"{where}: {fid}: mood must be one or more of {', '.join(MOODS)}")
            if fam["tempos"] != ["any"] and (not fam["tempos"] or set(fam["tempos"]) - set(TEMPOS)):
                raise Fail(f"{where}: {fid}: tempo must be 'any' or some of {', '.join(TEMPOS)}")
            if set(fam["answers"]) - set(JOBS):
                raise Fail(f"{where}: {fid}: answers must be jobs")
            if fam["scales"] not in ("all", "7"):
                raise Fail(f"{where}: {fid}: scales must be 'all' or '7'")
            if fam.get("scene") is not None and not (str(fam["scene"]).isdigit() and int(fam["scene"]) < SCENES):
                raise Fail(f"{where}: {fid}: scene must be a scene's number, 0 to {SCENES - 1}")
            missing = [f for f in REQUIRED if f not in fam["forms"]]
            if missing:
                raise Fail(f"{where}: {fid}: missing {', '.join(missing)}")
            ts = {f: tokens(fam, f) for f in fam["forms"]}
            for f, t in ts.items():
                check_form(fam, f, t)
            seen = {}
            for f, t in ts.items():
                if tuple(t) in seen:
                    raise Fail(f"{where}: {fid}: '{f}' is the same as '{seen[tuple(t)]}'")
                seen[tuple(t)] = f
            if fam["part"] != "drums":
                n = lambda f: len(notes_of(ts[f]))
                deg = lambda f: [x[2] for x in notes_of(ts[f])]
                sp = lambda f: max(deg(f)) - min(deg(f))
                if n("restrained") > n("idea") or sp("restrained") > sp("idea"):
                    raise Fail(f"{where}: {fid}: 'restrained' has more notes or a wider range than 'idea'")
                if not (n("intense") > n("idea") or sp("intense") > sp("idea") or max(deg("intense")) > max(deg("idea"))):
                    raise Fail(f"{where}: {fid}: 'intense' has no more notes, range or height than 'idea'")
            else:
                hits = lambda f: len(notes_of(ts[f]))
                if hits("restrained") > hits("idea") or hits("intense") <= hits("idea"):
                    raise Fail(f"{where}: {fid}: drums: 'restrained' has more hits, or 'intense' no more, than 'idea'")
                if fam["job"] == "transition":
                    span = lambda f: sum(x[1] for x in ts[f])
                    if any(span(f) != span("idea") for f in ts):
                        raise Fail(f"{where}: {fid}: drums: a transition (a fill, ending its window) has every form "
                                   f"as long as its 'idea'")
            scope = fam.get("scene")
            key = (fam["part"], rhythm(ts["idea"]),
                   tuple(x[2] for x in notes_of(ts["idea"])) if fam["part"] == "drums" else contour(ts["idea"]))
            for sk in {(None, key), (scope, key)}:
                if sk in ideas:
                    raise Fail(f"{where}: {fid}: its idea has the same rhythm and contour as {ideas[sk]}'s")
            ideas[(scope, key)] = fid
            for f, t in ts.items():                  # (and no form is another family's form)
                for sk in {(None, fam["part"], tuple(t)), (scope, fam["part"], tuple(t))}:
                    if sk in forms_seen:
                        raise Fail(f"{where}: {fid}: its '{f}' is the same as {forms_seen[sk]}")
            for f, t in ts.items():
                forms_seen[(scope, fam["part"], tuple(t))] = f"{fid}'s '{f}'"
            fam["ts"] = ts
        except Fail as e:
            errs.append(str(e))
    return errs


def mask(names, vocab):
    m = 0
    for n in names:
        m |= 1 << vocab.index(n)
    return m


def scene_of(fam):
    return 255 if fam.get("scene") is None else int(fam["scene"])


def rows_of(fams):
    """the engine's records: (fam, part, job, moods, tempos, answers, flags, first[], n[]) and the notes"""
    notes, rows = [], []
    for fam in fams:
        first, count = [], []
        for f in FORMS:
            t = fam["ts"].get(f, [])
            first.append(len(notes) if t else 0)
            count.append(len(t))
            notes += t
        tempos = 7 if fam["tempos"] == ["any"] else mask(fam["tempos"], TEMPOS)
        flags = 1 if fam["scales"] == "7" else 0
        rows.append((fam, PARTS.index(fam["part"]), JOBS.index(fam["job"]), mask(fam["moods"], MOODS), tempos,
                     mask(fam["answers"], JOBS), flags, first, count))
    return rows, notes


PACK_MAGIC, PACK_VERSION = b"NCPB", 1


def pack(fams, out):
    """the scenes' own families as the desktop engine loads them (en_pb_bank): 'NCPB', version, families, notes
    (little-endian uint32s), then each family's 40-byte record as pb_family_t lays it out, then the notes (3 bytes
    each, pb_note_t). Families in scene order, so each scene's are together"""
    import struct
    fams = sorted(fams, key=lambda f: (scene_of(f), PARTS.index(f["part"]), JOBS.index(f["job"])))
    rows, notes = rows_of(fams)
    with open(out, "wb") as f:
        f.write(PACK_MAGIC + struct.pack("<III", PACK_VERSION, len(rows), len(notes)))
        for fam, part, job, moods, tempos, ans, flags, first, count in rows:
            f.write(struct.pack("<8B6I6B2x", part, job, moods, tempos, ans, flags, scene_of(fam), 0, *first, *count))
        for d, ln, fl in notes:
            f.write(struct.pack("<bBB", d, ln, fl))
    return len(rows), len(notes)


def emit(fams, out, sources):
    rows, notes = rows_of(fams)
    with open(out, "w") as f:
        w = f.write
        w("/* SPDX-License-Identifier: GPL-3.0-only */\n")
        w("/* The phrase bank, generated by desktop/phrases/phrasec.py from " + ", ".join(sources) + ".\n"
          " * Do not edit: edit the bank and build it again. The format: desktop/phrases/FORMAT.md. */\n")
        w("#pragma once\n#include <stdint.h>\n#include \"phrase_marks.h\"   /* (a note's marks: PB_SHORT ..) */\n")
        w(f"enum {{ PB_LEAD, PB_BASS, PB_ACCOMP, PB_DRUMS }};\n")
        w("enum { " + ", ".join("PB_J_" + j.upper() for j in JOBS) + " };\n")
        w("enum { " + ", ".join(f"PB_M_{m.upper()} = {1 << i}" for i, m in enumerate(MOODS)) + " };\n")
        w("enum { " + ", ".join(f"PB_T_{t.upper()} = {1 << i}" for i, t in enumerate(TEMPOS)) + " };\n")
        w("enum { " + ", ".join("PB_F_" + x.upper() for x in FORMS) + ", PB_NFORMS };\n")
        w("#define PB_REST (-128)\n#define PB_ONLY7 1u                             /* (kept out of five-note scenes) */\n")
        w("typedef struct { int8_t deg; uint8_t len, mark; } pb_note_t;   /* (deg: degrees over the chord root, in a\n"
          "                                                  * seven-note scale; drums: the hit kind, 1 .. 4) */\n")
        w("typedef struct { uint8_t part, job, moods, tempos, answers, flags, scene, rsv; uint32_t first[PB_NFORMS];\n"
          "                 uint8_t n[PB_NFORMS], rsv2[2]; } pb_family_t;   /* (a form absent: n 0; scene: PB_ANY, or\n"
          "                                                  * the one scene that draws it; 40 bytes, packed's) */\n"
          "#define PB_ANY 255\n")
        w(f"#define PB_NFAM {len(rows)}\n#define PB_NNOTE {len(notes)}\n")
        w("static const pb_note_t PB_NOTE[PB_NNOTE ? PB_NNOTE : 1] = {\n")
        for i in range(0, len(notes), 8):
            w("    " + " ".join(f"{{{d}, {ln}, {fl}}}," for d, ln, fl in notes[i:i + 8]) + "\n")
        if not notes:
            w("    {0, 0, 0},\n")
        w("};\nstatic const pb_family_t PB_FAM[PB_NFAM ? PB_NFAM : 1] = {\n")
        for fam, part, job, moods, tempos, ans, flags, first, count in rows:
            w(f"    {{{part}, {job}, {moods}, {tempos}, {ans}, {flags}, {scene_of(fam)}, 0, {{{', '.join(map(str, first))}}}, "
              f"{{{', '.join(map(str, count))}}}, {{0, 0}}}},   /* {fam['id']} */\n")
        if not rows:
            w("    {0, 0, 0, 0, 0, 0, 255, 0, {0}, {0}, {0, 0}},\n")
        w("};\n#ifdef EN_HOST\nstatic const char *const PB_ID[PB_NFAM ? PB_NFAM : 1] = {\n")
        for r in rows:
            w(f"    \"{r[0]['id']}\",\n")
        if not rows:
            w("    \"\",\n")
        w("};\n#endif\n")


def stats(fams):
    w = sys.stdout.write
    by = Counter((f["part"]) for f in fams)
    w(f"{len(fams)} families, {sum(len(f['forms']) for f in fams)} forms\n")
    for part in PARTS:
        fs = [f for f in fams if f["part"] == part]
        if not fs:
            continue
        w(f"\n{part}: {len(fs)} families\n")
        w("  jobs:   " + ", ".join(f"{j} {c}" for j, c in Counter(f["job"] for f in fs).most_common()) + "\n")
        w("  moods:  " + ", ".join(f"{m} {c}" for m, c in Counter(m for f in fs for m in f["moods"]).most_common()) + "\n")
        w("  tempos: " + ", ".join(f"{t} {c}" for t, c in Counter(t for f in fs for t in f["tempos"]).most_common()) + "\n")


def main(argv):
    if not argv or argv[0] not in ("check", "build", "stats", "pack"):
        sys.stderr.write(__doc__)
        return 2
    cmd, rest, out = argv[0], argv[1:], None
    if "--out" in rest:
        k = rest.index("--out")
        out = rest[k + 1]
        rest = rest[:k] + rest[k + 2:]
    here = os.path.dirname(os.path.abspath(__file__))
    paths = rest or sorted(glob.glob(os.path.join(here, "bank", "*.txt")))
    if cmd == "pack" and not rest:
        paths += sorted(glob.glob(os.path.join(here, "gen", "*.txt.gz")))
    fams, errs = parse(paths)
    errs += check([f for f in fams if f["id"]]) if not errs else []
    if errs:
        sys.stderr.write("\n".join(errs) + f"\n{len(errs)} problem(s)\n")
        return 1
    if cmd == "stats":
        stats(fams)
    elif cmd == "build":
        if not out:
            sys.stderr.write("build needs --out FILE\n")
            return 2
        emit(fams, out, [os.path.relpath(p, os.path.join(here, "..", "..")) for p in paths])
        print(f"{len(fams)} families -> {out}")
    elif cmd == "pack":
        if not out:
            sys.stderr.write("pack needs --out FILE\n")
            return 2
        nf, nn = pack([f for f in fams if f.get("scene") is not None], out)
        print(f"{nf} scenes' families, {nn} notes -> {out}")
    else:
        print(f"{len(fams)} families, all rules kept")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
