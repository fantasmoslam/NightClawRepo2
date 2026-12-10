# SPDX-License-Identifier: GPL-3.0-only
"""The style model: a variable-order Markov model over a part's phrases, read from the corpus (extract.py), and
the constrained sampler the composer writes with (Pachet's Markov constraints, in the small: the rules are kept
while a line is written, not only checked after).

A token is one entry of a form as the bank writes it: (degree, length, short) for a pitched part, (hit, length)
for the drums, with END closing a phrase. A context is the onset's place in the bar (sixteenths, mod 16) and up to
ORDER tokens before it. Writing backs off from the longest context that still branches (at least BRANCH different
continuations, so a run is never copied from one source by having nowhere else to go) to shorter ones.
"""
import math
import random
from collections import Counter, defaultdict

END = ("END",)
ORDER = 4
BRANCH = 3
CHORD = {0, 2, 4}


def on_chord(d):
    return d % 7 in CHORD


def parse_tokens(part, words):
    out = []
    for w in words:
        d, rest = w.split("/", 1)
        mk = ""
        while rest and not rest[-1].isdigit():
            mk = rest[-1] + mk
            rest = rest[:-1]
        ln = int(rest)
        if part == "drums":
            out.append((d, ln, ">" in mk))
        else:
            out.append((int(d), ln, "." in mk))
    return out


class Model:
    def __init__(self, part, order=ORDER):
        self.part, self.order = part, order
        self.tab = [defaultdict(Counter) for _ in range(order + 1)]
        self.n = 0

    def add(self, toks):
        pos, hist = 0, []
        for t in list(toks) + [END]:
            for k in range(self.order + 1):
                if k > len(hist):
                    break
                self.tab[k][(pos % 16,) + tuple(hist[len(hist) - k:])][t] += 1
            if t is END:
                break
            hist.append(t)
            pos += t[1]
        self.n += 1

    def choices(self, pos, hist):
        """the continuations of the longest branching context, as (token, weight)"""
        for k in range(min(self.order, len(hist)), -1, -1):
            c = self.tab[k].get((pos % 16,) + tuple(hist[len(hist) - k:]))
            if c and (len(c) >= BRANCH or k == 0):
                return c, k
        return Counter(), -1

    def logp(self, toks):
        """mean log probability per token under order-2 contexts (backing off): how natural a line is"""
        pos, hist, s = 0, [], 0.0
        toks = list(toks) + [END]
        for t in toks:
            p = None
            for k in range(min(2, len(hist)), -1, -1):
                c = self.tab[k].get((pos % 16,) + tuple(hist[len(hist) - k:]))
                if c and c[t]:
                    p = c[t] / sum(c.values()) * (0.6 ** (2 - k))
                    break
            s += math.log(p if p else 1e-6)
            if t is END:
                break
            hist.append(t)
            pos += t[1]
        return s / len(toks)


def sample(model, rng, accept, start=(), temp=1.0, tries=60, maxlen=64, maxent=16, guide=None):
    """one phrase written token by token: accept(state, token) says whether a token may come next (the rules kept
    while writing; END included); guide(state, token) optionally reweights (the motif's rhythm, a sequence).
    start: tokens already written (an answer's opening). None after tries dead ends."""
    for _ in range(tries):
        hist = list(start)
        pos = sum(t[1] for t in hist)
        ok = True
        while True:
            c, k = model.choices(pos, hist)
            cand = []
            for t, w in c.items():
                if t is not END and (pos + t[1] > maxlen or len(hist) >= maxent):
                    continue
                if not accept(hist, pos, t):
                    continue
                if guide:
                    w *= guide(hist, pos, t)
                if w > 0:
                    cand.append((t, w ** (1.0 / temp)))
            if not cand:
                # back off once more: the shortest contexts, before giving up on this try
                c0 = model.tab[0].get((pos % 16,), Counter())
                cand = [(t, w ** (1.0 / temp)) for t, w in c0.items()
                        if (t is END or (pos + t[1] <= maxlen and len(hist) < maxent)) and accept(hist, pos, t)]
                if not cand:
                    ok = False
                    break
            tot = sum(w for _, w in cand)
            x = rng.random() * tot
            for t, w in cand:
                x -= w
                if x <= 0:
                    break
            if t is END:
                break
            hist.append(t)
            pos += t[1]
        if ok and len(hist) > len(start):
            return hist
    return None
