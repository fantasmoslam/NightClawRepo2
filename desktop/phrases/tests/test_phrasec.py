#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tests for phrasec.py: every rule refuses a family that breaks it, the fixtures that keep them all pass, the
pentatonic reading, and the built table compiles and holds what was written.
    python3 desktop/phrases/tests/test_phrasec.py"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import phrasec  # noqa: E402

GOOD = os.path.join(HERE, "good.txt")
BASE = dict(part="lead", job="statement", mood="grand", idea="0/8 2/4 4/4 5/8. 4/8", answer="4/4 2/4 1/8 0/16",
            restrained="0/8 2/8 4/16", intense="0/4 2/2 4/2 7/8> 5/4 4/4 2/8")
fails = 0


def text(fid=None, **kw):
    f = dict(BASE, **kw)
    fid = fid or f"{f['part']}.{f['job']}.t-01"
    lines = [f"family {fid}"]
    for k in ("part", "job", "mood", "tempo", "answers", "scales", "extra"):
        if f.get(k):
            lines.append(f"  {k if k != 'extra' else ''} {f[k]}".replace("   ", "  "))
    for k in phrasec.FORMS:
        if f.get(k):
            lines.append(f"  {k} {f[k]}")
    return "\n".join(lines) + "\n"


def run(src):
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as t:
        t.write(src)
    try:
        fams, errs = phrasec.parse([t.name])
        return errs or phrasec.check(fams), fams
    finally:
        os.unlink(t.name)


def expect(name, src, snippet):
    global fails
    errs, _ = run(src)
    if snippet is None:
        ok = not errs
    else:
        ok = len(errs) >= 1 and any(snippet in e for e in errs)
    print(("ok   " if ok else "FAIL ") + name + ("" if ok else f": got {errs}"))
    fails += not ok


expect("the base family keeps every rule", text(), None)
fams, errs = phrasec.parse([GOOD])
errs = errs or phrasec.check(fams)
print(("ok   " if not errs else "FAIL ") + "the fixtures keep every rule" + ("" if not errs else f": {errs}"))
fails += bool(errs)

# the family's lines
expect("bad id", text(fid="lead.statement.Bad"), "is not <part>.<job>.<name>-<nn>")
expect("id's part and job must match", text(fid="bass.statement.t-01"), "must match")
expect("unknown part", text(fid="horn.statement.t-01", part="horn"), "is not <part>")
expect("unknown job", text(fid="lead.ending.t-01", job="ending"), "job 'ending'")
expect("unknown mood", text(mood="happy"), "mood must be")
expect("the western mood (the western scenes' families)", text(mood="western grand"), None)
expect("a bass length off the eighths", text(fid="bass.statement.t-01", part="bass", idea="0/3 0/1 0/4 4/8",
       answer="0/4 2/4 0/8", restrained="0/8 4/8", intense="0/2 0/2 4/4 2/4 4/4"), "the sequences step in eighths")
expect("an accompaniment length off the eighths", text(fid="accomp.statement.t-01", part="accomp",
       idea="4/1 4/1 4/2 2/4 4/8", answer="4/4 2/4 0/8", restrained="4/8 2/8", intense="4/2 4/2 2/4 4/4 7/4"),
       "the sequences step in eighths")
expect("unknown tempo", text(tempo="presto"), "tempo must be")
expect("answers must be jobs", text(answers="call"), "answers must be jobs")
expect("unknown line", text(extra="colour red"), "unknown line")
expect("missing form", text(intense=""), "missing intense")
expect("duplicate id", text() + text(), "also at")
expect("bad token", text(idea="0/8 two/4 4/20"), "bad token")
expect("length 1..32", text(idea="0/8 2/4 4/40"), "not 1..32")
expect("degree -14..14", text(idea="0/8 15/4 4/4"), "not -14..14")
expect("a rest takes no marks", text(idea="0/8 r/4. 4/4"), "takes no marks")
expect("drum kinds in a pitched part", text(idea="0/8 B/4 4/4"), "drum hit in a pitched part")

# rule 1: size
expect("1 entries", text(idea=" ".join(["0/1", "2/1"] * 8) + " 4/4"), "entries, at most 16")
expect("1 a breath is an entry", text(idea=" ".join(["0/1", "2/1"] * 7) + " 0/2, 4/4"), "a ',' breath takes one")
expect("1 length", text(idea="0/32 2/32 4/4"), "sixteenths long, at most 64")
# rule 2: held notes on the chord
expect("2 held off the chord", text(idea="0/4 1/8 2/4"), "held off the chord")
expect("2 a tension resolved is kept", text(idea="0/4 3/8 2/8 4/8"), None)
# rule 3: strong beats
expect("3 off the chord on a strong beat by leap", text(idea="0/8 5/2 2/6"), "strong beat")
# rule 4: leaps turn back (Lead only)
expect("4 a leap goes on", text(idea="0/4 4/4 5/4 4/4"), "goes on the same way")
expect("4 a note repeated after a leap is kept", text(idea="0/4 4/4 4/4 5/8. 4/12"), None)
expect("4 bass may leap on", text(fid="bass.statement.t-01", part="bass", idea="0/4 4/4 7/4 4/4",
                                  answer="0/4 4/4 0/8", restrained="0/8 4/8", intense="0/2 4/2 7/2 4/2 2/2 4/6"), None)
# rule 5: range
expect("5 range", text(idea="0/4 11/4 9/4 7/4 4/4"), "spans 11 degrees")
# rule 6: endings
expect("6 off the chord at the end", text(idea="0/4 2/4 1/4"), "not a chord tone")
expect("6 an answer ends closed", text(answer="4/4 2/4 4/8 2/16"), "must end closed")
expect("6 an answer's end held", text(answer="4/4 2/4 1/8 0/2"), "must end closed")
expect("6 a statement ends open", text(idea="4/8 2/4 1/4 0/8 2/8 0/8", restrained="4/8 2/8 4/16",
                                       intense="4/4 2/4 1/4 0/4 2/4 4/4 7/8"), "ends open")
expect("6 an arrival ends closed", text(fid="lead.arrival.t-01", job="arrival", idea="0/8 2/4 4/4 3/8 2/8"), "must end closed")
# rule 7: breath
expect("7 breath", text(idea="0/16 2/16 4/8 5/8 4/8", restrained="0/8 2/8 4/16",
                        intense="0/8 2/8 4/8, 5/4 7/4 9/4 7/4 4/8"), "without a rest")
expect("7 a breath mark is enough", text(idea="0/16 2/16, 4/8 5/8 4/8", restrained="0/8 2/8 4/16",
                                         intense="0/8 2/8 4/8, 5/4 7/4 9/4 7/4 4/8"), None)
# rule 8: forms differ
expect("8 the same form twice", text(restrained=BASE["idea"]), "is the same as")
expect("8 restrained no busier", text(restrained="0/2 2/2 4/2 2/2 0/4 4/16"), "'restrained' has more notes")
expect("8 intense busier", text(intense="0/8 2/4 4/4 3/8 2/8"), "'intense' has no more")
# rule 9: families differ
expect("9 same rhythm and contour", text() + text(fid="lead.statement.t-02", idea="7/8 9/4 11/4 12/8. 11/8"),
       "same rhythm and contour")
expect("9 a form note for note another family's", text() + text(fid="lead.statement.t-02", idea="0/4 4/4 2/4 1/4 0/4 2/8",
       answer="2/4 1/4 0/8 0/8", restrained=BASE["answer"], intense="0/4 4/4 2/4 1/4, 0/4 2/4 4/4 7/8"), "is the same as lead.statement.t-01's 'answer'")
# rule 10: drums
D = dict(fid="drums.statement.t-01", part="drums", idea="B/4 g/4 g/2 g/2 B/4", answer="B/8 g/8",
         restrained="B/16", intense="B/2 g/2 g/2 g/2 h/2 g/2 B/2 B/2")
expect("10 drums keep the rules", text(**D), None)
expect("10 the first hit on beat 1", text(**dict(D, idea="r/4 B/4 g/4 B/4")), "not on beat 1")
expect("10 a transition may start late", text(**dict(D, fid="drums.transition.t-01", job="transition",
                                                    idea="r/8 g/2 g/2 h/2 B/2")), None)
expect("10 a fill's forms all as long as its idea", text(**dict(D, fid="drums.transition.t-01", job="transition",
                                                    intense="B/2 g/2 g/2 g/2 h/2 g/2 B/2 B/2 B/16")),
       "every form as long as its 'idea'")
expect("10 a drum idea fills a bar", text(**dict(D, idea="B/4 g/4 B/4")), "fills one bar or two")
expect("10 drums take B g h t", text(**dict(D, idea="B/4 0/4 g/4 B/4")), "drums take B g h t")
expect("10 drum hits must grow", text(**dict(D, intense="B/4 g/4 B/8")), "drums:")

# five-note scenes
expect("pent: a passing tone let go is fine", text(), None)
expect("pent: losing a quarter needs scales 7", text(idea="2/4 1/4 0/4 1/4 2/4 1/4 0/4 2/4", restrained="2/8 1/8 2/16",
                                                     intense="2/4 1/4 0/4 1/4 2/4 3/4 4/4 2/4"), "add 'scales 7'")
expect("pent: scales 7 keeps it out", text(scales="7", idea="2/4 1/4 0/4 1/4 2/4 1/4 0/4 2/4",
                                           restrained="2/8 0/8 2/16", intense="2/4 1/4 0/4 1/4 2/4 3/4 4/4 2/4"), None)
s = phrasec.pent_map([4, 2, 1, 0], [0, 2, 4, 7, 9], phrasec.MODES["Ionian"], 2)
print(("ok   " if s == [9, 7, None, 4] else "FAIL ") + f"pent: E in C major pentatonic, 5 3 2 1 reads A G (gone) E: {s}")
fails += s != [9, 7, None, 4]
s = phrasec.pent_map([0, 1, 2], [0, 3, 5, 7, 10], phrasec.MODES["Aeolian"], 0)
print(("ok   " if s == [0, None, 3] else "FAIL ") + f"pent: A minor pentatonic, 1 2 3 reads A (gone) C: {s}")
fails += s != [0, None, 3]

# the built table
with tempfile.TemporaryDirectory() as d:
    h = os.path.join(d, "phrase_bank.h")
    r = subprocess.run([sys.executable, os.path.join(os.path.dirname(HERE), "phrasec.py"), "build", GOOD, "--out", h],
                       capture_output=True, text=True)
    c = os.path.join(d, "t.c")
    with open(c, "w") as f:
        f.write('#define EN_HOST\n#include <stdio.h>\n#include <string.h>\n#include "phrase_bank.h"\n'
                "int main(void){const pb_family_t*l=&PB_FAM[0];const pb_note_t*n=&PB_NOTE[l->first[PB_F_IDEA]];\n"
                "int ok=PB_NFAM==4&&l->part==PB_LEAD&&l->job==PB_J_STATEMENT&&l->moods==(PB_M_SEARCHING|PB_M_GRAND)&&\n"
                " l->tempos==7&&l->answers==((1<<PB_J_OPENING)|(1<<PB_J_STATEMENT))&&l->n[PB_F_IDEA]==5&&l->n[PB_F_SHORT]==0&&\n"
                " n[3].deg==5&&n[3].len==8&&n[3].mark==PB_SHORT&&PB_NOTE[l->first[PB_F_INTENSE]+3].mark==PB_ACCENT&&\n"
                " PB_FAM[1].tempos==(PB_T_MID|PB_T_FAST)&&PB_FAM[3].part==PB_DRUMS&&PB_NOTE[PB_FAM[3].first[0]].deg==2&&\n"
                " !strcmp(PB_ID[2],\"accomp.continuation.fan-01\");\n"
                "printf(\"%d\\n\",ok);return !ok;}\n")
    b = subprocess.run(["gcc", "-std=c99", "-Wall", "-Werror", "-I", os.path.join(os.path.dirname(HERE), "..", "..", "firmware", "src", "dsp"),
                        "-o", os.path.join(d, "t"), c], capture_output=True, text=True)
    t = subprocess.run([os.path.join(d, "t")], capture_output=True, text=True) if b.returncode == 0 else None
    ok = r.returncode == 0 and b.returncode == 0 and t and t.returncode == 0
    print(("ok   " if ok else "FAIL ") + "build: the table compiles and holds what was written" +
          ("" if ok else f": {r.stderr}{b.stderr}{t.stdout if t else ''}"))
    fails += not ok

print(f"{fails} failed" if fails else "all passed")
sys.exit(1 if fails else 0)
