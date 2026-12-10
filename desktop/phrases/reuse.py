#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Phrase reuse report from note logs (log.c, run by run.sh).

How the parts repeat themselves over long fixed-seed runs. It measures, it doesn't judge:
some return is intended (the Lead remembers its motifs and brings the theme back), and only
listening says whether a part sounds varied.

Lead (MIDI channel 3 in the app, 2 here), one phrase = the notes between two of the engine's
own phrase starts:
  idea     the phrase's intervals (semitones, so a transposed return is the same idea) and its
           rhythm (onset to onset, sixteenths)
  rhythm   the onset-to-onset pattern alone; contour the up/down/same of each interval
  fresh    the share of phrases whose idea had not been heard earlier in that run
  return   bars between one hearing of an idea and its next, median over every return
  top      the share of phrases taken by the most common rhythm (or contour)
Across scenes: how alike two scenes' Lead rhythms are (1 - Jensen-Shannon distance, base 2:
1 = the same mix of rhythms, 0 = none shared), and the share of every scene's phrases that use
the ten rhythms most common overall.
Sequence and Sequence 2, as figures: every run of 8 notes in a row (their onset gaps and intervals),
so a loop of L notes gives L figures however it sits on the bar; how many different figures an
hour, and the most common figure's share. This counts note-level change (Density thinning a
pattern as it plays gives new figures too), not new ideas. STAMPEDE's Sequence 2 holds long notes
by its own path, which sends no MIDI out, so the log has none of them and shows it silent.
"""
import math
import sys
from collections import Counter, defaultdict

MODES = ["Ionian", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Major pent.", "Minor pent.",
         "Harmonic minor", "Phrygian dominant"]


def parse(path):
    head = None
    notes = defaultdict(list)          # ch -> [onset, note, off]
    open_ = {}
    phr = []
    with open(path) as f:
        for line in f:
            if line.startswith("#"):
                v = line[1:].split()
                head = dict(scene=int(v[0]), seed=int(v[1]), cond=int(v[2]), tempo=int(v[3]), root=int(v[4]),
                            mode=int(v[5]), lead=int(v[6]), seq=int(v[7]), seq2=int(v[8]), name=" ".join(v[9:]))
                continue
            t, k, a, b = line.split()
            t, a, b = float(t), int(a), int(b)
            if k == "N":
                n = [t, b, None]
                notes[a].append(n)
                open_[(a, b)] = n
            elif k == "F":
                n = open_.pop((a, b), None)
                if n:
                    n[2] = t
            elif k == "P":
                phr.append(t)
    return head, notes, phr


def lead_phrases(notes, starts):
    out = []
    lead = sorted(notes.get(2, []))
    j = 0
    cur = []
    bounds = starts + [math.inf]
    k = 0
    for n in lead:
        while n[0] >= bounds[k]:
            if cur:
                out.append(cur)
            cur = []
            k += 1
        if k == 0:                     # (before the first phrase start: none expected)
            continue
        cur.append(n)
    if cur:
        out.append(cur)
    res = []
    for p in out:
        o = [x[0] for x in p]
        ns = [x[1] for x in p]
        rhy = tuple(int(round(o[i + 1] - o[i])) for i in range(len(o) - 1))
        iv = tuple(ns[i + 1] - ns[i] for i in range(len(ns) - 1))
        con = tuple((i > 0) - (i < 0) for i in iv)
        res.append(dict(t=o[0], rhy=(len(ns),) + rhy, iv=iv, con=(len(ns),) + con, idea=(iv, rhy), notes=ns))
    return res


def figures(notes, ch, n=8):
    """every run of n notes in a row: its intervals and onset gaps (alignment-free, so a loop of
    any length gives as many figures as it has notes, and a pattern that grows gives more)"""
    v = sorted(notes.get(ch, []))
    o = [int(round(x[0])) for x in v]
    p = [x[1] for x in v]
    return [tuple((o[i + j + 1] - o[i + j], p[i + j + 1] - p[i + j]) for j in range(n - 1)) for i in range(len(v) - n + 1)]


def median(v):
    v = sorted(v)
    if not v:
        return None
    m = len(v) // 2
    return v[m] if len(v) % 2 else 0.5 * (v[m - 1] + v[m])


def pct(x):
    return "-" if x is None else f"{100 * x:.0f}%"


def num(x, d=1):
    return "-" if x is None else f"{x:.{d}f}"


def js_sim(a, b):
    ta, tb = sum(a.values()), sum(b.values())
    if not ta or not tb:
        return None
    keys = set(a) | set(b)
    d = 0.0
    for k in keys:
        p, q = a.get(k, 0) / ta, b.get(k, 0) / tb
        m = 0.5 * (p + q)
        if p:
            d += 0.5 * p * math.log2(p / m)
        if q:
            d += 0.5 * q * math.log2(q / m)
    return 1.0 - math.sqrt(max(d, 0.0))


def run_stats(ph, minutes):
    seen = {}
    fresh = 0
    gaps = []
    for p in ph:
        if p["idea"] in seen:
            gaps.append((p["t"] - seen[p["idea"]]) / 16.0)
        else:
            fresh += 1
        seen[p["idea"]] = p["t"]
    return fresh, gaps


def main(argv):
    seconds, rev, files, up, bank = None, "?", [], False, 0
    i = 0
    while i < len(argv):
        if argv[i] == "--seconds":
            seconds = float(argv[i + 1]); i += 2
        elif argv[i] == "--up":
            up = True; i += 1
        elif argv[i] == "--bank":
            bank = int(argv[i + 1]); i += 2
        elif argv[i] == "--rev":
            rev = argv[i + 1]; i += 2
        else:
            files.append(argv[i]); i += 1
    scenes = {}
    for path in files:
        head, notes, starts = parse(path)
        minutes = (seconds or 0) / 60.0
        ph = lead_phrases(notes, starts)
        fresh, gaps = run_stats(ph, minutes)
        s = scenes.setdefault(head["scene"], dict(head=head, runs=[], ph=[], gaps=[], fresh=0, seq=[], seq2=[],
                                                 seqfp=Counter(), seq2fp=Counter(), seqdist=[], seq2dist=[]))
        s["runs"].append(head)
        s["ph"] += ph
        s["gaps"] += gaps
        s["fresh"] += fresh
        for ch, key in ((1, "seq"), (3, "seq2")):
            fp = figures(notes, ch)
            s[key + "fp"].update(fp)
            s[key + "dist"].append(len(set(fp)) / (minutes / 60.0) if minutes else 0)
    minutes = (seconds or 0) / 60.0
    nruns = sum(len(s["runs"]) for s in scenes.values())
    w = sys.stdout.write
    w(f"# Phrase reuse report ({rev})\n\n")
    w(f"{nruns} runs of {minutes:.0f} minutes: {len(scenes)} scenes, seeds and Conductor off and on pooled per scene "
      f"({nruns // max(len(scenes), 1)} runs each). Made by `desktop/phrases/run.sh`; what each column means is in "
      "`desktop/phrases/reuse.py`. " + ("Every Lead, Sequence and Sequence 2 a scene leaves at level 0 is brought up to 30, "
      "as they are when played. " if up else "Each scene as it loads: a part at level 0 plays nothing. ") +
      (f"The Lead's Bank at {bank}: that share of its fresh ideas from the phrase bank (`desktop/phrases/bank`). " if bank
       else "") +
      "This measures repetition; it is not a judgement of how anything sounds.\n\n")

    allrhy = Counter()
    for s in scenes.values():
        allrhy.update(p["rhy"] for p in s["ph"])
    top10 = {r for r, _ in allrhy.most_common(10)}
    leading = [k for k in sorted(scenes) if scenes[k]["ph"]]
    tot = sum(len(scenes[k]["ph"]) for k in leading)
    alliv = Counter()
    for k in leading:
        for p in scenes[k]["ph"]:
            for x in p["iv"]:
                alliv[min(abs(x), 13)] += 1
    ivn = sum(alliv.values()) or 1
    steps = (alliv[1] + alliv[2]) / ivn
    same = alliv[0] / ivn
    leaps = sum(v for k, v in alliv.items() if k >= 5) / ivn
    sims = []
    for a in range(len(leading)):
        for b in range(a + 1, len(leading)):
            ra = Counter(p["rhy"] for p in scenes[leading[a]]["ph"])
            rb = Counter(p["rhy"] for p in scenes[leading[b]]["ph"])
            sims.append((js_sim(ra, rb), leading[a], leading[b]))
    sims.sort(reverse=True)

    w("## Summary\n\n")
    w(f"- Scenes whose Lead plays: {len(leading)} of {len(scenes)}. Lead phrases over all runs: {tot}.\n")
    w(f"- Different Lead rhythms heard in all scenes together: {len(allrhy)}. The ten most common carry "
      f"{pct(sum(allrhy[r] for r in top10) / max(tot, 1))} of all phrases.\n")
    if sims:
        w(f"- How alike two scenes' Lead rhythms are (1 = the same mix): median {num(median([x[0] for x in sims]), 2)}, "
          f"most alike pair {num(sims[0][0], 2)}, least alike {num(sims[-1][0], 2)}.\n")
    w(f"- Lead intervals, all scenes: {pct(same)} repeated notes, {pct(steps)} steps (1-2 semitones), "
      f"{pct(leaps)} leaps of a fourth or more.\n\n")

    w("## Lead, per scene\n\n")
    w("| scene | name | tempo | mode | phrases / min | notes / phrase | fresh ideas | idea return, bars (median) | "
      "rhythms | top rhythm | top 10 overall | contours | top contour | range (5-95%) |\n")
    w("|---:|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|\n")
    for k in sorted(scenes):
        s = scenes[k]
        h = s["head"]
        ph = s["ph"]
        n = len(ph)
        mins = minutes * len(s["runs"])
        if not n:
            w(f"| {k} | {h['name']} | {h['tempo']} | {MODES[h['mode']]} | 0 | - | - | - | - | - | - | - | - | silent |\n")
            continue
        rh = Counter(p["rhy"] for p in ph)
        co = Counter(p["con"] for p in ph)
        allnotes = sorted(x for p in ph for x in p["notes"])
        lo, hi = allnotes[int(0.05 * (len(allnotes) - 1))], allnotes[int(0.95 * (len(allnotes) - 1))]
        w(f"| {k} | {h['name']} | {h['tempo']} | {MODES[h['mode']]} | {num(n / mins, 2)} | "
          f"{num(sum(len(p['notes']) for p in ph) / n)} | {pct(s['fresh'] / n)} | {num(median(s['gaps']), 0)} | "
          f"{len(rh)} | {pct(rh.most_common(1)[0][1] / n)} | {pct(sum(rh[r] for r in top10) / n)} | {len(co)} | "
          f"{pct(co.most_common(1)[0][1] / n)} | {lo}-{hi} |\n")

    if sims:
        w("\n## The most alike scenes (Lead rhythms)\n\n| scenes | likeness |\n|---|---:|\n")
        for x, a, b in sims[:8]:
            w(f"| {a} {scenes[a]['head']['name']} and {b} {scenes[b]['head']['name']} | {num(x, 2)} |\n")

    w("\n## The ten most common Lead rhythms, all scenes\n\n"
      "Notes, then onset to onset in sixteenths.\n\n| rhythm | share of all phrases | scenes using it |\n|---|---:|---:|\n")
    for r, c in allrhy.most_common(10):
        used = sum(1 for k in leading if any(p["rhy"] == r for p in scenes[k]["ph"]))
        w(f"| {r[0]} notes: {' '.join(map(str, r[1:])) or '(one note)'} | {pct(c / max(tot, 1))} | {used} |\n")

    w("\n## Sequence and Sequence 2, per scene\n\n"
      "Figures: every run of 8 notes in a row, by onset gaps and intervals. A loop of L notes repeated unchanged gives L figures. "
      "Different figures an hour (mean over runs) and the most common figure's share. Note-level change, not new ideas: "
      "Density thinning a pattern as it plays makes new figures too. STAMPEDE's Sequence 2 holds long notes that send no MIDI "
      "out, so the log can't see them.\n\n"
      "| scene | name | Sequence: figures / hour | Sequence: top figure | Sequence 2: figures / hour | Sequence 2: top figure |\n"
      "|---:|---|---:|---:|---:|---:|\n")
    for k in sorted(scenes):
        s = scenes[k]
        cells = []
        for key in ("seq", "seq2"):
            fp = s[key + "fp"]
            t = sum(fp.values())
            cells += [num(sum(s[key + "dist"]) / len(s[key + "dist"]), 0) if t else "-",
                      pct(fp.most_common(1)[0][1] / t) if t else "silent"]
        w(f"| {k} | {s['head']['name']} | {' | '.join(cells)} |\n")


if __name__ == "__main__":
    main(sys.argv[1:])
