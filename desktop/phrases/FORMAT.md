# Phrase families: the format

The phrase bank is written by hand in `desktop/phrases/bank/*.txt`, one file per part. `phrasec.py` checks every
family against the rules below and compiles the bank into `firmware/src/dsp/phrase_bank.h` (desktop builds only).
A family that breaks a rule does not compile. Every family is original: reference cues teach what phrases do,
never their notes.

Each scene also has its own families, written by `desktop/phrases/corpus/compose.py` from its own share of a melody
corpus (`corpus/README.md`) into `desktop/phrases/gen/<scene>-<part>.txt.gz`, in this same format with a `scene`
line. The checker holds them to every rule below, and `phrasec.py pack` writes them as the data built into the
desktop engine.

## A family

```
family lead.statement.ridge-01
  part     lead
  job      statement
  mood     grand searching
  tempo    any
  answers  opening statement
  idea        0/8 2/4 4/4 5/8. 4/8
  answer      4/4 2/4 1/8 0/16
  restrained  0/8 2/8 4/16
  intense     0/4 2/2 4/2 7/8> 5/4 4/4 2/8
```

- `family <id>`: a unique id, `<part>.<job>.<name>-<nn>`, letters, digits and `-` only.
- `part`: `lead`, `bass`, `accomp` or `drums`.
- `job`: what the phrase does in the music. One of `opening`, `statement`, `answer`, `suspension`,
  `continuation`, `arrival`, `transition`, `withdrawal`.
- `mood`: one or more of `still`, `dark`, `tense`, `searching`, `grand`, `wild`, `western`. A `western` family is
  drawn only in the western scenes (their moods include it), three in four of their draws from the hand-written
  bank; every other scene never draws one.
- `tempo`: `any`, or the tempos it suits, any of `slow` (under 80 BPM), `mid` (80 to 112) and `fast` (over 112).
- `answers`: the jobs this family may answer when another part (or the Lead itself) has just played one. Optional.
- `scales`: `all` (the default) or `7`, to keep a family out of five-note scenes when it can't keep its shape there.
- `scene`: a scene's number (0 to 41). Only the generated families (`desktop/phrases/gen`, below) have it: such a
  family is drawn only in that scene. Optional.
- `note`: free text for the author. Optional.
- Forms, each on one line: `idea`, `answer`, `restrained` and `intense` are required; `short` and `long` are
  optional.

Indented lines belong to the family above them. `#` starts a comment.

## Notes

A pitched form is a list of tokens, `<degree>/<length><marks>`, or `r/<length>` for a rest.

- **Degree:** scale steps over the chord's root in a seven-note scale: `0` the root, `2` the third, `4` the fifth,
  `7` the octave, `-3` the fifth below, and so on, from -14 to 14. The engine plays the degree in the scene's mode,
  on whatever chord is sounding, in the part's register. A family is written once and fits every chord, root and
  mode.
- **Length:** sixteenths, 1 to 32. Onsets follow from the lengths, so the first note is on the phrase's downbeat
  unless the form starts with a rest.
- **Marks:** `.` short (half its length sounds, the rest is silence), `>` accented, `~` slurred into the next note
  (no new attack; the Lead glides; a note not slurred into takes its own attack), `^` scooped from below, `,` a breath after it (the note ends early enough for
  the instrument's breath or bow change).

Drum forms use hit kinds in place of degrees: `B` the low boom, `g` a ghost or mid stroke, `h` the high stroke,
`t` the talking (pitch-bent) stroke, with the same lengths, `r` rests and the `>` mark.

## Five-note scenes

In a pentatonic scene a degree is read in the scale's seven-note parent (Aeolian for minor pentatonic, Ionian for
major), and a note the scale lacks moves to its neighbour in the scale: the one in the direction the line is going (to its next different note),
or the other one if that keeps the line's shape (up, down or the same into and out of the note) and the first
doesn't; a repeated note goes where the one before it went. If neither keeps it, the note is let go and the note before it is held through its time, as a player
skips a passing tone the scale hasn't got. Any other scale the player sets up is read the same way, from Aeolian
if it has a minor third over its root and Ionian if not. The
checker plays every form through both pentatonic scales on every chord root: if it would lose its last note or
more than a quarter of its notes, the family must say `scales 7`.

## The rules

The checker enforces these on every form, and on every family in every mode and every chord root.

0. **The grid.** The sequences (bass and accompaniment) step in eighths, so every length in their forms is even
   (2, 4, 6 ... sixteenths). The Lead and the drums play sixteenths.
1. **Size.** Lead forms up to 16 entries (notes and rests; a ',' breath is a sixteenth's rest, so it counts as one)
   and 4 bars; bass and accompaniment up to 32 entries and 4 bars; drums up to 32 entries and 2 bars.
2. **Held notes are chord tones.** A note of a dotted eighth or longer (6 sixteenths) is on the chord (degree 0, 2
   or 4, in any octave), unless it is a tension that the next note resolves a step down onto a chord tone.
3. **Strong beats.** A note off the chord on beat 1 or 3 is reached or left by step.
4. **Leaps turn back.** In a Lead form, after a leap of a fourth or more (3 degrees) the next note moves the other
   way or repeats (a call's repeated note), never on the same way. Bass and accompaniment may leap freely (octaves, fifths, broken chords).
5. **Range.** A Lead form spans at most 10 degrees, an accompaniment form 12, a bass form 11.
6. **Endings.** The last note is a chord tone. An `answer` form, and the `idea` of an `arrival` or `withdrawal`
   family, ends closed (the root or the fifth) and is held a quarter or longer. The `idea` of an `opening`,
   `statement`, `suspension`, `continuation` or `transition` family ends open (a chord tone not the root).
7. **Breath.** A Lead form longer than 2 bars has a rest or a `,` breath in it.
8. **Forms differ.** No two forms in a family are the same. `restrained` has no more notes than `idea` and no wider
   range; `intense` has more notes, a wider range or a higher top than `idea`.
9. **Families differ.** No two families' ideas have the same rhythm and the same contour (up, down or the same at
   each step), so every family is its own idea, not a transposition or a renaming of another; and no form of one
   family is note for note a form of another.
10. **Drums.** A drum form's first hit is on beat 1 unless its job is `transition`; a drum `idea` fills a whole
    bar or two. A `transition` is a fill, played to end a four-bar window, so every one of its forms is as long as
    its `idea`.

What the rules don't cover: whether a family sounds good, fits a scene, or plays well on a given instrument. The
instrument profiles (range, breath, longest note) fit each family to the voice it lands on when it plays, and
listening decides the rest.
