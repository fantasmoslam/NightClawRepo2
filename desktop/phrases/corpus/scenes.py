# SPDX-License-Identifier: GPL-3.0-only
"""The scenes' dialects: what each scene's own phrases are learned from and how they are written.

Each scene learns from its own share of the corpus, so no two scenes learn from the same files: the corpus's
files are dealt out among the scenes by the styles each one draws on (STYLE), its mode's kind (minor or major)
and its tempo. The styles are the corpus's own labels where it has them (PDMX's genres) and its sources:

  folk       the folk collections (Essen, Nottingham, O'Neill, Ryan, Aird, Norbeck) and PDMX's folk
  classical  PDMX's classical
  film       PDMX's soundtrack
  sacred     PDMX's religious music
  pop        PDMX's rock, pop, electronic, metal, country, disco, reggae; the Lakh MIDI Dataset
  jazz       PDMX's jazz, blues, R&B, funk and soul
  world      PDMX's world music
  other      PDMX's files with no genre

The drums learn from the drum parts of the same styles and from the Groove MIDI Dataset (style "groove").
"""

# moods by mode (amb.c ld_pb_moods' M), and the desktop scenes' own (SCENE_MOODS)
MODE_MOODS = {
    "ionian": "grand searching", "dorian": "searching still", "phrygian": "dark tense", "lydian": "grand searching",
    "mixolydian": "grand searching", "aeolian": "dark searching", "pent_maj": "still grand",
    "pent_min": "still searching", "harm_min": "dark grand", "phryg_dom": "tense grand",
}
MINOR = {"dorian", "phrygian", "aeolian", "pent_min", "harm_min", "phryg_dom"}
SEVEN = {"ionian", "dorian", "phrygian", "lydian", "mixolydian", "aeolian", "harm_min", "phryg_dom"}

# (name, tempo, mode, moods or None for the mode's, styles {style: weight})
SCENES = [
    ("EXTINCTION", 60, "phrygian", None, {"film": 3, "classical": 2, "sacred": 1}),
    ("STAMPEDE", 54, "phrygian", None, {"film": 2, "pop": 2, "world": 1, "groove": 2}),
    ("RAPTOR NIGHT", 68, "phrygian", None, {"film": 3, "classical": 1, "other": 1}),
    ("BONE RIDER", 124, "phrygian", None, {"pop": 3, "film": 1, "world": 1, "groove": 2}),
    ("BONE TEMPLE", 64, "phrygian", None, {"sacred": 3, "classical": 1, "world": 1}),
    ("DUST TRAIL", 112, "pent_min", None, {"folk": 3, "pop": 1, "groove": 1}),
    ("TAR PIT", 62, "phrygian", None, {"classical": 2, "film": 2, "other": 1}),
    ("DISTANT HERD", 60, "pent_min", None, {"folk": 2, "world": 2, "sacred": 1}),
    ("RED MESA", 128, "phrygian", None, {"pop": 2, "world": 2, "groove": 2}),
    ("PRIMEVAL", 64, "phrygian", None, {"world": 2, "film": 2, "sacred": 1}),
    ("FROZEN BONES", 60, "aeolian", None, {"classical": 3, "film": 1}),
    ("VOLCANIC DUSK", 76, "phrygian", None, {"film": 2, "pop": 1, "classical": 1}),
    ("FOSSIL PASS", 104, "pent_min", None, {"folk": 2, "pop": 2, "groove": 1}),
    ("SWAMP RITUAL", 70, "pent_min", None, {"world": 3, "jazz": 1, "folk": 1}),
    ("STONE SENTINEL", 60, "phrygian", None, {"sacred": 2, "classical": 2}),
    ("HIGH FRONTIER", 116, "dorian", None, {"folk": 3, "film": 1, "groove": 1}),
    ("MAMMOTH PASS", 64, "dorian", None, {"folk": 2, "classical": 2}),
    ("NIGHT RIDER", 136, "phrygian", None, {"pop": 3, "film": 1, "groove": 2}),
    ("LAST SUNRISE", 62, "dorian", None, {"film": 2, "folk": 1, "classical": 1}),
    ("DEEP TIME", 60, "pent_min", None, {"other": 2, "world": 1, "sacred": 1}),
    ("FIRST LIGHT", 66, "lydian", "still searching", {"film": 2, "classical": 2}),
    ("OPEN PLAINS", 100, "pent_maj", "searching still", {"folk": 3, "pop": 1}),
    ("GREAT MIGRATION", 120, "mixolydian", "grand wild", {"film": 3, "folk": 1}),
    ("THUNDER VALLEY", 132, "aeolian", "tense wild dark", {"film": 2, "pop": 2, "groove": 1}),
    ("NEW WORLD", 116, "lydian", "grand searching", {"film": 3, "classical": 1}),
    ("SUMMIT", 124, "ionian", "grand", {"film": 2, "classical": 2}),
    ("RIVER CROSSING", 96, "pent_maj", "searching grand", {"folk": 2, "film": 1, "pop": 1}),
    ("STARFALL", 60, "lydian", "still searching", {"film": 2, "other": 1, "jazz": 1}),
    ("HOMEWARD", 70, "ionian", "still grand", {"sacred": 2, "folk": 1, "classical": 1}),
    ("LONG HORIZON", 108, "mixolydian", "searching grand", {"folk": 2, "film": 2}),
    ("GOLD FEVER", 100, "harm_min", "western grand tense", {"film": 3, "classical": 1, "folk": 1}),
    ("THREE GRAVES", 96, "harm_min", "western dark tense", {"film": 2, "folk": 2}),
    ("ARENA", 136, "phryg_dom", "western tense grand", {"film": 2, "world": 2, "groove": 1}),
    ("WIDOW'S LAND", 60, "ionian", "western still grand", {"film": 2, "sacred": 1, "folk": 1}),
    ("BLOOD GALLOP", 104, "harm_min", "western wild dark", {"film": 2, "folk": 2, "groove": 1}),
    ("DAY OF WRATH", 136, "aeolian", "western wild tense", {"film": 2, "pop": 1, "classical": 1}),
    ("VENGEANCE ROAD", 70, "phrygian", "western dark still", {"film": 2, "world": 1, "folk": 1}),
    ("LAST NOD", 104, "aeolian", "western searching still", {"folk": 3, "film": 1}),
    ("POCKET WATCH", 112, "aeolian", "western tense searching", {"film": 2, "classical": 2}),
    ("LONE GUN", 117, "phryg_dom", "western searching tense", {"film": 2, "world": 1, "folk": 1}),
    ("BEGGARS' MARCH", 110, "harm_min", "western grand dark", {"folk": 2, "classical": 1, "film": 1}),
    ("CHEYENNE", 96, "dorian", "western still searching", {"folk": 2, "film": 2}),
]


def band(tempo):
    return "slow" if tempo < 80 else "mid" if tempo <= 112 else "fast"


def moods(scene):
    name, tempo, mode, md, _ = scene
    return (md or MODE_MOODS[mode]).split()


GENRE_STYLE = {
    "folk": "folk", "classical": "classical", "soundtrack": "film", "religiousmusic": "sacred", "rock": "pop",
    "pop": "pop", "electronic": "pop", "metal": "pop", "country": "pop", "disco": "pop", "reggaeska": "pop",
    "hiphop": "pop", "newage": "film", "experimental": "other", "comedy": "other", "darkwave": "pop",
    "jazz": "jazz", "blues": "jazz", "rbfunksoul": "jazz", "worldmusic": "world",
}
SOURCE_STYLE = {"essen": "folk", "folk": "folk", "lakh": "pop", "groove": "groove"}
