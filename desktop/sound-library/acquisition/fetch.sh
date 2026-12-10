#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Fetches the recordings the modelled instruments are measured from (all CC0) at pinned commits, only the instruments
# used, into build/sources (not committed: about 1.5 GB). Then checks every file against SHA256SUMS. The app ships none
# of them: desktop/sound-library/model/analyze.py measures them into firmware/src/pt/model_data.h.
#   sh desktop/sound-library/acquisition/fetch.sh [source names...]   (default: all; e.g. "leeoskar vsco")
# The Whistler has no recordings to fetch: desktop/sound-library/synth/whistle.py writes its notes (PROVENANCE.md).
set -eu
cd "$(dirname "$0")"; HERE=$(pwd); cd ../../..
OUT=build/sources; mkdir -p "$OUT"
WANT="${*:-vcsl vsco leeoskar pastabass bigcat guitar}"
fetch() { # name url commit paths...
  name=$1 url=$2 commit=$3; shift 3
  case " $WANT " in *" $name "*) ;; *) return 0;; esac
  if [ ! -d "$OUT/$name/.git" ]; then
    GIT_LFS_SKIP_SMUDGE=1 git clone -q --filter=blob:none --no-checkout "$url" "$OUT/$name"
  fi
  git -C "$OUT/$name" sparse-checkout set --no-cone "$@"
  git -C "$OUT/$name" checkout -q "$commit"
}
fetch vcsl https://github.com/sgossner/VCSL c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e /LICENSE /README.md \
  "/Aerophones/Free Aerophones/Harmonica-Hohner-Special20-C/" "/Aerophones/Free Aerophones/Harmonica-Hohner-Super64/" \
  "/Membranophones/Struck Membranophones/Bass Drum 2/" "/Membranophones/Struck Membranophones/Timpani 1/" \
  "/Membranophones/Struck Membranophones/Frame Drum/" "/Membranophones/Struck Membranophones/Tom 1/" \
  "/Idiophones/Struck Idiophones/Anvil/" "/Idiophones/Struck Idiophones/Gong 1/" \
  "/Idiophones/Struck Idiophones/Slit Drum/" "/Idiophones/Struck Idiophones/Slapstick/"
fetch vsco https://github.com/sgossner/VSCO-2-CE 440300901dfe9275fd84e0b7763af1f8443ae62e /LICENSE /README.md /Readme.txt \
  "/Brass/Trumpet/" "/Strings/Cello Section/" "/Percussion/Timpani/"
fetch leeoskar https://github.com/NeoSoundFonts/SimonePiervergili-LeeOskar 6a6f36088c99d4018c86c4c5496f97bceff4ee53 \
  /LICENSE /README.md "/Lee Oskar.sfz" /samples/
fetch pastabass https://github.com/sfzinstruments/karoryfer.pastabass 90135cd026db5d4fa0fe538240b4203f085f5244 \
  /LICENSE /readme.txt /samples/spaghetti/ /samples/linguine/ /samples/tagliatelle/ /samples/fetuccine/
fetch bigcat https://github.com/sfzinstruments/karoryfer-bigcat.cello 6fd75fbfc1dbb3109bf26220ba1adea46188a18b \
  /LICENSE /readme.txt /Samples/sus/ /Samples/staccato/ /Samples/pizzcato/
fetch guitar https://github.com/freepats/spanish-classical-guitar 6f4eb1b092acc88f5448cea1a0001bd07b971af8 \
  /LICENSE /README.md /samples/
pat=$(echo $WANT | sed "s/ /|/g")
(cd "$OUT" && grep -E "^[0-9a-f]{64}  ($pat)/" "$HERE/SHA256SUMS" | sha256sum -c --quiet -) && echo "All files of $WANT match SHA256SUMS."
