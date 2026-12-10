# Phrase reuse report (1c6c0df)

120 runs of 60 minutes: 20 scenes, seeds and Conductor off and on pooled per scene (6 runs each). Made by `desktop/phrases/run.sh`; what each column means is in `desktop/phrases/reuse.py`. Every Lead, Sequence and Sequence 2 a scene leaves at level 0 is brought up to 30, as they are when played. The Lead's Bank at 100: that share of its fresh ideas from the phrase bank (`desktop/phrases/bank`). This measures repetition; it is not a judgement of how anything sounds.

## Summary

- Scenes whose Lead plays: 20 of 20. Lead phrases over all runs: 18756.
- Different Lead rhythms heard in all scenes together: 354. The ten most common carry 23% of all phrases.
- How alike two scenes' Lead rhythms are (1 = the same mix): median 0.12, most alike pair 0.53, least alike 0.01.
- Lead intervals, all scenes: 13% repeated notes, 49% steps (1-2 semitones), 10% leaps of a fourth or more.

## Lead, per scene

| scene | name | tempo | mode | phrases / min | notes / phrase | fresh ideas | idea return, bars (median) | rhythms | top rhythm | top 10 overall | contours | top contour | range (5-95%) |
|---:|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 0 | EXTINCTION | 60 | Phrygian | 2.30 | 5.4 | 45% | 27 | 54 | 14% | 22% | 118 | 11% | 60-77 |
| 1 | STAMPEDE | 54 | Phrygian | 1.49 | 5.1 | 40% | 40 | 40 | 10% | 29% | 81 | 8% | 56-70 |
| 2 | RAPTOR NIGHT | 68 | Phrygian | 2.56 | 5.9 | 44% | 28 | 59 | 11% | 14% | 154 | 11% | 60-77 |
| 3 | BONE RIDER | 124 | Phrygian | 3.62 | 8.6 | 53% | 27 | 62 | 12% | 15% | 238 | 6% | 63-77 |
| 4 | BONE TEMPLE | 64 | Phrygian | 2.03 | 5.2 | 47% | 32 | 52 | 10% | 27% | 95 | 10% | 58-75 |
| 5 | DUST TRAIL | 112 | Minor pent. | 3.23 | 6.6 | 51% | 28 | 89 | 6% | 14% | 189 | 5% | 57-74 |
| 6 | TAR PIT | 62 | Phrygian | 2.31 | 5.9 | 43% | 25 | 57 | 9% | 20% | 124 | 8% | 59-76 |
| 7 | DISTANT HERD | 60 | Minor pent. | 1.99 | 4.4 | 48% | 37 | 48 | 14% | 29% | 69 | 14% | 68-85 |
| 8 | RED MESA | 128 | Phrygian | 3.79 | 8.6 | 49% | 27 | 62 | 11% | 22% | 259 | 6% | 65-79 |
| 9 | PRIMEVAL | 64 | Phrygian | 2.34 | 5.1 | 45% | 26 | 59 | 10% | 32% | 123 | 7% | 58-73 |
| 10 | FROZEN BONES | 60 | Aeolian | 2.27 | 5.8 | 49% | 23 | 50 | 9% | 33% | 129 | 7% | 64-81 |
| 11 | VOLCANIC DUSK | 76 | Phrygian | 2.58 | 5.2 | 44% | 31 | 67 | 11% | 24% | 106 | 16% | 63-82 |
| 12 | FOSSIL PASS | 104 | Minor pent. | 3.01 | 4.9 | 49% | 40 | 76 | 7% | 20% | 140 | 9% | 58-72 |
| 13 | SWAMP RITUAL | 70 | Minor pent. | 2.38 | 4.6 | 48% | 24 | 64 | 21% | 34% | 115 | 9% | 60-79 |
| 14 | STONE SENTINEL | 60 | Phrygian | 1.98 | 5.4 | 50% | 50 | 50 | 12% | 37% | 113 | 8% | 58-75 |
| 15 | HIGH FRONTIER | 116 | Dorian | 3.40 | 7.8 | 53% | 24 | 72 | 9% | 12% | 230 | 7% | 63-77 |
| 16 | MAMMOTH PASS | 64 | Dorian | 2.43 | 5.1 | 44% | 23 | 52 | 17% | 29% | 112 | 13% | 60-77 |
| 17 | NIGHT RIDER | 136 | Phrygian | 3.98 | 8.4 | 51% | 29 | 70 | 6% | 10% | 260 | 6% | 58-74 |
| 18 | LAST SUNRISE | 62 | Dorian | 2.36 | 5.5 | 44% | 24 | 58 | 10% | 27% | 124 | 8% | 68-85 |
| 19 | DEEP TIME | 60 | Minor pent. | 2.04 | 4.3 | 49% | 29 | 42 | 13% | 44% | 91 | 13% | 58-77 |

## The most alike scenes (Lead rhythms)

| scenes | likeness |
|---|---:|
| 4 BONE TEMPLE and 9 PRIMEVAL | 0.53 |
| 4 BONE TEMPLE and 10 FROZEN BONES | 0.40 |
| 9 PRIMEVAL and 10 FROZEN BONES | 0.40 |
| 13 SWAMP RITUAL and 16 MAMMOTH PASS | 0.37 |
| 8 RED MESA and 17 NIGHT RIDER | 0.34 |
| 2 RAPTOR NIGHT and 6 TAR PIT | 0.33 |
| 1 STAMPEDE and 9 PRIMEVAL | 0.32 |
| 6 TAR PIT and 10 FROZEN BONES | 0.31 |

## The ten most common Lead rhythms, all scenes

Notes, then onset to onset in sixteenths.

| rhythm | share of all phrases | scenes using it |
|---|---:|---:|
| 4 notes: 8 8 8 | 4% | 16 |
| 6 notes: 4 4 4 4 4 | 3% | 12 |
| 5 notes: 8 4 4 8 | 3% | 16 |
| 4 notes: 4 4 8 | 2% | 11 |
| 4 notes: 8 4 4 | 2% | 10 |
| 6 notes: 6 2 8 6 2 | 2% | 16 |
| 2 notes: 16 | 2% | 11 |
| 11 notes: 2 2 2 2 4 4 2 2 2 2 | 2% | 4 |
| 6 notes: 8 4 4 8 4 | 2% | 13 |
| 5 notes: 8 8 4 4 | 2% | 10 |

## Sequence and Sequence 2, per scene

Figures: every run of 8 notes in a row, by onset gaps and intervals. A loop of L notes repeated unchanged gives L figures. Different figures an hour (mean over runs) and the most common figure's share. Note-level change, not new ideas: Density thinning a pattern as it plays makes new figures too. STAMPEDE's Sequence 2 holds long notes that send no MIDI out, so the log can't see them.

| scene | name | Sequence: figures / hour | Sequence: top figure | Sequence 2: figures / hour | Sequence 2: top figure |
|---:|---|---:|---:|---:|---:|
| 0 | EXTINCTION | 2086 | 1% | 1175 | 0% |
| 1 | STAMPEDE | 1247 | 6% | - | silent |
| 2 | RAPTOR NIGHT | 2193 | 1% | 1359 | 0% |
| 3 | BONE RIDER | 2304 | 5% | 3351 | 1% |
| 4 | BONE TEMPLE | 1929 | 3% | 1750 | 0% |
| 5 | DUST TRAIL | 2128 | 5% | 3109 | 1% |
| 6 | TAR PIT | 2131 | 1% | 1123 | 0% |
| 7 | DISTANT HERD | 2138 | 1% | 1103 | 0% |
| 8 | RED MESA | 2226 | 5% | 3266 | 2% |
| 9 | PRIMEVAL | 2053 | 1% | 1278 | 0% |
| 10 | FROZEN BONES | 2115 | 1% | 1091 | 0% |
| 11 | VOLCANIC DUSK | 2241 | 3% | 2150 | 0% |
| 12 | FOSSIL PASS | 1906 | 5% | 2795 | 2% |
| 13 | SWAMP RITUAL | 2444 | 1% | 1364 | 0% |
| 14 | STONE SENTINEL | 1615 | 3% | 1490 | 0% |
| 15 | HIGH FRONTIER | 2166 | 5% | 3154 | 1% |
| 16 | MAMMOTH PASS | 2197 | 1% | 1220 | 0% |
| 17 | NIGHT RIDER | 2309 | 5% | 3440 | 2% |
| 18 | LAST SUNRISE | 1977 | 1% | 1207 | 0% |
| 19 | DEEP TIME | 2157 | 1% | 1072 | 0% |
