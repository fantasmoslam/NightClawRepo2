#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The scenes' own phrase families from the downloaded sources (README.md), into desktop/phrases/gen. Needs Python 3
# with mido, numpy and scipy, and abc2midi (abcmidi). CORPUS: where the sources were unpacked:
#   $CORPUS/pdmx            PDMX: mid/, subset_paths/, PDMX.csv
#   $CORPUS/lpd/lpd_17      the Lakh Pianoroll Dataset, LPD-17 full
#   $CORPUS/lpd/metadata.zip  its metadata (matched_ids.txt: the files of one song)
#   $CORPUS/abc             the ABC collections (Essen, O'Neill, Ryan, Aird, misc, Norbeck), any layout
#   $CORPUS/nottingham      jukedeck/nottingham-dataset
#   $CORPUS/groove          the Groove MIDI Dataset
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
CORPUS=${CORPUS:?set CORPUS to the sources\' directory}
PY=${PY:-python3}
SEED=${SEED:-1}
cd "$CORPUS"
find abc -name "*.abc" | while read -r f; do (cd "$(dirname "$f")" && abc2midi "$(basename "$f")" -silent >/dev/null 2>&1 || true); done
sed 's#^./data/\(.*\)\.json#pdmx/mid/\1.mid#' pdmx/subset_paths/deduplicated.txt > pdmx.txt
find abc -path "*essen*" -name "*.mid" | sort > essen.txt
{ find abc -name "*.mid" ! -path "*essen*"; find nottingham -name "*.mid"; } | sort > folk.txt
$PY "$HERE/extract.py" pdmx.tsv pdmx.txt --source pdmx
$PY "$HERE/extract.py" essen.tsv essen.txt --source essen
$PY "$HERE/extract.py" folk.tsv folk.txt --source folk
$PY "$HERE/extract.py" groove.tsv groove --source groove --loose
$PY "$HERE/lpd_extract.py" lakh.tsv lpd/lpd_17
unzip -o -q lpd/metadata.zip matched_ids.txt -d lpd/meta
$PY "$HERE/originality.py" make originality pdmx.tsv essen.tsv folk.tsv groove.tsv lakh.tsv
rm -rf gen
$PY "$HERE/compose.py" --corpus pdmx.tsv essen.tsv folk.tsv groove.tsv lakh.tsv --genres pdmx/PDMX.csv --lakh-ids lpd/meta/matched_ids.txt \
    --originality originality --out gen --seed "$SEED"
mkdir -p "$HERE/../gen"
rm -f "$HERE/../gen/"*.txt.gz
cp gen/*.txt.gz "$HERE/../gen/"
$PY "$HERE/../phrasec.py" pack --out "$HERE/../../../build/phrases.bin"
