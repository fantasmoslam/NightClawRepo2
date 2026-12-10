/* SPDX-License-Identifier: GPL-3.0-only */
/* Measures every voice on the Lead, Sequence and Sequence 2 lists through the whole instrument, the part alone at
 * the engine's own settings (no reverb, echo, atmosphere, drums or calls), for the instrument profiles (profile.py).
 *   profile            one line per voice:
 *     <part> <voice> <name> onset_ms hold_db decay_ms release_ms lvl36 lvl48 lvl60 lvl72 lvl84
 *   part: lead, seq, seq2. onset: note on to within 6 dB of its peak. hold_db: its level 2 s in, held, against its
 *   peak (0: holds, -60: gone). decay_ms: to 20 dB under its peak while held (0: never within the 3 s held).
 *   release_ms: note off to 40 dB under its peak (the Sequences': the step's own gate; -1: never within 2 s).
 *   lvlNN: its peak with the note an octave apart, dB against the middle one (lvl60), -99: silent.
 * The Lead's notes come from MIDI in (en_lead_midi; its own phrases off), a Sequence's from a written pattern of one
 * note a bar at 60 BPM, held for the step's gate. Each voice is measured in a process of its own (fork), from the
 * engine's state at start: en_init doesn't reset every state there is (the voices' dice, the modelled voices' seed),
 * so measured one after another a voice's numbers hung on the voices before it, and a voice added to one list moved
 * others' (18 November 2026, the Whistler: half the Sequence's measured again differently). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "amb.h"
void en_midi_out(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; }
void en_lead_auto(int on);
#define SR 44100
#define W 220                                    /* (5 ms windows) */
static int32_t ob[512];
static float env[SR * 6 / W + 2];

static const struct { const char *name; int lvl, voice; } PART[3] = {
    {"lead", P_LEAD, P_LVOICE}, {"seq", P_SEQ, P_SVOICE}, {"seq2", P_SEQ2, P_S2VOICE}};

/* one note on part k's voice v, octave o (-2 .. 2 from the middle); env: its level, in 5 ms windows */
static int note(int k, int v, int o, float secs)
{
    const int lv[3] = {P_LEAD, P_SEQ, P_SEQ2};
    int i, b, j, nw = 0, acc = 0;
    double s = 0.0;
    en_init();
    for (i = 0; i < 3; i++)
        en_set(lv[i], i == k ? 70 : 0);
    en_set(P_CHORD, 0);
    en_set(P_CRACKLE, 0);
    en_set(P_SKLEVEL, 0);
    en_set(P_CLLEVEL, 0);
    en_set(P_REVERB, 0);
    en_set(P_ECHO, 0);
    en_set(P_TEMPO, 60);
    en_set(P_ROOT, 0);
    en_set(P_MODE, MODE_IONIAN);
    en_set(PART[k].voice, v);
    if (k == 0) {
        en_set(P_LOCT, 0);
        en_lead_auto(0);
    } else {
        seq_t q;
        memset(&q, 0, sizeof q);
        q.deg[0] = (int8_t)(7 * o);
        q.gate = 1u;
        q.len = q.base_len = 16;
        en_seq_set(k == 1 ? 0 : 1, &q);
    }
    en_play(1);
    for (b = 0; b < (int)(secs * SR / 256); b++) {
        if (k == 0 && b == (int)(0.1 * SR / 256))
            en_lead_midi(60 + 12 * o, 1);
        if (k == 0 && b == (int)(3.1 * SR / 256))
            en_lead_midi(60 + 12 * o, 0);
        en_render(ob, 256, 2048);
        for (j = 0; j < 256; j++) {
            const double x = (double)(ob[2 * j] + ob[2 * j + 1]) / 16777216.0;
            s += x * x;
            if (++acc == W) {
                if (nw < (int)(sizeof env / sizeof env[0]))
                    env[nw++] = (float)(10.0 * log10(s / W + 1e-20));
                s = 0.0;
                acc = 0;
            }
        }
    }
    return nw;
}

int main(void)
{
    int k, v;
    for (k = 0; k < 3; k++) {
        const en_param_t *pi = en_param_info(PART[k].voice);
        for (v = pi->lo; v <= pi->hi; v++) {
            pid_t child;
            int st;
            fflush(stdout);
            child = fork();
            if (child < 0) {
                perror("profile: fork");
                return 1;
            }
            if (child > 0) {                     /* (the parent: waits, so the lines stay in order) */
                if (waitpid(child, &st, 0) < 0 || !WIFEXITED(st) || WEXITSTATUS(st) != 0) {
                    fprintf(stderr, "profile: %s voice %d failed\n", PART[k].name, v);
                    return 1;
                }
                continue;
            }
        {
            char nm[64];
            int nw, i, ipk = 0, on = -1, dec = 0, rel = -1, o, start = -1;
            float pk = -200.0f, lv[5];
            const int t_on = k == 0 ? (int)(0.1 * SR / W) : 0, t_off = k == 0 ? (int)(3.1 * SR / W) : -1;
            en_init();
            en_param_text(PART[k].voice, v, nm);
            for (i = 0; nm[i]; i++)
                if (nm[i] == ' ')
                    nm[i] = '_';
            for (o = -2; o <= 2; o++) {
                float p = -200.0f;
                nw = note(k, v, o, 2.0f);
                for (i = 0; i < nw; i++)
                    p = env[i] > p ? env[i] : p;
                lv[o + 2] = p;
            }
            nw = note(k, v, 0, 6.0f);
            for (i = 0; i < nw; i++) {
                if (start < 0 && env[i] > -90.0f)
                    start = i;
                if (env[i] > pk && (t_off < 0 || i < t_off))
                    pk = env[i], ipk = i;
            }
            for (i = start < 0 ? 0 : start; i <= ipk; i++)
                if (env[i] >= pk - 6.0f) {
                    on = i;
                    break;
                }
            for (i = ipk; i < nw && (t_off < 0 || i < t_off); i++)
                if (env[i] < pk - 20.0f) {
                    dec = i - (start < 0 ? 0 : start);
                    break;
                }
            if (t_off >= 0) {
                for (i = t_off; i < nw; i++)
                    if (env[i] < pk - 40.0f) {
                        rel = i - t_off;
                        break;
                    }
            } else
                for (i = ipk; i < nw; i++)
                    if (env[i] < pk - 40.0f) {
                        rel = i - ipk;
                        break;
                    }
            {
                const int t2 = (start < 0 ? 0 : start) + 2 * SR / W;
                const float hold = pk < -150.0f ? -60.0f : env[t2 < nw ? t2 : nw - 1] - pk;
                printf("%s %d %s %d %.1f %d %d", PART[k].name, v, nm, on < 0 ? -1 : (on - (k == 0 ? t_on : start)) * 5,
                       hold < -60.0f ? -60.0f : hold, dec * 5, rel < 0 ? -1 : rel * 5);
                for (o = 0; o < 5; o++)
                    printf(" %.1f", lv[o] < -150.0f ? -99.0 : lv[o] - lv[2]);
                printf("\n");
                fflush(stdout);
            }
        }
            _exit(0);                            /* (the child: its one voice measured) */
        }
    }
    return 0;
}
