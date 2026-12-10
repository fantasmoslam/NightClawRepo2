/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: the creature cast (amb.c crt_). Each scene's Creature 2 (middle distance) and 3 (far) beside the
 * scene's own call (near), calling in the Lead's gaps and answering each other, the Lead and the pads:
 *   - no cast and Answers 0: the calls as they were (none through the cast);
 *   - the cast's calls never overlap, never start in the Lead's phrase, and an answer is never the same creature
 *     while another is there; the Lead, the pads and the creatures get answered;
 *   - near is louder and brighter than the middle, the middle than far;
 *   - Mute Wild, Calls level 0, Freeze and Auto off stop them, and a stop (the pads' Stop) leaves nothing due.
 * Build: gcc -O2 -std=c99 -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp desktop/test_calls.c amb.c ptd.o -lm */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "amb.h"
#include "../firmware/src/pt/pt.h"

void en_midi_out(uint32_t s, uint32_t a, uint32_t b) { (void)s; (void)a; (void)b; }
void pt_host_seed(uint32_t s);
extern volatile uint32_t en_crt_calls[4], en_crt_answers, en_crt_lead_answers, en_crt_over, en_crt_in_phrase, en_crt_same;
extern volatile int8_t en_crt_now, en_crt_dist;
extern volatile int16_t en_crt_creature;

static int fails, f0;                             /* (f0: the failures before this part) */
#define OK if (fails == f0) printf
#define NEXT f0 = fails
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } } while (0)
static int32_t pcm[512];

static void zero(void)
{
    int i;
    for (i = 0; i < 4; i++) en_crt_calls[i] = 0;
    en_crt_answers = en_crt_lead_answers = en_crt_over = en_crt_in_phrase = en_crt_same = 0;
    en_call_hits = 0;
}
static void scene(int i, uint32_t seed)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p;
    en_init();
    en_freeze(0);                                 /* (Freeze and the mutes outlive en_init) */
    en_mute(0);
    en_seed(seed);
    en_piece(i, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++) en_set(p, pp[p]);
    en_pool(pl);
    en_piece_theme(i);
    en_drum_pattern(en_piece_beat(i));
    en_regrow();
    zero();
}
static void seconds(double s)
{
    long b, n = (long)(s * 44100.0 / 256.0);
    for (b = 0; b < n; b++) en_render(pcm, 256, 2048);
}
static uint32_t total(void) { return en_crt_calls[0] + en_crt_calls[1] + en_crt_calls[2] + en_crt_calls[3]; }

int main(void)
{
    int i, d;
    uint32_t over = 0, in_phrase = 0, same = 0, calls = 0, answers = 0, lead = 0;

    /* no cast, Answers 0: the old calls, none through the cast */
    scene(0, 1);
    en_desktop_cast(-1, -1);
    en_desktop_answers(0);
    en_calls_auto(1);
    en_play(1);
    seconds(240);
    CHECK(en_call_hits > 3 && total() == 0, "no cast: %u calls, %u through the cast", en_call_hits, total());
    en_call(2);
    seconds(4);
    CHECK(en_crt_calls[3] == 0 && en_crt_answers == 0, "no cast: a pad went through the cast");
    OK("ok: no cast and Answers 0: %u calls as before, none through the cast, a pad unanswered\n", en_call_hits);
    NEXT;

    /* every scene with its own cast, Answers at the factory 40 and at 100 */
    for (d = 0; d < 2; d++)
        for (i = 0; i < EN_NPIECES; i++) {
            scene(i, 7391u + (uint32_t)i);
            en_desktop_cast(en_piece_cast(i, 1), en_piece_cast(i, 2));
            en_desktop_answers(d ? 100 : 40);
            en_calls_auto(1);
            en_play(1);
            seconds(300);
            CHECK(total() > 0, "%s: no creature called in 5 minutes", en_piece_name(i));
            CHECK(!en_crt_over && !en_crt_in_phrase && !en_crt_same, "%s, Answers %d: %u overlapping, %u in the Lead's "
                  "phrase, %u the same creature answering", en_piece_name(i), d ? 100 : 40, en_crt_over,
                  en_crt_in_phrase, en_crt_same);
            over += en_crt_over, in_phrase += en_crt_in_phrase, same += en_crt_same;
            calls += total(), answers += en_crt_answers, lead += en_crt_lead_answers;
            if (d && en_piece_cast(i, 1) >= 0)
                CHECK(en_crt_calls[1] + en_crt_calls[2] > 0, "%s: its cast never called", en_piece_name(i));
        }
    CHECK(answers > calls / 5, "%u answers in %u calls", answers, calls);
    CHECK(lead > 10, "the Lead answered %u times", lead);
    OK("ok: the thirty scenes' casts, 5 minutes each at Answers 40 and 100: %u calls, %u answers, %u to the Lead; "
           "%u overlapping, %u in the Lead's phrase, %u the same creature answering\n", calls, answers, lead, over,
           in_phrase, same);
    NEXT;

    /* a cast sharing the scene's creature: an answer is the other one, or the same one further off, never itself */
    scene(5, 21);
    en_set(P_CLVOICE, 3);
    en_set(P_CLCHANCE, 100);
    en_desktop_cast(3, 9);
    en_desktop_answers(100);
    en_calls_auto(1);
    en_play(1);
    seconds(600);
    CHECK(en_crt_answers > 10 && !en_crt_same && !en_crt_over, "a shared creature: %u answers, %u by the same creature",
          en_crt_answers, en_crt_same);
    OK("ok: a cast sharing the scene's creature: %u answers, never the same creature answering itself\n", en_crt_answers);
    NEXT;

    /* the pads: answered by the cast, and Stop leaves nothing due */
    scene(3, 11);
    en_desktop_cast(en_piece_cast(3, 1), en_piece_cast(3, 2));
    en_desktop_answers(100);
    en_play(1);
    for (i = 0; i < 6; i++) {
        en_call(i);
        seconds(14);
    }
    CHECK(en_crt_calls[3] == 6 && en_crt_answers >= 3 && !en_crt_over, "pads: %u pad calls, %u answers, %u overlapping",
          en_crt_calls[3], en_crt_answers, en_crt_over);
    OK("ok: the pads (Auto off): 6 calls, %u answered by the cast\n", en_crt_answers);
    NEXT;
    for (i = 0; i < 20; i++) {
        en_call(1);
        seconds(4.0);                             /* (its answer due, then:) */
        en_call(-1);
        seconds(0.05);
        {
            const uint32_t c = total();
            seconds(8);
            CHECK(total() == c, "Stop: a creature called after it (%u)", total() - c);
        }
    }
    OK("ok: Stop leaves nothing to answer\n");
    NEXT;

    /* what stops them: Mute Wild, Calls level 0, Freeze, Auto off */
    for (d = 0; d < 4; d++) {
        uint32_t c;
        scene(0, 5);
        en_desktop_cast(en_piece_cast(0, 1), en_piece_cast(0, 2));
        en_desktop_answers(100);
        en_set(P_CLCHANCE, 100);
        en_calls_auto(1);
        en_play(1);
        seconds(30);
        CHECK(total() > 0, "no creature called before the stop");
        if (d == 0) en_mute(EN_M_WILD);
        if (d == 1) en_set(P_CLLEVEL, 0);
        if (d == 2) en_freeze(1);
        if (d == 3) en_calls_auto(0);
        seconds(10);                              /* (a call already going finishes; one due) */
        c = total();
        seconds(120);
        CHECK(total() == c, "%s: %u more calls", d == 0 ? "Mute Wild" : d == 1 ? "Calls 0" : d == 2 ? "Freeze" : "Auto off",
              total() - c);
        if (d == 3) {
            en_call(0);
            seconds(20);
            CHECK(en_crt_calls[3] == 1 && en_crt_answers > 0, "Auto off: a pad not answered by the cast");
        }
    }
    OK("ok: Mute Wild, Calls level 0, Freeze and Auto off stop the cast; a pad is still answered with Auto off\n");
    NEXT;

    /* distance: one creature in all three places, the music silent and dry; near louder and brighter than middle,
     * middle than far */
    {
        double e[3] = {0}, dd[3] = {0}, lr[3][2] = {{0}}, quiet = 0;
        long n[3] = {0}, b, nq = 0;
        int j, run;
        float lp = 0.0f;                          /* (brightness: the share above about 400 Hz) */
        for (run = 0; run < 3; run++) {           /* (three runs, each from known dice, whatever played before: the
                                                  * creature's calls vary call to call, so a level is many calls') */
            pt_host_seed(0x1234567u + (uint32_t)run);
            scene(0, 99 + run);
            en_set(P_CHORD, 0), en_set(P_SEQ, 0), en_set(P_SEQ2, 0), en_set(P_LEAD, 0), en_set(P_SKLEVEL, 0);
            en_set(P_CRACKLE, 0), en_set(P_REVERB, 0), en_set(P_ECHO, 0), en_set(P_CLLEVEL, 60), en_set(P_CLCHANCE, 100);
            en_set(P_CLVOICE, 13);                    /* (the Ptero: a bright one, its tone filtered as it goes) */
            en_mute(EN_M_CHORD | EN_M_PINGS | EN_M_BASS | EN_M_KICK | EN_M_HATS | EN_M_NOISE);   /* (all but the calls) */
            en_desktop_cast(13, 13);
            en_desktop_answers(0);
            en_calls_auto(1);
            en_play(1);
            for (b = 0; b < (long)(600.0 * 44100.0 / 256.0); b++) {
                en_render(pcm, 256, 2048);
                if (en_crt_now < 0 || en_crt_dist < 0 || en_crt_dist > 2) {
                    for (j = 0; j < 512; j++) {
                        const double x = (double)pcm[j] / 8388608.0;
                        quiet += x * x;
                    }
                    nq++;
                    continue;
                }
                d = en_crt_dist;
                for (j = 0; j < 256; j++) {
                    const float l = (float)pcm[2 * j] / 8388608.0f, r = (float)pcm[2 * j + 1] / 8388608.0f, m = l + r;
                    e[d] += (double)m * m;
                    lp += 0.055f * (m - lp);
                    dd[d] += (double)(m - lp) * (m - lp);
                    lr[d][0] += (double)l * l, lr[d][1] += (double)r * r;
                }
                n[d]++;
            }
        }
        printf("between calls: %.1f dB\n", 10.0 * log10(quiet / (double)(nq ? nq : 1) / 512.0 + 1e-30));
        for (d = 0; d < 3; d++) {
            CHECK(n[d] > 0, "distance %d never called", d);
            if (n[d]) {
                printf("distance %d: %ld blocks, level %.1f dB, brightness %.4f, left-right %.1f dB\n", d, n[d],
                       10.0 * log10(e[d] / (double)n[d] / 256.0 + 1e-30), dd[d] / (e[d] + 1e-30),
                       10.0 * log10((lr[d][0] + 1e-30) / (lr[d][1] + 1e-30)));
                e[d] /= (double)n[d];
            }
        }
        for (d = 0; d < 2; d++) {
            CHECK(e[d] > e[d + 1] * 2.0, "distance %d not louder than %d", d, d + 1);
            CHECK(dd[d] / e[d] > dd[d + 1] / e[d + 1] * 1.1, "distance %d not brighter than %d", d, d + 1);
        }
        CHECK(lr[1][0] / lr[1][1] > lr[0][0] / lr[0][1] * 1.25, "the middle not to the left of near");
        OK("ok: near louder and brighter than the middle, the middle than far; the middle to the left\n");
        NEXT;
    }

    /* every creature's level: its loudest 50 ms (notes 36 and 48, as the cast plays them, velocity 87, ten calls each,
     * the mean); every creature after the first eight at their median less 2 dB, as set; every call finite */
    {
        static float fb[256];
        double lv[PT_NCALL], med[8], target;
        int k, o, r, j, b;
        for (k = 0; k < PT_NCALL; k++) {
            double sum = 0, pk = 0;
            int finite = 1;
            for (o = 0; o < 2; o++)
                for (r = 0; r < 10; r++) {
                    static double win[1000];
                    double best = 0;
                    int nb = 0;
                    pt_quiet(PT_CALLS);
                    pt_sound(PT_CALLS, k);
                    pt_note_on(PT_CALLS, 36 + 12 * o, 87, 3u * 44100u);
                    for (b = 0; b < 5 * 44100 / 256; b++) {
                        double e = 0;
                        if (pt_render(PT_CALLS, fb, 256))
                            for (j = 0; j < 256; j++) {
                                finite &= isfinite(fb[j]) != 0;
                                e += (double)fb[j] * fb[j];
                                if (fabs(fb[j]) > pk) pk = fabs(fb[j]);
                            }
                        win[nb++] = e;
                    }
                    for (b = 0; b + 9 <= nb; b++) {
                        double e = 0;
                        for (j = 0; j < 9; j++) e += win[b + j];
                        if (e > best) best = e;
                    }
                    sum += 10.0 * log10(best / (9 * 256.0) + 1e-30);
                }
            lv[k] = sum / 20.0;
            CHECK(finite && pk < 4.0, "%s: not finite, or its peak %.2f", pt_name(PT_CALLS, k), pk);   /* (the layer's floats: the mix takes them down) */
        }
        pt_quiet(PT_CALLS);
        for (k = 0; k < 8; k++) med[k] = lv[k];
        for (k = 0; k < 8; k++)
            for (j = k + 1; j < 8; j++)
                if (med[j] < med[k]) { double t = med[k]; med[k] = med[j]; med[j] = t; }
        target = (med[3] + med[4]) / 2.0 - 2.0;
        for (k = 8; k < PT_NCALL; k++)   /* (a call's bursts differ from call to call: 1 dB) */
            CHECK(fabs(lv[k] - target) < 1.0, "%s: %.2f dB, not %.2f", pt_name(PT_CALLS, k), lv[k], target);
        OK("ok: every creature after the first eight (Classic's twelve, Layered SAURUS 2's twenty-two, Big Rex) within 1 dB of "
           "%.1f dB (the first eight's median less 2 dB); all finite\n", target);
        NEXT;
    }
    {   /* Layered SAURUS 2: its own engine, beside Classic; its creature names Classic's own, a "2" after; then Big Rex */
        int k, n2 = 0;
        for (k = 0; k < PT_NCALL; k++)
            n2 += strstr(pt_name(PT_CALLS, k), " 2") != NULL;
        CHECK(PT_NCALL == 43 && n2 == 22 && !strcmp(pt_name(PT_CALLS, 42), "Big Rex"), "%d creatures, %d of them Layered, the last %s",
              PT_NCALL, n2, pt_name(PT_CALLS, PT_NCALL - 1));
        for (k = 0; k < 20; k++)
            CHECK(strstr(pt_name(PT_CALLS, k), " 2") == NULL, "Classic's %d is now %s", k, pt_name(PT_CALLS, k));
        OK("ok: twenty Classic creatures in their places, Layered SAURUS 2's twenty-two after them, then Big Rex\n");
        NEXT;
    }

    /* every creature through the cast */
    for (i = 0; i < PT_NCALL; i++) {
        scene(0, 3);
        en_desktop_cast(i, -1);
        en_desktop_answers(100);
        en_set(P_CLVOICE, (i + 1) % PT_NCALL);
        en_play(1);
        en_call((i + 1) % PT_NCALL);
        {
            int heard = 0, k;
            for (k = 0; k < 40 * 44100 / 256 && !heard; k++) {
                en_render(pcm, 256, 2048);
                heard = en_crt_now == 1 && en_crt_creature == i;
            }
            CHECK(heard, "%s never answered a pad", pt_name(PT_CALLS, i));
        }
    }
    OK("ok: each of the %d creatures answers as Creature 2\n", PT_NCALL);
    NEXT;

    printf(fails ? "FAIL: %d\n" : "PASS: the creature cast\n", fails);
    return fails != 0;
}
