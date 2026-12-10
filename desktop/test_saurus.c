/* SPDX-License-Identifier: GPL-3.0-only */
/* SAURUS's controls on the dinosaur voices (19 November 2026; pt.c pt_saurus, pc_engine.c pc_saurus_*): every one of
 * the sixteen changes the sound, the right way where there is one (MOUTH open brighter (on a call, not darker), SIZE big darker, the LFO to the
 * level a tremolo at its RATE, on SYNC a note value of the scene's tempo); a change reaches a held note; a voice that
 * isn't SAURUS plays as ever whatever was set; through the app: the voice's own until set, each scene's own, Reset
 * scene and the reset back to the voice's, kept in a project (v9), v8 opening with the voices' own, bad values refused;
 * the creature calls: each cast slot's own whenever it calls (the generator, the cast, a pad of its creature), a pad of
 * a creature not in the cast its own, another creature in a slot starting at its own (calls_app). 
 *   gcc -std=gnu99 -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -o test_saurus desktop/test_saurus.c desktop/pc_engine.c \
 *       firmware/src/dsp/amb.c ptd.o -lm */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "amb.h"
#include "../firmware/src/pt/pt.h"
#include "test_files.h"

void pc_init(void); void pc_scene(int); void pc_set(int, int); int pc_get(int); int pc_save(uint8_t *, int);
int pc_load(const uint8_t *, int); int pc_save_size(void); int pc_voice_param(int); void pc_play(int);
void pc_render(float *, int); void pc_tool_action(int); int pc_track_param(int, int);
int pc_saurus_count(void); int pc_saurus_sets(void); int pc_saurus_active(int); int pc_saurus_min(int, int); int pc_saurus_max(int, int);
int pc_saurus_custom(int, int); int pc_saurus_get(int, int); void pc_saurus_set(int, int, int); void pc_saurus_reset(int);
void pc_saurus_text(int, int, int, char *); int pc_saurus_sound(int); void pc_call(int); int pc_cast_get(int); void pc_cast_set(int, int); void pc_cast_clear(void);

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
enum { CALL, SIZE, SWOOP, LEN, GROWL, BRTH, MOUTH, WILD, RATE, WAVE, SYNC, FADE, TOPIT, TOMOUTH, TOAMP, ENVMOUTH };
static const char *const NAME[PT_NSAU] = {"CALL", "SIZE", "SWOOP", "LEN", "GROWL", "BRTH", "MOUTH", "WILD", "RATE", "WAVE",
                                          "SYNC", "FADE", "LFO>PITCH", "LFO>MOUTH", "LFO>LEVEL", "ENV>MOUTH"};
#define SR 44100
#define N (SR * 9)
static float buf[N + 64];
static const int OWN[4] = {EN_NCV, EN_NSV, EN_NBV, EN_NS2V};
#define SAUROPOD (PT_NDRONE - 1 - PT_NPL)
#define REXROAR (PT_NLEAD - 1 - PT_NPL)   /* (after each, the track's Surge) */

/* the layer alone on pt.c: sound k, what's set (pairs of control and value, -1 ending them), a chord or a note held
 * 0.1 s in for secs; an optional change at `at` s (control, value). Returns a hash of the samples */
static uint32_t take(int l, int k, const int *set, double secs, double at, int ctl, int val)
{
    static const int chord[3] = {41, 48, 53};
    uint32_t h = 2166136261u;
    int i, j, n = (int)(secs * SR), a = (int)(at * SR);
    for (j = 0; j < PT_NSAU; j++)
        pt_saurus(l, j, PT_SAU_OWN);
    pt_quiet(l);
    pt_sound(l, -1);
    pt_sound(l, k);
    for (i = 0; set && set[i] >= 0; i += 2)
        pt_saurus(l, set[i], set[i + 1]);
    if (l == PT_DRONE)
        for (i = 0; i < 3; i++)
            pt_note_on(l, chord[i], 96, 0);
    else
        pt_note_on(l, 55, 96, 0);
    memset(buf, 0, sizeof buf);
    for (i = 0; i < n; i += 32) {
        if (ctl >= 0 && i <= a && i + 32 > a)
            pt_saurus(l, ctl, val);
        pt_render(l, buf + i, 32);
    }
    for (i = 0; i < n; i++) {
        uint32_t u;
        memcpy(&u, &buf[i], 4);
        h = (h ^ u) * 16777619u;
    }
    return h;
}
static double rms(int a, int b)
{
    double s = 0.0;
    int i;
    for (i = a; i < b; i++)
        s += (double)buf[i] * buf[i];
    return sqrt(s / (b > a ? b - a : 1));
}
static double bright(int a, int b)                /* what's above 500 Hz against the whole, dB (a one-pole's split) */
{
    const double k = 1.0 - exp(-6.28318531 * 500.0 / SR);
    double lp = 0.0, s = 0.0, h = 0.0;
    int i;
    for (i = 0; i < b; i++) {
        lp += (buf[i] - lp) * k;
        if (i >= a)
            s += (double)buf[i] * buf[i], h += (buf[i] - lp) * (buf[i] - lp);
    }
    return 10.0 * log10((h + 1e-30) / (s + 1e-30));
}
static double diff_db(const float *x, const float *y, int a, int b)   /* how far apart: their difference against x, dB */
{
    double s = 0.0, d = 0.0;
    int i;
    for (i = a; i < b; i++) {
        s += (double)x[i] * x[i];
        d += (double)(x[i] - y[i]) * (x[i] - y[i]);
    }
    return 10.0 * log10((d + 1e-30) / (s + 1e-30));
}
/* the period of a full-depth square tremolo: the mean time between its rises (10 ms windows' RMS from silence over a
 * floor, after 30 ms under it) between a and b; lo, hi: the period it may be (0 if fewer than two rises) */
static double period(int a, int b, double lo, double hi)
{
    const int w = SR / 100;
    double first = -1.0, last = -1.0, peak = 0.0, p;
    int i, quiet = 0, rises = 0;
    for (i = a; i + w <= b; i += w) {
        double s = 0.0;
        int j;
        for (j = i; j < i + w; j++)
            s += (double)buf[j] * buf[j];
        if (sqrt(s / w) > peak)
            peak = sqrt(s / w);
    }
    for (i = a; i + w <= b; i += w) {
        double s = 0.0;
        int j;
        for (j = i; j < i + w; j++)
            s += (double)buf[j] * buf[j];
        if (sqrt(s / w) < peak * 0.05)
            quiet++;
        else {
            if (quiet >= 3) {
                last = (double)i / SR;
                if (first < 0.0)
                    first = last;
                rises++;
            }
            quiet = 0;
        }
    }
    p = rises >= 2 ? (last - first) / (rises - 1) : 0.0;
    return p >= lo && p <= hi ? p : 0.0;
}

static float ref[N];
/* the engine: each control, at its two ends (CALL: TUNED against ROAR; the LFO's own with its depth to the level up),
 * changes what the voice plays */
static void every_control(void)
{
    static const int L2[4] = {PT_DRONE, PT_LEAD, PT_CALLS, PT_CALLS}, K2[4] = {SAUROPOD, REXROAR, 11, 21};
    static const char *const PART[4] = {"Drone", "Lead", "Calls (Classic)", "Calls (SAURUS 2)"};
    int c, v;
    for (v = 0; v < 4; v++) {
        const int l = L2[v], k = K2[v];
        for (c = 0; c < PT_NSAU; c++) {
            int lo = 0, hi = 0, set[8], n = 0, a, b;
            double d;
            pt_saurus_range(l, k, c, &lo, &hi);
            if (c == CALL)
                lo = l == PT_CALLS ? 0 : 14, hi = 2;     /* (TUNED, or a creature's HOLD; ROAR) */
            if (c == SWOOP || c == LEN)                  /* (a call's contour: TUNED has none, so on ROAR) */
                set[n++] = CALL, set[n++] = 2;
            if (c == RATE || c == WAVE || c == SYNC || c == FADE)   /* (the LFO heard: on the level) */
                set[n++] = TOAMP, set[n++] = 127;
            if (c == WAVE)
                lo = 0, hi = 3;                          /* (SIN, SQR) */
            if (c == SYNC)
                lo = 0, hi = 5, set[n++] = RATE, set[n++] = 20;   /* (OFF at a slow RATE, 1/4 at 120 BPM) */
            set[n] = c, set[n + 1] = lo, set[n + 2] = -1;
            take(l, k, set, 4.0, 0, -1, 0);
            memcpy(ref, buf, sizeof ref);
            set[n + 1] = hi;
            take(l, k, set, 4.0, 0, -1, 0);
            a = SR / 2, b = 4 * SR;
            d = diff_db(ref, buf, a, b);
            CHECK(d > -20.0, "%s %s: %s %d against %d changes it by %.1f dB only", PART[v], pt_name(l, k),
                  NAME[c], hi, lo, d);
        }
        {                                                /* the ways that have a direction */
            int s0[4] = {MOUTH, 0, -1}, s1[4] = {MOUTH, 127, -1};
            const int w0 = l == PT_CALLS ? SR / 20 : SR, w1 = l == PT_CALLS ? SR * 3 / 2 : 3 * SR;   /* (a call: its body) */
            double b0, b1, z0, z1;
            take(l, k, s0, 3.0, 0, -1, 0), b0 = bright(w0, w1);
            take(l, k, s1, 3.0, 0, -1, 0), b1 = bright(w0, w1);
            /* (a call's own mouth moves with its shape and opens with a harder note: MOUTH's part there is small, under
             * 1 dB above 500 Hz on Tyrant and Tyrant 2, so for the calls only its direction: not darker) */
            CHECK(b1 > b0 + (l == PT_CALLS ? 0.0 : 1.0), "%s: MOUTH open (%.1f dB above 500 Hz) not brighter than closed (%.1f)",
                  pt_name(l, k), b1, b0);
            s0[0] = s1[0] = SIZE;
            take(l, k, s0, 3.0, 0, -1, 0), z0 = bright(w0, w1);
            take(l, k, s1, 3.0, 0, -1, 0), z1 = bright(w0, w1);
            CHECK(z1 < z0 - 1.0, "%s: SIZE big (%.1f dB above 500 Hz) not darker than small (%.1f)", pt_name(l, k), z1, z0);
            printf("ok: %s %s: all sixteen controls change it; above 500 Hz, MOUTH 0 -> 127 %.1f -> %.1f dB, SIZE %.1f -> %.1f\n",
                   PART[v], pt_name(l, k), b0, b1, z0, z1);
        }
    }
}
/* the LFO's tremolo at its RATE, and on SYNC at the scene's tempo (pt_lfo_tempo, amb.c's tempo_set) */
static void lfo(void)
{
    int s[12] = {TOAMP, 127, WAVE, 3, RATE, 0, SYNC, 0, GROWL, 0, -1}, i;   /* (the growl off: its own flutter) */
    double p1, p2;
    static const int SY[3] = {5, 4, 3};               /* (1/4, 1/2, 1BAR) */
    static const int BPM[2] = {120, 90};
    for (i = 0; i < 2; i++) {
        int j;
        pt_lfo_tempo(BPM[i]);
        for (j = 0; j < 3; j++) {
            const double want = 60.0 / BPM[i] * (SY[j] == 5 ? 1 : SY[j] == 4 ? 2 : 4);
            s[5] = 20, s[7] = SY[j];
            take(PT_DRONE, SAUROPOD, s, 9.0, 0, -1, 0);
            p1 = period(SR, 9 * SR, want * 0.6, want * 1.4);
            CHECK(fabs(p1 - want) < 0.03 * want + 0.01, "SYNC %d at %d BPM: a tremolo every %.3f s, not %.3f", SY[j], BPM[i],
                  p1, want);
        }
    }
    pt_lfo_tempo(120);
    s[5] = 64, s[7] = 0;                              /* (OFF: RATE's own, as it shows it: 1.45 Hz at 64, 3.37 at 80) */
    take(PT_DRONE, SAUROPOD, s, 6.0, 0, -1, 0), p1 = period(SR, 6 * SR, 0.4, 1.0);
    s[5] = 80;
    take(PT_DRONE, SAUROPOD, s, 6.0, 0, -1, 0), p2 = period(SR, 6 * SR, 0.15, 0.45);
    CHECK(fabs(p1 - 1 / 1.45) < 0.03 && fabs(p2 - 1 / 3.37) < 0.015, "RATE: 64 every %.3f s (1.45 Hz), 80 every %.3f s (3.37 Hz)",
          p1, p2);
    printf("ok: the LFO's tremolo on SYNC is a quarter, a half and a bar of the tempo, at 120 and 90 BPM; on RATE, "
           "every %.3f s at 64 (1.45 Hz), %.3f s at 80 (3.37 Hz)\n", p1, p2);
}
/* a change reaches a note already held (the same take: SIZE small, then big at 2 s); a voice that isn't SAURUS plays as
 * ever, whatever was set (its every parameter as with nothing set) */
int pt_host_param(int layer, int id);
int pt_host_nparam(void);
static void live_and_others(void)
{
    int i, set[2 * PT_NSAU + 2], n = 0, s0[4] = {SIZE, 0, -1};
    double before, after;
    take(PT_LEAD, REXROAR, s0, 4.0, 2.0, SIZE, 127);
    before = bright(SR / 2, 2 * SR);
    after = bright((int)(2.2 * SR), 4 * SR);
    CHECK(after < before - 1.0, "a held note: SIZE big at 2 s, %.1f dB above 500 Hz before, %.1f after", before, after);
    {   /* (a Lead model and a Drone synth sound with every control set: as with none) */
        static const int L2[2] = {PT_LEAD, PT_DRONE}, K2[2] = {PT_NLEAD - PT_NPL - PT_NDN_LEAD - PT_NMD_LEAD, 0};
        static int16_t p0[512];
        int v, bad;
        for (i = 0; i < PT_NSAU; i++) {
            int lo, hi;
            pt_saurus_range(PT_LEAD, REXROAR, i, &lo, &hi);
            set[n++] = i, set[n++] = hi;
        }
        set[n] = -1;
        for (v = 0; v < 2; v++) {
            take(L2[v], K2[v], 0, 0.1, 0, -1, 0);
            for (i = 0; i < pt_host_nparam(); i++)
                p0[i] = (int16_t)pt_host_param(L2[v], i);
            take(L2[v], K2[v], set, 0.1, 0, -1, 0);
            for (i = 0, bad = -1; i < pt_host_nparam(); i++)
                if (pt_host_param(L2[v], i) != p0[i])
                    bad = i;
            CHECK(bad < 0 && !pt_is_saurus(L2[v]), "%s with SAURUS's controls set: its parameter %d moved",
                  pt_name(L2[v], K2[v]), bad);
            for (i = 0; i < PT_NSAU; i++)            /* (set while it plays: nothing either) */
                pt_saurus(L2[v], i, 0);
            for (i = 0, bad = -1; i < pt_host_nparam(); i++)
                if (pt_host_param(L2[v], i) != p0[i])
                    bad = i;
            CHECK(bad < 0, "%s: a control set while it plays moved its parameter %d", pt_name(L2[v], K2[v]), bad);
        }
        CHECK(!strcmp(pt_name(PT_LEAD, K2[0]), "Trumpet"), "the Lead's first model is %s", pt_name(PT_LEAD, K2[0]));
    }
    printf("ok: a change reaches a held note (%.1f -> %.1f dB above 500 Hz); the Trumpet and the Drone's first sound keep "
           "every parameter with every control set\n", before, after);
}

/* through the app (pc_engine.c, amb.c's queue): the voice's own until set; what's set reaches the engine; each scene its
 * own; Reset scene and the reset; the project */
static void flush(void) { static float b[256]; pc_render(b, 64); }
static void app(void)
{
    static uint8_t d[1 << 20], o[1 << 20];
    const int dv = pc_voice_param(0), lv = pc_voice_param(2), NS = EN_NPIECES * SAU_BYTES;
    int n, k, n8, n9;
    enum { SAU_SETS_N = 7 };
    char t[16];
    pc_init();
    CHECK(pc_saurus_count() == PT_NSAU, "%d controls", pc_saurus_count());
    pc_scene(3);
    pc_set(dv, OWN[0] + SAUROPOD);
    pc_set(lv, OWN[2] + REXROAR);
    flush();
    CHECK(pc_saurus_active(0) && pc_saurus_active(2) && !pc_saurus_active(1) && !pc_saurus_active(3),
          "active: %d %d %d %d", pc_saurus_active(0), pc_saurus_active(1), pc_saurus_active(2), pc_saurus_active(3));
    for (k = 0; k < PT_NSAU; k++) {
        CHECK(pc_saurus_get(0, k) == pt_saurus_value(PT_DRONE, k) && !pc_saurus_custom(0, k),
              "Sauropod's own %s: the app says %d, it plays %d", NAME[k], pc_saurus_get(0, k), pt_saurus_value(PT_DRONE, k));
        CHECK(pc_saurus_get(2, k) == pt_saurus_value(PT_LEAD, k), "Rex Roar's own %s: %d, it plays %d", NAME[k],
              pc_saurus_get(2, k), pt_saurus_value(PT_LEAD, k));
    }
    CHECK(pc_saurus_get(0, CALL) == 14 && pc_saurus_get(0, SIZE) == 112 && pc_saurus_get(2, MOUTH) == 44,
          "the presets' own: CALL %d SIZE %d MOUTH %d", pc_saurus_get(0, CALL), pc_saurus_get(0, SIZE), pc_saurus_get(2, MOUTH));
    pc_saurus_set(0, SIZE, 300);                    /* (clamped to its range) */
    pc_saurus_set(0, TOPIT, -64);
    pc_saurus_set(2, CALL, 2);
    pc_saurus_set(2, SYNC, 6);
    flush();
    CHECK(pc_saurus_get(0, SIZE) == 127 && pt_saurus_value(PT_DRONE, SIZE) == 127 && pc_saurus_custom(0, SIZE),
          "SIZE set: %d, plays %d", pc_saurus_get(0, SIZE), pt_saurus_value(PT_DRONE, SIZE));
    CHECK(pt_saurus_value(PT_DRONE, TOPIT) == -64 && pt_saurus_value(PT_LEAD, CALL) == 2 && pt_saurus_value(PT_LEAD, SYNC) == 6,
          "set: plays %d %d %d", pt_saurus_value(PT_DRONE, TOPIT), pt_saurus_value(PT_LEAD, CALL), pt_saurus_value(PT_LEAD, SYNC));
    pc_set(lv, OWN[2] + 22);                        /* (the Trumpet, then Rex Roar again: kept) */
    flush();
    CHECK(!pc_saurus_active(2) && !pt_is_saurus(PT_LEAD), "the Trumpet active");
    pc_set(lv, OWN[2] + REXROAR);
    flush();
    CHECK(pt_saurus_value(PT_LEAD, CALL) == 2, "Rex Roar again: CALL %d", pt_saurus_value(PT_LEAD, CALL));
    pc_scene(4);                                    /* (another scene: its own) */
    pc_set(dv, OWN[0] + SAUROPOD);
    flush();
    CHECK(!pc_saurus_custom(0, SIZE) && pt_saurus_value(PT_DRONE, SIZE) == 112, "scene 4 has scene 3's SIZE (%d)",
          pt_saurus_value(PT_DRONE, SIZE));
    pc_saurus_set(0, GROWL, 5);
    pc_scene(3);
    flush();
    CHECK(pt_saurus_value(PT_DRONE, SIZE) == 127 && pt_saurus_value(PT_DRONE, GROWL) == 36, "back in scene 3: SIZE %d GROWL %d",
          pt_saurus_value(PT_DRONE, SIZE), pt_saurus_value(PT_DRONE, GROWL));
    pc_set(P_TEMPO, 90);                            /* (the tempo reaches SYNC: the engine's LFO, as lfo() checks it) */
    flush();
    {
        int s[10] = {TOAMP, 127, WAVE, 3, SYNC, 5, GROWL, 0, -1};
        double p;
        take(PT_DRONE, SAUROPOD, s, 6.0, 0, -1, 0);
        p = period(SR, 6 * SR, 0.4, 1.0);
        CHECK(fabs(p - 60.0 / 90) < 0.03, "the scene's tempo 90: a quarter every %.3f s", p);
        pc_scene(3);                                /* (take() reset the layer: the scene's own again) */
    }
    pc_saurus_text(0, CALL, 14, t);
    CHECK(!strcmp(t, "TUNED"), "CALL 14 shows %s", t);
    pc_saurus_text(0, SYNC, 5, t);
    CHECK(!strcmp(t, "1/4"), "SYNC 5 shows %s", t);
    pc_saurus_text(0, RATE, 60, t);
    CHECK(strstr(t, " Hz") != 0, "RATE shows %s", t);
    pc_saurus_text(0, TOPIT, -64, t);
    CHECK(!strcmp(t, "-100 %"), "LFO to pitch -64 shows %s", t);
    pc_scene(35);                                   /* (a western scene's creature: v16 keeps it, v9 hasn't the scene) */
    pc_saurus_set(4, SIZE, pc_saurus_min(4, SIZE) + 1);
    CHECK(pc_saurus_custom(4, SIZE), "scene 35's creature: SIZE not set");
    pc_scene(3);
    n = pc_save(d, sizeof d);                       /* the project: v17 (every scene's, then the parts) */
    CHECK(n == pc_save_size() && d[4] == 17, "saved %d bytes, version %d", n, d[4]);
    pc_init();
    CHECK(pc_load(d, n) == 0, "v17 does not open");
    pc_scene(3);
    flush();
    CHECK(pc_saurus_get(0, SIZE) == 127 && pc_saurus_get(0, TOPIT) == -64 && pc_saurus_get(2, CALL) == 2 &&
          pc_saurus_get(2, SYNC) == 6 && pt_saurus_value(PT_DRONE, SIZE) == 127, "v17: scene 3 not kept");
    pc_scene(4);
    flush();
    CHECK(pc_saurus_get(0, GROWL) == 5 && pc_saurus_custom(0, GROWL) && !pc_saurus_custom(0, SIZE), "v17: scene 4 not kept");
    pc_scene(35);
    CHECK(pc_saurus_custom(4, SIZE) && pc_saurus_get(4, SIZE) == pc_saurus_min(4, SIZE) + 1, "v17: scene 35's creature not kept");
    pc_scene(4);
    pc_saurus_reset(0);                             /* (the reset: the voice's own) */
    flush();
    for (k = 0; k < PT_NSAU; k++)
        CHECK(!pc_saurus_custom(0, k), "reset: %s still set", NAME[k]);
    CHECK(pt_saurus_value(PT_DRONE, GROWL) == 36, "reset: GROWL plays %d", pt_saurus_value(PT_DRONE, GROWL));
    pc_scene(3);
    pc_tool_action(4);                              /* (Reset scene: the voices' own, with the rest of the scene) */
    for (k = 0; k < PT_NSAU; k++)
        CHECK(!pc_saurus_custom(0, k) && !pc_saurus_custom(2, k), "Reset scene: %s still set", NAME[k]);
    memcpy(o, d, (size_t)n);                        /* (refused: a value past its range; the old marker is fine) */
    o[TF_BASE16 - NS + 2 * (3 * 7 * PT_NSAU + 0 * PT_NSAU + SIZE)] = 200, o[TF_BASE16 - NS + 2 * (3 * 7 * PT_NSAU + SIZE) + 1] = 0;
    seal(o, 17u, n);                                /* (the SAURUS controls end v16's base) */
    CHECK(pc_load(o, n) != 0, "v17: SIZE 200 opens");
    CHECK(pc_load(d, n - 1) != 0, "a short v17 opens");
    n9 = as_old(d, n, 9, o);                            /* (v9: the thirty scenes' kept, the twelve western the voices' own) */
    pc_init();
    CHECK(pc_load(o, n9) == 0, "v9 does not open");
    pc_scene(4);
    flush();
    CHECK(pc_saurus_get(0, GROWL) == 5 && pc_saurus_custom(0, GROWL), "v9: scene 4 not kept");
    pc_scene(35);
    for (k = 0; k < SAU_SETS_N; k++)
        CHECK(!pc_saurus_custom(k, SIZE), "v9: scene 35's set %d has SIZE set", k);
    n8 = as_v8(o, n9, o);                           /* (v8: the voices' own everywhere) */
    pc_init();
    pc_scene(3);
    pc_saurus_set(0, SIZE, 1);
    CHECK(pc_load(o, n8) == 0, "v8 does not open");
    for (n = 0; n < EN_NPIECES; n++) {
        pc_scene(n);
        for (k = 0; k < PT_NSAU; k++)
            CHECK(!pc_saurus_custom(0, k) && !pc_saurus_custom(2, k), "v8: %s has %s set", en_piece_name(n), NAME[k]);
    }
    printf("ok: the app: the voice's own until set; a value reaches the engine (clamped); kept through a voice change; "
           "each scene its own; the scene's tempo reaches SYNC; the reset and Reset scene; v17 keeps them, v9 opens "
           "with its thirty scenes' (the western twelve the voices' own), v8 with the voices' own, a bad value is refused\n");
}
/* the creature calls through the app: each cast slot's own settings (the scene's creature, Creature 2, Creature 3) on
 * the calls' layer whenever that slot calls, from the generator, the cast or a pad of its creature; a pad of a creature
 * not in the cast plays its own; a change reaches the calls as they play; another creature in a slot starts it at its
 * own; Classic's and SAURUS 2's ranges; kept in v9 with the scene */
extern volatile int8_t en_crt_now, en_crt_dist;
static int calls_render_until(int slot, int k, int want, double secs)   /* (the calls play until slot plays k at want) */
{
    static float b[512];
    long i;
    for (i = 0; i < (long)(secs * SR / 256.0); i++) {
        pc_render(b, 256);
        if ((slot < 0 || en_crt_now == slot) && pt_saurus_value(PT_CALLS, k) == want)
            return 1;
    }
    return 0;
}
static void calls_app(void)
{
    static uint8_t d[1 << 20];
    int n, k, ok;
    char t[16], u[16];
    pc_init();
    pc_scene(3);
    pc_cast_clear();                                /* (no cast first: the calls as before, the generator's and the pads') */
    pc_set(P_CLVOICE, 11);                          /* (the Tyrant, Classic) */
    pc_set(P_CLLEVEL, 60), pc_set(P_CLCHANCE, 100);
    flush();
    CHECK(pc_saurus_active(4) && !pc_saurus_active(5) && !pc_saurus_active(6), "the cast: active %d %d %d",
          pc_saurus_active(4), pc_saurus_active(5), pc_saurus_active(6));
    for (k = 0; k < PT_NSAU; k++)
        CHECK(pc_saurus_get(4, k) == pt_saurus_preset(PT_CALLS, 11, k) && !pc_saurus_custom(4, k),
              "the Tyrant's own %s: the app says %d, its own %d", NAME[k], pc_saurus_get(4, k), pt_saurus_preset(PT_CALLS, 11, k));
    CHECK(pc_saurus_sound(4) == 11 && pc_saurus_sound(5) == -1 && pc_saurus_sound(0) == pc_get(pc_voice_param(0)) - OWN[0],
          "the sets' sounds: %d %d %d", pc_saurus_sound(4), pc_saurus_sound(5), pc_saurus_sound(0));
    CHECK(pc_saurus_min(-1, CALL) == 0 && pc_saurus_max(-1, CALL) == 15 && pc_saurus_max(-1, SIZE) == 127 &&
          pc_saurus_min(-1, TOPIT) == -64, "any creature's ranges: CALL to %d", pc_saurus_max(-1, CALL));
    CHECK(pc_saurus_max(4, CALL) >= 10 && pc_saurus_max(4, CALL) < 14 && pc_saurus_min(4, CALL) == 0, "Classic's CALL: %d..%d", pc_saurus_min(4, CALL),
          pc_saurus_max(4, CALL));
    pc_saurus_set(4, SIZE, 20);
    pc_saurus_set(4, CALL, 3);
    pc_call(11);                                    /* (a pad of the scene's creature: its slot's) */
    flush();
    CHECK(pt_saurus_value(PT_CALLS, SIZE) == 20 && pt_saurus_value(PT_CALLS, CALL) == 3, "the Tyrant's pad: SIZE %d CALL %d",
          pt_saurus_value(PT_CALLS, SIZE), pt_saurus_value(PT_CALLS, CALL));
    pc_saurus_set(4, GROWL, 3);                     /* (live, while it calls) */
    flush();
    CHECK(pt_saurus_value(PT_CALLS, GROWL) == 3, "live: GROWL plays %d", pt_saurus_value(PT_CALLS, GROWL));
    pc_call(12);                                    /* (a pad of a creature not in the cast: its own) */
    flush();
    for (k = 0, ok = 1; k < PT_NSAU; k++)
        ok &= pt_saurus_value(PT_CALLS, k) == pt_saurus_preset(PT_CALLS, 12, k);
    CHECK(ok, "creature 12's pad does not play its own (SIZE %d, its own %d)", pt_saurus_value(PT_CALLS, SIZE),
          pt_saurus_preset(PT_CALLS, 12, SIZE));
    en_calls_auto(1);
    pc_play(1);                                     /* (the generator's own calls: the scene's creature, its slot's) */
    CHECK(calls_render_until(-1, SIZE, 20, 120.0), "the generator's Tyrant does not play SIZE 20 (plays %d)",
          pt_saurus_value(PT_CALLS, SIZE));
    pc_cast_set(1, 21);                             /* (Creature 2: Tyrant 2, SAURUS 2, its own until set) */
    flush();
    CHECK(pc_saurus_active(5) && pc_saurus_max(5, CALL) == 15 && !pc_saurus_custom(5, MOUTH) &&
          pc_saurus_get(5, MOUTH) == pt_saurus_preset(PT_CALLS, 21, MOUTH), "Creature 2: active %d, CALL to %d, MOUTH %d",
          pc_saurus_active(5), pc_saurus_max(5, CALL), pc_saurus_get(5, MOUTH));
    pc_saurus_set(5, MOUTH, 10);
    pc_saurus_set(5, CALL, 40);                     /* (clamped to SAURUS 2's 15, REX) */
    CHECK(pc_saurus_get(5, CALL) == 15, "Creature 2's CALL 40 reads %d", pc_saurus_get(5, CALL));
    CHECK(calls_render_until(1, MOUTH, 10, 240.0), "the cast's Creature 2 does not play MOUTH 10");
    CHECK(pt_saurus_value(PT_CALLS, SIZE) == pt_saurus_preset(PT_CALLS, 21, SIZE),
          "Creature 2 plays SIZE %d, not its own %d (the scene's creature's leaked)", pt_saurus_value(PT_CALLS, SIZE),
          pt_saurus_preset(PT_CALLS, 21, SIZE));
    CHECK(calls_render_until(0, SIZE, 20, 240.0), "the cast's scene creature does not play SIZE 20");
    pc_play(0);
    pc_call(21);                                    /* (a pad of a cast creature: its slot's) */
    flush();
    CHECK(pt_saurus_value(PT_CALLS, MOUTH) == 10, "Tyrant 2's pad: MOUTH %d", pt_saurus_value(PT_CALLS, MOUTH));
    pc_call(12);
    flush();
    CHECK(pt_saurus_value(PT_CALLS, SIZE) == pt_saurus_preset(PT_CALLS, 12, SIZE), "with a cast, creature 12's pad: SIZE %d",
          pt_saurus_value(PT_CALLS, SIZE));
    pc_saurus_text(4, CALL, 10, t);                 /* (Classic's names, SAURUS 2's; each cut to the screen's five) */
    pc_saurus_text(5, CALL, 10, u);
    CHECK(!strcmp(t, "KEYS") && !strncmp(u, "SHRIE", 5), "CALL 10: Classic %s, SAURUS 2 %s", t, u);
    pc_saurus_text(5, CALL, 14, u);
    CHECK(!strcmp(u, "TUNED"), "SAURUS 2's CALL 14: %s", u);
    pc_saurus_text(5, CALL, 15, u);
    CHECK(!strcmp(u, "REX"), "SAURUS 2's CALL 15: %s", u);
    pc_scene(4);                                    /* (another scene: its own) */
    flush();
    CHECK(!pc_saurus_custom(4, SIZE), "scene 4 has scene 3's SIZE");
    pc_scene(3);
    n = pc_save(d, sizeof d);                       /* (v9: the cast's settings with the scene) */
    pc_init();
    CHECK(pc_load(d, n) == 0, "v9 with calls does not open");
    pc_scene(3);
    flush();
    CHECK(pc_cast_get(1) == 21 && pc_saurus_get(4, SIZE) == 20 && pc_saurus_get(4, GROWL) == 3 && pc_saurus_get(5, MOUTH) == 10 &&
          !pc_saurus_custom(6, SIZE), "v9: the calls' settings not kept (SIZE %d GROWL %d MOUTH %d)", pc_saurus_get(4, SIZE),
          pc_saurus_get(4, GROWL), pc_saurus_get(5, MOUTH));
    pc_call(21);
    flush();
    CHECK(pt_saurus_value(PT_CALLS, MOUTH) == 10, "v9: Tyrant 2's pad plays MOUTH %d", pt_saurus_value(PT_CALLS, MOUTH));
    pc_cast_set(1, 22);                             /* (another creature in the slot: its own) */
    pc_set(P_CLVOICE, 12);
    flush();
    for (k = 0, ok = 1; k < PT_NSAU; k++)
        ok &= !pc_saurus_custom(4, k) && !pc_saurus_custom(5, k);
    CHECK(ok, "another creature keeps the last one's settings");
    pc_call(12);
    flush();
    CHECK(pt_saurus_value(PT_CALLS, SIZE) == pt_saurus_preset(PT_CALLS, 12, SIZE), "the new scene creature plays SIZE %d",
          pt_saurus_value(PT_CALLS, SIZE));
    en_calls_auto(0);
    pc_cast_clear();
    printf("ok: the calls: each cast slot's own on the calls whenever it calls (the generator, the cast, its pad), a pad "
           "not in the cast its own, live changes, Classic's and SAURUS 2's ranges, each scene its own, kept in v9, "
           "another creature starting at its own\n");
}
/* Big Rex against Dylan's own T-rex call (trex_combined_dry.wav, 19 November 2026: roars layered in Dehumanizer), as
 * measured then (Hann frames of 4096, every frame within 20 dB of the loudest): its share in each band of the whole
 * call, and in its five stretches (0-15, 15-40, 40-60, 60-80 and 80-100 % of its length to -30 dB); 5.3 s long. The
 * call renders at E2 (note 40, about 82 Hz, where the recording sits), velocity 90, held 3 s as the cast's calls are. */
static const double REX_EDGE[9] = {0, 60, 120, 250, 500, 1000, 2000, 4000, 8000};
static const double REX_BANDS[8] = {-8.4, -11.0, -5.9, -5.6, -13.4, -16.9, -12.9, -19.6};
static const double REX_PHASE[5][8] = {{-6.0, -13.7, -10.7, -4.5, -10.7, -14.5, -9.2, -16.3},
                                       {-8.2, -11.8, -6.2, -4.1, -12.5, -15.8, -12.6, -19.3},
                                       {-4.8, -10.8, -3.3, -10.9, -18.8, -21.6, -19.1, -24.4},
                                       {-2.7, -6.7, -6.4, -18.5, -28.0, -35.4, -24.5, -25.7},
                                       {-1.6, -6.5, -11.3, -18.8, -34.4, -44.9, -29.6, -29.0}};
#define FT 4096
static void fft(double *re, double *im)
{
    int i, j = 0, len, k;
    for (i = 1; i < FT; i++) {
        int b = FT >> 1;
        for (; j & b; b >>= 1)
            j ^= b;
        j ^= b;
        if (i < j) {
            double t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (len = 2; len <= FT; len <<= 1) {
        const double a = -6.283185307179586 / len;
        for (i = 0; i < FT; i += len)
            for (k = 0; k < len / 2; k++) {
                const double c = cos(a * k), s = sin(a * k), xr = re[i + k + len / 2], xi = im[i + k + len / 2];
                const double tr = xr * c - xi * s, ti = xr * s + xi * c;
                re[i + k + len / 2] = re[i + k] - tr, im[i + k + len / 2] = im[i + k] - ti;
                re[i + k] += tr, im[i + k] += ti;
            }
    }
}
static void big_rex(void)
{
    static double spec[N / 1024][8], tot[N / 1024], re[FT], im[FT];
    const int n = 7 * SR, nf = (n - FT) / 1024;
    int f, i, b, on = -1, end = 0, k = -1;
    double top = 0, all[8] = {0}, sa = 0, err = 0, perr = 0, worst = 0, early, late;
    for (i = 0; i < PT_NCALL; i++)
        if (!strcmp(pt_name(PT_CALLS, i), "Big Rex"))
            k = i;
    CHECK(k >= 0, "no Big Rex");
    if (k < 0)
        return;
    pt_quiet(PT_CALLS);
    pt_sound(PT_CALLS, -1);
    pt_sound(PT_CALLS, k);
    for (i = 0; i < PT_NSAU; i++)
        pt_saurus(PT_CALLS, i, PT_SAU_OWN);
    pt_note_on(PT_CALLS, 40, 90, 3u * 44100u);
    memset(buf, 0, sizeof buf);
    for (i = 0; i < n; i += 32)
        pt_render(PT_CALLS, buf + i, 32);
    for (f = 0; f < nf; f++) {
        for (i = 0; i < FT; i++)
            re[i] = buf[f * 1024 + i] * (0.5 - 0.5 * cos(6.283185307179586 * i / FT)), im[i] = 0;
        fft(re, im);
        tot[f] = 0;
        memset(spec[f], 0, sizeof spec[f]);
        for (i = 1; i < FT / 2; i++) {
            const double hz = (double)i * SR / FT, e = re[i] * re[i] + im[i] * im[i];
            tot[f] += e;
            for (b = 0; b < 8; b++)
                if (hz >= REX_EDGE[b] && hz < REX_EDGE[b + 1])
                    spec[f][b] += e;
        }
        if (tot[f] > top)
            top = tot[f];
    }
    for (f = 0; f < nf; f++) {
        if (tot[f] > top * 1e-3) {                  /* (its length: from -30 dB to -30 dB) */
            if (on < 0)
                on = f;
            end = f;
        }
        if (tot[f] > top * 1e-2)                    /* (the whole call's bands: frames within 20 dB) */
            for (b = 0; b < 8; b++)
                all[b] += spec[f][b];
    }
    for (b = 0; b < 8; b++)
        sa += all[b];
    for (b = 0; b < 8; b++) {
        const double d = 10.0 * log10(all[b] / sa + 1e-20) - REX_BANDS[b];
        err += d * d;
        if (fabs(d) > worst)
            worst = fabs(d);
    }
    err = sqrt(err / 8);
    {
        static const double CUT[6] = {0, .15, .4, .6, .8, 1};
        double up[5];
        int p;
        for (p = 0; p < 5; p++) {
            double s[8] = {0}, ss = 0;
            const int a = on + (int)(CUT[p] * (end - on)), z = on + (int)(CUT[p + 1] * (end - on));
            for (f = a; f <= z && f < nf; f++)
                for (b = 0; b < 8; b++)
                    s[b] += spec[f][b];
            for (b = 0; b < 8; b++)
                ss += s[b];
            up[p] = 10.0 * log10((s[4] + s[5] + s[6] + s[7]) / (ss + 1e-30) + 1e-20);
            for (b = 0; b < 8; b++) {
                const double d = 10.0 * log10(s[b] / (ss + 1e-30) + 1e-20) - REX_PHASE[p][b];
                perr += d * d;
            }
        }
        perr = sqrt(perr / 40);
        early = (up[0] + up[1]) / 2, late = up[4];
    }
    {
        const double secs = (double)(end - on) * 1024 / SR;
        CHECK(err < 2.5 && worst < 5.0, "Big Rex: its bands %.1f dB from Dylan's call (RMS; the worst %.1f)", err, worst);
        CHECK(perr < 5.0, "Big Rex: over its call, %.1f dB from Dylan's (RMS of five stretches)", perr);
        CHECK(early - late > 10.0, "Big Rex: does not darken as it dies (above 500 Hz %.1f dB early, %.1f late)", early, late);
        CHECK(secs > 4.3 && secs < 6.3, "Big Rex: %.1f s long, Dylan's call 5.3", secs);
        printf("ok: Big Rex against Dylan's T-rex call: its bands %.1f dB RMS from it (the worst %.1f), over its call %.1f; "
               "above 500 Hz %.1f dB early, %.1f dB as it dies (Dylan's -7.0, -25.6); %.1f s long (5.3)\n", err, worst,
               perr, early, late, secs);
    }
    pt_quiet(PT_CALLS);
}
/* the cast's far distance against Dylan's distant T-rex (trex_combined_distant.wav, the same call far off: against the
 * dry one, -6 dB under 60 Hz, 60 Hz to 1 kHz as it was, -4 at 1-2 kHz, -25 at 2-4, -68 at 4-8): Big Rex as the scene's
 * own creature (near) and as Creature 3 (far), through the engine with the reverb and echo off and the rest muted;
 * far against near, band by band (as big_rex() measures them), in the whole mix: the scene's other quiet sounds sit near
 * -66 dB at 4-8 kHz there, so that band asks -20 only (the call itself, tapped, falls to -91; Dylan's -88). The middle
 * stays between: tested in test_calls. */
extern volatile int8_t en_crt_now;
extern volatile int16_t en_crt_creature;
static double band_of(const float *x, int n, double out[8])   /* (each band's share, dB, of frames within 20 dB) */
{
    static double re[FT], im[FT], sp[N / 1024][8], tt[N / 1024];
    double top = 0, all[8] = {0}, sa = 0;
    int f, i, b, nf = (n - FT) / 1024;
    for (f = 0; f < nf; f++) {
        for (i = 0; i < FT; i++)
            re[i] = x[f * 1024 + i] * (0.5 - 0.5 * cos(6.283185307179586 * i / FT)), im[i] = 0;
        fft(re, im);
        tt[f] = 0;
        memset(sp[f], 0, sizeof sp[f]);
        for (i = 1; i < FT / 2; i++) {
            const double hz = (double)i * SR / FT, e = re[i] * re[i] + im[i] * im[i];
            tt[f] += e;
            for (b = 0; b < 8; b++)
                if (hz >= REX_EDGE[b] && hz < REX_EDGE[b + 1])
                    sp[f][b] += e;
        }
        if (tt[f] > top)
            top = tt[f];
    }
    for (f = 0; f < nf; f++)
        if (tt[f] > top * 1e-2)
            for (b = 0; b < 8; b++)
                all[b] += sp[f][b];
    for (b = 0; b < 8; b++)
        sa += all[b];
    for (b = 0; b < 8; b++)
        out[b] = 10.0 * log10(all[b] / (sa + 1e-30) + 1e-20);
    return top;
}
static void far_rex(void)
{
    static int32_t pcm[512];
    static const double DYLAN[8] = {-6, 0, 2, 2, 0, -4, -25, -68};
    double nb[8] = {0}, fb[8] = {0};
    int slot, k = PT_NCALL - 1;
    for (slot = 0; slot < 3; slot += 2) {
        int16_t pp[P_NPARAMS];
        uint16_t pl;
        int p, n = 0, after = 0;
        long b, start = -1;
        en_init();
        en_freeze(0), en_mute(0), en_seed(99);
        en_piece(0, pp, &pl);
        for (p = 0; p < P_NPARAMS; p++)
            en_set(p, pp[p]);
        en_pool(pl);
        en_set(P_CHORD, 0), en_set(P_SEQ, 0), en_set(P_SEQ2, 0), en_set(P_LEAD, 0), en_set(P_SKLEVEL, 0), en_set(P_CRACKLE, 0);
        en_set(P_REVERB, 0), en_set(P_ECHO, 0), en_set(P_CLLEVEL, 60), en_set(P_CLCHANCE, 100);
        en_mute(EN_M_CHORD | EN_M_PINGS | EN_M_BASS | EN_M_KICK | EN_M_HATS | EN_M_NOISE);
        if (slot == 0)
            en_set(P_CLVOICE, k), en_desktop_cast(3, -1), en_desktop_answers(0);
        else
            en_set(P_CLVOICE, 3), en_desktop_cast(-1, k), en_desktop_answers(100);
        en_calls_auto(1);
        en_play(1);
        memset(buf, 0, sizeof buf);
        for (b = 0; b < 400L * SR / 256 && n < N - 256; b++) {
            int j;
            en_render(pcm, 256, 2048);
            if (start < 0 && en_crt_now == slot && en_crt_creature == k)
                start = b;
            if (start < 0)
                continue;
            for (j = 0; j < 256; j++)
                buf[n++] = (float)(pcm[2 * j] + pcm[2 * j + 1]) / 16777216.0f;
            if (en_crt_now != slot && ++after > 3 * SR / 256)
                break;
        }
        CHECK(start >= 0 && n > 3 * SR, "Big Rex never called as %s", slot ? "Creature 3" : "the scene's creature");
        band_of(buf, n, slot ? fb : nb);
    }
    {
        int b, chest = 1;
        for (b = 1; b <= 4; b++)
            chest &= fabs(fb[b] - nb[b]) < 4.0;
        CHECK(chest, "far: its chest (60 Hz to 1 kHz) not kept: %.1f %.1f %.1f %.1f dB against near", fb[1] - nb[1],
              fb[2] - nb[2], fb[3] - nb[3], fb[4] - nb[4]);
        CHECK(fb[6] - nb[6] < -15.0 && fb[7] - nb[7] < -20.0, "far: its top not cut: 2-4 kHz %.1f dB, 4-8 kHz %.1f",
              fb[6] - nb[6], fb[7] - nb[7]);
        CHECK(fb[0] - nb[0] < 0.0, "far: its lowest not lower (%.1f dB)", fb[0] - nb[0]);
        printf("ok: Big Rex far against near, by band (0, 60, 120, 250, 500 Hz, 1, 2, 4 kHz):");
        for (b = 0; b < 8; b++)
            printf(" %+.0f", fb[b] - nb[b]);
        printf(" dB (Dylan's distant against his dry:");
        for (b = 0; b < 8; b++)
            printf(" %+.0f", DYLAN[b]);
        printf(")\n");
    }
}
int main(void)
{
    en_init();
    every_control();
    lfo();
    live_and_others();
    app();
    calls_app();
    big_rex();
    far_rex();
    printf("%d checks, %s\n", checks, fails ? "FAILED" : "all passed");
    return fails != 0;
}
