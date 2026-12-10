/* SPDX-License-Identifier: GPL-3.0-only */
/* MIDI expression on the Lead (EN_DESKTOP): a full-velocity note with no bend renders exactly
 * like a mouse-pad note, so the approved sound is unchanged at rest; a soft note and a bend
 * change the audio. Build on the host:
 *   gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -c firmware/src/pt/pt.c -o pt.o
 *   gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -o test_expression \
 *       desktop/test_expression.c firmware/src/dsp/amb.c pt.o -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "amb.h"
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }
void en_desktop_lead_note(int note, int velocity);
void en_desktop_lead_bend(float semis);
static int32_t buf[512];
/* mode 0: mouse-pad notes; 1: MIDI notes at velocity v with bend b from block 400 */
static uint32_t render(int piece, int mode, int v, float b)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    uint32_t h = 2166136261u;
    int p, k, j;
    en_init();
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++) en_set(p, pp[p]);
    en_pool(pl);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_play(1);
    for (k = 0; k < 1200; k++) {
        if (k == 300) { if (mode) en_desktop_lead_note(62, v); else en_lead_midi(62, 1); }
        if (k == 400 && mode) en_desktop_lead_bend(b);
        if (k == 500) { if (mode) en_desktop_lead_note(65, v); else en_lead_midi(65, 1); }
        if (k == 700) { if (mode) en_desktop_lead_note(65, 0); else en_lead_midi(65, 0); }
        if (k == 800) { if (mode) en_desktop_lead_note(62, 0); else en_lead_midi(62, 0); }
        en_render(buf, 256, 2048);
        for (j = 0; j < 512; j++) {
            if (buf[j] > 8388608 * 2 || buf[j] < -8388608 * 2) { printf("FAIL: piece %d out of range\n", piece); exit(1); }
            h = (h ^ (uint32_t)buf[j]) * 16777619u;
        }
    }
    return h;
}
/* each render in a fresh process: the engine keeps some state across en_init */
static uint32_t run(int piece, int mode, int v, float b)
{
    int fd[2], status;
    uint32_t h = 0;
    pid_t pid;
    if (pipe(fd)) exit(2);
    pid = fork();
    if (pid == 0) {
        h = render(piece, mode, v, b);
        if (write(fd[1], &h, sizeof h) != (ssize_t)sizeof h) _exit(2);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &h, sizeof h) != (ssize_t)sizeof h) { printf("FAIL: render process\n"); exit(1); }
    close(fd[0]);
    waitpid(pid, &status, 0);
    return h;
}
int main(void)
{
    static const int pieces[] = {2, 5, 12};      /* (a Paleotone Lead, and synth Leads) */
    int i, soft = 0, bent = 0;
    for (i = 0; i < 3; i++) {
        const uint32_t base = run(pieces[i], 0, 0, 0.0f);
        if (run(pieces[i], 1, 127, 0.0f) != base) { printf("FAIL: piece %d full velocity, no bend, differs from a pad note\n", pieces[i]); return 1; }
        soft += run(pieces[i], 1, 40, 0.0f) != base;
        bent += run(pieces[i], 1, 127, 2.0f) != base;
    }
    if (soft != 3 || bent != 3) { printf("FAIL: velocity changed %d of 3, bend %d of 3\n", soft, bent); return 1; }
    printf("PASS: full-velocity unbent MIDI notes match pad notes; velocity and bend shape the Lead.\n");
    return 0;
}
