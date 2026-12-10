#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""How many distinct families a scene's model can write: compose.py's writing, checks and keeping, without its
counts, run until new families stop coming.

    saturation.py --corpus A.tsv [...] --genres PDMX.csv --lakh-ids matched_ids.txt --originality DIR
                  --scenes 0,9,19 [--parts lead,bass,accomp,drums] [--tries N] [--jobs J] [--seed S]

For each scene and part, job by job: families are written and checked as compose.py writes them (phrasec's
rules, no seven-note run of the corpus, none of the western recordings' in a western scene), and each is kept if
it is distinct from those kept so far (not the same idea or form, not half its four-note figures shared with one
kept). Every 1,000 tries the counts so far are printed: tries, families that pass, families kept. A job stops when
the last 2,000 families that passed added fewer than one in ten new, or at N tries a job (default 60,000).

The yield is the share of passing families that are new. compose.py keeps the most natural of 2.5 written per
family kept, so a part's bank is sized to where the yield, measured so, is still high.
"""
import os
import random
import sys
import multiprocessing as mp
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import compose as C          # noqa: E402

P, M, S, O = C.P, C.M, C.S, C.O

WINDOW = 2000
FLOOR = 0.1


def one(args):
    k, part, texts, seed, orig_dir, cap = args
    name, tempo, mode, _, _ = S.SCENES[k]
    seven = mode in S.SEVEN
    md = M.Model(part)
    for t in texts:
        md.add(M.parse_tokens(part, t.split()))
    rng = random.Random(C.stable(f"saturation:{seed}:{k}:{part}"))
    dial = C.dialect(k, seed)
    orig = O.Index.load(orig_dir, part) if orig_dir else None
    west = C.western_prints() if "western" in S.moods(S.SCENES[k]) and part != "drums" else None
    used_ideas, used_forms = C.hand_keys(part)
    rows = []
    total = Counter()
    for job in P.JOBS:
        by_fig = defaultdict(list)        # (a figure: the kept families that have it)
        figs = []
        tries = passed = kept = 0
        recent = []
        while tries < cap:
            tries += 1
            ft = C.family_forms(md, rng, part, job, dial, C.lengths(part, tempo, rng))
            if ft:
                base = dict(id=f"{part}.{job}.s{k:02d}-0000-00", where=f"scene {k}", part=part, job=job,
                            moods=S.moods(S.SCENES[k]), tempos=[S.band(tempo)], answers=C.ANSWERS[job],
                            scales="7" if seven else "all", scene=k)
                fam, r = C.checked(base, ft, part, rng, dial)
                if fam and not (orig and any(orig.copies(t) for t in (ft["idea"], ft["answer"], r, ft["intense"]))) \
                        and not (west and any(C.west_copy(west, t) for t in (ft["idea"], ft["answer"], r, ft["intense"]))):
                    passed += 1
                    ik, fks = C.keys_of(fam)
                    new = ik not in used_ideas and not any(x in used_forms for x in fks)
                    fg = C.figures(ft["idea"])
                    if new and fg:
                        share = Counter(i for g in fg for i in by_fig[g])
                        new = not any(n / len(fg | figs[i]) > 0.5 for i, n in share.items())
                    if new:
                        used_ideas.add(ik)
                        used_forms.update(fks)
                        for g in fg:
                            by_fig[g].append(len(figs))
                        figs.append(fg)
                        kept += 1
                    recent.append(new)
                    if len(recent) > WINDOW:
                        recent.pop(0)
            if tries % 1000 == 0:
                rows.append((job, tries, passed, kept))
            if len(recent) == WINDOW and sum(recent) < FLOOR * WINDOW:
                break
        if tries % 1000:
            rows.append((job, tries, passed, kept))
        total["tries"] += tries
        total["passed"] += passed
        total["kept"] += kept
    return k, part, rows, total, md.n


def main(argv):
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--corpus", nargs="+", required=True)
    ap.add_argument("--genres")
    ap.add_argument("--lakh-ids")
    ap.add_argument("--originality")
    ap.add_argument("--scenes", required=True)
    ap.add_argument("--parts", default=",".join(P.PARTS))
    ap.add_argument("--tries", type=int, default=60000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    a = ap.parse_args(argv)
    mine = C.shares_of(a.corpus, a.genres, a.lakh_ids, a.seed)
    work = [(int(k), part, mine[(int(k), part)], a.seed, a.originality, a.tries)
            for k in a.scenes.split(",") for part in a.parts.split(",")]
    work.sort(key=lambda w: -len(w[2]))
    with mp.Pool(a.jobs) as pool:
        for k, part, rows, total, n in pool.imap_unordered(one, work):
            print(f"scene {k:2d} {S.SCENES[k][0]:<16} {part:<6} from {n:6d} phrases: {total['kept']:6d} kept of "
                  f"{total['passed']:6d} passing, {total['tries']:7d} tries", flush=True)
            for job, tries, passed, kept in rows:
                print(f"  {k} {part} {job} {tries} {passed} {kept}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
