#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Fixed-seed A/B: renders the same scenes and seeds through a reference engine (default 0.4,
# commit a684c62) and the working tree, then writes a report and, with --wav, paired WAV files
# for listening: which scenes a change touched (matching 0.4 is no longer required: Dylan, 17 November 2026). The
# scenes default to the first twenty; the ten desktop scenes (20-29) and the twelve western (30-41) only against a
# reference that has them.
#   sh desktop/compare/compare.sh [--ref COMMIT] [--seconds N] [--seeds "1 2 3"] [--scenes "0 1 ..."] [--wav] [--out DIR]
set -eu
cd "$(dirname "$0")/../.."
REF=a684c62 SECONDS_=120 SEEDS="1 7391 424242" SCENES="$(seq 0 19)" WAV=0 OUT=build/compare
while [ $# -gt 0 ]; do case $1 in
  --ref) REF=$2; shift;; --seconds) SECONDS_=$2; shift;; --seeds) SEEDS=$2; shift;;
  --scenes) SCENES=$2; shift;; --wav) WAV=1;; --out) OUT=$2; shift;; *) echo "unknown option $1"; exit 2;; esac; shift; done
CC=${CC:-gcc}; FLAGS="-O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP"
mkdir -p "$OUT/ref/firmware" "$OUT/ref/desktop"
git archive "$REF" firmware/src desktop/conductor.h | tar -x -C "$OUT/ref"
for side in ref new; do
  root=$([ $side = ref ] && echo "$OUT/ref" || echo .)
  $CC $FLAGS -c "$root/firmware/src/pt/pt.c" -o "$OUT/pt-$side.o"
  $CC $FLAGS -I"$root/firmware/src/dsp" -o "$OUT/render-$side" desktop/compare/render.c "$root/firmware/src/dsp/amb.c" "$OUT/pt-$side.o" -lm
done
REPORT="$OUT/report.md"; same=0 diff=0
{ echo "# Fixed-seed comparison: $REF vs working tree ($(git rev-parse --short HEAD)$(git diff --quiet || echo ', with uncommitted changes'))"
  echo; echo "$SECONDS_ s per render. Columns: peak, RMS, Lead/Seq/Seq2 note counts (the Conductor's counters: Lead counts only with the Conductor on), active 10 s windows."; echo
  echo "| scene | seed | conductor | same audio | reference | new |"; echo "| --- | --- | --- | --- | --- | --- |"; } > "$REPORT"
for s in $SCENES; do for seed in $SEEDS; do for d in 0 1; do
  w1= w2=; [ $WAV = 1 ] && w1="$OUT/wav/s${s}-seed${seed}-c${d}-ref.wav" w2="$OUT/wav/s${s}-seed${seed}-c${d}-new.wav" && mkdir -p "$OUT/wav"
  a=$("$OUT/render-ref" "$s" "$seed" "$SECONDS_" "$d" $w1); b=$("$OUT/render-new" "$s" "$seed" "$SECONDS_" "$d" $w2)
  ha=$(echo "$a" | cut -d' ' -f4); hb=$(echo "$b" | cut -d' ' -f4)
  if [ "$ha" = "$hb" ]; then same=$((same+1)); m=yes; else diff=$((diff+1)); m=**no**; fi
  echo "| $s | $seed | $d | $m | $(echo "$a" | cut -d' ' -f5-) | $(echo "$b" | cut -d' ' -f5-) |" >> "$REPORT"
done; done; done
printf '\n%d identical, %d different.\n' "$same" "$diff" >> "$REPORT"
echo "$same identical, $diff different. Report: $REPORT"
