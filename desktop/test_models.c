/* SPDX-License-Identifier: GPL-3.0-only */
/* The modelled instruments (firmware/src/pt/eng_model.c, NightClaw PC only): every one in every list it joins loads,
 * plays, stays finite, lets go; plays in tune; and every control reaches it the way it reaches the other voices:
 * the track's ADSR (a slow attack a crescendo: darker first), velocity, Tone and Movement, the Lead's vibrato,
 * glide, bend and key velocity, the Drone's register, through the whole instrument its level, mute, Drop, reverb,
 * echo and meter; projects keep the choice; projects from the recorded-instrument test builds (v4, v5) still open.
 *   gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -c firmware/src/pt/pt.c -o ptd.o
 *   gcc -O2 -ffp-contract=off -std=gnu99 -Wall -Wextra -Wno-unused-function -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp \
 *       -o test_models desktop/test_models.c desktop/pc_engine.c firmware/src/dsp/amb.c ptd.o -lm
 *   test_models                         the checks
 *   test_models --render L K NOTE VEL SECS GATE    raw float32 mono of one note on layer L's sound K, to stdout
 *                                                  (desktop/sound-library/model/verify.py compares it to the recording) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "amb.h"
#include "../firmware/src/pt/pt.h"
#include "test_files.h"

void pc_init(void); void pc_scene(int); void pc_set(int, int); int pc_get(int); int pc_save(uint8_t *, int);
int pc_load(const uint8_t *, int); int pc_save_size(void); int pc_voice_param(int); void pc_play(int);
void pc_render(float *, int); int pc_bank_get(int); void pc_bank_set(int, int); int pc_scene_current(void);
int pc_cast_get(int); void pc_cast_set(int, int); int pc_answers_get(void); void pc_answers_set(int); void pc_cast_clear(void);
int pc_creature_count(void); const char *pc_creature_name(int); int en_piece_cast(int, int); void pc_tool_action(int);
int pc_beat(void); void pc_beat_set(int); int pc_scene_count(void);
void en_desktop_lead_note(int note, int velocity);

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static const int BASE[4] = {30, 26, 22, 38};          /* each list's sounds before the modelled ones */
static const int MEND[4] = {30 + PT_NMD_DRONE, 26 + PT_NMD_SEQ, 22 + PT_NMD_LEAD, 38 + PT_NMD_SEQ};   /* and after them (the
                                                  * dinosaur voices follow: eng_saurus2.c, not modelled) */
static const char *const LNAME[4] = {"Drone", "Sequence", "Lead", "Sequence 2"};
#define SR 44100
#define MAXN (SR * 16)
static float buf[MAXN];

/* one layer alone, straight on pt.c: its sound k, notes at velocity vel, held gate seconds, rendered secs */
static int one(int l, int k, const int *notes, int nn, int vel, float gate, float secs)
{
    int i, n = (int)(secs * SR), g = (int)(gate * SR);
    pt_quiet(l);
    pt_sound(l, k);
    for (i = 0; i < nn; i++)
        pt_note_on(l, notes[i], vel, 0);
    memset(buf, 0, sizeof(float) * (size_t)n);
    for (i = 0; i < n; i += 32) {
        const int m = n - i < 32 ? n - i : 32;
        if (i <= g && i + 32 > g)
            pt_notes_off(l);
        pt_render(l, buf + i, (uint32_t)m);
    }
    return n;
}
static double rms(const float *x, int a, int b)
{
    double s = 0.0;
    int i;
    for (i = a; i < b; i++)
        s += (double)x[i] * x[i];
    return b > a ? sqrt(s / (b - a)) : 0.0;
}
/* the magnitude spectrum of x[a .. a + N) (Hann), N a power of two at most 65536 */
#define NF 65536
static float re[NF], im[NF];
static void fft(float *xr, float *xi, int n)
{
    int i, j, len;
    for (i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = xr[i]; xr[i] = xr[j]; xr[j] = t;
            t = xi[i]; xi[i] = xi[j]; xi[j] = t;
        }
    }
    for (len = 2; len <= n; len <<= 1) {
        const double a = -2.0 * M_PI / len;
        for (i = 0; i < n; i += len)
            for (j = 0; j < len / 2; j++) {
                const float wr = (float)cos(a * j), wi = (float)sin(a * j);
                const float ur = xr[i + j], ui = xi[i + j];
                const float vr = xr[i + j + len / 2] * wr - xi[i + j + len / 2] * wi;
                const float vi = xr[i + j + len / 2] * wi + xi[i + j + len / 2] * wr;
                xr[i + j] = ur + vr, xi[i + j] = ui + vi;
                xr[i + j + len / 2] = ur - vr, xi[i + j + len / 2] = ui - vi;
            }
    }
}
static int spec(const float *x, int a, int N)
{
    int i;
    for (i = 0; i < N; i++) {
        re[i] = x[a + i] * (float)(0.5 - 0.5 * cos(2.0 * M_PI * i / N));
        im[i] = 0.0f;
    }
    fft(re, im, N);
    for (i = 0; i < N / 2; i++)
        re[i] = sqrtf(re[i] * re[i] + im[i] * im[i]);
    return N;
}
static double centroid(const float *x, int a, int N)   /* Hz, by power */
{
    double s = 0.0, w = 0.0;
    int i;
    spec(x, a, N);
    for (i = 1; i < N / 2; i++) {
        const double p = (double)re[i] * re[i];
        s += p * i * SR / N;
        w += p;
    }
    return w > 0 ? s / w : 0.0;
}
/* the fundamental near f (Hz): from the first four harmonics' peaks, weighted */
static double f0_near(const float *x, int a, int N, double f)
{
    double num = 0.0, den = 0.0;
    int k, i;
    spec(x, a, N);
    for (k = 1; k <= 4; k++) {
        const int lo = (int)(k * f * 0.96 * N / SR), hi = (int)(k * f * 1.04 * N / SR) + 1;
        int b = lo;
        double p, fk;
        if (hi >= N / 2 - 1)
            break;
        for (i = lo; i < hi; i++)
            if (re[i] > re[b])
                b = i;
        {
            const double al = log(re[b - 1] + 1e-12), be = log(re[b] + 1e-12), ga = log(re[b + 1] + 1e-12);
            p = 0.5 * (al - ga) / (al - 2 * be + ga);
        }
        fk = (b + p) * SR / N / k;
        num += re[b] * fk;
        den += re[b];
    }
    return den > 0 ? num / den : 0.0;
}
/* brightness: the share of the power above 1 kHz, in dB */
static double bright(const float *x, int a, int N)
{
    double hi = 0.0, all = 1e-30;
    int i;
    spec(x, a, N);
    for (i = 1; i < N / 2; i++) {
        const double p = (double)re[i] * re[i];
        all += p;
        if (i * (double)SR / N > 1000.0)
            hi += p;
    }
    return 10.0 * log10(hi / all + 1e-30);
}
/* the pitch by autocorrelation, between fmin and fmax (Hz) */
static double f0_auto(const float *x, int a, int N, double fmin, double fmax)
{
    int lag, best = 0, lo = (int)(SR / fmax), hi = (int)(SR / fmin) + 1, i;
    double bv = -1e30, c[2048];
    for (lag = lo - 1; lag <= hi + 1 && lag < 2048; lag++) {
        double s = 0.0, e1 = 1e-30, e2 = 1e-30;
        for (i = 0; i < N; i++) {
            s += (double)x[a + i] * x[a + i + lag];
            e1 += (double)x[a + i] * x[a + i];
            e2 += (double)x[a + i + lag] * x[a + i + lag];
        }
        c[lag] = s / sqrt(e1 * e2);
        if (lag >= lo && lag <= hi && c[lag] > bv)
            bv = c[lag], best = lag;
    }
    {
        const double y0 = c[best - 1], y1 = c[best], y2 = c[best + 1], d = y0 - 2 * y1 + y2;
        return SR / (best + (d != 0.0 ? 0.5 * (y0 - y2) / d : 0.0));
    }
}
static double cents(double f, double ref) { return 1200.0 * log2(f / ref); }
static double hz(double note) { return 440.0 * pow(2.0, (note - 69.0) / 12.0); }

static int render_mode(int argc, char **argv)
{
    const int l = atoi(argv[2]), k = atoi(argv[3]), note = atoi(argv[4]), vel = atoi(argv[5]);
    const float secs = (float)atof(argv[6]), gate = (float)atof(argv[7]);
    int n;
    (void)argc;
    en_init();
    n = one(l, k, &note, 1, vel, gate, secs);
    fwrite(buf, sizeof(float), (size_t)n, stdout);
    return 0;
}

static int is_harmonic_name(const char *s)   /* (the percussion's names) */
{
    static const char *const P[] = {"Timpani", "Timp Roll", "Bass Drum", "Frame Drm", "Tom", "Log Drum", "Anvil", "Gong", "Slapstick"};
    unsigned i;
    for (i = 0; i < sizeof P / sizeof *P; i++)
        if (!strcmp(s, P[i]))
            return 0;
    return 1;
}

/* ---- through the whole instrument (amb.c): the layer alone, at 70, on its first modelled sound */
static const struct { int lvl, voice, own, tone, move, rev, echo; uint32_t mute; } T[4] = {
    {P_CHORD, P_CVOICE, EN_NCV, P_CCOL, P_MW0, P_DRREV, P_DRECHO, EN_M_CHORD},
    {P_SEQ, P_SVOICE, EN_NSV, P_CUTOFF, P_MW1, P_SQREV, P_SQECHO, EN_M_PINGS},
    {P_LEAD, P_LVOICE, EN_NBV, P_LTONE, P_MW2, P_LDREV, P_LDECHO, EN_M_BASS},
    {P_SEQ2, P_S2VOICE, EN_NS2V, P_S2CUT, P_MW3, P_S2REV, P_S2ECHO, EN_M_KICK | EN_M_HATS},
};
static int32_t ob[512];
static float mono[SR * 8];
typedef struct { double rms, act, cen; uint32_t h; } inst_t;
static inst_t inst(int l, int k, int p, int v, uint32_t mute, uint32_t perf)
{
    static const int N[6] = {57, 60, 62, 64, 62, 55};
    inst_t r = {0, 0, 0, 2166136261u};
    int i, b, j, m = 0;
    double s = 0.0;
    en_init();
    for (i = 0; i < 4; i++)
        en_set(T[i].lvl, i == l ? 70 : 0);
    en_set(P_CRACKLE, 0);   /* (the Atmosphere, the skin drums and the calls quiet: this track alone) */
    en_set(P_SKLEVEL, 0);
    en_set(P_CLLEVEL, 0);
    en_set(P_REVERB, 60);   /* (the master's sends open: the track's own decide) */
    en_set(P_ECHO, 60);
    en_set(T[l].voice, T[l].own + k);
    if (p >= 0)
        en_set(p, v);
    en_mute(mute);
    en_perf(perf);
    en_play(1);
    for (b = 0; b < (int)(7.0 * SR / 256); b++) {
        if (l == 2 && b % 86 == 0)
            en_lead_midi(N[(b / 86) % 6], 1);
        if (l == 2 && b % 86 == 70)
            en_lead_midi(N[(b / 86) % 6], 0);
        en_render(ob, 256, 2048);
        for (j = 0; j < 512; j++) {
            const double x = (double)ob[j] / 8388608.0;
            r.h = (r.h ^ (uint32_t)ob[j]) * 16777619u;
            if (b * 256 > 2 * SR) {
                s += x * x;
                m++;
            }
        }
        for (j = 0; j < 256 && b * 256 + j < SR * 8; j++)
            mono[b * 256 + j] = (float)(ob[2 * j] + ob[2 * j + 1]) * (1.0f / 16777216.0f);
        if (en_layer_act[l] > r.act)
            r.act = en_layer_act[l];
    }
    r.rms = sqrt(s / (m ? m : 1));
    r.cen = bright(mono, 3 * SR, 65536);
    return r;
}
static void whole_one(int l, int k)
{
    {
        const inst_t on = inst(l, k, -1, 0, 0, 0), off = inst(l, k, T[l].lvl, 0, 0, 0), mu = inst(l, k, -1, 0, T[l].mute, 0);
        /* (each knob across its own range, as the window's slider has it) */
#define LO(p) en_param_info(p)->lo
#define HI(p) en_param_info(p)->hi
        const inst_t t0 = inst(l, k, T[l].tone, LO(T[l].tone), 0, 0), t1 = inst(l, k, T[l].tone, HI(T[l].tone), 0, 0);
        const inst_t m0 = inst(l, k, T[l].move, LO(T[l].move), 0, 0), m1 = inst(l, k, T[l].move, HI(T[l].move), 0, 0);
        const inst_t r0 = inst(l, k, T[l].rev, LO(T[l].rev), 0, 0), r1 = inst(l, k, T[l].rev, HI(T[l].rev), 0, 0);
        const inst_t e0 = inst(l, k, T[l].echo, LO(T[l].echo), 0, 0), e1 = inst(l, k, T[l].echo, HI(T[l].echo), 0, 0);
#undef LO
#undef HI
        const char *nm = pt_name(l, k);
        CHECK(on.rms > 1e-3, "%s %s: silent in the instrument (%g)", LNAME[l], nm, on.rms);
        CHECK(off.rms < on.rms * 0.05, "%s %s: level 0 still sounds (%g vs %g)", LNAME[l], nm, off.rms, on.rms);
        CHECK(mu.rms < on.rms * 0.05, "%s %s: muted still sounds (%g vs %g)", LNAME[l], nm, mu.rms, on.rms);
        CHECK(on.act > 0.05, "%s %s: its meter stays down (%g)", LNAME[l], nm, on.act);
        CHECK(t0.cen < t1.cen - 3.0, "%s %s: Tone does nothing (%.1f vs %.1f dB above 1 kHz)", LNAME[l], nm, t0.cen, t1.cen);
        CHECK(m0.h != m1.h, "%s %s: Movement does nothing", LNAME[l], nm);
        CHECK(r0.h != r1.h && r1.rms > r0.rms, "%s %s: its reverb does nothing", LNAME[l], nm);
        CHECK(e0.h != e1.h, "%s %s: its echo does nothing", LNAME[l], nm);
        if (l & 1) {
            const inst_t dr = inst(l, k, -1, 0, 0, EN_PF_DROP);
            CHECK(dr.rms < on.rms * 0.05, "%s %s: Drop leaves it sounding", LNAME[l], nm);
        }
        printf("ok: %s on %s in the instrument: level, mute,%s meter, Tone (%.1f -> %.1f dB above 1 kHz), Movement, reverb, echo\n",
               LNAME[l], nm, l & 1 ? " Drop," : "", t0.cen, t1.cen);
    }
}
static void whole(void)
{
    int l;
    for (l = 0; l < 4; l++)
        whole_one(l, BASE[l]);   /* (its first modelled sound) */
}

/* ---- the playable dinosaur voices (19 November 2026; Layered SAURUS 2, eng_saurus2.c): the Drone's Sauropod and the
 * Lead's Rex Roar, last on their lists, after the modelled sounds; synth voices (not modelled); every control of the
 * instrument as its neighbours; the envelope; in tune, chords and melody; no brighter than their lists' synth voices
 * (err dark); the Drone holds, the Lead is mono */
static void dino(void)
{
    static const int L2[2] = {PT_DRONE, PT_LEAD};
    static const char *const NM[2] = {"Sauropod", "Rex Roar"};
    int d;
    for (d = 0; d < 2; d++) {
        const int l = L2[d], k = MEND[l];
        int i, j, n;
        double cen, med[64], worst = 0.0;
        int nm = 0;
        CHECK(k == PT_N[l] - 1 - PT_NPL && !strcmp(pt_name(l, k), NM[d]),
              "%s: %s not last but the plugin slots (%d of %d: %s)", LNAME[l], NM[d], k,
              PT_N[l], pt_name(l, k));
        pt_sound(l, k);
        CHECK(pt_is(l) == k + 1 && !pt_is_model(l), "%s %s: loads as a modelled sound, or not at all", LNAME[l], NM[d]);
        CHECK(pt_mono(l, k) == (l == PT_LEAD), "%s %s: mono %d", LNAME[l], NM[d], pt_mono(l, k));
        whole_one(l, k);
        /* in tune: notes across the part's range (the Drone's as chords' notes, one at a time), the pitch after the
         * onset (0.3 .. 1.0 s) */
        for (i = 0; i < 5; i++) {
            const int note = (l == PT_LEAD ? 45 : 36) + i * 5;
            double f, c;
            n = one(l, k, &note, 1, 90, 3.0f, 1.3f);
            (void)n;
            f = f0_near(buf, SR * 3 / 10, 32768, hz(note));
            c = cents(f, hz(note));
            CHECK(fabs(c) < 12.0, "%s %s: note %d at %.2f Hz, %+.1f cents", LNAME[l], NM[d], note, f, c);
            worst = fabs(c) > worst ? fabs(c) : worst;
        }
        /* dark: its centroid (note 48, 1 .. 2.5 s) no higher than the median of its list's synth voices */
        {
            static const int note = 48;
            for (j = 0; j < BASE[l]; j++) {
                one(l, j, &note, 1, 90, 3.0f, 3.0f);
                med[nm++] = centroid(buf, SR, 65536);
            }
            for (i = 0; i < nm; i++)
                for (j = i + 1; j < nm; j++)
                    if (med[j] < med[i]) { double t = med[i]; med[i] = med[j]; med[j] = t; }
            one(l, k, &note, 1, 90, 3.0f, 3.0f);
            cen = centroid(buf, SR, 65536);
            CHECK(cen <= med[nm / 2], "%s %s: centroid %.0f Hz, brighter than its list's median %.0f", LNAME[l], NM[d], cen,
                  med[nm / 2]);
        }
        /* the envelope reaches it: a slow attack against a fast one (the first 0.15 s), a short release against a long
         * one (0.4 .. 0.9 s after letting go); then its own again */
        {
            static const int note = 48;
            double fast, slow, rs, rl;
            pt_envelope(l, 0, 0);
            one(l, k, &note, 1, 90, 2.0f, 2.0f);
            fast = rms(buf, 0, SR * 15 / 100);
            pt_envelope(l, 0, 100);
            one(l, k, &note, 1, 90, 2.0f, 2.0f);
            slow = rms(buf, 0, SR * 15 / 100);
            pt_envelope(l, 0, -1);
            pt_envelope(l, 3, 10);
            one(l, k, &note, 1, 90, 1.5f, 2.5f);
            rs = rms(buf, SR * 19 / 10, SR * 24 / 10);
            pt_envelope(l, 3, 110);
            one(l, k, &note, 1, 90, 1.5f, 2.5f);
            rl = rms(buf, SR * 19 / 10, SR * 24 / 10);
            for (i = 0; i < 4; i++)
                pt_envelope(l, i, -1);
            CHECK(slow < fast * 0.5, "%s %s: Attack does nothing (%g vs %g)", LNAME[l], NM[d], slow, fast);
            CHECK(rs < rl * 0.5, "%s %s: Release does nothing (%g vs %g)", LNAME[l], NM[d], rs, rl);
        }
        if (l == PT_DRONE) {   /* (a drone: held 8 s, as loud at the end as at 2 s, within 6 dB) */
            static const int note = 41;
            one(l, k, &note, 1, 90, 9.0f, 8.0f);
            CHECK(rms(buf, SR * 7, SR * 8) > rms(buf, SR * 2, SR * 3) * 0.5, "%s %s: fades while held", LNAME[l], NM[d]);
        }
        printf("ok: %s's %s: last, a synth voice, %s; every control in the instrument; in tune (worst %.1f cents); "
               "centroid %.0f Hz under its list's median %.0f; Attack and Release reach it%s\n", LNAME[l], NM[d],
               l == PT_LEAD ? "mono" : "poly", worst, cen, med[nm / 2], l == PT_DRONE ? "; it holds" : "");
    }
}
/* ---- projects: a modelled voice is kept; v10 keeps every scene (the 42) and each one's beat, and each part's Bank;
 * v9 opens with its thirty, the twelve at their recipes; the 20-scene versions open with the rest at their recipes: v6
 * with its Banks, v3 with the Bank at 0, the recorded-instrument test builds' v4 and v5; a Bank out of range, a short
 * file and a 20-scene file on a 21st scene are refused. The older files are written from today's (test_files.h) */
static void files(void)
{
    static uint8_t data[1 << 20], old[1 << 20], v6[1 << 20], v9[1 << 20];
    static int16_t rp[P_NPARAMS];
    const int p = pc_voice_param(2), v = EN_NBV + MEND[2] - 1;   /* (the last modelled Lead) */
    int n, n6, ver, i;
    uint16_t pool;
    CHECK(offsetof(project_t, rsv) - offsetof(project20_t, rsv) == 22 * (sizeof(slot_t) + EN_ENV_LAYERS * 4) &&
          offsetof(project_t, rsv) - offsetof(project30_t, rsv) == 12 * (sizeof(slot_t) + EN_ENV_LAYERS * 4),
          "the 22 and 12 scenes' room");
    CHECK(EN_NPIECES == 42 && pc_scene_count() == 42, "%d scenes, not 42", pc_scene_count());
    pc_init();
    {                                            /* (each scene's beat its own, kept with the project: v16, 9 December
                                                  * 2026; the 20, the 30 and the 42 each in their place; the PC's beats
                                                  * past the fourteen: v12 to v15 kept them apart) */
        static const int SC[3] = {5, 25, 35};
        for (i = 0; i < 3; i++) {
            pc_scene(SC[i]);
            CHECK(pc_beat() == en_piece_beat(SC[i]), "%s's beat %d, not its recipe's %d", en_piece_name(SC[i]), pc_beat(),
                  en_piece_beat(SC[i]));
            pc_beat_set((en_piece_beat(SC[i]) + 3 + i) % EN_NBEAT_HW);
        }
        pc_scene(2);                             /* (a scene the older versions have) */
        n = pc_save(v9, sizeof v9);
        pc_init();
        CHECK(pc_load(v9, n) == 0, "v17 with beats set does not open");
        for (i = 0; i < 3; i++) {
            pc_scene(SC[i]);
            CHECK(pc_beat() == (en_piece_beat(SC[i]) + 3 + i) % EN_NBEAT_HW, "v17: %s's beat not kept (%d)", en_piece_name(SC[i]),
                  pc_beat());
        }
        for (i = 0; i < EN_NPIECES; i++)
            if (i != 5 && i != 25 && i != 35) {
                pc_scene(i);
                CHECK(pc_beat() == en_piece_beat(i), "v17: %s's beat moved (%d)", en_piece_name(i), pc_beat());
            }
        memcpy(old, v9, (size_t)n);              /* (a beat past the list: refused) */
        old[16 + offsetof(project_t, beat) + 40] = EN_NBEAT;
        seal(old, 17u, n);
        CHECK(pc_load(old, n) != 0, "v17: a beat past the list opens");
        n = as_old(v9, n, 9, old);               /* (v9: the thirty's beats from rsv, the twelve at their recipes) */
        pc_init();
        CHECK(pc_load(old, n) == 0, "a v9 project does not open");
        for (i = 0; i < EN_NPIECES; i++) {
            const int want = i == 5 || i == 25 ? (en_piece_beat(i) + 3 + (i == 25)) % EN_NBEAT_HW : en_piece_beat(i);
            pc_scene(i);
            CHECK(pc_beat() == want, "v9: %s's beat %d, not %d", en_piece_name(i), pc_beat(), want);
        }
        n = as_v6(old, as_v7(old, as_v8(old, n, old), old), v6);   /* (v6: the twenty's from rsv, the rest at recipes) */
        pc_init();
        CHECK(pc_load(v6, n) == 0, "a v6 project does not open");
        for (i = 0; i < EN_NPIECES; i++) {
            const int want = i == 5 ? (en_piece_beat(i) + 3) % EN_NBEAT_HW : en_piece_beat(i);
            pc_scene(i);
            CHECK(pc_beat() == want, "v6: %s's beat %d, not %d", en_piece_name(i), pc_beat(), want);
        }
        {                                        /* (a PC beat, past the fourteen: v16 keeps it in every scene; v12 to v15
                                                  * kept it apart, in "NCKT"; v11 had none, its scene its nibble's) */
            static const int PS[3] = {12, 29, 41}, PB[3] = {20, EN_NBEAT - 1, 30};
            pc_init();
            for (i = 0; i < 3; i++)
                pc_scene(PS[i]), pc_beat_set(PB[i]);
            pc_scene(2);
            n = pc_save(v9, sizeof v9);
            pc_init();
            CHECK(pc_load(v9, n) == 0, "v17 with PC beats does not open");
            for (i = 0; i < 3; i++) {
                pc_scene(PS[i]);
                CHECK(pc_beat() == PB[i], "v17: %s's PC beat %d, not %d", en_piece_name(PS[i]), pc_beat(), PB[i]);
            }
            for (ver = 12; ver <= 15; ver++) {
                int m = as_old(v9, n, ver, old);
                pc_init();
                CHECK(pc_load(old, m) == 0, "a v%d project with PC beats does not open", ver);
                for (i = 0; i < 3; i++) {
                    const int want = PS[i] < 30 ? PB[i] : en_piece_beat(PS[i]);
                    pc_scene(PS[i]);
                    CHECK(pc_beat() == want, "v%d: %s's beat %d, not %d", ver, en_piece_name(PS[i]), pc_beat(), want);
                }
            }
            printf("ok: the PC beats past the fourteen kept (v17) and read from v12 to v15's own part\n");
        }
        printf("ok: each scene's beat kept (v17, all 42); a v9 project opens with its thirty's, a v6 with its twenty's, "
               "the rest at their recipes; a beat past the list refused\n");
    }
    pc_init();
    pc_scene(25);                                /* (a desktop scene, as left: its tempo moved) */
    pc_set(P_TEMPO, 77);
    pc_set(P_MODE, MODE_HARM_MIN);               /* (the desktop's two scales, 19 November 2026: kept like the eight) */
    pc_scene(2);
    pc_set(P_MODE, MODE_PHRYG_DOM);
    pc_set(p, v);
    pc_bank_set(0, 60);
    pc_bank_set(3, 100);
    n = pc_save(data, sizeof data);
    CHECK(n == pc_save_size(), "save: %d bytes", n);
    pc_init();
    CHECK(pc_load(data, n) == 0 && pc_get(p) == v, "a modelled Lead voice not kept (%d)", pc_get(p));
    CHECK(pc_get(P_MODE) == MODE_PHRYG_DOM, "Phrygian dominant not kept (mode %d)", pc_get(P_MODE));
    CHECK(pc_bank_get(0) == 60 && pc_bank_get(1) == 0 && pc_bank_get(3) == 100, "the Bank not kept (%d %d %d)",
          pc_bank_get(0), pc_bank_get(1), pc_bank_get(3));
    pc_scene(25);
    CHECK(pc_get(P_TEMPO) == 77, "v8: a desktop scene's change not kept (%d)", pc_get(P_TEMPO));
    CHECK(pc_get(P_MODE) == MODE_HARM_MIN, "harmonic minor not kept (mode %d)", pc_get(P_MODE));
    {                                            /* (v8: the creatures) */
        static uint8_t d8[1 << 20];
        int n8;
        pc_init();
        CHECK(pc_answers_get() == 40, "a new project's Answers %d, not 40", pc_answers_get());
        for (i = 0; i < EN_NPIECES; i++) {
            pc_scene(i);
            CHECK(pc_cast_get(1) == en_piece_cast(i, 1) && pc_cast_get(2) == en_piece_cast(i, 2) && pc_cast_get(1) >= 0,
                  "a new project's %s: cast %d %d, not its own", en_piece_name(i), pc_cast_get(1), pc_cast_get(2));
        }
        pc_scene(7);
        pc_cast_set(1, PT_NCALL - 1);
        pc_cast_set(2, -1);
        pc_answers_set(73);
        pc_scene(3);
        pc_cast_set(2, 8);
        n8 = as_old(v9, pc_save(v9, sizeof v9), 8, d8);   /* (v9's SAURUS controls: test_saurus.c) */
        pc_init();
        CHECK(pc_load(d8, n8) == 0 && pc_answers_get() == 73, "v8: Answers not kept (%d)", pc_answers_get());
        CHECK(pc_cast_get(2) == 8, "v8: scene 3's Creature 3 not kept (%d)", pc_cast_get(2));
        for (i = 30; i < EN_NPIECES; i++) {      /* (the scenes added since: their own cast) */
            pc_scene(i);
            CHECK(pc_cast_get(1) == en_piece_cast(i, 1) && pc_cast_get(2) == en_piece_cast(i, 2),
                  "v8: %s opens with cast %d %d, not its own", en_piece_name(i), pc_cast_get(1), pc_cast_get(2));
        }
        pc_scene(7);
        CHECK(pc_cast_get(1) == PT_NCALL - 1 && pc_cast_get(2) == -1, "v8: scene 7's cast not kept (%d %d)", pc_cast_get(1),
              pc_cast_get(2));
        pc_tool_action(4);                       /* (Reset scene: its own cast back) */
        CHECK(pc_cast_get(1) == en_piece_cast(7, 1) && pc_cast_get(2) == en_piece_cast(7, 2), "Reset scene: cast %d %d",
              pc_cast_get(1), pc_cast_get(2));
        pc_cast_clear();
        CHECK(pc_cast_get(1) == -1 && pc_cast_get(2) == -1 && pc_answers_get() == 0, "Return to classic: a cast left");
        pc_scene(0);
        CHECK(pc_cast_get(1) == -1, "Return to classic: another scene's cast left");
        memcpy(old, d8, (size_t)n8);             /* (refused: Answers 101; a creature past the list) */
        put32(old + n8 - 4, 101u);
        seal(old, 8u, n8);
        CHECK(pc_load(old, n8) != 0, "v8: Answers of 101 opens");
        memcpy(old, d8, (size_t)n8);
        old[n8 - 4 - PROJECT30_N * 2] = (uint8_t)PT_NCALL;
        seal(old, 8u, n8);
        CHECK(pc_load(old, n8) != 0, "v8: a creature past the list opens");
        CHECK(pc_load(d8, n8 - 1) != 0, "a short v8 project opens");
        n = as_old(data, n, 8, old);
        memcpy(data, old, (size_t)n);
        n = as_v7(data, n, old);                 /* (v7: no cast, no answers, as it sounded) */
        memcpy(data, old, (size_t)n);
        pc_init();
        CHECK(pc_load(data, n) == 0 && pc_get(p) == v && pc_answers_get() == 0, "a v7 project: Answers %d, not 0",
              pc_answers_get());
        for (i = 0; i < EN_NPIECES; i++) {
            pc_scene(i);
            CHECK(pc_cast_get(1) == -1 && pc_cast_get(2) == -1, "a v7 project's %s opens with a cast", en_piece_name(i));
        }
        printf("ok: projects keep each scene's cast and Answers (v8); a new project has every scene's own and Answers "
               "40; Reset scene brings a scene's back, Return to classic clears them; v7 opens with none, as it sounded\n");
    }
    memcpy(old, data, (size_t)n);                /* (v7: a Bank of 101 refused) */
    put32(old + n - 16, 101u);
    seal(old, 7u, n);
    pc_init();
    CHECK(pc_load(old, n) != 0 && pc_bank_get(0) == 0, "a Bank of 101 opens");
    CHECK(pc_load(data, n - 1) != 0, "a short v7 project opens");
    n6 = as_v6(data, n, v6);                     /* (v6: the 20 scenes as saved, the ten at their recipes) */
    pc_init();
    pc_scene(25);
    pc_set(P_TEMPO, 90);
    CHECK(pc_load(v6, n6) == 0 && pc_get(p) == v && pc_bank_get(0) == 60 && pc_bank_get(3) == 100,
          "a v6 project does not open with its voice and Banks");
    CHECK(pc_scene_current() == 2, "v6: its scene (%d)", pc_scene_current());
    for (i = 20; i < EN_NPIECES; i++) {
        en_piece(i, rp, &pool);
        pc_scene(i);
        CHECK(pc_get(P_TEMPO) == rp[P_TEMPO] && pc_get(P_LVOICE) == rp[P_LVOICE] && pc_get(P_MODE) == rp[P_MODE],
              "v6: %s not at its recipe (tempo %d)", en_piece_name(i), pc_get(P_TEMPO));
        CHECK(project_drum_pattern() == en_piece_beat(i), "v6: %s's beat %d, not %d", en_piece_name(i),
              project_drum_pattern(), en_piece_beat(i));
    }
    memcpy(old, v6, (size_t)n6);                 /* (a 20-scene file on scene 21: refused) */
    old[16 + offsetof(project20_t, piece)] = 20;
    seal(old, 6u, n6);
    CHECK(pc_load(old, n6) != 0, "a v6 project on a 21st scene opens");
    {                                            /* (v3: v6's without the Banks) */
        const int n3 = n6 - 16;
        memcpy(old, v6, (size_t)n3);
        seal(old, 3u, n3);
        pc_bank_set(0, 40);
        CHECK(pc_load(old, n3) == 0 && pc_get(p) == v && pc_bank_get(0) == 0, "a v3 project does not open with the Bank at 0");
        n = n3;                                  /* (the older versions below: the v3 data) */
    }
    for (ver = 4; ver <= 5; ver++) {             /* the v3 data, then the recorded-instrument choices (ignored) */
        const int extra = ver == 4 ? 4 * 32 + 4 * 4 : 20 * 4 * 32 + 20 * 4 * 4, len = n + extra;
        memcpy(old, v6, (size_t)n);
        memset(old + n, 0, (size_t)extra);
        strcpy((char *)old + n, "Harmonica");
        seal(old, (uint32_t)ver, len);
        pc_init();
        CHECK(pc_load(old, len) == 0 && pc_get(p) == v, "a v%d project (recorded instruments) does not open", ver);
        put32(old + 8, (uint32_t)(len - 1));
        CHECK(pc_load(old, len - 1) != 0, "a short v%d project opens", ver);
    }
    printf("ok: projects keep a modelled voice, every scene and the Bank (v17, and v7); v6, v3, v4 and v5 projects open "
           "with the scenes added since at their recipes\n");
    {   /* v17 (10 December 2026): the five electric guitars gone from the Lead, its list v9's again. Rex Roar and the
         * Whistler kept. v10 to v16 numbered the sounds after the Whistler five on: a project from them opens with Rex
         * Roar as Rex Roar, on the Lead and in its scenes, and a guitar as the Nylon Gtr (no Surge here: with Surge, the
         * Lead's Surge on Lead Guitar, test_plugins.c); v9 and the western test builds' "v10" as they were */
        const int g_old = EN_NBV + MEND[2], rex = EN_NBV + PT_NLEAD - 1 - PT_NPL, whis = EN_NBV + MEND[2] - 1;
        int nylon = -1, ver;
        for (i = BASE[2]; i < MEND[2]; i++)
            if (!strcmp(pt_name(PT_LEAD, i), "Nylon Gtr"))
                nylon = EN_NBV + i;
        CHECK(!strcmp(pt_name(PT_LEAD, MEND[2] - 1), "Whistler") && !strcmp(pt_name(PT_LEAD, MEND[2]), "Rex Roar") &&
              PT_NMD_LEAD == 19 && nylon > 0, "the Lead's list not v9's: the Whistler, then Rex Roar");
        pc_init();
        pc_scene(4);
        pc_set(p, rex);
        pc_scene(6);
        pc_set(p, whis);
        pc_scene(2);
        pc_set(p, rex);
        n = pc_save(data, sizeof data);
        pc_init();
        CHECK(data[4] == 17 && pc_load(data, n) == 0 && pc_get(p) == rex, "v17: Rex Roar not kept (%d)", pc_get(p));
        for (ver = 9; ver <= 16; ver++) {        /* (as saved: v10 to v16 numbered Rex Roar five on, as_old) */
            const int m = as_old(data, n, ver, old);
            pc_init();
            CHECK(pc_load(old, m) == 0 && pc_get(p) == rex, "v%d: Rex Roar opens as %d, not Rex Roar (%d)", ver, pc_get(p), rex);
            pc_scene(4);
            CHECK(pc_get(p) == rex, "v%d: scene 4's Rex Roar opens as %d", ver, pc_get(p));
            pc_scene(6);
            CHECK(pc_get(p) == whis, "v%d: scene 6's Whistler opens as %d", ver, pc_get(p));
            if (ver < 10)
                continue;
            {   /* (a guitar there instead, where v10 to v16 had them, today's Rex Roar's place on: MetalGtr in the scene
                 * playing, 2, and DI Gtr, the fifth, in scene 4) */
                const int s16 = ver == 16, sl = (int)sizeof(slot_t);
                const int slot0 = 16 + (s16 ? (int)offsetof(project_t, slot) : (int)offsetof(project30_t, slot)) +
                                  (int)offsetof(slot_t, par) + P_LVOICE * 2;
                const int head = 16 + (s16 ? (int)offsetof(project_t, par) : (int)offsetof(project30_t, par)) + P_LVOICE * 2;
                const int16_t g = (int16_t)g_old, g5 = (int16_t)(g_old + 4);
                memcpy(old + head, &g, 2);
                memcpy(old + slot0 + 2 * sl, &g, 2);
                memcpy(old + slot0 + 4 * sl, &g5, 2);
                seal(old, (uint32_t)ver, m);
                pc_init();
                CHECK(pc_load(old, m) == 0 && pc_get(p) == nylon, "v%d: MetalGtr opens as %d, not the Nylon Gtr (%d)", ver,
                      pc_get(p), nylon);
                pc_scene(4);
                CHECK(pc_get(p) == nylon, "v%d: scene 4's DI Gtr opens as %d, not the Nylon Gtr", ver, pc_get(p));
                pc_scene(6);
                CHECK(pc_get(p) == whis, "v%d: scene 6's Whistler opens as %d", ver, pc_get(p));
            }
        }
        {   /* (the western test builds' "v10": v16's base, numbered as v9) */
            const int m = as_old(data, n, AS_WEST10, old);
            pc_init();
            CHECK(pc_load(old, m) == 0 && pc_get(p) == rex, "the western test builds' v10: Rex Roar opens as %d", pc_get(p));
            pc_scene(4);
            CHECK(pc_get(p) == rex, "the western test builds' v10: scene 4's Rex Roar opens as %d", pc_get(p));
        }
        printf("ok: v17 keeps Rex Roar and the Whistler; v10 to v16 projects open with Rex Roar as Rex Roar and a guitar as "
               "the Nylon Gtr (no Surge); v9 and the western test builds' v10 as they were\n");
    }
}

/* ---- legato on a modelled Lead (voice.c's mono_play: a new note on the held one, no note-on): the new note's own
 * sound (its centroid as a fresh note's), not the first note's played higher (md_legato_off: the old way) */
extern volatile unsigned md_legatos;
extern volatile int md_legato_off;
static int legato_run(int k, int slur)            /* note 67 from silence, or slurred to from 55; samples rendered */
{
    const int n = (int)(1.8 * SR);
    int i;
    pt_quiet(PT_LEAD);
    pt_sound(PT_LEAD, k);
    memset(buf, 0, sizeof(float) * (size_t)n);
    pt_note_on(PT_LEAD, slur ? 55 : 67, 100, 0);
    for (i = 0; i < n; i += 32) {
        if (slur && i <= (int)(0.6 * SR) && i + 32 > (int)(0.6 * SR)) {
            pt_note_on(PT_LEAD, 67, 100, 0);
            pt_note_off(PT_LEAD, 55);
        }
        pt_render(PT_LEAD, buf + i, (uint32_t)(n - i < 32 ? n - i : 32));
    }
    pt_notes_off(PT_LEAD);
    return n;
}
static void legato(void)
{
    static const char *const NAMES[] = {"Trumpet", "Harmonica", "Cellos", "SoloCello", "Super 64"};
    double sum_new = 0.0, sum_old = 0.0;
    int t, k, done = 0;
    for (t = 0; t < 5; t++) {
        for (k = BASE[PT_LEAD]; k < MEND[PT_LEAD]; k++)
            if (!strcmp(pt_name(PT_LEAD, k), NAMES[t]))
                break;
        CHECK(k < MEND[PT_LEAD], "legato: no %s on the Lead", NAMES[t]);
        if (k >= MEND[PT_LEAD])
            continue;
        {
            const int a = (int)(1.2 * SR), N = 16384;
            unsigned before = md_legatos;
            double fresh, slurred, old;
            int r;                               /* (each the mean of four notes: a note's own dice, a section's
                                                  * players most of all, move its centroid by a fifth or more) */
            fresh = slurred = old = 0.0;
            for (r = 0; r < 4; r++) {
                legato_run(k, 0);
                fresh += log2(centroid(buf, a, N)) / 4.0;
                legato_run(k, 1);
                slurred += log2(centroid(buf, a, N)) / 4.0;
                md_legato_off = 1;
                legato_run(k, 1);
                old += log2(centroid(buf, a, N)) / 4.0;
                md_legato_off = 0;
            }
            fresh = pow(2.0, fresh), slurred = pow(2.0, slurred), old = pow(2.0, old);
            CHECK(md_legatos > before, "legato: %s's slur not retuned", NAMES[t]);
            CHECK(fabs(log2(slurred / fresh)) < 0.15, "legato: %s slurred to G4 %.0f Hz centroid, fresh %.0f", NAMES[t],
                  slurred, fresh);
            sum_new += fabs(log2(slurred / fresh));
            sum_old += fabs(log2(old / fresh));
            printf("legato: %-9s G4 fresh %5.0f Hz, slurred from G3 %5.0f (the old way %5.0f)\n", NAMES[t], fresh, slurred, old);
            done++;
        }
    }
    CHECK(done == 5 && sum_new < sum_old, "legato: slurred notes no nearer a fresh note's sound (%.3f, the old way %.3f)",
          sum_new / 5, sum_old / 5);
    printf("ok: legato on the modelled Lead: a slurred note sounds as the new note (centroid %.3f octaves from a fresh "
           "one's on average; the old way %.3f)\n", sum_new / 5, sum_old / 5);
}

/* ---- breath and bow (eng_model.c's md_art): a blown model held past its longest breathes (a short silence, then
 * tongued again), a bowed one changes bow (a dip, not a silence); a note let go first, and a model with neither, as
 * ever; a slur goes on with the breath it is on; let go in a breath, the note does not come back */
extern volatile unsigned md_breaths, md_bows;
static int lead_of(const char *name)
{
    int k;
    for (k = BASE[PT_LEAD]; k < MEND[PT_LEAD]; k++)
        if (!strcmp(pt_name(PT_LEAD, k), name))
            return k;
    CHECK(0, "breath and bow: no %s on the Lead", name);
    return -1;
}
/* hold note 55 for secs (let go at off_at s); 20 ms into the first breath, act 1 lets go, act 2 slurs to 62. The 10 ms
 * RMS of each window from 1 s into rms[] (nw of them); returns the sample the act came at (-1: none) */
static int art_run(int k, double secs, double off_at, int act, double *rms, int *nw)
{
    const int n = (int)(secs * SR), W = SR / 100;
    unsigned b0 = md_breaths;
    int i, held = 1, done = 0, off_in = -1, w = 0;
    if (n > MAXN)
        return 0;
    pt_quiet(PT_LEAD);
    pt_sound(PT_LEAD, k);
    pt_note_on(PT_LEAD, 55, 100, 0);
    for (i = 0; i < n; i += 32) {
        if (held && i >= (int)(off_at * SR)) {
            pt_note_off(PT_LEAD, done && act == 2 ? 62 : 55);
            held = 0;
        }
        if (act && off_in < 0 && md_breaths != b0)
            off_in = i + SR / 50;
        if (held && !done && off_in >= 0 && i >= off_in) {
            if (act == 2)
                pt_note_on(PT_LEAD, 62, 100, 0);
            pt_note_off(PT_LEAD, 55);
            held = act == 2;
            done = 1;
        }
        pt_render(PT_LEAD, buf + i, (uint32_t)(n - i < 32 ? n - i : 32));
    }
    pt_notes_off(PT_LEAD);
    for (i = SR; i + W <= n; i += W) {
        double e = 0.0;
        int j;
        for (j = 0; j < W; j++)
            e += (double)buf[i + j] * buf[i + j];
        rms[w++] = sqrt(e / W);
    }
    *nw = w;
    return off_in;
}
static double median_of(const double *x, int n)
{
    static double t[4096];
    int i, j;
    if (n > 4096)
        n = 4096;
    memcpy(t, x, sizeof(double) * (size_t)n);
    for (i = 1; i < n; i++)
        for (j = i; j > 0 && t[j] < t[j - 1]; j--) {
            const double y = t[j];
            t[j] = t[j - 1], t[j - 1] = y;
        }
    return t[n / 2];
}
static double min_of(const double *x, int a, int b)
{
    double m = 1e9;
    int i;
    for (i = a; i < b; i++)
        if (x[i] < m)
            m = x[i];
    return m;
}
static void breath_bow(void)
{
    static double rms[16 * 100];
    static const char *const BLOWN[] = {"Harmonica", "Super 64", "Trumpet", "Whistler"};
    static const double HOLD[] = {12.0, 12.0, 15.0, 15.0};
    static const unsigned MIN[] = {2, 2, 1, 2};
    static const char *const BOWED[] = {"Cellos", "SoloCello"};
    int t, k, nw;
    for (t = 0; t < 4; t++) {                    /* blown: breaths, each a silence */
        unsigned b0 = md_breaths, w0 = md_bows;
        double med, lo;
        if ((k = lead_of(BLOWN[t])) < 0)
            continue;
        art_run(k, HOLD[t], 99.0, 0, rms, &nw);
        med = median_of(rms, nw);
        lo = min_of(rms, 0, nw);
        CHECK(md_breaths - b0 >= MIN[t] && md_bows == w0, "breath: %s held %.0f s took %u breaths, %u bows",
              BLOWN[t], HOLD[t], md_breaths - b0, md_bows - w0);
        CHECK(med > 1e-4 && lo < med * 0.01, "breath: %s's breath no silence (quietest 10 ms %.2g of the median %.2g)",
              BLOWN[t], lo, med);
        printf("breath: %-9s held %2.0f s: %u breaths, the quietest 10 ms %.1f dB under the median\n", BLOWN[t], HOLD[t],
               md_breaths - b0, 20.0 * log10(med / (lo + 1e-12)));
    }
    for (t = 0; t < 2; t++) {                    /* bowed: bow changes, each a dip, never a silence */
        unsigned b0 = md_breaths, w0 = md_bows;
        double med, lo;
        if ((k = lead_of(BOWED[t])) < 0)
            continue;
        art_run(k, 16.0, 99.0, 0, rms, &nw);
        med = median_of(rms, nw);
        lo = min_of(rms, 0, nw);
        CHECK(md_bows - w0 >= 1 && md_breaths == b0, "bow: %s held 16 s changed bow %u times, breathed %u", BOWED[t],
              md_bows - w0, md_breaths - b0);
        CHECK(med > 1e-4 && lo > med * 0.2, "bow: %s's bow change a silence (quietest 10 ms %.2g of the median %.2g)",
              BOWED[t], lo, med);
        printf("bow:    %-9s held 16 s: %u bow changes, the quietest 10 ms %.1f dB under the median\n", BOWED[t],
               md_bows - w0, 20.0 * log10(med / (lo + 1e-12)));
    }
    {                                            /* let go before the longest; a model with neither: none */
        unsigned b0 = md_breaths, w0 = md_bows;
        if ((k = lead_of("Harmonica")) >= 0)
            art_run(k, 4.0, 3.0, 0, rms, &nw);
        if ((k = lead_of("Cellos")) >= 0)
            art_run(k, 8.0, 7.0, 0, rms, &nw);
        if ((k = lead_of("Tpt Stac")) >= 0)
            art_run(k, 12.0, 99.0, 0, rms, &nw);
        CHECK(md_breaths == b0 && md_bows == w0, "breath and bow: a short note or a plain model breathed %u, bowed %u",
              md_breaths - b0, md_bows - w0);
    }
    if ((k = lead_of("Harmonica")) >= 0) {       /* a slur in a breath goes on with it (not tongued at once) */
        unsigned b0 = md_breaths;
        int at, from;
        double med, hi;
        art_run(k, 8.0, 99.0, 0, rms, &nw);
        med = median_of(rms, nw);
        at = art_run(k, 8.0, 99.0, 2, rms, &nw);
        from = (at - SR) / (SR / 100) + 1;       /* (the first whole window after the slur: 20 ms into the breath) */
        hi = at >= 0 && from + 13 < nw ? rms[from + 3] : 1.0;
        for (t = from + 3; at >= 0 && t < from + 13 && t < nw; t++)
            hi = rms[t] > hi ? rms[t] : hi;
        CHECK(at >= 0 && md_breaths - b0 >= 2 && hi < med * 0.01,
              "breath: a slur in a breath tongued the note at once (%u breaths in two runs, the gap's loudest %.2g of %.2g)",
              md_breaths - b0, hi, med);
    }
    if ((k = lead_of("Harmonica")) >= 0) {       /* let go in a breath (a long release): over, not tongued in it */
        int off, from;
        double med, hi = 1.0;
        art_run(k, 8.0, 99.0, 0, rms, &nw);
        med = median_of(rms, nw);
        pt_envelope(PT_LEAD, 3, 110);            /* (a release of seconds: a tongued note would sound in it) */
        off = art_run(k, 8.0, 99.0, 1, rms, &nw);
        pt_envelope(PT_LEAD, 3, -1);
        from = off < 0 ? nw : (off - SR) / (SR / 100) + 1;
        if (from + 60 < nw)
            for (hi = 0.0, t = from + 3; t < from + 60; t++)
                hi = rms[t] > hi ? rms[t] : hi;
        CHECK(off >= 0 && hi < med * 0.01, "breath: let go in a breath, the note came back in its release (%.2g of %.2g)",
              hi, med);
    }
    printf("ok: breath and bow: the blown models held past their longest breathe (a silence, then tongued again), the "
           "bowed change bow (a dip, never a silence); a short note, a plain model, a slur and a note let go in a breath "
           "as they should be\n");
}

/* ---- the Whistler (synthesised, desktop/sound-library/synth/whistle.py): on the Lead only; an almost pure tone
 * with breath about it (the 2nd harmonic 20 dB or more under, little above the 3rd); no louder than the Trumpet */
static double peak_near(int N, double f)          /* (spec's magnitude, the largest bin within 3% of f) */
{
    int i, a = (int)(f * 0.97 * N / SR), b = (int)(f * 1.03 * N / SR) + 1;
    double m = 0.0;
    for (i = a; i <= b && i < N / 2; i++)
        m = re[i] > m ? re[i] : m;
    return m;
}
static void whistler(void)
{
    static const int C5[] = {72};
    const int N = 32768, a = (int)(1.0 * SR), b = (int)(1.7 * SR);
    int l, k, w, tr, i;
    double h1, h2, hi = 0.0, all = 0.0, gap = 0.0, rw, rt;
    for (l = 0; l < 4; l++)
        if (l != PT_LEAD)
            for (k = BASE[l]; k < MEND[l]; k++)
                CHECK(strcmp(pt_name(l, k), "Whistler") != 0, "the Whistler on %s's list", LNAME[l]);
    if ((w = lead_of("Whistler")) < 0 || (tr = lead_of("Trumpet")) < 0)
        return;
    CHECK(w == BASE[PT_LEAD] + 18, "the Whistler not the Lead's 19th modelled sound (%d): a saved Lead voice moved",
          w - BASE[PT_LEAD] + 1);
    one(PT_LEAD, w, C5, 1, 100, 2.0f, 2.2f);
    rw = rms(buf, a, b);
    spec(buf, a, N);
    h1 = peak_near(N, hz(72));
    h2 = peak_near(N, 2.0 * hz(72));
    for (i = 1; i < N / 2; i++) {
        const double f = (double)i * SR / N, p = (double)re[i] * re[i];
        all += p;
        if (f > 3.5 * hz(72))
            hi += p;
        if (f > 1.3 * hz(72) && f < 1.7 * hz(72))
            gap = re[i] > gap ? re[i] : gap;
    }
    CHECK(h1 > 0.0 && 20.0 * log10(h1 / (h2 + 1e-12)) >= 20.0, "Whistler C5: the 2nd harmonic %.1f dB under the 1st",
          20.0 * log10(h1 / (h2 + 1e-12)));
    CHECK(10.0 * log10(hi / (all + 1e-30)) < -30.0, "Whistler C5: %.1f dB of it above the 3rd harmonic",
          10.0 * log10(hi / (all + 1e-30)));
    CHECK(gap > h1 * 1e-5 && gap < h1 * 0.03, "Whistler C5: breath between the partials %.1f dB under the tone (none, "
          "or a tone of its own)", 20.0 * log10(gap / h1 + 1e-12));
    printf("whistler: C5 2nd harmonic %.1f dB under, %.1f dB above the 3rd, breath %.1f dB under the tone\n",
           20.0 * log10(h1 / (h2 + 1e-12)), 10.0 * log10(hi / (all + 1e-30)), 20.0 * log10(gap / h1 + 1e-12));
    one(PT_LEAD, tr, C5, 1, 100, 2.0f, 2.2f);
    rt = rms(buf, a, b);
    CHECK(rw > 0.0 && rw <= rt * 1.12, "Whistler C5 %.1f dB against the Trumpet's (err quiet: at most +1)",
          20.0 * log10(rw / rt));
    printf("ok: the Whistler: on the Lead only, 19th as saved; an almost pure tone with breath about it; %.1f dB against the "
           "Trumpet\n", 20.0 * log10(rw / rt));
}

int main(int argc, char **argv)
{
    int l, k, i;
    if (argc > 7 && !strcmp(argv[1], "--render"))
        return render_mode(argc, argv);
    en_init();
    /* every list: its modelled sounds load as modelled sounds, play, stay finite and in range, and let go */
    for (l = 0; l < 4; l++) {
        int nm = 0;
        for (k = BASE[l]; k < MEND[l]; k++) {
            static const int notes[3] = {48, 55, 60};
            const char *nm_ = pt_name(l, k);
            const int strike = !is_harmonic_name(nm_);
            double r, pk = 0.0;
            int n, bad = 0, j;
            pt_sound(l, k);
            CHECK(pt_is(l) == k + 1 && pt_is_model(l), "%s %d (%s): not a modelled sound", LNAME[l], k, nm_);
            n = one(l, k, notes, l == PT_LEAD ? 1 : 3, 100, 1.0f, strike ? 14.0f : 4.0f);
            for (j = 0; j < n; j++) {
                if (buf[j] != buf[j])
                    bad++;
                pk = fabs(buf[j]) > pk ? fabs(buf[j]) : pk;
            }
            r = rms(buf, 0, SR);
            CHECK(!bad, "%s %s: %d samples not a number", LNAME[l], nm_, bad);
            CHECK(r > 0.003, "%s %s: silent (%g)", LNAME[l], nm_, r);
            /* (levelled to its list by RMS, tools/pt_levels.py --desktop, and twr_voice_desktop checks that. Here: no
             * runaway peak (the list's own sounds peak at 0.4 .. 1.9 here; a gong held as a drone, levelled by its
             * RMS, peaks higher for it) */
            CHECK(pk < 8.0, "%s %s: peak %.2f", LNAME[l], nm_, pk);
            CHECK(rms(buf, n - SR / 2, n) < r * 0.02, "%s %s: still sounding %g s after it let go (%g vs %g)", LNAME[l], nm_,
                  strike ? 13.0 : 3.0, rms(buf, n - SR / 2, n), r);
            nm++;
        }
        CHECK(nm == MEND[l] - BASE[l] && nm > 0, "%s: %d modelled sounds", LNAME[l], nm);
        printf("ok: %s: its %d modelled sounds load, play, stay finite and let go\n", LNAME[l], nm);
    }
    /* in tune: the harmonic ones on the Lead, at a recorded note's pitch and between, as equal temperament says */
    {
        double worst = 0.0;
        for (k = BASE[2]; k < MEND[2]; k++) {
            static const int notes[2] = {50, 57};
            if (!is_harmonic_name(pt_name(2, k)))
                continue;
            for (i = 0; i < 2; i++) {
                const int n = one(2, k, &notes[i], 1, 100, 1.6f, 1.7f);
                const double f = f0_near(buf, SR / 10, 32768, hz(notes[i])), c = cents(f, hz(notes[i]));   /* (0.1 .. 0.84 s) */
                (void)n;
                CHECK(fabs(c) < 10.0, "Lead %s: note %d at %.2f Hz, %+.1f cents", pt_name(2, k), notes[i], f, c);
                worst = fabs(c) > worst ? fabs(c) : worst;
            }
        }
        printf("ok: the Lead's modelled sounds play in tune (worst %.1f cents, vibrato averaged)\n", worst);
    }
    {   /* the Drone's register: the cellos play its chord an octave down, as the Drone's other low sounds */
        int kc = -1;
        static const int note = 60;
        for (k = BASE[0]; k < MEND[0]; k++)
            if (!strcmp(pt_name(0, k), "Cellos"))
                kc = k;
        {
            const int n = one(0, kc, &note, 1, 100, 2.0f, 2.0f);
            const double f = f0_near(buf, n - 32768 - 2000, 32768, hz(48));
            CHECK(fabs(cents(f, hz(48))) < 15.0, "Drone Cellos: note 60 at %.2f Hz, not note 48's", f);
        }
        printf("ok: the Drone's Cellos play its chords an octave down\n");
    }
    /* the track's ADSR: a slow attack is a crescendo (darker first), the release darkens as it dies */
    {
        int kt = -1, n;
        static const int note = 57;
        double c_early, c_held, c_rel, r_early, r_held;
        for (k = BASE[2]; k < MEND[2]; k++)
            if (!strcmp(pt_name(2, k), "Trumpet"))
                kt = k;
        pt_sound(2, kt);
        pt_envelope(2, 0, 100);   /* attack ~1.4 s */
        pt_envelope(2, 3, 105);   /* release ~2 s */
        n = one(2, kt, &note, 1, 110, 2.5f, 4.5f);
        c_early = bright(buf, SR / 4, 8192), r_early = rms(buf, SR / 4, SR / 4 + 8192);
        c_held = bright(buf, 2 * SR, 8192), r_held = rms(buf, 2 * SR, 2 * SR + 8192);
        c_rel = bright(buf, (int)(3.4 * SR), 8192);
        CHECK(r_early < r_held * 0.5, "Trumpet: slow attack not slow (%g vs %g)", r_early, r_held);
        CHECK(c_early < c_held - 3.0, "Trumpet: slow attack not darker first (%.1f vs %.1f dB above 1 kHz)", c_early, c_held);
        CHECK(c_rel < c_held - 2.0, "Trumpet: release not darker (%.1f vs %.1f dB above 1 kHz)", c_rel, c_held);
        (void)n;
        printf("ok: the ADSR shapes it: a slow attack swells %.1f -> %.1f dB above 1 kHz, the release darkens to %.1f\n",
               c_early, c_held, c_rel);
        pt_envelope(2, 0, -1), pt_envelope(2, 3, -1);
        pt_sound(2, 0);
        pt_sound(2, kt);
        {   /* and the voice's own envelope (Voice): the recording's attack, the sound held */
            n = one(2, kt, &note, 1, 110, 1.5f, 2.0f);
            CHECK(rms(buf, SR / 10, SR / 10 + 4096) > rms(buf, SR, SR + 4096) * 0.4, "Trumpet: its own attack too slow");
        }
    }
    /* velocity: soft is darker, on a bowed, a plucked and a struck one */
    {
        static const char *const W[3] = {"Pizz", "Nylon Gtr", "Timpani"};
        for (i = 0; i < 3; i++) {
            int kk = -1;
            static const int note = 52;
            double cs, cl;
            for (k = BASE[1]; k < MEND[1]; k++)
                if (!strcmp(pt_name(1, k), W[i]))
                    kk = k;
            one(1, kk, &note, 1, 35, 0.6f, 0.4f);
            cs = bright(buf, 512, 8192);
            one(1, kk, &note, 1, 127, 0.6f, 0.4f);
            cl = bright(buf, 512, 8192);
            CHECK(cs < cl - 2.0, "%s: soft not darker (%.1f vs %.1f dB above 1 kHz)", W[i], cs, cl);
            printf("ok: %s: soft %.1f dB, hard %.1f dB above 1 kHz\n", W[i], cs, cl);
        }
    }
    /* the Tone (amb.c hands it, moved by Movement): darker at its bottom */
    {
        int kk = -1;
        static const int note = 52;
        double c0, c1;
        for (k = BASE[1]; k < MEND[1]; k++)
            if (!strcmp(pt_name(1, k), "Nylon Gtr"))
                kk = k;
        pt_desktop_expr(PT_SEQ, 0.2f, -1.0f, 0.0f, 1.0f);
        one(1, kk, &note, 1, 110, 0.6f, 0.4f);
        c0 = bright(buf, 512, 8192);
        pt_desktop_expr(PT_SEQ, 4.0f, -1.0f, 0.0f, 1.0f);
        one(1, kk, &note, 1, 110, 0.6f, 0.4f);
        c1 = bright(buf, 512, 8192);
        pt_desktop_expr(PT_SEQ, 0.0f, -1.0f, 0.0f, 1.0f);
        CHECK(c0 < c1 - 6.0, "Nylon Gtr: Tone does nothing (%.1f vs %.1f dB above 1 kHz)", c0, c1);
        printf("ok: Tone darkens it (%.1f dB above 1 kHz at the bottom, %.1f at the top)\n", c0, c1);
    }
    /* the Lead: its vibrato knob, its glide, the bend, the key's velocity */
    {
        int kv = -1, kt = -1, n, j;
        static const int note = 57;
        double sd[3];
        for (k = BASE[2]; k < MEND[2]; k++) {
            if (!strcmp(pt_name(2, k), "Tpt Vib"))
                kv = k;
            if (!strcmp(pt_name(2, k), "Trumpet"))
                kt = k;
        }
        for (j = 0; j < 3; j++) {   /* the pitch's spread over a second, from 46 ms windows: knob 0, 40, 100 */
            double s = 0.0, s2 = 0.0;
            int w;
            pt_desktop_expr(PT_LEAD, 1.0f, j == 0 ? 0.0f : j == 1 ? 40.0f : 100.0f, 0.0f, 1.0f);
            n = one(2, kv, &note, 1, 100, 2.6f, 2.6f);
            for (w = 0; w < 40; w++) {
                const double f = f0_near(buf, (int)(1.2 * SR) + w * 1024, 2048, hz(note)), c = cents(f, hz(note));
                s += c, s2 += c * c;
            }
            sd[j] = sqrt(s2 / 40 - (s / 40) * (s / 40));
            (void)n;
        }
        CHECK(sd[0] < sd[1] && sd[1] < sd[2], "Tpt Vib: the Lead's vibrato knob does nothing (%.1f, %.1f, %.1f cents)", sd[0], sd[1], sd[2]);
        printf("ok: the Lead's Vibrato knob: 0 %.1f, 40 (as recorded) %.1f, 100 %.1f cents of spread\n", sd[0], sd[1], sd[2]);
        {   /* the knob on one recorded without vibrato: none at 40, some at 100 */
            double a, b;
            int w;
            for (j = 0; j < 2; j++) {
                double s = 0.0, s2 = 0.0;
                pt_desktop_expr(PT_LEAD, 1.0f, j ? 100.0f : 40.0f, 0.0f, 1.0f);
                one(2, kt, &note, 1, 100, 2.6f, 2.6f);
                for (w = 0; w < 40; w++) {
                    const double f = f0_near(buf, (int)(1.2 * SR) + w * 1024, 2048, hz(note)), c = cents(f, hz(note));
                    s += c, s2 += c * c;
                }
                if (j)
                    b = sqrt(s2 / 40 - (s / 40) * (s / 40));
                else
                    a = sqrt(s2 / 40 - (s / 40) * (s / 40));
            }
            CHECK(b > a * 2.0, "Trumpet: the Lead's vibrato knob above 40 adds none (%.1f vs %.1f)", a, b);
        }
        /* glide: legato from 55 to 62, 150 ms against none */
        for (j = 0; j < 2; j++) {
            double f;
            int s;
            pt_desktop_expr(PT_LEAD, 1.0f, 0.0f, j ? 150.0f : 0.0f, 1.0f);
            pt_quiet(PT_LEAD);
            pt_sound(PT_LEAD, kt);
            pt_note_on(PT_LEAD, 55, 100, 0);
            memset(buf, 0, sizeof buf);
            for (s = 0; s < SR; s += 32) {
                if (s <= SR / 2 && s + 32 > SR / 2)   /* (the block that holds the half second) */
                    pt_note_on(PT_LEAD, 62, 100, 0);
                pt_render(PT_LEAD, buf + s, 32);
            }
            f = f0_auto(buf, SR / 2 + 1500, 1024, 150.0, 400.0);   /* (34 .. 57 ms after the second note) */
            if (j)
                CHECK(f < hz(62) * 0.97, "Trumpet: glide 150 ms, at %.1f Hz 34 ms after (62 is %.1f)", f, hz(62));
            else
                CHECK(f > hz(62) * 0.98, "Trumpet: no glide, still at %.1f Hz 34 ms after (62 is %.1f)", f, hz(62));
            pt_notes_off(PT_LEAD);
        }
        printf("ok: the Lead's glide reaches it (legato)\n");
        pt_desktop_expr(PT_LEAD, 1.0f, 40.0f, 0.0f, 1.0f);
        pt_bend(PT_LEAD, 2.0f);
        n = one(2, kt, &note, 1, 100, 1.6f, 1.7f);
        {
            const double f = f0_near(buf, n - 32768 - 2000, 32768, hz(note + 2));
            CHECK(fabs(cents(f, hz(note + 2))) < 10.0, "Trumpet: bent 2 up, at %.1f Hz", f);
        }
        pt_bend(PT_LEAD, 0.0f);
        printf("ok: the bend reaches it\n");
        {
            double cs, cl;
            pt_desktop_expr(PT_LEAD, 1.0f, 40.0f, 0.0f, 0.3f);
            one(2, kt, &note, 1, 100, 1.0f, 1.0f);
            cs = bright(buf, SR / 2, 8192);
            pt_desktop_expr(PT_LEAD, 1.0f, 40.0f, 0.0f, 1.0f);
            one(2, kt, &note, 1, 100, 1.0f, 1.0f);
            cl = bright(buf, SR / 2, 8192);
            CHECK(cs < cl - 2.0, "Trumpet: a soft key not darker (%.1f vs %.1f dB above 1 kHz)", cs, cl);
            printf("ok: a soft key on the Lead plays it darker (%.1f vs %.1f dB above 1 kHz)\n", cs, cl);
        }
    }
    /* the cost: eight low cello notes at once */
    {
        static const int notes[8] = {36, 40, 43, 47, 48, 52, 55, 59};
        int kc = -1;
        clock_t c0;
        double t;
        for (k = BASE[0]; k < MEND[0]; k++)
            if (!strcmp(pt_name(0, k), "Cellos"))
                kc = k;
        c0 = clock();
        one(0, kc, notes, 8, 100, 9.0f, 10.0f);
        t = (double)(clock() - c0) / CLOCKS_PER_SEC;
        CHECK(t < 5.0, "8 Cellos notes: %.2f s CPU for 10 s", t);
        printf("ok: 8 low Cellos notes at once: %.2f s CPU for 10 s of sound\n", t);
    }
    whole();
    dino();
    files();
    legato();
    breath_bow();
    whistler();
    printf("%s: modelled instruments\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
