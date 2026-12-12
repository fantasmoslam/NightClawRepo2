#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The composer: each scene's own phrase families, written by its style model under the bank's rules.

    compose.py --corpus A.tsv [B.tsv ...] --genres PDMX.csv --originality DIR --out DIR [--scenes 0-41] [--seed S]
               [--lead N] [--bass N] [--accomp N] [--drums N] [--jobs J]

For every scene (scenes.py) and part: a style model learned from the scene's own share of the corpus (model.py;
the corpus's files are dealt out among the scenes, so no two learn from the same file), and families written with
it, job by job, each one's forms made the way the hand-written ones are (FORMAT.md):

  idea        written whole by the model: the job's ending (an opening's, statement's, suspension's,
              continuation's and transition's open, an arrival's and withdrawal's closed), the motif's rhythm
              returning in the second bar as often as the scene's dialect has it, every rule kept note by note
  answer      the idea's first half, then the model's own close (the root or the fifth, held a quarter or more)
  restrained  the idea reduced: its notes on the beats (or the half bars), each held to the next
  intense     the idea's opening, then the model's continuation reaching higher, with more notes

Every family is checked by phrasec.py as a hand-written one is, scored (how natural under the scene's model; the
motif's return), dropped if it is a near-copy of one already kept (half its four-note figures shared), shares a
run of seven notes and lengths with any phrase of the corpus (originality.py) or, in a western scene, a run of
seven notes with the western recordings' leads (western/prints.py), and the best N per part kept.
Writes DIR/<nn>-<part>.txt.gz in the bank's format (with 'scene <nn>'), and DIR/<nn>-report.txt.
"""
import csv
import gzip
import hashlib
import io
import math
import multiprocessing as mp
import os
import random
import sys
import zlib

import numpy as np
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import phrasec as P          # noqa: E402
import model as M            # noqa: E402
import scenes as S           # noqa: E402
import originality as O      # noqa: E402
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "western"))
import prints as W           # noqa: E402

WEST_PRINTS = os.path.join(os.path.dirname(HERE), "western", "prints.txt")


def western_prints():
    """the western recordings' lead runs (western/prints.py): a western scene's family may share none"""
    have = set()
    for line in open(WEST_PRINTS):
        if line.strip() and not line.startswith("#") and int(line.split()[0]) == W.RUN:
            have.add(line.split()[1])
    return have


def west_copy(have, toks):
    return any(W.key(r) in have for r in W.runs(W.merged([t[0] for t in toks]), W.RUN))

OPEN, CLOSED = P.OPEN_JOBS, P.CLOSED_JOBS
SPAN = {"lead": 10, "bass": 11, "accomp": 12}
ANSWERS = {   # the jobs each job's families answer (the hand-written bank's commonest)
    "opening": ["statement"], "statement": ["opening"], "suspension": ["statement"],
    "continuation": ["statement"], "arrival": ["continuation"], "transition": ["continuation"],
    "withdrawal": ["arrival"], "answer": ["statement", "opening"],
}
JOB_SHARE = {"lead": {j: (1 if j == "answer" else 3) for j in P.JOBS}}   # (the Lead's answers: a third as many)
OVERSAMPLE = 2.5      # families written for each kept


def sgn(x):
    return (x > 0) - (x < 0)


def stable(s):
    return zlib.crc32(s.encode())


# ------------------------------------------------------------------------------------------------ the rules, live

def owed(hist):
    """the tests the next note must pass after hist (a pitched part): a held note off the chord resolves a step
    down onto it; an off-chord note on beat 1 or 3 not reached by step is left by step"""
    if not hist:
        return []
    pos = sum(t[1] for t in hist[:-1])
    d, ln = hist[-1][0], hist[-1][1]
    prv = hist[-2][0] if len(hist) > 1 else None
    tests = []
    if ln >= P.HELD and not M.on_chord(d):
        tests.append(lambda x, d=d: x == d - 1 and M.on_chord(x))
    if pos % 8 == 0 and not M.on_chord(d) and not (prv is not None and abs(d - prv) == 1):
        tests.append(lambda x, d=d: abs(x - d) == 1)
    return tests


def accept_pitched(part, job, form, higher_than=None):
    closed = form == "answer" or (form == "idea" and job in CLOSED)
    open_ = form == "idea" and job in OPEN

    def ok(hist, pos, t):
        tests = owed(hist)
        if t is M.END:
            if not hist or tests:
                return False
            d, ln = hist[-1][0], hist[-1][1]
            if not M.on_chord(d):
                return False
            if closed and (d % 7 not in (0, 4) or ln < 4):
                return False
            if open_ and d % 7 == 0:
                return False
            if higher_than is not None and max(h[0] for h in hist) <= higher_than:
                return False
            return True
        x = t[0]
        if any(not f(x) for f in tests):
            return False
        degs = [h[0] for h in hist] + [x]
        if max(degs) - min(degs) > SPAN[part] or not -14 <= x <= 14:
            return False
        if part == "lead" and len(hist) >= 2:
            leap = hist[-1][0] - hist[-2][0]
            if abs(leap) >= 3 and sgn(x - hist[-1][0]) == sgn(leap):
                return False
        return True
    return ok


def accept_drums(form, bars=None):
    """a drum form's rules, live: an idea (or any form given bars) ends at that many bars, any other at one or two"""
    def ok(hist, pos, t):
        if t is M.END:
            if not hist:
                return False
            if form == "idea" or bars:
                return pos == 16 * bars
            return pos in (16, 32)
        return pos + t[1] <= 32
    return ok


# ------------------------------------------------------------------------------------------------ forms

def motif_guide(rep, seqp):
    """from the second bar on, the first bar's rhythm returns (weight rep) and often its intervals (seqp)"""
    def g(hist, pos, t):
        if pos < 16 or t is M.END:
            return 1.0
        want = pos % 16
        acc = 0
        for k, h in enumerate(hist):
            if acc == want:
                w = rep if h[1] == t[1] else 1.0
                if seqp != 1.0 and k and hist and t[0] - hist[-1][0] == h[0] - hist[k - 1][0]:
                    w *= seqp
                return w
            acc += h[1]
            if acc > want:
                return 1.0
        return 1.0
    return g


def reductions(idea):
    """the restrained form's candidates: the notes on the beats, on the half bars, every other note; each kept note
    held to the next kept one; the last note always kept"""
    out = []
    for keep in ("beat", "half", "alt"):
        res, pos = [], 0
        for k, t in enumerate(idea):
            on = (pos % 4 == 0) if keep == "beat" else (pos % 8 == 0) if keep == "half" else (k % 2 == 0)
            if on or k == len(idea) - 1 or not res:
                res.append([t[0], 0, False] if len(t) == 3 and isinstance(t[0], int) else [t[0], 0, t[2]])
            res[-1][1] += t[1]
            pos += t[1]
        res = [tuple(x) for x in res]
        if 2 <= len(res) < len(idea):
            out.append(res)
    return out


def tok_str(part, t):
    if part == "drums":
        return f"{t[0]}/{t[1]}{'>' if t[2] else ''}"
    return f"{t[0]}/{t[1]}{'.' if t[2] else ''}"


def strs_of(part, toks, rng, dial):
    """a form's tokens as the bank writes them: a Lead form over two bars takes a breath after its middle's longest
    note; the Lead's accents (on a beat), shorts (a note of a quarter or less, not the last), slurs and scoops at
    the dialect's rates (never a slur on a short or breathing note, nor a scoop on a short one), as the
    hand-written Lead families have them"""
    out = [tok_str(part, t) for t in toks]
    if part != "lead":
        return out
    breath = None
    if sum(t[1] for t in toks) > 32:
        pos = 0
        for k, t in enumerate(toks[:-1]):
            pos += t[1]
            if 12 <= pos <= 48 and t[1] > 1 and (breath is None or t[1] > toks[breath][1]):
                breath = k
        if breath is None:
            return None
    pos = 0
    for k in range(len(out)):
        at, pos = pos, pos + toks[k][1]
        if toks[k][0] is None:                   # (a rest)
            continue
        short = toks[k][2]
        if not short and k + 1 < len(out) and k != breath and 2 <= toks[k][1] <= 4 and rng.random() < dial["short"]:
            out[k] += "."
            short = True
        if at % 4 == 0 and rng.random() < dial["accent"]:
            out[k] += ">"
        if short:
            continue
        if k != breath and k + 1 < len(out) and rng.random() < dial["slur"]:
            out[k] += "~"
        elif k and rng.random() < dial["scoop"]:
            out[k] += "^"
    if breath is not None:
        out[breath] += ","
    return out


def family_forms(md, rng, part, job, dial, target):
    """one family's forms as token lists, or None"""
    maxlen, maxent = P.MAX_LEN[part], P.MAX_ENTRIES[part] - (1 if part == "lead" else 0)
    if part == "drums":
        bars = 1 if target <= 16 else 2
        idea = M.sample(md, rng, accept_drums("idea", bars), temp=dial["temp"], maxlen=32, maxent=maxent,
                        guide=motif_guide(dial["rep"], 1.0))
        if not idea:
            return None
        fill = bars if job == "transition" else None      # (a fill's forms all end its window: the idea's length)
        rs = reductions(idea)
        restr = rs[0] if rs else None
        ans = M.sample(md, rng, accept_drums("answer", fill), start=idea[:max(1, len(idea) // 2)], temp=dial["temp"],
                       maxlen=32, maxent=maxent)
        dense = lambda h, p, t: 1.0 if t is M.END else (2.5 if t[1] <= 2 else 1.0)
        inten = None
        for _ in range(6):
            x = M.sample(md, rng, accept_drums("intense", fill), start=idea[:max(1, len(idea) // 3)],
                         temp=dial["temp"] * 1.15, maxlen=32, maxent=maxent, guide=dense)
            if x and len(x) > len(idea):
                inten = x
                break
        if not (ans and restr and inten):
            return None
        return dict(idea=idea, answer=ans, restrained=restr, intense=inten)
    guide = motif_guide(dial["rep"], dial["seq"])
    idea = M.sample(md, rng, accept_pitched(part, job, "idea"), temp=dial["temp"], maxlen=min(maxlen, target),
                    maxent=maxent, guide=guide)
    if not idea or len(idea) < (4 if part == "lead" else 3) or sum(t[1] for t in idea) < 8:
        return None
    cut = max(2, (len(idea) + 1) // 2)
    ans = None
    for _ in range(4):
        ans = M.sample(md, rng, accept_pitched(part, job, "answer"), start=idea[:cut], temp=dial["temp"],
                       maxlen=maxlen, maxent=maxent)
        if ans and ans != idea:
            break
        ans = None
    top = max(t[0] for t in idea)
    inten = None
    for _ in range(4):
        start = idea[:max(2, len(idea) - 2)]
        x = M.sample(md, rng, accept_pitched(part, job, "intense", higher_than=top if rng.random() < 0.6 else None),
                     start=start, temp=dial["temp"] * 1.1, maxlen=maxlen, maxent=maxent,
                     guide=lambda h, p, t: 1.0 if t is M.END else (2.0 if t[0] >= top else 1.0))
        if x and (len(x) > len(idea) or max(t[0] for t in x) > top) and x != idea:
            inten = x
            break
    if not ans or not inten:
        return None
    return dict(idea=idea, answer=ans, restrained=reductions(idea), intense=inten)


def checked(fam_base, forms_tok, part, rng, dial):
    """the family with the first restrained candidate the checker passes, or None"""
    rest = forms_tok["restrained"]
    cands = rest if part != "drums" else [rest]
    for r in cands:
        forms = {}
        ok = True
        for k, toks in (("idea", forms_tok["idea"]), ("answer", forms_tok["answer"]), ("restrained", r),
                        ("intense", forms_tok["intense"])):
            s = strs_of(part, toks, rng, dial)
            if s is None:
                ok = False
                break
            forms[k] = (s, "gen")
        if not ok:
            continue
        fam = dict(fam_base, forms=forms)
        if not P.check([fam]):
            return fam, r
    return None, None


# ------------------------------------------------------------------------------------------------ corpus

def styles_of(genres_csv):
    out = {}
    if not genres_csv:
        return out
    with open(genres_csv) as f:
        for r in csv.DictReader(f):
            base = os.path.basename(r["mid"])
            gs = [g for g in r["genres"].split("-") if g in S.GENRE_STYLE]
            out[base] = S.GENRE_STYLE[gs[0]] if gs else "other"
    return out


def songs_of(phrases, lakh_ids=None):
    """the files that are one song, so that no two scenes learn from it:
    - the Lakh files matched to the same recording (lakh_ids, the Lakh Pianoroll Dataset's matched_ids.txt: a
      file's md5 and its Million Song Dataset track), unless fifty files or more match it (a loose match, not a
      song); a hundred files at most to a song;
    - any two files that share three long pitched phrases (sixteen notes or more on four degrees or more, alike to
      the last mark, that no more than three files have), at least three in ten of either's: the same tune in two
      editions. Joined so, a song is a dozen files at most, since a chain of likenesses is not one tune.
    A file's song is the first of its group (as read)"""
    up = {}

    def find(x):
        while up.get(x, x) != x:
            up[x] = up.get(up[x], up[x])
            x = up[x]
        return x

    many = Counter()

    def join(a, b, cap=None):
        a, b = find(a), find(b)
        if a == b or (cap and many[a] + many[b] + 2 > cap):
            return
        lo, hi = min(a, b), max(a, b)
        up[hi] = lo
        many[lo] += many[hi] + 1

    order = {}
    for (key, part) in phrases:
        order.setdefault(key, len(order))
    if lakh_ids:
        by_md5 = {key[1][:-4]: key for key in order if key[0] == "lakh"}
        pairs = []
        with open(lakh_ids) as f:
            for line in f:
                c = line.split()
                if len(c) == 2 and c[0] in by_md5:
                    pairs.append((order[by_md5[c[0]]], c[1]))
        held = Counter(t for _, t in pairs)
        track = {}
        for k, t in pairs:
            if held[t] > 50:                     # (a recording fifty files match is a loose match, not a song)
                continue
            if t in track:
                join(k, track[t], cap=100)
            else:
                track[t] = k
    holders, longs = defaultdict(set), Counter()
    for (key, part), ts in phrases.items():
        if part == "drums":                      # (a beat is any song's)
            continue
        k = order[key]
        for t in set(ts):
            if t.count(" ") >= 15 and len({x.split("/")[0] for x in t.split()}) >= 4:
                h = hashlib.blake2b((part + t).encode(), digest_size=8).digest()
                longs[k] += 1
                if len(holders[h]) < 4:
                    holders[h].add(k)
    shared = Counter()
    for ks in holders.values():
        if 2 <= len(ks) <= 3:                    # (a phrase many files have is a commonplace, not a song)
            ks = sorted(ks)
            for i in range(len(ks)):
                for j in range(i + 1, len(ks)):
                    shared[(ks[i], ks[j])] += 1
    for (a, b), n in shared.items():
        if n >= 3 and n >= 0.3 * min(longs[a], longs[b]):
            join(a, b, cap=12)
    keys = list(order)
    return {key: keys[find(order[key])] for key in keys}


def deal(files, scenes, seed, drums=False, size=None, song=None):
    """each file to one scene, drawn by how well it suits each (its style's weight in the scene, its mode's kind,
    its tempo). The scenes' suitabilities are scaled (Sinkhorn's balancing) until every scene expects a like share
    of the phrases (size: a file's phrases), as far as the files that suit a scene at all allow. The files of one
    song (song: a file's song, songs_of) are dealt together, by their phrases' summed suitability. The drums are
    dealt on their own (drums=True): drum parts are fewer, so every style's may go to any scene, its own styles'
    three times as likely, and the mode doesn't count"""
    keys = list(files)
    aff = []
    for key in keys:
        style, minor, bpm = files[key]
        row = []
        for sc in scenes:
            name, tempo, mode, _, w = sc
            a = 1.0 + 3.0 * w.get(style, 0.0) if drums else w.get(style, 0.0)
            if a and not drums:
                a *= 1.0 if (mode in S.MINOR) == bool(minor) else 0.3
            if a and bpm and bpm != 120:          # (120: often a score's default, not its tempo)
                a *= math.exp(-abs(math.log(bpm / tempo)))
            row.append(a)
        aff.append(row)
    if not aff:
        return {}
    A = np.array(aff)
    m = np.array([float(size.get(k, 1)) if size else 1.0 for k in keys])
    if song:
        heads = {}
        for i, key in enumerate(keys):
            heads.setdefault(song.get(key, key), []).append(i)
        groups = list(heads.values())
        A = np.array([(A[g] * m[g, None]).sum(axis=0) / m[g].sum() for g in groups])
        m = np.array([m[g].sum() for g in groups])
        members = [[keys[i] for i in g] for g in groups]
        keys = [ks[0] for ks in members]
    else:
        members = [[k] for k in keys]
    goal = m.sum() / len(scenes)
    c = np.ones(len(scenes))
    for _ in range(200):
        w = A * c
        s = w.sum(axis=1, keepdims=True)
        s[s == 0] = 1.0
        got = ((w / s) * m[:, None]).sum(axis=0)
        f = np.where(got > 0, goal / np.maximum(got, 1e-12), 1.0)
        if np.abs(f - 1).max() < 1e-3:
            break
        c *= f ** 0.5                         # (half steps: a scene few files suit can't swing the rest)
        c /= c.max()
    out = {}
    for key, ks, row in zip(keys, members, A * c):
        s = row.sum()
        if not s:
            continue
        x = random.Random(stable(f"{seed}:{drums}:{key[0]}:{key[1]}")).random() * s
        j = int(np.flatnonzero(row)[-1])
        for i, pj in enumerate(row):
            x -= pj
            if x <= 0:
                j = i
                break
        for k in ks:
            out[k] = j
    return out


def read_corpus(paths, styles):
    """phrases by (source, file) and part; the files' style, mode kind and tempo"""
    phrases, files = defaultdict(list), {}
    for path in paths:
        with open(path) as f:
            for line in f:
                c = line.rstrip("\n").split("\t")
                if len(c) < 8:
                    continue
                src, fn, part, meter, bpm, minor = c[:6]
                key = (src, fn)
                if key not in files:
                    st = styles.get(fn) or S.SOURCE_STYLE.get(src, "other")
                    files[key] = (st, int(minor), int(bpm))
                phrases[(key, part)].append(c[7])
    return phrases, files


# ------------------------------------------------------------------------------------------------ one scene

def keys_of(fam):
    """what phrasec.py's check holds unique within a scene (and against the hand-written bank): the idea's rhythm
    and contour, and every form"""
    ts = fam["ts"]
    idea = (fam["part"], P.rhythm(ts["idea"]),
            tuple(x[2] for x in P.notes_of(ts["idea"])) if fam["part"] == "drums" else P.contour(ts["idea"]))
    return idea, [(fam["part"], tuple(t)) for t in ts.values()]


def hand_keys(part):
    fams, errs = P.parse(sorted(__import__("glob").glob(os.path.join(os.path.dirname(HERE), "bank", "*.txt"))))
    P.check(fams)
    ideas, forms = set(), set()
    for f in fams:
        if f["part"] == part and "ts" in f:
            i, fs = keys_of(f)
            ideas.add(i)
            forms.update(fs)
    return ideas, forms

def figures(toks):
    return frozenset(tuple((t[0] - toks[i][0] if isinstance(t[0], int) else t[0], t[1]) for t in toks[i:i + 4])
                     for i in range(len(toks) - 3))


def dialect(k, seed):
    r = random.Random(stable(f"dialect:{seed}:{k}"))
    return dict(temp=0.8 + 0.35 * r.random(), rep=1.0 + 4.0 * r.random(), seq=1.0 + 2.5 * r.random(),
                slur=0.02 + 0.15 * r.random(), scoop=0.06 * r.random() ** 2,
                short=0.02 + 0.08 * r.random(), accent=0.01 + 0.05 * r.random())


def lengths(part, tempo, r):
    """a form's length target in sixteenths: shorter phrases in the slow scenes"""
    if part == "drums":
        return r.choice([16, 32, 32])
    if part == "lead":
        return r.choice([16, 24, 32, 32] if tempo < 80 else [24, 32, 48, 64] if tempo > 112 else [16, 32, 32, 48, 64])
    return r.choice([16, 32, 32, 64])


def scene_part(args):
    k, part, texts, want, seed, orig_dir = args
    name, tempo, mode, _, _ = S.SCENES[k]
    seven = mode in S.SEVEN
    md = M.Model(part)
    for t in texts:
        md.add(M.parse_tokens(part, t.split()))
    rng = random.Random(stable(f"compose:{seed}:{k}:{part}"))
    dial = dialect(k, seed)
    orig = O.Index.load(orig_dir, part) if orig_dir else None
    west = western_prints() if "western" in S.moods(S.SCENES[k]) and part != "drums" else None
    shares = JOB_SHARE.get(part, {j: 1 for j in P.JOBS})
    tot = sum(shares.values())
    kept, report = [], Counter()
    used_ideas, used_forms = hand_keys(part)
    for job in P.JOBS:
        n_job = max(1, round(want * shares[job] / tot))
        cands, tries = [], 0
        while len(cands) < n_job * OVERSAMPLE and tries < n_job * OVERSAMPLE * 40:
            tries += 1
            ft = family_forms(md, rng, part, job, dial, lengths(part, tempo, rng))
            if not ft:
                report["unwritten"] += 1
                continue
            base = dict(id=f"{part}.{job}.s{k:02d}-{len(cands):04d}-00", where=f"scene {k}", part=part, job=job,
                        moods=S.moods(S.SCENES[k]), tempos=[S.band(tempo)], answers=ANSWERS[job],
                        scales="7" if seven else "all", scene=k)
            fam, r = checked(base, ft, part, rng, dial)
            if not fam:
                report["rule"] += 1
                continue
            if orig and any(orig.copies(t) for t in (ft["idea"], ft["answer"], r, ft["intense"])):
                report["copy"] += 1
                continue
            if west and any(west_copy(west, t) for t in (ft["idea"], ft["answer"], r, ft["intense"])):
                report["western copy"] += 1
                continue
            score = md.logp(ft["idea"]) + 0.5 * md.logp(ft["answer"])
            cands.append((score, fam, figures(ft["idea"])))
        cands.sort(key=lambda c: -c[0])
        got = []
        for score, fam, fg in cands:
            if len(got) >= n_job:
                break
            ik, fks = keys_of(fam)
            if ik in used_ideas or any(x in used_forms for x in fks):
                report["same"] += 1
                continue
            if fg and any(len(fg & g) / len(fg | g) > 0.5 for _, _, g in got):
                report["near"] += 1
                continue
            used_ideas.add(ik)
            used_forms.update(fks)
            got.append((score, fam, fg))
        for i, (score, fam, _) in enumerate(got):
            fam["id"] = f"{part}.{job}.s{k:02d}-{i:04d}-00"
            kept.append((score, fam))
        report[f"kept {job}"] = len(got)
    return k, part, kept, report, md.n


def write(dirn, k, part, kept):
    path = os.path.join(dirn, f"{k:02d}-{part}.txt.gz")
    name = S.SCENES[k][0]
    with gzip.GzipFile(path, "wb", mtime=0) as raw, io.TextIOWrapper(raw, encoding="utf-8") as f:   # (mtime 0: the
                                                  # same families write the same bytes)
        f.write(f"# {name}'s own {part} families, written by desktop/phrases/corpus/compose.py from its share of the\n"
                f"# corpus. Generated: change the composer and write them again, don't edit by hand.\n\n")
        for score, fam in kept:
            f.write(f"family {fam['id']}\n  part     {part}\n  job      {fam['job']}\n  scene    {k}\n"
                    f"  mood     {' '.join(fam['moods'])}\n  tempo    {' '.join(fam['tempos'])}\n")
            if fam["answers"]:
                f.write(f"  answers  {' '.join(fam['answers'])}\n")
            if fam["scales"] == "7":
                f.write("  scales   7\n")
            for form in ("idea", "answer", "restrained", "intense"):
                f.write(f"  {form:<11} {' '.join(fam['forms'][form][0])}\n")
            f.write("\n")
    return path


def shares_of(corpus, genres, lakh_ids, seed):
    """each scene's own share of the corpus: its phrases by (scene, part)"""
    phrases, files = read_corpus(corpus, styles_of(genres))
    size, drum_size = Counter(), Counter()
    for (key, part), ts in phrases.items():
        (drum_size if part == "drums" else size)[key] += len(ts)
    song = songs_of(phrases, lakh_ids)
    owner = deal(files, S.SCENES, seed, size=size, song=song)
    drum_files = {key: files[key] for key in drum_size}
    drum_owner = deal(drum_files, S.SCENES, seed, drums=True, size=drum_size, song=song)
    mine = defaultdict(list)
    for (key, part), ts in phrases.items():
        own = drum_owner if part == "drums" else owner
        if key in own:
            mine[(own[key], part)].extend(ts)
    return mine


def main(argv):
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--corpus", nargs="+", required=True)
    ap.add_argument("--genres")
    ap.add_argument("--originality")
    ap.add_argument("--lakh-ids")
    ap.add_argument("--out", required=True)
    ap.add_argument("--scenes", default=f"0-{len(S.SCENES) - 1}")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    ap.add_argument("--parts", default=",".join(P.PARTS),
                    help="the parts to write (comma separated); the others' files are left as they are")
    for part, n in (("lead", 1000), ("bass", 500), ("accomp", 500), ("drums", 300)):
        ap.add_argument(f"--{part}", type=int, default=n)
    a = ap.parse_args(argv)
    parts = a.parts.split(",")
    if any(p not in P.PARTS for p in parts):
        ap.error(f"--parts: one of {', '.join(P.PARTS)}")
    lo, hi = (int(x) for x in a.scenes.split("-")) if "-" in a.scenes else (int(a.scenes),) * 2
    os.makedirs(a.out, exist_ok=True)
    mine = shares_of(a.corpus, a.genres, a.lakh_ids, a.seed)
    work = [(k, part, mine[(k, part)], getattr(a, part), a.seed, a.originality)
            for k in range(lo, hi + 1) for part in P.PARTS if part in parts]
    work.sort(key=lambda w: -len(w[2]))
    with mp.Pool(a.jobs) as pool:
        for k, part, kept, report, n in pool.imap_unordered(scene_part, work):
            write(a.out, k, part, kept)
            with open(os.path.join(a.out, f"{k:02d}-report.txt"), "a") as f:
                f.write(f"{part}: learned from {n} phrases; " + ", ".join(f"{x} {c}" for x, c in sorted(report.items())) + "\n")
            print(f"scene {k:2d} {S.SCENES[k][0]:<16} {part:<6} {len(kept):5d} families from {n} phrases", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
