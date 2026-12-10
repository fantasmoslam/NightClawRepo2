# Phrase reuse report (6fa203a)

120 runs of 60 minutes: 20 scenes, seeds and Conductor off and on pooled per scene (6 runs each). Made by `desktop/phrases/run.sh`; what each column means is in `desktop/phrases/reuse.py`. Every Lead, Sequence and Sequence 2 a scene leaves at level 0 is brought up to 30, as they are when played. This measures repetition; it is not a judgement of how anything sounds.

## Summary

- Scenes whose Lead plays: 20 of 20. Lead phrases over all runs: 18566.
- Different Lead rhythms heard in all scenes together: 63. The ten most common carry 72% of all phrases.
- How alike two scenes' Lead rhythms are (1 = the same mix): median 0.44, most alike pair 0.84, least alike 0.12.
- Lead intervals, all scenes: 18% repeated notes, 49% steps (1-2 semitones), 8% leaps of a fourth or more.

## Lead, per scene

| scene | name | tempo | mode | phrases / min | notes / phrase | fresh ideas | idea return, bars (median) | rhythms | top rhythm | top 10 overall | contours | top contour | range (5-95%) |
|---:|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 0 | EXTINCTION | 60 | Phrygian | 2.30 | 3.7 | 48% | 21 | 31 | 21% | 63% | 76 | 8% | 62-77 |
| 1 | STAMPEDE | 54 | Phrygian | 1.56 | 3.7 | 49% | 31 | 11 | 32% | 69% | 29 | 10% | 56-72 |
| 2 | RAPTOR NIGHT | 68 | Phrygian | 2.63 | 3.7 | 59% | 20 | 31 | 23% | 62% | 68 | 7% | 60-77 |
| 3 | BONE RIDER | 124 | Phrygian | 3.49 | 3.4 | 49% | 30 | 17 | 25% | 89% | 44 | 10% | 63-77 |
| 4 | BONE TEMPLE | 64 | Phrygian | 2.09 | 4.1 | 60% | 26 | 34 | 21% | 59% | 81 | 9% | 58-75 |
| 5 | DUST TRAIL | 112 | Minor pent. | 3.21 | 3.6 | 38% | 37 | 22 | 29% | 87% | 51 | 10% | 60-74 |
| 6 | TAR PIT | 62 | Phrygian | 2.30 | 3.7 | 60% | 16 | 30 | 21% | 67% | 64 | 12% | 59-76 |
| 7 | DISTANT HERD | 60 | Minor pent. | 2.08 | 3.9 | 47% | 24 | 24 | 27% | 81% | 55 | 10% | 68-85 |
| 8 | RED MESA | 128 | Phrygian | 3.56 | 3.4 | 49% | 29 | 20 | 24% | 86% | 53 | 8% | 65-79 |
| 9 | PRIMEVAL | 64 | Phrygian | 2.46 | 3.7 | 53% | 22 | 33 | 20% | 68% | 68 | 8% | 60-75 |
| 10 | FROZEN BONES | 60 | Aeolian | 2.26 | 4.0 | 58% | 21 | 39 | 15% | 55% | 93 | 9% | 66-81 |
| 11 | VOLCANIC DUSK | 76 | Phrygian | 2.56 | 4.3 | 58% | 22 | 37 | 24% | 55% | 89 | 9% | 63-80 |
| 12 | FOSSIL PASS | 104 | Minor pent. | 2.95 | 3.5 | 36% | 35 | 17 | 30% | 91% | 43 | 10% | 58-72 |
| 13 | SWAMP RITUAL | 70 | Minor pent. | 2.51 | 4.1 | 49% | 29 | 32 | 27% | 73% | 77 | 9% | 60-77 |
| 14 | STONE SENTINEL | 60 | Phrygian | 1.98 | 4.2 | 63% | 19 | 32 | 21% | 58% | 74 | 10% | 58-75 |
| 15 | HIGH FRONTIER | 116 | Dorian | 3.24 | 3.4 | 50% | 33 | 24 | 22% | 85% | 49 | 8% | 63-77 |
| 16 | MAMMOTH PASS | 64 | Dorian | 2.33 | 4.1 | 57% | 24 | 34 | 20% | 51% | 84 | 14% | 62-76 |
| 17 | NIGHT RIDER | 136 | Phrygian | 3.72 | 3.4 | 46% | 36 | 25 | 22% | 82% | 48 | 9% | 60-74 |
| 18 | LAST SUNRISE | 62 | Dorian | 2.34 | 3.9 | 58% | 17 | 36 | 18% | 58% | 80 | 9% | 70-85 |
| 19 | DEEP TIME | 60 | Minor pent. | 2.01 | 4.0 | 52% | 27 | 31 | 28% | 72% | 55 | 10% | 58-75 |

## The most alike scenes (Lead rhythms)

| scenes | likeness |
|---|---:|
| 3 BONE RIDER and 8 RED MESA | 0.84 |
| 8 RED MESA and 15 HIGH FRONTIER | 0.82 |
| 15 HIGH FRONTIER and 17 NIGHT RIDER | 0.81 |
| 5 DUST TRAIL and 12 FOSSIL PASS | 0.79 |
| 8 RED MESA and 17 NIGHT RIDER | 0.77 |
| 3 BONE RIDER and 15 HIGH FRONTIER | 0.76 |
| 3 BONE RIDER and 17 NIGHT RIDER | 0.72 |
| 0 EXTINCTION and 6 TAR PIT | 0.72 |

## The ten most common Lead rhythms, all scenes

Notes, then onset to onset in sixteenths.

| rhythm | share of all phrases | scenes using it |
|---|---:|---:|
| 4 notes: 12 2 2 | 15% | 19 |
| 4 notes: 12 2 12 | 11% | 18 |
| 3 notes: 12 4 | 9% | 20 |
| 2 notes: 8 | 7% | 19 |
| 5 notes: 8 6 2 8 | 7% | 6 |
| 3 notes: 8 8 | 7% | 19 |
| 3 notes: 4 4 | 5% | 16 |
| 2 notes: 16 | 4% | 17 |
| 4 notes: 4 4 4 | 3% | 15 |
| 4 notes: 8 8 8 | 3% | 19 |

## Sequence and Sequence 2, per scene

Figures: every run of 8 notes in a row, by onset gaps and intervals. A loop of L notes repeated unchanged gives L figures. Different figures an hour (mean over runs) and the most common figure's share. Note-level change, not new ideas: Density thinning a pattern as it plays makes new figures too. STAMPEDE's Sequence 2 holds long notes that send no MIDI out, so the log can't see them.

| scene | name | Sequence: figures / hour | Sequence: top figure | Sequence 2: figures / hour | Sequence 2: top figure |
|---:|---|---:|---:|---:|---:|
| 0 | EXTINCTION | 2148 | 1% | 1177 | 0% |
| 1 | STAMPEDE | 1269 | 6% | - | silent |
| 2 | RAPTOR NIGHT | 2136 | 1% | 1358 | 0% |
| 3 | BONE RIDER | 2353 | 5% | 3382 | 1% |
| 4 | BONE TEMPLE | 1906 | 3% | 1749 | 0% |
| 5 | DUST TRAIL | 2138 | 5% | 3095 | 1% |
| 6 | TAR PIT | 2138 | 1% | 1118 | 0% |
| 7 | DISTANT HERD | 2099 | 1% | 1102 | 0% |
| 8 | RED MESA | 2277 | 5% | 3258 | 2% |
| 9 | PRIMEVAL | 2048 | 1% | 1276 | 0% |
| 10 | FROZEN BONES | 2121 | 1% | 1083 | 0% |
| 11 | VOLCANIC DUSK | 2246 | 3% | 2150 | 0% |
| 12 | FOSSIL PASS | 1902 | 5% | 2782 | 2% |
| 13 | SWAMP RITUAL | 2375 | 1% | 1360 | 0% |
| 14 | STONE SENTINEL | 1643 | 3% | 1482 | 0% |
| 15 | HIGH FRONTIER | 2227 | 5% | 3168 | 1% |
| 16 | MAMMOTH PASS | 2204 | 1% | 1216 | 0% |
| 17 | NIGHT RIDER | 2363 | 5% | 3465 | 2% |
| 18 | LAST SUNRISE | 1992 | 1% | 1217 | 0% |
| 19 | DEEP TIME | 2099 | 1% | 1068 | 0% |
