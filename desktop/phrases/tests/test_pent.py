#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The engine's five-note reading (firmware/src/dsp/phrase_pent.h) against the checker's (phrasec.pent_map), note for
note: every form of the bank and the fixtures, and 4000 random lines (steps, leaps, repeats), through both pentatonic
scales, and six- and four-note ones, on every chord root.
    python3 desktop/phrases/tests/test_pent.py"""
import glob
import os
import random
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import phrasec  # noqa: E402

ROOT = os.path.join(HERE, "..", "..", "..")
GONE = -32768
# both pentatonic scales (the checker's), and scales a player might set up from them: six notes (blues-less
# hexatonics within each parent) and four
SCALES = list(phrasec.PENTS.values()) + [([0, 2, 4, 5, 7, 9], phrasec.MODES["Ionian"]),
                                          ([0, 2, 3, 5, 7, 10], phrasec.MODES["Aeolian"]),
                                          ([0, 3, 7, 10], phrasec.MODES["Aeolian"]), ([0, 4, 7, 9], phrasec.MODES["Ionian"])]


def lines():
    files = sorted(glob.glob(os.path.join(HERE, "..", "bank", "*.txt"))) + [os.path.join(HERE, "good.txt")]
    fams, errs = phrasec.parse(files)
    if errs:
        sys.exit("\n".join(errs))
    out = []
    for f in fams:
        if f["part"] == "drums":
            continue
        for toks, _ in f["forms"].values():
            degs = [int(t.split("/")[0]) for t in toks if not t.startswith("r/")]
            out.append(degs)
    rnd = random.Random(7)
    for _ in range(4000):
        n, d, line = rnd.randint(1, 16), rnd.randint(-4, 7), []
        for _ in range(n):
            line.append(d)
            d = max(-14, min(14, d + rnd.choice([-4, -3, -2, -1, -1, 0, 1, 1, 2, 3, 5])))
        out.append(line)
    return out


def main():
    cases = []
    for degs in lines():
        for scale, parent in SCALES:
            for croot in range(len(scale)):
                got = phrasec.pent_map(degs, scale, parent, croot)
                cases.append((degs, scale, parent, croot, [GONE if x is None else x for x in got]))
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "t.c")
        with open(c, "w") as f:
            f.write('#include <stdio.h>\n#include "phrase_pent.h"\n'
                    "typedef struct { int n; int8_t degs[32]; int ns; int8_t sc[7], pa[7]; int cr; int16_t want[32]; } case_t;\n"
                    "static const case_t C[] = {\n")
            for degs, scale, parent, croot, want in cases:
                f.write("{%d,{%s},%d,{%s},{%s},%d,{%s}},\n" % (len(degs), ",".join(map(str, degs)), len(scale), ",".join(map(str, scale)),
                                                          ",".join(map(str, parent)), croot, ",".join(map(str, want))))
            f.write("};\nint main(void){unsigned i;int bad=0,k;for(i=0;i<sizeof C/sizeof C[0];i++){int16_t o[32];\n"
                    " pb_pent_map(C[i].degs,C[i].n,C[i].sc,C[i].ns,C[i].pa,C[i].cr,o);for(k=0;k<C[i].n;k++)if(o[k]!=C[i].want[k]){\n"
                    "  if(bad<10){printf(\"FAIL case %u note %d: %d, the checker's %d\\n\",i,k,o[k],C[i].want[k]);}bad++;break;}}\n"
                    " printf(\"%u lines, %s\\n\",(unsigned)(sizeof C/sizeof C[0]),bad?\"FAILED\":\"all agree\");return bad!=0;}\n")
        b = subprocess.run(["gcc", "-std=c99", "-Wall", "-Werror", "-Wno-unused-function", "-I",
                            os.path.join(ROOT, "firmware", "src", "dsp"), "-o", os.path.join(d, "t"), c],
                           capture_output=True, text=True)
        if b.returncode:
            sys.exit(b.stderr)
        t = subprocess.run([os.path.join(d, "t")], capture_output=True, text=True)
        print(t.stdout, end="")
        return t.returncode


if __name__ == "__main__":
    sys.exit(main())
