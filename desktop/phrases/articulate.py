#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A first articulation for families written without it: marks a pitched form by the conventions a player would
use, and keeps every mark already written. Run once over a bank file, then read and edit the result by hand; the
checker (phrasec.py check) has the last word.

    articulate.py desktop/phrases/bank/lead.txt [--dry]

- `~` slur: a note joined to the next by a step (one degree), neither of them held a half note or longer, no rest
  between, the next not short; the line sings. Leaps and repeated notes get their own attack.
- `.` short: a repeated note of a quarter or less (the next the same degree), and in fast, tense or wild families a
  note of an eighth or less before a rest or a leap; a figure that bites.
- `^` scoop: at most one a form, in still, searching, dark or grand families not only for fast tempos: the first note
  a half note or longer reached from below by a step or a third; the voice leans into it.
- `>` accent: in grand, wild or tense families, the intense form's top note when it lands on a beat and is held a
  quarter or longer, once.
"""
import re
import sys

TOK = re.compile(r"^(r|-?\d+)/(\d+)([.>~^,]*)$")
FORMS = ("idea", "answer", "restrained", "intense", "short", "long")


def mark_form(form, toks, moods, tempo):
    notes = []
    for i, t in enumerate(toks):
        m = TOK.match(t)
        if not m:
            return toks
        notes.append([m[1], int(m[2]), set(m[3]), i])
    fast = "fast" in tempo and "slow" not in tempo
    bite = fast or moods & {"tense", "wild"}
    lyric = moods & {"still", "searching", "dark", "grand"} and tempo != {"fast"}
    pitched = [n for n in notes if n[0] != "r"]

    def nxt(k):                                   # the entry after k, and whether a rest comes between
        return notes[k + 1] if k + 1 < len(notes) else None
    for k, n in enumerate(notes):
        if n[0] == "r":
            continue
        after = nxt(k)
        if after is None:
            continue
        if after[0] == "r":
            if bite and n[1] <= 2 and not n[2] & {"~", ","}:
                n[2].add(".")
            continue
        d, e = int(n[0]), int(after[0])
        if d == e and n[1] <= 4 and not n[2] & {"~", ","}:
            n[2].add(".")
        elif bite and n[1] <= 2 and abs(e - d) >= 3 and not n[2] & {"~", ","}:
            n[2].add(".")
    for k, n in enumerate(notes):                 # slurs after shorts: a short note is never slurred
        after = nxt(k)
        if n[0] == "r" or after is None or after[0] == "r" or n[2] & {".", ","}:
            continue
        if abs(int(after[0]) - int(n[0])) == 1 and n[1] < 8 and after[1] < 8 and "." not in after[2]:
            n[2].add("~")
    if lyric:
        for j in range(1, len(pitched)):
            a, b = pitched[j - 1], pitched[j]
            if b[1] >= 8 and "." not in b[2] and 1 <= int(b[0]) - int(a[0]) <= 2 and a[3] + 1 == b[3] and not any("^" in x[2] for x in pitched):
                b[2].add("^")
                break
    if form == "intense" and moods & {"grand", "wild", "tense"} and not any(">" in x[2] for x in pitched):
        at, top = 0, None
        for n in notes:
            if n[0] != "r" and n[1] >= 4 and at % 4 == 0 and (top is None or int(n[0]) > int(top[0])):
                top = n
            at += n[1]
        if top is not None:
            top[2].add(">")
    order = ".>~^,"
    return [f"{n[0]}/{n[1]}{''.join(c for c in order if c in n[2])}" for n in notes]


def main(argv):
    path, dry = argv[0], "--dry" in argv
    lines = open(path).read().split("\n")
    moods, tempo, part, changed = set(), {"any"}, "", 0
    for i, line in enumerate(lines):
        w = line.split()
        if not w:
            continue
        if w[0] == "family":
            moods, tempo, part = set(), {"any"}, ""
        elif w[0] == "part":
            part = w[1]
        elif w[0] == "mood":
            moods = set(w[1:])
        elif w[0] == "tempo":
            tempo = set(w[1:])
        elif w[0] in FORMS and part != "drums":
            new = mark_form(w[0], w[1:], moods, tempo)
            if new != w[1:]:
                changed += sum(a != b for a, b in zip(new, w[1:]))
                lines[i] = line[:line.index(w[1])] + " ".join(new)
    if not dry:
        open(path, "w").write("\n".join(lines))
    print(f"{changed} notes marked")


if __name__ == "__main__":
    main(sys.argv[1:])
