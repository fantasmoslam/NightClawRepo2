/* SPDX-License-Identifier: GPL-3.0-only */
/* One fixed-seed render of a scene through the engine, for A/B comparison against a reference
 * build (compare.sh builds this file against two engine trees):
 *   render <scene 0-41> <seed> <seconds> <conductor 0|1> [out.wav]
 * Prints: scene seed conductor hash peak rms lead_notes seq_notes seq2_notes active_10s_windows */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "amb.h"
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }
void en_desktop_direction(int, int, int, int, int);
void en_desktop_direction_reset(void);
int en_desktop_direction_stat(int);
static int32_t buf[512];
static void put32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24, f); }
int main(int argc, char **argv)
{
    int piece, dir, p, j, active = 0;
    uint32_t seed, h = 2166136261u;
    long blocks, b, win = 0;
    double sq = 0, peak = 0, wsq = 0;
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    FILE *wav = NULL;
    if (argc < 5) { fprintf(stderr, "usage: render scene seed seconds conductor [out.wav]\n"); return 2; }
    piece = atoi(argv[1]); seed = (uint32_t)strtoul(argv[2], NULL, 10); dir = atoi(argv[4]);
    blocks = (long)(atof(argv[3]) * 44100.0 / 256.0);
    en_init();
    en_seed(seed);
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++) en_set(p, pp[p]);
    en_pool(pl);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_desktop_direction(dir, 70, 85, 7391, 70);
    en_desktop_direction_reset();
    en_play(1);
    if (argc > 5 && (wav = fopen(argv[5], "wb"))) {
        const uint32_t n = (uint32_t)blocks * 256u * 4u;
        fwrite("RIFF", 1, 4, wav); put32(wav, 36 + n); fwrite("WAVEfmt ", 1, 8, wav); put32(wav, 16);
        put32(wav, 1 | 2u << 16); put32(wav, 44100); put32(wav, 44100 * 4); put32(wav, 4 | 16u << 16);
        fwrite("data", 1, 4, wav); put32(wav, n);
    }
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        for (j = 0; j < 512; j++) {
            const double x = buf[j] / 8388608.0;
            h = (h ^ (uint32_t)buf[j]) * 16777619u;
            sq += x * x; wsq += x * x;
            if (fabs(x) > peak) peak = fabs(x);
            if (wav) { long s = lrint(x * 32767.0); s = s > 32767 ? 32767 : s < -32768 ? -32768 : s; fputc(s & 255, wav); fputc((s >> 8) & 255, wav); }
        }
        if (++win == 1723) { active += sqrt(wsq / (1723.0 * 512)) > 1e-3; win = 0; wsq = 0; }   /* (~10 s) */
    }
    if (wav) fclose(wav);
    printf("%d %u %d %08x %.4f %.5f %d %d %d %d\n", piece, seed, dir, h, peak, sqrt(sq / (blocks * 512.0)),
           en_desktop_direction_stat(10), en_desktop_direction_stat(11), en_desktop_direction_stat(12), active);
    return 0;
}
