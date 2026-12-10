#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The instrument profiles again: measures every Lead, Sequence and Sequence 2 voice (profile.c) and writes
# desktop/phrases/profiles.md and firmware/src/dsp/phrase_profiles.h (profile.py). Run it after a voice is added,
# removed or changed; CI fails while they're out of date.
#   sh desktop/phrases/profiles.sh [--out DIR]   (DIR: write there instead, for comparing)
set -eu
cd "$(dirname "$0")/../.."
MD=desktop/phrases/profiles.md H=firmware/src/dsp/phrase_profiles.h
[ "${1:-}" = --out ] && { mkdir -p "$2"; MD=$2/profiles.md H=$2/phrase_profiles.h; }
B=build/phrases; mkdir -p "$B"
CC=${CC:-gcc}; FLAGS="-O2 -ffp-contract=off -std=gnu99 -w -DEN_HOST -DEN_DESKTOP"
$CC $FLAGS -c firmware/src/pt/pt.c -o "$B/pt.o"
$CC $FLAGS -Ifirmware/src/dsp -o "$B/profile" desktop/phrases/profile.c firmware/src/dsp/amb.c "$B/pt.o" -lm
"$B/profile" > "$B/profile.txt"
python3 desktop/phrases/profile.py "$B/profile.txt" --md "$MD" --h "$H"
