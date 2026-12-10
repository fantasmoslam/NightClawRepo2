# Phrase reuse report (c8353e5)

120 runs of 60 minutes: 20 scenes, seeds and Conductor off and on pooled per scene (6 runs each). Made by `desktop/phrases/run.sh`; what each column means is in `desktop/phrases/reuse.py`. Each scene as it loads: a part at level 0 plays nothing. This measures repetition; it is not a judgement of how anything sounds.

## Summary

- Scenes whose Lead plays: 14 of 20. Lead phrases over all runs: 13954.
- Different Lead rhythms heard in all scenes together: 61. The ten most common carry 74% of all phrases.
- How alike two scenes' Lead rhythms are (1 = the same mix): median 0.50, most alike pair 0.85, least alike 0.12.
- Lead intervals, all scenes: 18% repeated notes, 51% steps (1-2 semitones), 7% leaps of a fourth or more.

## Lead, per scene

| scene | name | tempo | mode | phrases / min | notes / phrase | fresh ideas | idea return, bars (median) | rhythms | top rhythm | top 10 overall | contours | top contour | range (5-95%) |
|---:|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 0 | EXTINCTION | 60 | Phrygian | 2.31 | 3.7 | 47% | 17 | 32 | 21% | 67% | 59 | 10% | 62-77 |
| 1 | STAMPEDE | 54 | Phrygian | 1.61 | 3.5 | 45% | 31 | 12 | 25% | 76% | 27 | 16% | 55-72 |
| 2 | RAPTOR NIGHT | 68 | Phrygian | 2.68 | 3.8 | 56% | 22 | 37 | 21% | 67% | 85 | 7% | 60-77 |
| 3 | BONE RIDER | 124 | Phrygian | 3.57 | 3.4 | 45% | 34 | 24 | 23% | 83% | 43 | 9% | 63-77 |
| 4 | BONE TEMPLE | 64 | Phrygian | 0 | - | - | - | - | - | - | - | - | silent |
| 5 | DUST TRAIL | 112 | Minor pent. | 3.14 | 3.6 | 40% | 34 | 22 | 29% | 82% | 60 | 11% | 60-74 |
| 6 | TAR PIT | 62 | Phrygian | 2.31 | 3.7 | 55% | 22 | 30 | 21% | 72% | 66 | 9% | 61-76 |
| 7 | DISTANT HERD | 60 | Minor pent. | 0 | - | - | - | - | - | - | - | - | silent |
| 8 | RED MESA | 128 | Phrygian | 3.70 | 3.4 | 44% | 31 | 22 | 26% | 84% | 47 | 7% | 65-79 |
| 9 | PRIMEVAL | 64 | Phrygian | 2.46 | 3.8 | 53% | 20 | 32 | 20% | 64% | 71 | 8% | 60-75 |
| 10 | FROZEN BONES | 60 | Aeolian | 2.24 | 3.9 | 55% | 25 | 35 | 16% | 59% | 85 | 9% | 66-81 |
| 11 | VOLCANIC DUSK | 76 | Phrygian | 0 | - | - | - | - | - | - | - | - | silent |
| 12 | FOSSIL PASS | 104 | Minor pent. | 3.03 | 3.5 | 36% | 37 | 20 | 29% | 80% | 42 | 11% | 58-72 |
| 13 | SWAMP RITUAL | 70 | Minor pent. | 0 | - | - | - | - | - | - | - | - | silent |
| 14 | STONE SENTINEL | 60 | Phrygian | 0 | - | - | - | - | - | - | - | - | silent |
| 15 | HIGH FRONTIER | 116 | Dorian | 3.24 | 3.4 | 50% | 33 | 24 | 22% | 86% | 49 | 8% | 63-77 |
| 16 | MAMMOTH PASS | 64 | Dorian | 2.33 | 4.2 | 60% | 17 | 34 | 20% | 53% | 83 | 15% | 62-76 |
| 17 | NIGHT RIDER | 136 | Phrygian | 3.86 | 3.3 | 43% | 35 | 25 | 24% | 83% | 46 | 9% | 60-74 |
| 18 | LAST SUNRISE | 62 | Dorian | 2.30 | 3.8 | 54% | 23 | 33 | 17% | 55% | 75 | 8% | 68-84 |
| 19 | DEEP TIME | 60 | Minor pent. | 0 | - | - | - | - | - | - | - | - | silent |

## The most alike scenes (Lead rhythms)

| scenes | likeness |
|---|---:|
| 3 BONE RIDER and 8 RED MESA | 0.85 |
| 0 EXTINCTION and 9 PRIMEVAL | 0.78 |
| 8 RED MESA and 17 NIGHT RIDER | 0.77 |
| 3 BONE RIDER and 17 NIGHT RIDER | 0.74 |
| 5 DUST TRAIL and 12 FOSSIL PASS | 0.73 |
| 0 EXTINCTION and 18 LAST SUNRISE | 0.72 |
| 3 BONE RIDER and 15 HIGH FRONTIER | 0.71 |
| 15 HIGH FRONTIER and 17 NIGHT RIDER | 0.70 |

## The ten most common Lead rhythms, all scenes

Notes, then onset to onset in sixteenths.

| rhythm | share of all phrases | scenes using it |
|---|---:|---:|
| 4 notes: 12 2 12 | 16% | 13 |
| 4 notes: 12 2 2 | 13% | 13 |
| 3 notes: 12 4 | 10% | 14 |
| 2 notes: 8 | 9% | 14 |
| 2 notes: 16 | 5% | 13 |
| 3 notes: 8 8 | 5% | 13 |
| 5 notes: 8 6 2 8 | 5% | 4 |
| 3 notes: 4 4 | 5% | 10 |
| 4 notes: 8 8 8 | 3% | 13 |
| 4 notes: 24 4 4 | 2% | 12 |

## Sequence and Sequence 2, per scene

Figures: every run of 8 notes in a row, by onset gaps and intervals. A loop of L notes repeated unchanged gives L figures. Different figures an hour (mean over runs) and the most common figure's share. Note-level change, not new ideas: Density thinning a pattern as it plays makes new figures too. STAMPEDE's Sequence 2 holds long notes that send no MIDI out, so the log can't see them.

| scene | name | Sequence: figures / hour | Sequence: top figure | Sequence 2: figures / hour | Sequence 2: top figure |
|---:|---|---:|---:|---:|---:|
| 0 | EXTINCTION | 1797 | 1% | - | silent |
| 1 | STAMPEDE | - | silent | - | silent |
| 2 | RAPTOR NIGHT | 1746 | 1% | - | silent |
| 3 | BONE RIDER | - | silent | 3339 | 1% |
| 4 | BONE TEMPLE | 1270 | 3% | - | silent |
| 5 | DUST TRAIL | 1640 | 5% | - | silent |
| 6 | TAR PIT | - | silent | 1150 | 0% |
| 7 | DISTANT HERD | 1260 | 1% | - | silent |
| 8 | RED MESA | - | silent | - | silent |
| 9 | PRIMEVAL | 1706 | 1% | - | silent |
| 10 | FROZEN BONES | 1751 | 1% | - | silent |
| 11 | VOLCANIC DUSK | 1902 | 3% | 2198 | 0% |
| 12 | FOSSIL PASS | - | silent | 2784 | 2% |
| 13 | SWAMP RITUAL | 1368 | 1% | - | silent |
| 14 | STONE SENTINEL | 1410 | 3% | 1518 | 0% |
| 15 | HIGH FRONTIER | 2227 | 5% | 3168 | 1% |
| 16 | MAMMOTH PASS | 1781 | 1% | - | silent |
| 17 | NIGHT RIDER | - | silent | - | silent |
| 18 | LAST SUNRISE | 1704 | 1% | - | silent |
| 19 | DEEP TIME | 1271 | 1% | - | silent |
