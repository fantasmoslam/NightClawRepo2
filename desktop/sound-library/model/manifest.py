# SPDX-License-Identifier: GPL-3.0-only
"""The modelled instruments: which recordings each one is measured from, and how.

Each entry is one voice in NightClaw. kind:
  sustain  bowed or blown: partials that swell and hold; brightness follows how hard it is played, also as the
           track's envelope swells and dies (a fade-in is a crescendo, not a recording turned up)
  pluck    plucked or struck string, or a short bowed or tongued note (staccato, spiccato): harmonic partials (a
           string's stiffness measured) that die away by themselves
  strike   struck percussion: inharmonic modes that die away, measured as they are
  roll     a percussion roll: inharmonic modes held, with the roll's flutter
files: glob(s) under build/sources; note(): the recording's note name (None: measure the pitch); layer(): its
dynamic layer's name (sorted by measured loudness, so the names only group). Only the first round robin of each
note and layer is measured. lists: the voice lists it joins (drone, seq, lead)."""
import re

NOTE = re.compile(r"(?<![A-Za-z])([A-Ga-g])([#b]?)(-?\d)(?![0-9])")


def note_name(s):
    m = NOTE.search(s)
    if not m:
        return None
    pc = "c d ef g a b".index(m[1].lower())
    pc += {"#": 1, "b": -1}.get(m[2], 0)
    return 12 * (int(m[3]) + 1) + pc


def rx(pattern):
    r = re.compile(pattern)
    return lambda s: (r.search(s) or [None, None])[1]


def first_rr(s):   # the first round robin only (rr1, RR1, _1, d / up bow): False to skip
    m = re.search(r"(?:rr|RR)(\d+)", s)
    return not m or m[1] == "1"


VSCO_TPT = "vsco/Brass/Trumpet/"
CELLOS = "vsco/Strings/Cello Section/"
VCSL = "vcsl/"
HARP20 = VCSL + "Aerophones/Free Aerophones/Harmonica-Hohner-Special20-C/Sustains/"
HARP64 = VCSL + "Aerophones/Free Aerophones/Harmonica-Hohner-Super64/Sustains/"
PERC = VCSL + "Membranophones/Struck Membranophones/"
IDIO = VCSL + "Idiophones/Struck Idiophones/"

MODELS = [
    # name (9 characters at most: the screen's), kind, files, note, layer, keep, lists, section (an ensemble)
    dict(id="trumpet", name="Trumpet", kind="sustain", files=[VSCO_TPT + "sus/*.wav"], note=note_name,
         layer=rx(r"_(v\d)_"), keep=first_rr, lists=["lead"]),
    dict(id="trumpet_vib", name="Tpt Vib", kind="sustain", files=[VSCO_TPT + "susvib/*.wav"], note=note_name,
         layer=rx(r"_(v\d)_"), keep=first_rr, lists=["lead"]),
    dict(id="trumpet_stac", name="Tpt Stac", kind="pluck", files=[VSCO_TPT + "stac/*.wav"], note=note_name,
         layer=rx(r"_(v\d)_"), keep=first_rr, lists=["lead", "seq"]),
    dict(id="trumpet_straight", name="Tpt Mute", kind="sustain", files=[VSCO_TPT + "straightM-sus/*.wav"],
         note=note_name, layer=rx(r"_(v\d)_"), keep=first_rr, lists=["lead"]),
    dict(id="trumpet_harmon", name="Harmon", kind="sustain", files=[VSCO_TPT + "harmonM-sus/*.wav"],
         note=note_name, layer=rx(r"_(v\d)_"), keep=first_rr, lists=["lead"]),
    dict(id="harmonica", name="Harmonica", kind="sustain", files=["leeoskar/samples/*.wav"], note=note_name,
         layer=lambda s: "one", keep=lambda s: True, lists=["lead", "drone"]),
    dict(id="special20", name="Special20", kind="sustain", files=[HARP20 + "Normal/*.wav", HARP20 + "Soft/*.wav"],
         note=note_name, layer=rx(r"Sustains/(\w+)/"), keep=lambda s: True, lists=["lead", "drone"]),
    dict(id="special20_vib", name="Spec Vib", kind="sustain", files=[HARP20 + "Vib/*.wav"], note=note_name,
         layer=lambda s: "one", keep=lambda s: True, lists=["lead"]),
    dict(id="super64", name="Super 64", kind="sustain", files=[HARP64 + "Normal/*.wav", HARP64 + "Accented/*.wav"],
         note=note_name, layer=rx(r"Sustains/(\w+)/"), keep=lambda s: True, lists=["lead", "drone"]),
    dict(id="super64_vib", name="Super Vib", kind="sustain", files=[HARP64 + "Vib/*.wav"], note=note_name,
         layer=lambda s: "one", keep=lambda s: True, lists=["lead"]),
    dict(id="cellos", drone_down=12, name="Cellos", kind="sustain", section=True, files=[CELLOS + "susvib/*.wav"],
         note=note_name, layer=rx(r"_(v\d)_"), keep=lambda s: True, lists=["drone", "lead"]),
    dict(id="cellos_trem", drone_down=12, name="Tremolo", kind="sustain", section=True, files=[CELLOS + "trem/*.wav"],
         note=note_name, layer=rx(r"_(v\d)_"), keep=lambda s: True, lists=["drone", "lead"]),
    dict(id="cellos_pizz", name="Pizz", kind="pluck", section=True, files=[CELLOS + "pizzT/*.wav"],
         note=note_name, layer=rx(r"_(v\d)_"), keep=first_rr, lists=["seq"]),
    dict(id="cellos_spic", name="Spiccato", kind="pluck", section=True, files=[CELLOS + "spic/*.wav"],
         note=note_name, layer=rx(r"_(v\d)_"), keep=first_rr, lists=["seq"]),
    dict(id="cello", drone_down=12, name="SoloCello", kind="sustain", files=["bigcat/Samples/sus/*_d.wav"], note=note_name,
         layer=rx(r"_(p|mp|mf|f)_"), keep=lambda s: True, lists=["lead", "drone"]),
    dict(id="cello_stac", name="Cello Stc", kind="pluck", files=["bigcat/Samples/staccato/*.wav"],
         note=note_name, layer=rx(r"_(p|mp|mf|f)_?\d"), keep=lambda s: bool(re.search(r"_(p|mp|mf|f)_?1\.wav$", s)),
         lists=["seq", "lead"]),
    dict(id="cello_pizz", name="Cello Plk", kind="pluck", files=["bigcat/Samples/pizzcato/*.wav"],
         note=note_name, layer=lambda s: "one", keep=lambda s: s.endswith("_1.wav"), lists=["seq", "lead"]),
    dict(id="bass6", name="Bass VI", kind="pluck", files=["pastabass/samples/spaghetti/*.wav"], note=note_name,
         layer=rx(r"_(vl\d)_"), keep=first_rr, lists=["seq", "lead"]),
    dict(id="bass6_flat", name="VI Flat", kind="pluck", files=["pastabass/samples/linguine/*.wav"],
         note=note_name, layer=rx(r"_(vl\d)_"), keep=first_rr, lists=["seq", "lead"]),
    dict(id="bass6_mute", name="VI Mute", kind="pluck", files=["pastabass/samples/tagliatelle/*.wav"],
         note=note_name, layer=rx(r"_(vl\d)_"), keep=first_rr, lists=["seq"]),
    dict(id="bass6_finger", name="VI Finger", kind="pluck", files=["pastabass/samples/fetuccine/*.wav"],
         note=note_name, layer=rx(r"_(vl\d)_"), keep=first_rr, lists=["seq"]),
    dict(id="guitar", name="Nylon Gtr", kind="pluck", files=["guitar/samples/*.flac"], note=note_name,
         layer=lambda s: "one", keep=lambda s: True, lists=["seq", "lead"]),
    dict(id="timpani", name="Timpani", kind="strike", files=["vsco/Percussion/Timpani/Timpani*_Hit_*.wav"],
         note=None, layer=rx(r"_(v\d)_"), keep=first_rr, zone=rx(r"(Timpani\d)_"), lists=["seq"]),
    dict(id="timpani_roll", drone_down=12, name="Timp Roll", kind="roll", files=["vsco/Percussion/Timpani/Rolls/*.wav"], note=None,
         layer=rx(r"_(v\d)_"), keep=first_rr, zone=rx(r"(Timpani\d)_"), lists=["drone"]),
    dict(id="bass_drum", name="Bass Drum", kind="strike", files=[PERC + "Bass Drum 2/bassdrum_hit_*.wav"],
         note=None, layer=rx(r"hit_(\w+?)\d?\.wav"), keep=lambda s: not s.endswith("2.wav"), zone=lambda s: "one",
         lists=["seq"]),
    dict(id="frame_drum", name="Frame Drm", kind="strike", files=[PERC + "Frame Drum/HDrum?_Hit_*.wav"], note=None,
         layer=rx(r"_(v\d)_"), keep=first_rr, zone=rx(r"(HDrum[LS])_"), lists=["seq"]),
    dict(id="tom", name="Tom", kind="strike", files=[PERC + "Tom 1/Mallet/TomH_HitM_*.wav"], note=None,
         layer=rx(r"_(v\d)_"), keep=first_rr, zone=lambda s: "one", lists=["seq"]),
    dict(id="anvil", name="Anvil", kind="strike", files=[IDIO + "Anvil/*.wav"], note=None, layer=rx(r"_(v\d)_"),
         keep=first_rr, zone=rx(r"(Hit\d)_"), lists=["seq"]),
    dict(id="gong", name="Gong", kind="strike", files=[IDIO + "Gong 1/gong_*.wav"], note=None,
         layer=rx(r"gong_(?:2_)?(\w+)\.wav"), keep=lambda s: "gong_2" not in s, zone=lambda s: "one",
         lists=["seq", "drone"]),
    dict(id="slit_drum", name="Log Drum", kind="strike", files=[IDIO + "Slit Drum/*.wav"], note=None,
         layer=rx(r"_(v\d)_"), keep=first_rr, zone=rx(r"(LogDrum(?:Hi|Lo))_"), lists=["seq"]),
    dict(id="slapstick", name="Slapstick", kind="strike", files=[IDIO + "Slapstick/*.wav"], note=None,
         layer=lambda s: "quiet" if "quiet" in s else "loud", keep=first_rr, zone=lambda s: "one", lists=["seq"]),
    # synthesised, not recorded (desktop/sound-library/synth/whistle.py writes build/sources/whistle): a human whistle;
    # last, so every other model keeps its number
    dict(id="whistle", name="Whistler", kind="sustain", files=["whistle/*.wav"], note=note_name,
         layer=rx(r"_(p|f)_"), keep=lambda s: True, lists=["lead"]),
]
