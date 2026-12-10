/* SPDX-License-Identifier: GPL-3.0-only */
/* MIDI out (EN_DESKTOP): in every scene, every part's notes go out on its channel, each note-on let go by its note-off
 * (none left hanging after Rest and panic, no note-off for a note that isn't on or wasn't let go by an all-notes-off), STAMPEDE's held Sequence 2 notes
 * too (the heavy profile: they sent none before 17 November 2026). Each scene in a process of its own (en_init keeps
 * some state: test_bank's finding). Build on the host:
 *   gcc -O2 -ffp-contract=off -std=c99 -Wall -Wno-unused-function -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp \
 *       -o test_midi_out desktop/test_midi_out.c firmware/src/dsp/amb.c ptd.o -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "amb.h"
typedef struct { int on[16][128], cleared[16][128], ons[16], strays[16], hung[16]; } tally_t;
static tally_t *T;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    const int ch = (int)(st & 15u), kind = (int)(st & 0xF0u), n = (int)(d1 & 127u);
    if (kind == 0x90 && d2) {
        T->on[ch][n]++;
        T->ons[ch]++;
    } else if (kind == 0x80 || (kind == 0x90 && !d2)) {
        if (T->on[ch][n] > 0)
            T->on[ch][n]--;
        else if (T->cleared[ch][n] > 0)          /* (a note all-notes-off let go, its own note-off after it: harmless) */
            T->cleared[ch][n]--;
        else
            T->strays[ch]++;
    } else if (kind == 0xB0 && (d1 == 123u || d1 == 120u)) {   /* (all notes off: Rest sends it, the tails ring on) */
        int k;
        for (k = 0; k < 128; k++)
            T->cleared[ch][k] += T->on[ch][k], T->on[ch][k] = 0;
    }
}
static int32_t buf[512];
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static void run(int piece)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p, k, ch, n;
    en_init();
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++) en_set(p, pp[p]);
    en_set(P_MIDI, 1);
    en_pool(pl);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_play(1);
    for (k = 0; k < (int)(90.0f * 44100.0f / 256.0f); k++)
        en_render(buf, 256, 2048);
    en_play(0);
    for (k = 0; k < (int)(20.0f * 44100.0f / 256.0f); k++)   /* (Rest: the tails ring, their notes let go) */
        en_render(buf, 256, 2048);
    en_panic();
    en_render(buf, 256, 2048);
    for (ch = 0; ch < 16; ch++)
        for (n = 0; n < 128; n++)
            T->hung[ch] += T->on[ch][n];
}
int main(void)
{
    int s, ch, seq2_heavy = 0;
    T = mmap(NULL, sizeof *T, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (s = 0; s < EN_NPIECES; s++) {
        memset(T, 0, sizeof *T);
        fflush(stdout);
        if (!fork()) {
            run(s);
            _exit(0);
        }
        wait(NULL);
        for (ch = 0; ch < 16; ch++) {
            CHECK(!T->hung[ch], "%s: %d notes left on, channel %d", en_piece_name(s), T->hung[ch], ch + 1);
            CHECK(!T->strays[ch], "%s: %d note-offs for notes not on, channel %d", en_piece_name(s), T->strays[ch], ch + 1);
        }
        CHECK(T->ons[0] + T->ons[1] + T->ons[2] + T->ons[3] > 0, "%s: no notes out", en_piece_name(s));
        if (s == 1)
            seq2_heavy = T->ons[3];
        printf("%-15s notes out: Drone %d, Sequence %d, Lead %d, Sequence 2 %d\n", en_piece_name(s), T->ons[0], T->ons[1],
               T->ons[2], T->ons[3]);
    }
    CHECK(seq2_heavy > 0, "STAMPEDE's held Sequence 2 notes sent no MIDI");
    printf("%d checks, %s\n", checks, fails ? "FAILED" : "all passed");
    return fails != 0;
}
