/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: designed creatures in the scenes (5 December 2026; amb.c des_, desktop/pc_designer.c), through the app's
 * API as the app drives it, on generated takes. What's measured is the creature's part alone: each scene is played twice
 * from the same start, once with the takes and once with takes of the same lengths but silent (the engine's choices are
 * the same both times, so the difference is the creature's sound, exactly):
 *   - a call is a whole take (past the legacy calls' 3 s), at its own pitch, as it was rendered;
 *   - never the same take twice in a row, every take played; calls never over one another (alone or in a cast);
 *   - the calls' level (50: a quarter of 100's), distance (Creature 3: quieter and darker), reverb (a tail at 100,
 *     none at 0), and not the Call tone;
 *   - Mute Wild, Stop, Auto off silence it at once; Freeze and Auto off start no more; answers reach it;
 *   - a missing creature (no takes) is silent and starts nothing: bit-exact the same as a silent take;
 *   - the project keeps the slots by name (v15); a name the app doesn't know comes back as known and missing; a v14
 *     project opens with every slot its legacy creature;
 *   - choosing a legacy creature, Creature 2/3 none, the cast cleared, Reset scene: the right slots go back;
 *   - Audition: the take on its own, through the master level, stopped at its end or when asked.
 * Build (from the repo's root, with sd_decode.o built as build-engine.sh does):
 *   gcc -O2 -std=gnu99 -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -o test_designer_play desktop/test_designer_play.c \
 *       desktop/pc_engine.c firmware/src/dsp/amb.c firmware/src/pt/pt.c desktop/saurus/sd_dsp.c desktop/saurus/sd_throat.c \
 *       build/host/sd_decode.o -ldl -lm */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "amb.h"
#include "../firmware/src/pt/pt.h"
#include "test_files.h"

void pc_init(void); void pc_scene(int); void pc_set(int, int); int pc_get(int); int pc_save(uint8_t *, int);
int pc_load(const uint8_t *, int); void pc_play(int); void pc_render(float *, int); void pc_tool_action(int);
void pc_tool_set(int, int); void pc_call(int); int pc_cast_get(int); void pc_cast_set(int, int); void pc_cast_clear(void);
void pc_answers_set(int); int pc_master_get(void);
int pc_des_register(const char *); int pc_des_name(int, char *, int); int pc_des_takes(int); int pc_des_take_length(int, int);
void pc_des_clear(int); int pc_des_set_take(int, int, const float *, int); int pc_des_slot_get(int);
int pc_des_scene_slot(int, int); void pc_des_slot_set(int, int); void pc_des_audition(int, int); int pc_des_auditioning(void);
int pc_des_count(void);
extern volatile uint32_t en_des_calls, en_des_over, en_crt_calls[4], en_crt_answers, en_crt_over, en_crt_same;
extern volatile int8_t en_des_take, en_crt_dist, en_crt_now;

static int fails, f0;
#define OK if (fails == f0) printf
#define NEXT f0 = fails
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define SR 44100
#define MAXF (SR * 70)
static float A[2 * MAXF], B[2 * MAXF];
static int call_at[256], call_take[256], ncall;   /* (the chunk each designed call began in, its take) */

/* ---- the takes */
static float *tone(double secs, double hz, double hz2, double amp)   /* (a sine, or two; 10 ms fades) */
{
    const int n = (int)(secs * SR), f = SR / 100;
    float *x = (float *)malloc(sizeof(float) * (size_t)n);
    int i;
    for (i = 0; i < n; i++) {
        const double e = i < f ? (double)i / f : i > n - f ? (double)(n - i) / f : 1.0;
        x[i] = (float)(amp * e * (sin(6.283185307179586 * hz * i / SR) + (hz2 > 0.0 ? sin(6.283185307179586 * hz2 * i / SR) : 0.0)));
    }
    return x;
}
static float zeros[30 * SR];
/* creature id's takes: k of them, each its length; silent: the same lengths, all zero */
static void takes(int id, int k, float *const *x, const int *len, int silent)
{
    int t;
    pc_des_clear(id);
    for (t = 0; t < k; t++)
        CHECK(!pc_des_set_take(id, t, silent ? zeros : x[t], len[t]), "take %d not taken", t);
}

/* ---- playing */
static void play(float *o, int frames)            /* (the designed calls begun noted, by chunk) */
{
    static float scratch[2 * 256];
    uint32_t c = en_des_calls;
    int i;
    for (i = 0; i < frames; i += 256) {
        const int n = frames - i < 256 ? frames - i : 256;
        pc_render(o ? o + 2 * i : scratch, n);
        if (en_des_calls != c) {
            if (ncall < 256) call_at[ncall] = i, call_take[ncall] = en_des_take, ncall++;
            c = en_des_calls;
        }
    }
}
/* a scene with only the calls sounding: the tracks' levels at 0, Calls 100, chance 100, no reverb on them, no cast,
 * no answers, Auto on, playing. (Each run starts here, so two runs make the same choices) */
static void quiet_scene(int scene)
{
    pc_init();
    pc_scene(scene);
    pc_cast_clear();
    pc_answers_set(0);
    pc_set(P_CHORD, 0), pc_set(P_SEQ, 0), pc_set(P_LEAD, 0), pc_set(P_SEQ2, 0), pc_set(P_SKLEVEL, 0), pc_set(P_CRACKLE, 0);
    pc_set(P_CLLEVEL, 100), pc_set(P_CLCHANCE, 100), pc_set(P_CLVERB, 0);
    pc_set(P_EWIDTH, 0);                          /* (the widener off: it cross-feeds the whole mix, the calls too, a
                                                  * few ms on, moving, which a pure tone's level follows) */
    pc_tool_set(2, EN_M_CHORD | EN_M_PINGS | EN_M_BASS | EN_M_KICK | EN_M_HATS | EN_M_NOISE);   /* (and nothing ducking) */
    pc_tool_set(6, 1);
    ncall = 0;
    en_des_calls = en_des_over = en_crt_over = en_crt_same = en_crt_answers = 0;
    en_crt_calls[0] = en_crt_calls[1] = en_crt_calls[2] = en_crt_calls[3] = 0;
}
static double rms_d(int ch, int a, int b)         /* (the difference A-B, a channel, frames [a, b)) */
{
    double s = 0.0;
    int i;
    if (a < 0) a = 0;
    if (b > MAXF) b = MAXF;
    for (i = a; i < b; i++) {
        const double d = (double)A[2 * i + ch] - B[2 * i + ch];
        s += d * d;
    }
    return sqrt(s / (b > a ? b - a : 1));
}
static double db(double x) { return 20.0 * log10(x + 1e-30); }
static double goertzel_d(int ch, int a, int b, double hz)   /* (the difference's magnitude at hz) */
{
    const double w = 6.283185307179586 * hz / SR, c = 2.0 * cos(w);
    double s1 = 0.0, s2 = 0.0;
    int i;
    for (i = a; i < b; i++) {
        const double s0 = ((double)A[2 * i + ch] - B[2 * i + ch]) * (0.5 - 0.5 * cos(6.283185307179586 * (i - a) / (b - a))) + c * s1 - s2;
        s2 = s1, s1 = s0;
    }
    return sqrt(s1 * s1 + s2 * s2 - c * s1 * s2);
}
static int onset(int chunk, const float *x, int len)   /* (where in the chunk the take began: the best fit, left) */
{
    int best = chunk, lag;
    double bc = -1.0;
    for (lag = chunk - 256; lag < chunk + 512; lag++) {
        double xy = 0.0, yy = 0.0;
        int i;
        if (lag < 0) continue;
        for (i = 0; i < 4096 && i < len && lag + i < MAXF; i++) {
            const double d = (double)A[2 * (lag + i)] - B[2 * (lag + i)];
            xy += d * x[i], yy += d * d;
        }
        if (yy > 0.0 && xy / sqrt(yy) > bc) bc = xy / sqrt(yy), best = lag;
    }
    return best;
}
static double fit(int at, const float *x, int len, double *gain)   /* (the difference, left, against x from at: its
                                                                     * least-squares gain and what's left over, dB) */
{
    double xy = 0.0, xx = 0.0, r = 0.0;
    int i;
    for (i = 0; i < len && at + i < MAXF; i++) {
        const double d = (double)A[2 * (at + i)] - B[2 * (at + i)];
        xy += d * x[i], xx += (double)x[i] * x[i];
    }
    *gain = xy / (xx + 1e-30);
    for (i = 0; i < len && at + i < MAXF; i++) {
        const double d = (double)A[2 * (at + i)] - B[2 * (at + i)] - *gain * x[i];
        r += d * d;
    }
    return 10.0 * log10((r + 1e-30) / (*gain * *gain * xx + 1e-30));
}

static int rex;                                   /* (the creatures: registered once, the engine keeps them) */
static uint8_t file[1 << 21], file2[1 << 21];

int main(void)
{
    const int SCENE = 3;
    float *roar = tone(4.5, 330.0, 0.0, 0.05), *two = tone(4.5, 200.0, 4000.0, 0.03), *hi = tone(2.0, 3000.0, 0.0, 0.05);
    float *t3[3] = {tone(0.5, 220.0, 0.0, 0.05), tone(0.5, 330.0, 0.0, 0.05), tone(0.5, 440.0, 0.0, 0.05)};
    const int L45 = (int)(4.5 * SR), L05 = SR / 2, L2 = 2 * SR, len3[3] = {L05, L05, L05};
    int missing, other, i, k, at, n;
    double g, res;

    rex = pc_des_register("Rex Alpha");
    other = pc_des_register("Rex Beta");
    missing = pc_des_register("Ghost");
    CHECK(rex == 0 && other == 1 && missing == 2 && pc_des_register("rex alpha") == rex && pc_des_register("a/b") < 0 &&
          pc_des_count() == 3, "the registry: %d %d %d", rex, other, missing);

    /* a whole take, past 3 s, at its own pitch, as rendered */
    for (k = 0; k < 2; k++) {
        quiet_scene(SCENE);
        takes(rex, 1, &roar, &L45, k);
        pc_des_slot_set(0, rex);
        pc_play(1);
        play(k ? B : A, 20 * SR);
        if (!k) at = ncall ? call_at[0] : -1, n = ncall;
    }
    CHECK(n > 0 && at >= 0, "no designed call in 20 s (%d)", n);
    if (n > 0) {
        const int s = onset(at, roar, L45);
        const double r0 = rms_d(0, s + SR / 2, s + SR), r1 = rms_d(0, s + 4 * SR, s + (int)(4.4 * SR));
        res = fit(s, roar, L45, &g);
        CHECK(fabs(db(r1) - db(r0)) < 0.5, "the take's 4th second %.1f dB against its first (cut short?)", db(r1) - db(r0));
        CHECK(res < -40.0, "the call is not the take as rendered: %.1f dB left over after the best gain", res);
        CHECK(db(goertzel_d(0, s, s + 4 * SR, 330.0)) - db(goertzel_d(0, s, s + 4 * SR, 165.0)) > 60.0 &&
              db(goertzel_d(0, s, s + 4 * SR, 330.0)) - db(goertzel_d(0, s, s + 4 * SR, 660.0)) > 60.0,
              "not at its own pitch (330 Hz against 165 and 660)");
        OK("ok: a call is the whole 4.5 s take at its own pitch (4th second %+.2f dB of its first, %.0f dB left over "
           "against the take, gain %.3f)\n", db(r1) - db(r0), res, g);
    }
    CHECK(!en_des_over, "%u designed calls over another", en_des_over);
    NEXT;

    /* never the same take twice in a row; every take played */
    quiet_scene(SCENE);
    takes(rex, 3, t3, len3, 0);
    pc_des_slot_set(0, rex);
    pc_play(1);
    for (i = 0; i < 4; i++) play(0, 60 * SR);
    {
        int same = 0, used[3] = {0, 0, 0};
        for (i = 0; i < ncall; i++) {
            if (call_take[i] >= 0 && call_take[i] < 3) used[call_take[i]]++;
            if (i && call_take[i] == call_take[i - 1]) same++;
        }
        CHECK(ncall >= 12 && !same && used[0] && used[1] && used[2] && !en_des_over, "%d calls, %d the take before again "
              "(%d %d %d), %u over another", ncall, same, used[0], used[1], used[2], en_des_over);
        OK("ok: %d calls in 4 minutes, takes %d/%d/%d, never the same twice in a row, none over another\n", ncall, used[0],
           used[1], used[2]);
    }
    NEXT;

    /* the cast: designed and legacy creatures together, Answers 100, 10 minutes: one at a time, every slot heard */
    quiet_scene(SCENE);
    takes(rex, 1, &roar, &L45, 0);
    takes(other, 3, t3, len3, 0);
    pc_des_slot_set(0, rex);
    pc_cast_set(1, 11);
    pc_des_slot_set(2, other);
    pc_answers_set(100);
    pc_play(1);
    for (i = 0; i < 10; i++) play(0, 60 * SR);
    CHECK(en_crt_calls[0] && en_crt_calls[1] && en_crt_calls[2] && en_crt_answers && !en_crt_over && !en_des_over &&
          !en_crt_same, "the cast: calls %u %u %u, %u answers, %u over (designed %u), %u the same answering",
          en_crt_calls[0], en_crt_calls[1], en_crt_calls[2], en_crt_answers, en_crt_over, en_des_over, en_crt_same);
    OK("ok: a cast of two designed creatures and a legacy one, Answers 100, 10 minutes: calls %u/%u/%u, %u answers, "
       "none over another\n", en_crt_calls[0], en_crt_calls[1], en_crt_calls[2], en_crt_answers);
    NEXT;

    /* level: 50 a quarter of 100 (v squared); and the Call tone: none on a designed call (a 3 kHz take, Tone 0 and 100) */
    {
        double lv[2], tn[2];
        int j;
        for (j = 0; j < 4; j++) {
            for (k = 0; k < 2; k++) {
                quiet_scene(SCENE);
                takes(rex, 1, &hi, &L2, k);
                pc_des_slot_set(0, rex);
                if (j < 2) pc_set(P_CLLEVEL, j ? 50 : 100);
                else pc_set(P_CLTONE, j == 2 ? 0 : 100);
                pc_play(1);
                play(k ? B : A, 15 * SR);
                if (!k) at = ncall ? call_at[0] : 0;
            }
            at = onset(at, hi, L2);
            (j < 2 ? lv : tn)[j & 1] = rms_d(0, at + SR / 4, at + (int)(1.75 * SR));
        }
        CHECK(fabs(db(lv[1]) - db(lv[0]) + 12.04) < 0.3, "Calls 50 against 100: %.2f dB (a quarter: -12.04)",
              db(lv[1]) - db(lv[0]));
        CHECK(fabs(db(tn[1]) - db(tn[0])) < 0.05 && tn[0] > 0.0, "the Call tone moved a designed call: Tone 100 against 0 "
              "%.2f dB", db(tn[1]) - db(tn[0]));
        OK("ok: Calls 50 is %.2f dB of 100; Tone 0 and 100 the same (%.3f dB): no Call tone on it\n", db(lv[1]) - db(lv[0]),
           db(tn[1]) - db(tn[0]));
    }
    NEXT;

    /* distance: Creature 3 (the scene's own missing: only it calls) against the scene's own, near; quieter and darker */
    {
        double lo[2], hi4[2];
        int j;
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 2; k++) {
                quiet_scene(SCENE);
                takes(rex, 1, &two, &L45, k);
                pc_des_clear(missing);
                pc_des_slot_set(0, j ? missing : rex);
                if (j) pc_des_slot_set(2, rex);
                pc_play(1);
                play(k ? B : A, 30 * SR);
                if (!k) at = ncall ? call_at[0] : 0, n = ncall;
            }
            CHECK(n > 0, "%s: no call", j ? "far" : "near");
            if (j) CHECK(en_crt_dist == 2 && en_crt_calls[0] == 0, "far: distance %d, the scene's own called %u times",
                         en_crt_dist, en_crt_calls[0]);
            at = onset(at, two, L45);
            lo[j] = goertzel_d(0, at + SR / 2, at + 4 * SR, 200.0), hi4[j] = goertzel_d(0, at + SR / 2, at + 4 * SR, 4000.0);
        }
        CHECK(db(lo[1]) - db(lo[0]) < -7.0 && db(lo[1]) - db(lo[0]) > -16.0, "far's level against near: %.1f dB",
              db(lo[1]) - db(lo[0]));
        CHECK((db(hi4[1]) - db(lo[1])) - (db(hi4[0]) - db(lo[0])) < -3.0, "far not darker: 4 kHz against 200 Hz %.1f dB "
              "far, %.1f near", db(hi4[1]) - db(lo[1]), db(hi4[0]) - db(lo[0]));
        OK("ok: Creature 3 far off: %.1f dB of near at 200 Hz, 4 kHz a further %.1f dB down\n", db(lo[1]) - db(lo[0]),
           (db(hi4[1]) - db(lo[1])) - (db(hi4[0]) - db(lo[0])));
    }
    NEXT;

    /* reverb: Calls' reverb 100 leaves a tail after the take, 0 none (no more calls: chance 0 once it starts) */
    {
        double tail[2], body[2];
        int j;
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 2; k++) {
                quiet_scene(SCENE);
                takes(rex, 1, &hi, &L2, k);
                pc_des_slot_set(0, rex);
                pc_set(P_CLVERB, j ? 100 : 0);
                pc_play(1);
                ncall = 0;
                for (i = 0; i < 20 * SR && !ncall; i += 256) play((k ? B : A) + 2 * i, 256);
                pc_set(P_CLCHANCE, 0);
                play((k ? B : A) + 2 * i, 10 * SR);
                if (!k) at = i - 256;
            }
            at = onset(at, hi, L2);
            body[j] = rms_d(0, at + SR / 2, at + SR), tail[j] = rms_d(0, at + L2 + SR / 10, at + L2 + (int)(0.6 * SR));
        }
        CHECK(db(tail[0]) - db(body[0]) < -80.0 && db(tail[1]) - db(body[1]) > -40.0, "the tail after the take: %.1f dB "
              "of the call at reverb 0, %.1f at 100", db(tail[0]) - db(body[0]), db(tail[1]) - db(body[1]));
        OK("ok: the Calls' reverb: a tail %.1f dB of the call at 100, %.1f at 0\n", db(tail[1]) - db(body[1]),
           db(tail[0]) - db(body[0]));
    }
    NEXT;

    /* Mute Wild, Stop, Auto off: silent at once (within 20 ms); Freeze and Auto off: no new calls */
    {
        static const char *const what[3] = {"Mute Wild", "Stop", "Auto off"};
        int j;
        for (j = 0; j < 3; j++) {
            uint32_t c = 0;
            for (k = 0; k < 2; k++) {
                quiet_scene(SCENE);
                takes(rex, 1, &roar, &L45, k);
                pc_des_slot_set(0, rex);
                pc_play(1);
                ncall = 0;
                for (i = 0; i < 20 * SR && !ncall; i += 256) play((k ? B : A) + 2 * i, 256);
                play((k ? B : A) + 2 * i, SR);   /* (a second into it) */
                i += SR;
                pc_set(P_CLCHANCE, 0);      /* (no new call after it: Stop stops the call, not the creature) */
                if (j == 0) pc_tool_set(2, 127);
                else if (j == 1) pc_call(-1);
                else pc_tool_set(6, 0);
                c = en_des_calls;
                play((k ? B : A) + 2 * i, 20 * SR);
            }
            CHECK(db(rms_d(0, i + SR / 50, i + 20 * SR)) < -130.0 && db(rms_d(1, i + SR / 50, i + 20 * SR)) < -130.0 &&
                  rms_d(0, i - SR / 2, i) > 1e-4, "%s: the creature still sounds (%.1f dB)", what[j],
                  db(rms_d(0, i + SR / 50, i + 20 * SR)));
            if (j == 2) CHECK(en_des_calls == c, "Auto off: %u calls after it", en_des_calls - c);
            OK("ok: %s: the call silent within 20 ms (%.0f dB)%s\n", what[j],
               db(rms_d(0, i + SR / 50, i + 20 * SR)), j == 2 ? ", no more calls" : "");
            NEXT;
        }
        quiet_scene(SCENE);
        takes(rex, 3, t3, len3, 0);
        pc_des_slot_set(0, rex);
        pc_play(1);
        play(0, 10 * SR);
        pc_tool_set(0, 1);
        play(0, SR);
        {
            const uint32_t c = en_des_calls;
            play(0, 60 * SR);
            CHECK(en_des_calls == c, "Freeze: %u calls after it", en_des_calls - c);
        }
        OK("ok: Freeze: no calls in a minute\n");
        NEXT;
    }

    /* answers: the pads (Auto off) answered by designed creatures as Creature 2 and 3 */
    quiet_scene(SCENE);
    takes(rex, 3, t3, len3, 0);
    takes(other, 1, &roar, &L45, 0);
    pc_des_slot_set(1, rex);
    pc_des_slot_set(2, other);
    CHECK(pc_cast_get(1) == -1 && pc_cast_get(2) == -1, "a designed Creature 2/3 left a legacy one under it: %d %d",
          pc_cast_get(1), pc_cast_get(2));
    pc_answers_set(100);
    pc_tool_set(6, 0);
    pc_play(1);
    for (i = 0; i < 6; i++) {
        pc_call(i);
        play(0, 14 * SR);
    }
    CHECK(en_crt_answers >= 3 && en_des_calls >= 3 && !en_crt_over && !en_des_over, "the pads: %u answers, %u designed "
          "calls, %u over another", en_crt_answers, en_des_calls, en_crt_over);
    OK("ok: 6 pads answered %u times by designed creatures as Creature 2 and 3, none over another\n", en_crt_answers);
    NEXT;

    /* a missing creature: silent and starting nothing; bit-exact a single silent take's run */
    for (k = 0; k < 2; k++) {
        quiet_scene(SCENE);
        pc_des_clear(missing);
        if (k) takes(missing, 1, &roar, &L45, 1);
        pc_des_slot_set(0, missing);
        pc_play(1);
        play(k ? B : A, 30 * SR);
        if (!k) CHECK(ncall == 0 && pc_des_takes(missing) == 0, "missing: %d calls", ncall);
    }
    CHECK(!memcmp(A + 2048, B + 2048, sizeof(float) * (2 * 30 * SR - 2048)), "missing: not the same as a silent take "
          "(%.1f dB)", db(rms_d(0, 1024, 30 * SR)));   /* (from 23 ms: the first ms carry what the test before left in the
                                                  * mix's delays, which pc_init doesn't clear, nothing of a call) */
    pc_des_clear(missing);
    OK("ok: a missing creature: no calls, the scene bit-exact as with a silent take\n");
    NEXT;

    /* the project (v17, and v15 written from it): slots by name, a name unknown comes back known and missing, a v14
     * project all legacy */
    {
        int len, j, id;
        char nm[64];
        quiet_scene(SCENE);
        pc_des_slot_set(0, rex);
        pc_scene(5);
        pc_des_slot_set(2, other);
        len = pc_save(file, sizeof file);
        CHECK(len > 0, "save: %d", len);
        pc_des_slot_set(2, -1);
        pc_scene(SCENE);
        pc_des_slot_set(0, -1);
        CHECK(!pc_load(file, len), "load refused");
        CHECK(pc_des_scene_slot(SCENE, 0) == rex && pc_des_scene_slot(5, 2) == other && pc_des_scene_slot(5, 0) == -1 &&
              pc_des_scene_slot(SCENE, 1) == -1, "the slots back: %d %d", pc_des_scene_slot(SCENE, 0), pc_des_scene_slot(5, 2));
        memcpy(file2, file, (size_t)len);
        for (j = 0; j + 9 <= len; j++)
            if (!memcmp(file2 + j, "Rex Alpha", 9)) file2[j + 8] = 'Z';   /* ("Rex AlphZ": unknown) */
        seal(file2, 17u, len);
        CHECK(!pc_load(file2, len), "load of an unknown name refused");
        id = pc_des_scene_slot(SCENE, 0);
        CHECK(id >= 0 && pc_des_name(id, nm, sizeof nm) > 0 && !strcmp(nm, "Rex AlphZ") && pc_des_takes(id) == 0,
              "the unknown name: id %d, '%s', %d takes", id, id >= 0 ? nm : "", id >= 0 ? pc_des_takes(id) : -1);
        j = as_old(file, len, 15, file2);         /* (v15: thirty scenes) */
        pc_des_slot_set(0, -1);
        CHECK(!pc_load(file2, j), "a v15 project refused");
        CHECK(pc_des_scene_slot(SCENE, 0) == rex && pc_des_scene_slot(5, 2) == other && pc_des_scene_slot(5, 0) == -1,
              "v15: the slots back: %d %d", pc_des_scene_slot(SCENE, 0), pc_des_scene_slot(5, 2));
        for (j = 0; j + 4 <= len; j++)
            if (!memcmp(file + j, "NCSD", 4)) break;
        CHECK(j + 4 <= len, "no NCSD part");
        memcpy(file2, file, (size_t)j);
        seal(file2, 17u, j);
        CHECK(pc_load(file2, j) != 0, "a v17 project without its NCSD part opened");
        j = as_old(file, len, 14, file2);
        CHECK(!pc_load(file2, j), "a v14 project refused");
        CHECK(pc_des_scene_slot(SCENE, 0) == -1 && pc_des_scene_slot(5, 2) == -1, "v14: designed slots left %d %d",
              pc_des_scene_slot(SCENE, 0), pc_des_scene_slot(5, 2));
        seal(file2, 15u, j);
        CHECK(pc_load(file2, j) != 0, "a v15 project without its NCSD part opened");
        OK("ok: the project keeps the slots by name; an unknown name comes back missing; v14 opens all legacy\n");
    }
    NEXT;

    /* back to legacy: choosing a legacy creature, Creature 2 none, the cast cleared, Reset scene, scene by scene */
    pc_init();
    pc_scene(5);
    pc_des_slot_set(0, rex), pc_des_slot_set(1, other);
    pc_scene(SCENE);
    pc_des_slot_set(0, rex), pc_des_slot_set(1, rex), pc_des_slot_set(2, other);
    pc_set(P_CLVOICE, 7);
    CHECK(pc_des_slot_get(0) == -1 && pc_des_slot_get(1) == rex, "a legacy creature chosen: %d %d", pc_des_slot_get(0),
          pc_des_slot_get(1));
    pc_cast_set(1, -1);
    CHECK(pc_des_slot_get(1) == -1 && pc_des_slot_get(2) == other, "Creature 2 none: %d %d", pc_des_slot_get(1),
          pc_des_slot_get(2));
    pc_tool_action(4);
    CHECK(pc_des_slot_get(2) == -1 && pc_des_scene_slot(5, 0) == rex && pc_des_scene_slot(5, 1) == other, "Reset scene: "
          "%d, scene 5 %d %d", pc_des_slot_get(2), pc_des_scene_slot(5, 0), pc_des_scene_slot(5, 1));
    pc_cast_clear();
    CHECK(pc_des_scene_slot(5, 0) == rex && pc_des_scene_slot(5, 1) == -1, "the cast cleared: scene 5 %d %d",
          pc_des_scene_slot(5, 0), pc_des_scene_slot(5, 1));
    pc_init();
    CHECK(pc_des_scene_slot(5, 0) == -1 && pc_des_count() >= 3, "a new project: %d", pc_des_scene_slot(5, 0));
    OK("ok: a legacy creature, Creature 2 none, Reset scene, the cast cleared, a new project: the right slots back\n");
    NEXT;

    /* Audition: the take alone, over the scene, through the master level; its end; stopped when asked */
    for (k = 0; k < 2; k++) {
        pc_init();
        takes(rex, 3, t3, len3, 0);
        play(k ? B : A, SR / 2);
        if (!k) pc_des_audition(rex, 1);
        CHECK(pc_des_auditioning() == (k ? -1 : rex), "auditioning: %d", pc_des_auditioning());
        play((k ? B : A) + SR, SR);
    }
    {
        const double gm = pc_master_get() / 4096.0;
        double worst = 0.0;
        for (i = 0; i < L05; i++) {
            const double e = fabs((double)A[2 * (SR / 2 + i)] - B[2 * (SR / 2 + i)] - t3[1][i] * gm);
            const double e2 = fabs((double)A[2 * (SR / 2 + i) + 1] - B[2 * (SR / 2 + i) + 1] - t3[1][i] * gm);
            if (e > worst) worst = e;
            if (e2 > worst) worst = e2;
        }
        CHECK(worst < 1e-6 && rms_d(0, SR / 2 + L05, SR + SR / 2) == 0.0 && pc_des_auditioning() == -1, "Audition: off by "
              "%g; after its end %.1f dB; auditioning %d", worst, db(rms_d(0, SR / 2 + L05, SR + SR / 2)), pc_des_auditioning());
        pc_des_audition(rex, -1);
        CHECK(pc_des_auditioning() == rex, "Audition at random: not playing");
        pc_des_audition(-1, 0);
        CHECK(pc_des_auditioning() == -1, "Audition: not stopped");
        pc_des_audition(rex, 0);
        pc_des_clear(rex);
        CHECK(pc_des_auditioning() == -1, "Audition: its takes cleared, still playing");
        play(0, SR / 10);
        OK("ok: Audition: take x master/4096 exactly (within %g), over the scene, ends with the take, stops when asked\n",
           worst);
    }
    NEXT;

    if (fails) printf("%d FAILED\n", fails);
    else printf("PASS\n");
    return fails != 0;
}
