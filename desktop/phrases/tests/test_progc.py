#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The progression checker: the bank passes, each rule catches what it says, every error is listed in one run."""
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import progc  # noqa: E402

def errs(text):
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as f:
        f.write(text)
    progs, e = progc.parse([f.name])
    e2, good = progc.check(progs)
    return e + e2, good

def one(chords, modes="any", extra=""):
    return f"progression t.x-01\n  modes {modes}\n  mood still\n  tempo any\n  chords {chords}\n{extra}"

def main():
    progs, e = progc.parse(progc.BANK)
    e2, good = progc.check(progs)
    assert not e and not e2, e + e2
    assert len(good) >= 80, len(good)
    for name, (idx, _) in progc.MODES.items():   # every seven-note mode has progressions to draw
        n = sum(1 for p in good if p["modes"] >> idx & 1)
        assert n >= 10, (name, n)
    for i, m in enumerate(progc.MOODS):
        assert sum(1 for p in good if p["moods"] >> i & 1) >= 6, m
    # each rule
    assert not errs(one("0 3 4 0"))[0]
    assert any("rule 1" in x for x in errs(one("0 4"))[0])
    assert any("rule 1" in x for x in errs(one("0 1 2 3 4 5 6 1 0"))[0])
    assert any("rule 1" in x for x in errs(one("0 3/4 4/4 5/4 0"))[0])
    assert any("rule 2: the last" in x for x in errs(one("0 3 4"))[0])
    assert any("rule 2: the chord before" in x for x in errs(one("0 3 2 0"))[0])
    assert any("rule 3" in x for x in errs(one("0 3 3 4 0"))[0])
    assert any("rule 4" in x for x in errs(one("0p 3 4 0"))[0])
    assert any("rule 5" in x for x in errs(one("0 6 4 0", "ionian"))[0])   # vii dim in Ionian
    e, g = errs(one("0 6 4 0", "major"))                                   # kept for Mixolydian and Lydian
    assert not e and g[0]["modes"] == (1 << 3 | 1 << 4), g
    assert any("unknown mood" in x for x in errs("progression t.x-01\n  modes any\n  mood sunny\n  tempo any\n  chords 0 3 0\n")[0])
    assert any("chord '9'" in x for x in errs(one("0 9 0"))[0])
    # every problem in one run
    e, _ = errs(one("0 3 3", "ionian") + one("0 4", "any").replace("t.x-01", "t.y-01"))
    assert sum("rule" in x for x in e) >= 3, e
    # the table in the engine is the bank as written
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "prog_bank.h"
        assert subprocess.run([sys.executable, str(HERE.parent / "progc.py"), "build", "--out", str(out)]).returncode == 0
        assert out.read_text() == (HERE.parents[2] / "firmware/src/dsp/prog_bank.h").read_text(), "prog_bank.h is stale"
    print(f"PASS: {len(good)} progressions; every rule; every error in one run; prog_bank.h up to date")

main()
