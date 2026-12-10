#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""No tune copied: every run of seven notes of every phrase in the corpus, as its six intervals (scale steps) and
six note lengths, kept as 64-bit hashes; a generated form that shares one is a copy and is not kept. Intervals and
lengths together are a tune's fingerprint: the same steps in another rhythm, or the same rhythm on other steps,
are not that tune. A drum part's run is twelve hits (their kinds and eleven lengths): a beat of seven hits is
everyone's (seven in ten of the drum families written were refused at seven), a bar of twelve is a recording's.

    originality.py make OUT_DIR CORPUS.tsv...     writes OUT_DIR/<part>.npy (sorted hashes)

The hashes stay with the corpus, outside the repository.
"""
import hashlib
import os
import sys

import numpy as np

RUN = 7
DRUM_RUN = 12


def run_of(toks):
    return RUN if not toks or isinstance(toks[0][0], int) else DRUM_RUN


def key(toks, i):
    w = toks[i:i + run_of(toks)]
    if isinstance(w[0][0], int):
        sig = tuple(b[0] - a[0] for a, b in zip(w, w[1:])) + tuple(t[1] for t in w[:-1])
    else:
        sig = tuple(t[0] for t in w) + tuple(t[1] for t in w[:-1])
    return int.from_bytes(hashlib.blake2b(repr(sig).encode(), digest_size=8).digest(), "little")


def runs(toks):
    return [key(toks, i) for i in range(len(toks) - run_of(toks) + 1)]


class Index:
    def __init__(self, arr):
        self.arr = arr

    @classmethod
    def load(cls, dirn, part):
        p = os.path.join(dirn, f"{part}.npy")
        return cls(np.load(p, mmap_mode="r")) if os.path.exists(p) else None

    def copies(self, toks):
        ks = runs(toks)
        if not ks:
            return False
        q = np.array(ks, dtype=np.uint64)
        at = np.searchsorted(self.arr, q)
        at[at >= len(self.arr)] = len(self.arr) - 1 if len(self.arr) else 0
        return bool(len(self.arr) and (self.arr[at] == q).any())


def main(argv):
    if len(argv) < 3 or argv[0] != "make":
        sys.stderr.write(__doc__)
        return 2
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import model as M
    out = argv[1]
    os.makedirs(out, exist_ok=True)
    acc = {}
    for path in argv[2:]:
        with open(path) as f:
            for line in f:
                c = line.rstrip("\n").split("\t")
                if len(c) < 8:
                    continue
                toks = M.parse_tokens(c[2], c[7].split())
                if len(toks) >= run_of(toks):
                    acc.setdefault(c[2], []).extend(runs(toks))
    for part, ks in acc.items():
        a = np.unique(np.array(ks, dtype=np.uint64))
        np.save(os.path.join(out, f"{part}.npy"), a)
        print(f"{part}: {len(a)} runs")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
