/* SPDX-License-Identifier: GPL-3.0-only */
/* Note log of one fixed-seed run of a scene, for the phrase reuse report (reuse.py). Same setup as
 * desktop/compare/render.c, so a run here plays exactly what compare.sh renders, plus MIDI out on.
 *   log <scene 0-19> <seed> <seconds> <conductor 0|1> [up] [bank=N]
 * up: a Lead, Sequence or Sequence 2 the scene leaves at level 0 brought up to UP_LEVEL, as Dylan plays them
 * bank=N: the Lead's Bank, 0..100 (the share of its fresh ideas from the phrase bank; 0, as ever)
 * Prints a header line "# scene seed conductor tempo root mode lead_level seq_level seq2_level name",
 * then one line per event: "<sixteenth> <kind> <a> <b>", sixteenths from the start as a float:
 *   N <ch> <note>   a note on (ch 0 Drone, 1 Sequence, 2 Lead, 3 Sequence 2)
 *   F <ch> <note>   its note off
 *   P <role> <slot> a Lead phrase begins (the engine's own readouts: its role and memory slot) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define UP_LEVEL 30                              /* (a part brought up: about the scenes' own levels, 18 .. 40) */
#include "amb.h"
void en_desktop_direction(int, int, int, int, int);
void en_desktop_direction_reset(void);
void en_desktop_bank(int, int);
static double now16;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    const int ch = (int)(st & 15u), k = (int)(st & 0xF0u);
    if (ch > 3) return;
    if (k == 0x90 && d2) printf("%.3f N %d %u\n", now16, ch, d1);
    else if (k == 0x80 || k == 0x90) printf("%.3f F %d %u\n", now16, ch, d1);
}
static int32_t buf[512];
int main(int argc, char **argv)
{
    int piece, dir, p;
    uint32_t seed;
    long blocks, b;
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    uint8_t phr;
    double per16;
    int up = 0, bank = 0, a;
    if (argc < 5) { fprintf(stderr, "usage: log scene seed seconds conductor [up] [bank=N]\n"); return 2; }
    for (a = 5; a < argc; a++) {
        if (!strcmp(argv[a], "up")) up = 1;
        else if (!strncmp(argv[a], "bank=", 5)) bank = atoi(argv[a] + 5);
        else { fprintf(stderr, "log: unknown argument %s\n", argv[a]); return 2; }
    }
    piece = atoi(argv[1]); seed = (uint32_t)strtoul(argv[2], NULL, 10); dir = atoi(argv[4]);
    blocks = (long)(atof(argv[3]) * 44100.0 / 256.0);
    en_init();
    en_seed(seed);
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++) en_set(p, pp[p]);
    en_set(P_MIDI, 1);
    if (up) {
        static const int lv[3] = {P_LEAD, P_SEQ, P_SEQ2};
        for (p = 0; p < 3; p++)
            if (!pp[lv[p]])
                en_set(lv[p], pp[lv[p]] = UP_LEVEL);
    }
    en_pool(pl);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_desktop_direction(dir, 70, 85, 7391, 70);
    en_desktop_direction_reset();
    en_desktop_bank(0, bank);
    en_play(1);
    printf("# %d %u %d %d %d %d %d %d %d %s\n", piece, seed, dir, pp[P_TEMPO], pp[P_ROOT], pp[P_MODE], pp[P_LEAD], pp[P_SEQ], pp[P_SEQ2],
           en_piece_name(piece));
    per16 = 256.0 / (44100.0 * 60.0 / (pp[P_TEMPO] * 4.0));
    phr = en_lead_phr;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        if (en_lead_phr != phr) { phr = en_lead_phr; printf("%.3f P %d %d\n", now16, en_lead_role, en_lead_slot); }
        now16 += per16;
    }
    return 0;
}
