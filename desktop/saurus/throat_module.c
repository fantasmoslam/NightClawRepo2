/* SPDX-License-Identifier: GPL-3.0-only */
/* The SAURUS throat's own synth (sd_throat.c): firmware/src/pt/pt.c built again as a module of its own
 * (nightclaw-throat.dll; libthroat.so for the tests), loaded fresh for each render and let go after it, so every render
 * starts from the synth as it first starts (the same settings, the same sound) and the scenes' copy is never touched.
 * One export: a legacy creature's call, its note held hold_ms, rung out to at most cap samples (its silent tail left
 * off); returns its length, -1 a bad ask. */
#include <stdint.h>
#include <string.h>
#include "../../firmware/src/pt/pt.h"
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif
EXPORT int throat_render(int creature, int note, int hold_ms, float *out, int cap)
{
    const int32_t hold = (int32_t)((int64_t)hold_ms * 44100 / 1000);
    int32_t got = 0, last_loud = 0;
    float blk[256];
    int k;
    if (creature < 0 || creature >= PT_NCALL || note < 0 || note > 127 || hold_ms < 1 || cap < 1 || !out)
        return -1;
    pt_init();
    pt_sound(PT_CALLS, creature);
    for (k = 0; k < PT_NSAU; k++)                /* (the creature's own SAURUS controls) */
        pt_saurus(PT_CALLS, k, PT_SAU_OWN);
    pt_note_on(PT_CALLS, note, 100, (uint32_t)hold);
    while (got < cap) {
        const int32_t n = cap - got < 256 ? cap - got : 256;
        int32_t i;
        if (!pt_render(PT_CALLS, blk, (uint32_t)n)) {
            if (got >= hold) break;               /* (let go and fallen silent: over) */
            memset(blk, 0, sizeof blk);
        }
        for (i = 0; i < n; i++) {
            out[got + i] = blk[i];
            if (blk[i] > 3e-5f || blk[i] < -3e-5f) last_loud = got + i + 1;   /* (-90 dB) */
        }
        got += n;
        if (got > hold && got - last_loud > 22050) break;   /* (half a second under -90 dB after it let go) */
    }
    pt_quiet(PT_CALLS);
    return last_loud;
}
