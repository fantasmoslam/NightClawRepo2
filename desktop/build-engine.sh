#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/nightclaw-pc
python3 desktop/phrases/phrasec.py pack --out build/phrases.bin   # (the scenes' own phrase families, built in: pb_data.c)
x86_64-w64-mingw32-gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -c firmware/src/pt/pt.c -o build/nightclaw-pc/pt.o
# (the VST3 host: the SDK's C header needs C11's anonymous unions, so gnu99 for it alone)
x86_64-w64-mingw32-gcc -O2 -std=gnu99 -Wall -Wextra -Idesktop/vst3 -c desktop/vst_host.c -o build/nightclaw-pc/vst_host.o
# (the SAURUS creature designer's decoders: dr_wav, dr_mp3, dr_flac, as released, their own warnings left as they are)
x86_64-w64-mingw32-gcc -O2 -std=c99 -w -c desktop/saurus/sd_decode.c -o build/nightclaw-pc/sd_decode.o
x86_64-w64-mingw32-gcc -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation -DEN_HOST -DEN_DESKTOP -shared -static-libgcc -o build/nightclaw-pc/nightclaw-engine.dll desktop/pc_engine.c desktop/pb_data.c desktop/pc_audio.c desktop/pc_capture.c desktop/saurus/sd_dsp.c desktop/saurus/sd_throat.c firmware/src/dsp/amb.c build/nightclaw-pc/pt.o build/nightclaw-pc/vst_host.o build/nightclaw-pc/sd_decode.o -lole32 -luuid -lm
# (the SAURUS throat: the synth again as a module of its own, loaded fresh for each of the designer's throat renders)
x86_64-w64-mingw32-gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -shared -static-libgcc -o build/nightclaw-pc/nightclaw-throat.dll desktop/saurus/throat_module.c firmware/src/pt/pt.c -lm
# (the self-test's own VST3 instrument: a few sine voices that report what reached them; NightClaw.exe --self-test loads it)
mkdir -p "build/nightclaw-pc/qa/NightClaw Test Synth.vst3/Contents/x86_64-win"
x86_64-w64-mingw32-gcc -O2 -std=gnu99 -Wall -Wextra -Idesktop/vst3 -shared -static-libgcc -o "build/nightclaw-pc/qa/NightClaw Test Synth.vst3/Contents/x86_64-win/NightClaw Test Synth.vst3" desktop/vst3/test_synth.c -lm
