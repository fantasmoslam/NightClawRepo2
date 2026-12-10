# The answer and restraint rules

These rules act only while the **Lead bank** is above Off. At Off the Lead plays exactly as in 0.4. The engine code
is in `firmware/src/dsp/amb.c` (`ld_pb_hold`, `ld_pb_drop`, `ld_pair_end`, and the form choice in `ld_pb_take`).
The tests are in `tests/test_bank.c` (`rules`, `keys_first`).

The Lead plays in pairs: a call, then its answer. These rules decide when an answer comes, when it doesn't, how
long the Lead may keep talking, and how fast it may get louder in shape.

1. **Answers wait for their window.** With the Conductor on, the answer to a bank call waits while another part has
   the foreground (the Sequence's or Sequence 2's turn), checking again every beat for up to two bars. If the window
   doesn't open, the call is left unanswered. In the Conductor's closing space it is left unanswered at once. The
   theme's answer is never dropped: after two bars it plays anyway.
2. **Some calls are left unanswered.** Each bank call has a chance to stand alone, set by its job: arrivals and
   withdrawals already close, so half of them stand alone; suspensions 40%, transitions 35%, openings 25%,
   statements and continuations 15%. The answer's time is kept as silence, at least the call's own length.
   Two calls running are never both left unanswered (the second's answer plays, after its window if it has to),
   and the theme, the keys' call and a sentence's phrases are always answered.
3. **No barrage.** The Lead never plays more than three exchanges in a row with under two bars' rest between them;
   the third's rest becomes two bars. (In the twenty scenes the Lead's own rests already keep this, even with
   Phrases all the way up, so this rule is a guard: in the tests it never had to lengthen a rest.)
4. **Restrained escalation.** A bank idea's form still follows intensity (restrained when calm, intense at the top
   of a rise), but each new bank idea goes at most one step above the last one (restrained, then the idea, then
   intense), and never intense twice running.
5. **The keys come first.** This was already the Lead's behaviour and stays so with the bank: a key cuts the Lead's
   own phrase at once, and the Lead's own phrases wait two bars after the key is let go. With the Conductor on, the
   player's Lead takes the foreground from the other parts.
6. **Harmony and register.** Also already in place: a bank answer is played in its call's octave, its held notes are
   fitted to the chord sounding, and a bank idea is placed in the octave nearest the Lead's register.

# Where a bank phrase comes from

Every part's bank draws from two pools: the hand-written bank (`desktop/phrases/bank`, every scene's) and the
scene's own families (`desktop/phrases/gen`, written for that scene alone from its share of real music,
`corpus/README.md`). Each draw takes the scene's own pool three times in four and the hand-written bank otherwise;
within a pool a family is chosen as before (job, mood, tempo, scale, and not one played lately). If a pool has no
family that fits, the draw takes the other. In the western scenes, three in four of the hand-written bank's draws
are western families. With the scenes' families not loaded (the hardware, and the tests that leave them out), every
draw is the hand-written bank's, exactly as before. The tests are in `tests/test_bank.c` and `tests/test_parts.c`
(run with `pools`).

# The other parts' banks, and the answers between parts

The bass is **Sequence 2**, the accompaniment is the **Sequence**, and the drums are the **Skin drums**. Each has its
own bank on the Conductor page (Sequence bank, Sequence 2 bank, Skin drums bank), Off by default. At Off the part
plays exactly as in 0.4, and with every bank at Off nothing below happens and no dice are drawn. The engine code is
`xp_*` in `firmware/src/dsp/amb.c`; the tests are in `tests/test_parts.c`.

7. **A phrase in place of the loop.** At the first bar of each four-bar window, a part whose bank is up may play one
   of its bank's phrases (one or two bars) instead of its own loop or beat, then its loop or beat comes back. The
   loop keeps running unheard underneath, with its own dice, so the part picks up exactly where it would have been,
   and with only that part's bank up nothing else in the music changes (the tests compare every other note against
   Bank 0).
8. **Its turn.** With the Conductor on, a sequence starts a phrase only in a window where the Conductor gives it the
   front, or gives it to everyone; never in closing space, and only one sequence's own phrase at a time. The drums
   may start one in any window but closing space, and a drum fill (a transition family) is placed so that it ends
   the window, in place of the beat's own fill.
9. **The family.** As the Lead's: the job the arc's moment wants (an opening in Emerge, then statements,
   continuations and suspensions, an arrival at the top of a rise, transitions and withdrawals in the Bridge), the
   tempo, the scale and the mode's mood, none of the part's last eight. Its form climbs a step at a time (rule 4).
10. **The notes.** A sequence plays the phrase's degrees over the chord root as it is at each note, as its loop does
    (and through the same Transpose setting), in its own register; a phrase that would go below the part's lowest
    note moves up an octave whole. The chord root and accented notes take the loop's accent velocity, the others its
    normal one. The sequences' notes ring by their Decay, so the short, slur, scoop and breath marks aren't played
    there. The drums play the written hits with the beat's own strengths, an accent a little harder. Pattern mode, a
    written pattern, Lock and STAMPEDE's held Sequence 2 keep their own notes: no phrases there.
11. **Answers between parts.** When a sequence's phrase that is a call (an opening, statement, suspension,
    continuation or transition) ends, another part may answer it a beat later with its bank's answer family: the
    Lead (twice as likely as the others, when its bank is up and it is free), the other sequence, or the drums. The
    call's job sets how often it is left unanswered instead, with the Lead's table (rule 2). When the Lead leaves a
    bank call unanswered (rule 2, or its window didn't open), the bass, the accompaniment or the drums answer it half
    the time, the part in front first. An answer is never answered, there are none in closing space, and the Lead
    never answers in Emerge or while the keys are playing. The Lead's answer is a phrase of its own between its
    pairs: it doesn't change the Lead's memory or ideas, and its own pairs carry on after it.

What isn't covered: the drums never call, only answer; the Lead's own (non-bank) phrases aren't answered by other
parts; and how often each part plays a phrase is set only by its bank control.
