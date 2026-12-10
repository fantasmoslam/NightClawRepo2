#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Phrase reuse report: logs every scene's notes over long fixed-seed runs (log.c, the same setup as
# desktop/compare/render.c) and measures how the parts repeat themselves (reuse.py).
#   sh desktop/phrases/run.sh [--seconds N] [--seeds "1 7391 424242"] [--scenes "0 1 ..."] [--out FILE] [--jobs N] [--as-loaded] [--bank N]
# Every Lead, Sequence and Sequence 2 a scene leaves at level 0 is brought up (as Dylan plays them), unless --as-loaded.
# --bank N: the Lead's Bank (the share of its fresh ideas from the phrase bank; default 0, the generator's alone).
set -eu
cd "$(dirname "$0")/../.."
SECONDS_=3600 SEEDS="1 7391 424242" SCENES="$(seq 0 19)" OUT=desktop/phrases/report.md JOBS=$(nproc 2>/dev/null || echo 2) UP=up BANK=0
while [ $# -gt 0 ]; do case $1 in
  --seconds) SECONDS_=$2; shift;; --seeds) SEEDS=$2; shift;; --scenes) SCENES=$2; shift;;
  --out) OUT=$2; shift;; --jobs) JOBS=$2; shift;; --as-loaded) UP=;; --bank) BANK=$2; shift;; *) echo "unknown option $1"; exit 2;; esac; shift; done
B=build/phrases; mkdir -p "$B/logs"; rm -f "$B"/logs/*.txt
CC=${CC:-gcc}; FLAGS="-O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP"
$CC $FLAGS -c firmware/src/pt/pt.c -o "$B/pt.o"
$CC $FLAGS -Ifirmware/src/dsp -o "$B/log" desktop/phrases/log.c firmware/src/dsp/amb.c "$B/pt.o" -lm
for s in $SCENES; do for seed in $SEEDS; do for d in 0 1; do echo "$s $seed $d"; done; done; done |
  xargs -P "$JOBS" -L 1 sh -c "\"$B/log\" \"\$0\" \"\$1\" $SECONDS_ \"\$2\" $UP bank=$BANK > \"$B/logs/s\$0-\$1-c\$2.txt\""
python3 desktop/phrases/reuse.py --seconds "$SECONDS_" ${UP:+--up} --bank "$BANK" --rev "$(git rev-parse --short HEAD)$(git diff --quiet || echo '+')" "$B"/logs/*.txt > "$OUT"
echo "Report: $OUT"
