# The scenes' own phrase families: the corpus and the composer

Every scene has phrase families of its own, written for it from real music (`desktop/phrases/gen`): 603,003 in
all, 450 times what the hand-written bank holds. Per scene, about 4,000 for the Lead and up to 4,000 each for the
bass, the accompaniment and the drums (Dylan, 11 December 2026: every part to the Lead's size; a part falls short
where its model ran out of attempts first: the bass 2,442 to 4,000, the accompaniment 3,250 to 4,000, the drums
1,846 to 3,956; written with `compose.py --parts bass,accomp,drums --bass 4000 --accomp 4000 --drums 4000`, about
four hours on four cores, the Lead's files left as they were). The hand-written bank (335 families a part) is
still drawn from, one draw in four. Each scene's own families are its only source for the other three.

## How they are made

1. **The corpus** (`extract.py`, `lpd_extract.py`). Every usable line of every usable file is cut into phrases
   and written in the bank's own terms (`../FORMAT.md`): degrees over the chord under it, lengths in sixteenths,
   and marks. A file is usable when its metre is duple (2/4, 4/4, 2/2) and its notes sit on a sixteenth grid
   (performed takes are snapped to it). Each line is classed by register and texture:
   - the Lead: a single line above the bass, or a tune's only line;
   - the bass: the lowest line;
   - the accompaniment: an inner or broken-chord line;
   - the drums: the kit's kicks, snares and toms, and hand percussion, read as the Skin drums' hits.

   The key comes from the notes (Krumhansl-Schmuckler). The chord under each half bar is the best-fitting triad
   on a scale step. A phrase ends at a rest, at the part's size, or after a long note that closes a run of
   shorter ones.
2. **The deal** (`compose.py`). The corpus's files are dealt out among the 42 scenes. Each file goes to one
   scene, drawn by how well it suits each scene: the styles the scene draws on (`scenes.py`), its mode's kind
   and its tempo. The draw is balanced so that every scene gets as like a share as the files that suit it allow
   (a scene that takes no popular songs draws on fewer files, and gets less: 6,000 to 22,000 Lead phrases against
   the others' 66,000 to 99,000). The files of
   one song go together, so that no two scenes learn from the same song: the Lakh files matched to one recording,
   and any two files that share three long, uncommon phrases. The drums are dealt on their own, from every style,
   with the scene's own styles favoured.
3. **The style model** (`model.py`). Each scene and part gets a variable-order Markov model (up to four notes
   of context, and the place in the bar) learned from that scene's share. It writes by backing off from the
   longest context that still has three or more continuations, so no line is copied for want of another way on.
   The bank's rules are kept while it writes, note by note (Markov constraints), not just checked afterwards.
4. **The families** (`compose.py`). Each family is written job by job, its forms made as the hand-written ones
   are:
   - the idea, written whole;
   - the answer, from the idea's first half to a closed ending;
   - the restrained form, the idea reduced to its beats;
   - the intense form, the idea continued higher with more notes.

   Each scene has a dialect: how far the model is allowed to wander, how often the motif's rhythm and intervals
   return in the second bar, and its slurs and scoops.
5. **Keeping the best**. A family is kept only if:
   - `phrasec.py` passes it;
   - it is not a near-copy of a family already kept (half its four-note figures shared);
   - it shares no run of seven notes and lengths with any phrase of the corpus (`originality.py`; for the drums,
     twelve hits, since a beat of seven is everyone's);
   - in a western scene, it shares no seven-note run with the western recordings' leads (`../western/prints.py`).

   Within each job, the families the scene's model finds most natural are kept first.
6. **How many**. `saturation.py` runs the writing and keeping without counts until new families stop coming.
   In four scenes (the smallest share, a western one, a middle one and the largest), 240,000 attempts a part
   kept 7,000 to 33,000 distinct families a part and none had stopped: one in five to two in three of those that
   passed were still new. The bank is sized well under that (Dylan, 20 November 2026), so every family kept is
   among the most natural 2.5 written for it.
7. **Packed and built in**. `phrasec.py pack` checks the scenes' families together with the hand-written bank
   and writes them as the engine reads them. `desktop/pb_data.c` builds them into the engine, and
   `pc_engine.c` hands them over at start (`en_pb_bank`). Packed, they are 90 MB (40 bytes a family and 3 a note),
   which takes about a minute and a half to pack.

## The sources

None of these is in the repository. Only what the composer wrote from them is.

| Source | What | Licence |
|---|---|---|
| PDMX (Long et al., 2024), the deduplicated subset | 102,635 public-domain and CC0 MuseScore scores; their genres label the styles | Dataset CC BY 4.0; scores public domain or CC0 |
| The Lakh MIDI Dataset (Raffel, 2016), as the Lakh Pianoroll Dataset LPD-17 (Dong et al., 2018) | 174,154 MIDI files, mostly popular songs | Dataset CC BY 4.0; the songs are copyrighted: the style models learn from them, and no run of seven notes and lengths from any of them is kept (`originality.py`) |
| The Essen Folksong Collection (in music21's corpus) | 8,512 European folk songs | Free for research (as distributed) |
| The Nottingham Music Database (jukedeck's cleaned edition) | about 1,000 British and Irish folk tunes | As distributed |
| O'Neill's 1850, Ryan's Mammoth Collection, Aird's Airs (music21's corpus) | about 4,200 traditional tunes | Public domain |
| Norbeck's ABC tunes (norbeck.nu) | 3,453 traditional tunes | As distributed |
| The Groove MIDI Dataset (Gillick et al., 2019) | 1,150 drum takes by professional drummers | CC BY 4.0 |

The Session's tunes were left out. Its terms forbid processing them with AI models.

## Making them again

`run.sh` runs the whole thing from the downloaded sources (paths at its top). The same sources and seed write
the same families.
