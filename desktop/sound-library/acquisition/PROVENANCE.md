# Sound acquisition: provenance

The recordings NightClaw PC's modelled instruments are measured from, from the dinosaur-western research shortlist.
No recording is installed in the app: `desktop/sound-library/model/analyze.py` measures them (partials, noise,
vibrato, body) into `firmware/src/pt/model_data.h`, and the engine synthesizes the voices from those numbers. The raw
files are not committed; `fetch.sh` downloads exactly these files at the pinned commits and checks them against
`SHA256SUMS` (1,905 files). All of them are CC0.

## Synthesised, not recorded (18 November 2026)

The Whistler (a human whistle) has no recordings behind it: no CC0 recordings of a whistler were found in these
sources or in the open sample libraries checked. `desktop/sound-library/synth/whistle.py` writes its notes
(C4 to C6 every three semitones, soft and loud) into `build/sources/whistle` from a description of how a whistle
behaves (an almost pure tone, breath about it, a slow vibrato), each from a fixed seed; `analyze.py` then measures
them like the recordings. It is our own work under the project's licence; nobody's whistling was recorded or copied.

## Removed: the electric guitars and their cabinets (10 December 2026)

From 20 November to 10 December 2026 the Lead had five electric guitars measured from recordings that are not CC0
(Unreal Instruments' METAL-GTX and Standard Guitar, Karoryfer's Emilyguitar and Shinyguitar, Boyss's Guitar DI Lite),
played through cabinet impulse responses from Origin Effects' IR Cab Library and Redwirez, whose terms forbid
redistribution. They were taken out before the repository was published: their measurements, the cabinets and the
amp are gone, and none of those recordings or impulse responses is used.

## Fetched (15 November 2026)

| Source | License | Pinned commit | What we took | Why |
| --- | --- | --- | --- | --- |
| [VSCO 2 Community Edition](https://github.com/sgossner/VSCO-2-CE), Versilian Studios (recorded by Sam Gossner and Simon Dalzell) | CC0 1.0 (repository `LICENSE`) | `440300901dfe9275fd84e0b7763af1f8443ae62e` | Brass/Trumpet (sus, susvib, stac, two mutes), Strings/Cello Section (susvib, pizz, spiccato, tremolo), Percussion/Timpani | Solo trumpet calls; bowed and short cello gestures (a section, not the solo cello the shortlist prefers); timpani |
| [Versilian Community Sample Library (VCSL)](https://github.com/sgossner/VCSL), Versilian Studios | CC0 1.0 (repository `LICENSE`; README permits use in software and samplers) | `c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e` | Harmonica Hohner Special 20 in C, Hohner Super 64; Bass Drum 2, Timpani 1, Frame Drum, Tom 1, Anvil, Gong 1, Slit Drum, Slapstick | Harmonica identity gestures; heavy, resonant percussion |
| [Lee Oskar harmonica](https://github.com/NeoSoundFonts/SimonePiervergili-LeeOskar), recorded by Simone Piervergili | CC0 1.0 (repository `LICENSE`) | `6a6f36088c99d4018c86c4c5496f97bceff4ee53` | All 10 samples (C4 to C7) and the SFZ with loop points | A fuller harmonica than VCSL's |
| [Karoryfer Pastabass](https://github.com/sfzinstruments/karoryfer.pastabass) (Bass VI), sfzinstruments mirror | CC0 1.0 (repository `LICENSE`) | `90135cd026db5d4fa0fe538240b4203f085f5244` | samples/spaghetti, linguine, tagliatelle, fetuccine (pick, flatwound, palm-muted, finger) | The twangy baritone of the western |
| [Karoryfer x bigcat cello](https://github.com/sfzinstruments/karoryfer-bigcat.cello), sfzinstruments mirror | CC0 1.0 (repository `LICENSE`) | `6fd75fbfc1dbb3109bf26220ba1adea46188a18b` | Samples/sus (down bow), staccato, pizzcato | The solo cello the shortlist prefers |
| [FreePats Spanish classical guitar](https://github.com/freepats/spanish-classical-guitar), roberto@zenvoid.org, GitHub mirror | CC0 1.0 (repository `LICENSE` and README) | `6f4eb1b092acc88f5448cea1a0001bd07b971af8` | samples (the FLAC notes) | Nylon guitar |

Updated 15 November 2026: Pastabass, the bigcat cello and the guitar added (reachable on GitHub after all); the Sonatina
trumpet (CC Sampling Plus 1.0) dropped with the recorded-instrument player, as the modelled trumpet is measured from
VSCO's five articulations. `sfz2regions.py` went with it.

Only the community (CC0) editions are used, not the commercial VSCO 2 Pro.

## Blocked from this cloud environment

These hosts are refused by the environment's network policy, so nothing was downloaded from them:

| Source | Host | License claim (from the research guide, not re-checked) |
| --- | --- | --- |
| Arizona desert recording (felix.blume, Tres Bellotas) | freesound.org | Page says CC0; needs a free Freesound account to download |
| Vintage alligator effects (craigsmith, USC) | freesound.org | Page says CC0; needs a Freesound account |

The two field recordings are ambience, not instruments, so they would not be modelled in any case.

## Measured but not modelled

VCSL's harmonica release samples, the bigcat cello's noises, and the bass drum and tom rolls are fetched or present
but not used by any model.

## Rules
- Record the source URL, archive or commit, license text and checksum for every file before it is used.
- A soundtrack recording is never a sample source.
- A free plugin's samples are not necessarily licensed for extraction or bundling; check the terms first.
