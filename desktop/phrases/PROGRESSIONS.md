# The chord progression bank

The chords move by a walk: each change one weighted random step from the chord before (Home, Wander or Free). The
progression bank adds written progressions: shapes of three to eight chords that land home, drawn in place of the
walk's single steps when the **Chord bank** (Conductor page, 0-100, Off by default) is up. Desktop builds only.

The bank is written by hand in `progressions/*.txt`. `progc.py check` checks every progression against the rules
below (every problem in one run); `progc.py build` writes `firmware/src/dsp/prog_bank.h`, the engine's table;
`progc.py stats` counts them by mode, mood and tempo. `tests/test_progc.py` checks the checker and that the table is
the bank as written.

## A progression

```
progression minor.descent-01
  modes  minor
  mood   dark searching
  tempo  any
  chords 0 6 5 4 0
```

- `progression <id>`: `<group>.<name>-<nn>`, unique.
- `modes`: the modes it is written for: any of `ionian`, `dorian`, `phrygian`, `lydian`, `mixolydian`, `aeolian`,
  `harmonic` (harmonic minor), `phrygdom` (Phrygian dominant), or the groups `major` (Ionian, Lydian, Mixolydian),
  `minor` (the other five) and `any`. It is kept only for those where none of its chords is diminished or augmented
  (rule 5); the rest are dropped without an error, as long as one is left.
- `mood`: one or more of `still`, `dark`, `tense`, `searching`, `grand`, `wild`, `western`, as the phrase families'
  (FORMAT.md). A `western` progression is drawn only in the western scenes.
- `tempo`: `any`, or any of `slow` (under 80 BPM), `mid` (80 to 112), `fast` (over 112).
- `chords`: the chords in order. Each is `<degree>[/<n>][p]`:
  - **degree** 0 to 6: the scale's chord on that degree, I to VII, in whatever mode is playing (in Aeolian `0 6 5 4`
    is i, VII, VI, v);
  - **/n** (1 to 4): it holds for n of the scene's chord changes (Drift sets a change's bars);
  - **p**: a pedal: Sequence 2 stays on the home note under the chord.
- `note`: free text. Optional.

## The rules

1. **Size.** 3 to 8 chords, at most 12 changes in all.
2. **It lands home.** The last chord is 0, and the one before it is not the III (no cadence from there).
3. **No chord twice in a row.** A chord that should last is held with `/n`.
4. **A pedal is under another chord.** `p` on degree 0 is home itself.
5. **Playable.** In every mode it is kept for, every chord is a major or minor triad (the walk never plays a
   diminished or augmented one either). At least one of its modes must be left.

## How the engine plays them

`amb.c`, the progression bank (`pg_*`). The walk keeps eight chords written ahead in the chord slots. With the Chord
bank above Off, at each phrase line (a chord that will begin on a bar that is a multiple of eight, counting Drift's bars
a chord from the piece's first) the share is the chance a progression is drawn; otherwise the walk writes the next
chord. A progression is drawn for the mode (its kept modes, and the scale playing checked again), the tempo and the
scene's moods (a mood shared four times the weight; in the western scenes three draws in four from the western
progressions), not one of the last four. Its chords are written as the walk's are: a held chord as gaps after it (a
gap holds the chord before it), a first chord that is the one already sounding as a gap too, and after its last chord
home is held to the next phrase line, so it lands on one. Turning the Chord bank on or off, or a new piece, writes the
seven chords not yet heard again at once. Off, the walk is exactly as before (the bank has its own dice). Loop (the
eight slots as written) and five-note scales play no progressions. A pedal sets Sequence 2's notes over the home note
instead of the chord's root, its loop and its phrases both, as Transpose's "no transposing" does.

The project keeps the Chord bank (version 18; with it Off a project saves as version 17, as before).

## Not covered

With Drift above 8 bars every chord change is on a phrase line anyway; at 2 or 4 bars the landing holds home up to six
bars. Turning Drift mid-piece can put the count off the phrase line until the next new piece. The progressions are
written from common practice and film-score idioms, not taken from any recording, and nobody has heard them in the
scenes yet.
