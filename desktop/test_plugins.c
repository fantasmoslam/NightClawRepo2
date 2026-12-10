/* SPDX-License-Identifier: GPL-3.0-only */
/* The Lead's plugin slots (desktop/vst_host.c, pc_plugins.c, pt.c), against NightClaw's test plugin
 * (desktop/vst3/test_synth.c) and, given its path, any other VST3 instrument (Surge XT):
 *   the host: the plugin loads, its processor and controller find each other through the host's messages, MIDI pitch
 *     bend and the mod wheel reach it as its parameters, notes at their velocity, the scene's tempo, its editor's
 *     edits through the host's queue, its state out and back (processor and controller), a bad state refused, a
 *     reset stops it, a missing file refused with its reason;
 *   the Lead: a slot plays as one of its sounds, named by its label; the key's velocity reaches the plugin as velocity
 *     (no gain on top), the Lead's level, mute, meter, Tone, reverb and echo, the slot's Gain, the pitch bend (at the
 *     slot's bend range) and the Vibrato knob, the envelope's stages when they are set (none: as the plugin plays),
 *     Quiet, a change of sound; an empty slot is silence;
 *   the project: v17, and v11 to v16 written from it, keep each slot's plugin, sound, label, Gain and bend range; a plugin that won't load keeps what
 *     was saved and saves it again unchanged; a damaged plugin part is refused; a v10 project opens with none.
 *   gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -c firmware/src/pt/pt.c -o ptd.o
 *   gcc -std=gnu99 -O2 -shared -fPIC -fvisibility=hidden -Idesktop/vst3 \
 *       -o "plug/NightClaw Test Synth.vst3/Contents/x86_64-linux/NightClaw Test Synth.so" desktop/vst3/test_synth.c -lm
 *   gcc -O2 -std=gnu99 -Wall -Wextra -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -Idesktop -o test_plugins \
 *       desktop/test_plugins.c desktop/pc_engine.c desktop/vst_host.c firmware/src/dsp/amb.c ptd.o -ldl -lm
 *   test_plugins "plug/NightClaw Test Synth.vst3" ["Surge XT.vst3" ["Surge XT Effects.vst3"]]
 * With Surge XT Effects too (step 3): the space from it, each bus measured with the music in it and each send taken
 * away; every Space and Echo knob, Time with the tempo, the grid's Time, Tape stop, Repeat, Supernova, Reverb throw,
 * Wash, Freeze and dub hold read back from the Surge control each moves; Quiet; a project saved and loaded; scenes;
 * NightClaw's own space when the effects go. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <sys/stat.h>
#include "amb.h"
#include "../firmware/src/pt/pt.h"
#include "vst_host.h"
#include "test_files.h"

void pc_init(void); void pc_set(int, int); int pc_get(int); int pc_save(uint8_t *, int); int pc_load(const uint8_t *, int);
int pc_save_size(void); void pc_panic(void); void pc_envelope_set(int, int, int);
int pc_plug_load(int, const char *); int pc_surge_start(const char *); void pc_surge_stop(void); int pc_surge_engine(void); void pc_scene(int); int pc_scene_current(void); void pc_plug_clear(int); int pc_plug_status(int); const char *pc_plug_path(int);
const char *pc_plug_name(int); const char *pc_plug_error(int); const char *pc_plug_shown(int); void pc_plug_label_set(int, const char *);
const char *pc_plug_label(int); int pc_plug_bend_get(int); void pc_plug_bend_set(int, int); int pc_plug_gain_get(int);
void pc_plug_gain_set(int, int); int pc_plug_octave_get(int); void pc_plug_octave_set(int, int); int pc_plug_voice(int); void pc_plug_mod(int); int pc_plug_slots(void);
void pc_play(int); void pc_render(float *, int); int pc_plug_preset(int, const char *); const char *pc_plug_patch(int);
int pc_plug_mapped(int); int pc_plug_pull(int); double pc_plug_value(int, const char *); double pc_plug_sent(int); const char *pc_plug_value_text(int, const char *);
void pc_value_text(int, int, char *); int pc_envelope_get(int, int); int pc_min(int); int pc_max(int);
int pc_space_start(const char *); void pc_space_stop(void); int pc_space_surge(void); const char *pc_space_error(void);
double pc_space_value(int, int); const char *pc_space_text(int, int); double pc_space_rms(int);
int pc_plug_level_on(void); void pc_plug_level_on_set(int); double pc_plug_trim(int); double pc_plug_level_db(int);
void pc_plug_level_measure(int); double pc_plug_gain_now(int);

void en_desktop_lead_note(int note, int velocity);
void en_desktop_lead_bend(float semis);
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define SR 44100
static long (*probe)(int);
static int (*edit)(double);
static void (*probe_set)(int, long);

static double rms(const float *x, int n)
{
    double s = 0.0;
    int i;
    for (i = 0; i < n; i++)
        s += (double)x[i] * x[i];
    return sqrt(s / (n > 0 ? n : 1));
}
static double db(double a, double b) { return 20.0 * log10((a + 1e-12) / (b + 1e-12)); }
static double freq(const float *x, int n)        /* (by rising zero crossings, interpolated) */
{
    int i, c = 0;
    double first = -1.0, last = 0.0;
    for (i = 1; i < n; i++)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
            const double t = i - 1 + x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0.0)
                first = t;
            else
                c++;
            last = t;
        }
    return c ? c * (double)SR / (last - first) : 0.0;
}

/* ---- the host alone */
static float L[SR * 4], R[SR * 4];
static int run(vh_inst *p, int n)
{
    int i, any = 0;
    for (i = 0; i < n; i += 32)
        any |= vh_process(p, L + i, R + i, 32);
    return any;
}
static void host(const char *path)
{
    char err[256], so[1200];
    const char *b = strrchr(path, '/');
    vh_inst *p, *q;
    uint8_t *st, *st2;
    int n, n2;
    double a, f;
    p = vh_create(path, 32, err, sizeof err);
    CHECK(p != 0, "the test plugin won't load: %s", err);
    if (!p)
        return;
    snprintf(so, sizeof so, "%s/Contents/x86_64-linux/%.*s.so", path, (int)strlen(b ? b + 1 : path) - 5, b ? b + 1 : path);
    {
        void *h = dlopen(so, RTLD_NOW | RTLD_NOLOAD);
        probe = h ? (long (*)(int))dlsym(h, "ts_probe") : 0;
        edit = h ? (int (*)(double))dlsym(h, "ts_edit") : 0;
        probe_set = h ? (void (*)(int, long))dlsym(h, "ts_probe_set") : 0;
    }
    CHECK(probe && edit && probe_set, "the test plugin's probes (%s)", so);
    if (!probe || !edit)
        return;
    CHECK(!strcmp(vh_name(p), "NightClaw Test Synth") && !strcmp(vh_vendor(p), "NightClaw"), "its name: %s, %s", vh_name(p), vh_vendor(p));
    CHECK(probe(0) == 1, "its processor's message to its controller (made by the host) did not arrive");
    CHECK(probe(9) == 44100, "set up at %ld Hz", probe(9));
    CHECK(vh_has_bend(p) && vh_has_mod(p), "pitch bend and the mod wheel not mapped");
    vh_note(p, 57, 64, 1);
    run(p, SR);
    a = rms(L + SR / 2, SR / 2), f = freq(L + SR / 2, SR / 2);
    CHECK(probe(2) == 504, "velocity 64 reached it as %.3f", probe(2) / 1000.0);
    CHECK(fabs(f - 220.0) < 0.5 && a > 0.01, "note 57: %.2f Hz at %.4f RMS", f, a);
    CHECK(rms(R + SR / 2, SR / 2) > 0.01, "its right channel silent");
    vh_bend(p, 0.5f);                           /* (half the plugin's range: a semitone) */
    run(p, SR / 2);
    f = freq(L + SR / 4, SR / 4);
    CHECK(probe(3) == 750 && fabs(f - 233.08) < 0.5, "bend 0.5: %.3f, %.2f Hz", probe(3) / 1000.0, f);
    vh_bend(p, 0.0f);
    vh_mod(p, 0.25f);
    vh_tempo(p, 97.0);
    run(p, 64);
    CHECK(probe(4) == 250 && probe(5) == 97 && probe(3) == 500, "mod %ld, tempo %ld, bend back %ld", probe(4), probe(5), probe(3));
    n = (int)probe(6);
    CHECK(!edit(0.25), "the controller has no handler from the host");
    run(p, SR / 2);
    CHECK(probe(6) == n + 1 && probe(7) == 250, "its editor's edit did not reach its processor (%ld, %ld)", probe(6), probe(7));
    CHECK(fabs(db(rms(L + SR / 4, SR / 4), a) + 6.02) < 0.2, "Level 0.25 against 0.5: %.2f dB", db(rms(L + SR / 4, SR / 4), a));
    CHECK(!vh_get_state(p, &st, &n) && n == 16 + 12 + 8, "its state: %d bytes", n);
    q = vh_create(path, 32, err, sizeof err);
    CHECK(q && probe(7) == 250, "a second instance");
    n2 = (int)probe(8);
    CHECK(q && !vh_set_state(q, st, n) && probe(7) == 250 && probe(8) == n2 + 1, "its state into another: level %ld, controller's %ld",
          probe(7), probe(8) - n2);
    CHECK(q && !vh_get_state(q, &st2, &n2) && n2 == n && !memcmp(st, st2, (size_t)n), "the state back out differs");
    st[0] = 'X';
    CHECK(q && vh_set_state(q, st, n) != 0, "a damaged state taken");
    st[0] = 'N';
    CHECK(q && vh_set_state(q, st, n - 1) != 0, "a short state taken");
    free(st), free(st2);
    vh_destroy(q);
    n = (int)probe(1);
    vh_note(p, 60, 100, 1);
    run(p, 3200);
    vh_reset(p);
    run(p, 64);
    CHECK(probe(1) == n + 1 && !run(p, 3200), "a reset leaves it sounding (resets %ld)", probe(1) - n);
    vh_note(p, 62, 100, 1);
    CHECK(run(p, 3200), "after a reset it plays again");
    vh_note(p, -1, 0, 0);
    vh_destroy(p);
    CHECK(!vh_create("/nonexistent/Nothing.vst3", 32, err, sizeof err) && strstr(err, "would not load"), "a missing plugin: %s", err);
    p = vh_create(path, 32, err, sizeof err);    /* (its module kept loaded: again, at once) */
    CHECK(p != 0, "the plugin again: %s", err);
    vh_destroy(p);
    printf("ok: the host: messages between processor and controller, notes and velocity, bend and the mod wheel as its "
           "parameters, the tempo, its editor's edits, its state out and in (a damaged one refused), a reset, a missing file\n");
}

/* ---- the Lead: the whole instrument, the Lead alone, a figure of notes at velocity vel (0: the Lead's own lines'),
 * one control set */
static int32_t ob[512];
static float mono[SR * 8];
typedef struct { double rms, act, hi, early, late, tail, rel; } inst_t;
static double band(const float *x, int n, double lo)   /* (the share above lo Hz, dB: one-pole high-passes) */
{
    double a = exp(-2.0 * 3.14159265 * lo / SR), y1 = 0.0, x1 = 0.0, y2 = 0.0, x2 = 0.0, s = 0.0, t = 1e-30;
    int i;
    for (i = 0; i < n; i++) {
        y1 = a * (y1 + x[i] - x1), x1 = x[i];
        y2 = a * (y2 + y1 - x2), x2 = y1;
        s += y2 * y2, t += (double)x[i] * x[i];
    }
    return 10.0 * log10(s / t + 1e-30);
}
static int env_stage = -1, env_value;            /* (an envelope stage set, for inst) */
static int dry;                                  /* (1: no reverb or echo, for inst) */
static inst_t inst(int k, int note, int vel, int p, int v, uint32_t mute)
{
    inst_t r = {0, 0, 0, 0, 0, 0, 0};
    int b, j, m = 0;
    double s = 0.0;
    en_init();
    en_set(P_CHORD, 0), en_set(P_SEQ, 0), en_set(P_SEQ2, 0), en_set(P_LEAD, 70);
    en_set(P_CRACKLE, 0), en_set(P_SKLEVEL, 0), en_set(P_CLLEVEL, 0);
    en_set(P_REVERB, dry ? 0 : 60), en_set(P_ECHO, dry ? 0 : 60);
    if (dry)
        en_set(P_LDREV, 0), en_set(P_LDECHO, 0);
    en_set(P_LVOICE, EN_NBV + k);
    if (p >= 0)
        en_set(p, v);
    if (env_stage >= 0)
        en_envelope(PT_LEAD, env_stage, env_value);
    en_mute(mute);
    en_play(1);
    for (b = 0; b < (int)(7.0 * SR / 256); b++) {
        if (b == 0)
            vel ? en_desktop_lead_note(note, vel) : en_lead_midi(note, 1);
        if (b == (int)(4.0 * SR / 256))
            vel ? en_desktop_lead_note(note, 0) : en_lead_midi(note, 0);
        en_render(ob, 256, 2048);
        for (j = 0; j < 512; j++) {
            const double x = (double)ob[j] / 8388608.0;
            if (b * 256 > SR && b * 256 < 4 * SR)
                s += x * x, m++;
        }
        for (j = 0; j < 256 && b * 256 + j < SR * 7; j++)
            mono[b * 256 + j] = (float)(ob[2 * j] + ob[2 * j + 1]) * (1.0f / 16777216.0f);
        if (en_layer_act[2] > r.act)
            r.act = en_layer_act[2];
    }
    r.rms = sqrt(s / (m ? m : 1));
    r.hi = band(mono + SR, 2 * SR, 1000.0);
    r.early = rms(mono + SR / 50, SR / 10);     /* (20 .. 120 ms) */
    r.late = rms(mono + 3 * SR, SR / 2);
    r.tail = rms(mono + (int)(4.3 * SR), SR / 5);
    r.rel = rms(mono + (int)(4.03 * SR), SR / 10);   /* (just after the note lets go) */
    return r;
}
static void lead(const char *path)
{
    const int k = PT_NLEAD - 1, vp = P_LVOICE;   /* (the Lead's Surge: last on its list, slot 2) */
    inst_t on, off, mu, t0, t1, r0, r1, e0, e1, v40, v120, g0;
    char t[64];
    long n;
    pc_init();
    CHECK(pc_plug_slots() == 4 && pc_plug_voice(2) == EN_NBV + k && pc_plug_voice(2) == en_param_info(vp)->hi,
          "the slots: %d, the Lead's at %d of its list", pc_plug_slots(), pc_plug_voice(2));
    en_param_text(vp, pc_plug_voice(2), t);
    CHECK(!strcmp(t, "Surge") && pc_plug_status(2) == 0, "an empty slot shows %s", t);
    CHECK(pt_mono(PT_LEAD, k) && pt_plug_slot(PT_LEAD, k) == 2 && pt_plug_slot(PT_LEAD, k - 1) == -1, "the Lead's: mono, slot 2");
    on = inst(k, 69, 100, -1, 0, 0);
    CHECK(on.rms < 1e-6, "an empty slot sounds (%g)", on.rms);
    CHECK(pc_plug_load(2, path) == 0 && pc_plug_status(2) == 1 && !strcmp(pc_plug_name(2), "NightClaw Test Synth"),
          "the slot won't take the plugin: %s", pc_plug_error(2));
    en_param_text(vp, pc_plug_voice(2), t);
    CHECK(!strcmp(t, "NightClaw") && !strcmp(pc_plug_shown(2), "NightClaw"), "a loaded slot shows %s", t);
    pc_plug_label_set(2, "Strat Lead Long");
    en_param_text(vp, pc_plug_voice(2), t);
    CHECK(!strcmp(t, "Strat Lea") && !strcmp(pc_plug_label(2), "Strat Lea"), "its label shows %s", t);
    pc_plug_label_set(2, "");
    /* the whole instrument */
    on = inst(k, 69, 100, -1, 0, 0), off = inst(k, 69, 100, P_LEAD, 0, 0), mu = inst(k, 69, 100, -1, 0, EN_M_BASS);
    t0 = inst(k, 93, 100, P_LTONE, en_param_info(P_LTONE)->lo, 0), t1 = inst(k, 93, 100, P_LTONE, en_param_info(P_LTONE)->hi, 0);
    r0 = inst(k, 69, 100, P_LDREV, 0, 0), r1 = inst(k, 69, 100, P_LDREV, en_param_info(P_LDREV)->hi, 0);
    e0 = inst(k, 69, 100, P_LDECHO, 0, 0), e1 = inst(k, 69, 100, P_LDECHO, en_param_info(P_LDECHO)->hi, 0);
    CHECK(on.rms > 1e-3 && on.act > 0.05, "the plugin silent in the instrument (%g, meter %g)", on.rms, on.act);
    CHECK(off.rms < on.rms * 0.01 && mu.rms < on.rms * 0.01, "level 0 or muted, it sounds (%g, %g of %g)", off.rms, mu.rms, on.rms);
    CHECK(db(t0.late, t1.late) < -20.0,
          "Tone: a 1760 Hz note at the knob's bottom only %.1f dB under its top", db(t0.late, t1.late));
    CHECK(r1.tail > r0.tail * 1.2 && e1.tail > e0.tail * 1.2, "reverb or echo don't reach it (tails %.2g/%.2g, %.2g/%.2g)", r0.tail,
          r1.tail, e0.tail, e1.tail);
    /* the key's velocity: the plugin's own (velocity 40 against 120: its 9.5 dB), no gain of the Lead's on top */
    v40 = inst(k, 69, 40, -1, 0, 0);
    n = probe(2);
    v120 = inst(k, 69, 120, -1, 0, 0);
    CHECK(n == 315 && probe(2) == 945, "velocities reached it as %.3f and %.3f", n / 1000.0, probe(2) / 1000.0);
    CHECK(fabs(db(v40.rms, v120.rms) + 9.54) < 0.5, "velocity 40 against 120: %.2f dB (the plugin's own: -9.54)", db(v40.rms, v120.rms));
    v40 = inst(k, 69, 0, -1, 0, 0);
    CHECK(probe(2) == 787, "the Lead's own lines at velocity %.3f, not 100", probe(2) / 1000.0);
    /* the slot's Gain */
    pc_plug_gain_set(2, -12);
    g0 = inst(k, 69, 100, -1, 0, 0);
    CHECK(fabs(db(g0.rms, on.rms) + 12.0) < 0.3 && pc_plug_gain_get(2) == -12, "Gain -12: %.2f dB", db(g0.rms, on.rms));
    pc_plug_gain_set(2, 40);
    CHECK(pc_plug_gain_get(2) == 12, "Gain past +12 taken");
    pc_plug_gain_set(2, 0);
    /* the bend at the slot's range, and the Vibrato knob, as the plugin's pitch bend */
    en_init();
    en_set(P_LVOICE, EN_NBV + k), en_set(P_VIB, 0);
    en_desktop_lead_note(57, 100);
    en_render(ob, 256, 2048);
    en_desktop_lead_bend(1.0f);
    en_render(ob, 256, 2048);
    CHECK(probe(3) == 750, "a semitone up, range 2: %.3f", probe(3) / 1000.0);
    pc_plug_bend_set(2, 12);
    en_desktop_lead_bend(-6.0f);
    en_render(ob, 256, 2048);
    CHECK(probe(3) == 250 && pc_plug_bend_get(2) == 12, "six down, range 12: %.3f", probe(3) / 1000.0);
    pc_plug_bend_set(2, 2);
    en_desktop_lead_bend(0.0f);
    en_set(P_VIB, en_param_info(P_VIB)->hi);
    {
        long lo = 1000, hi = 0, early = 0;
        int b;
        en_desktop_lead_note(60, 100);
        for (b = 0; b < (int)(1.6 * SR / 256); b++) {
            en_render(ob, 256, 2048);
            if (b * 256 < SR / 4 && labs(probe(3) - 500) > early)
                early = labs(probe(3) - 500);
            if (b * 256 > SR) {
                lo = probe(3) < lo ? probe(3) : lo;
                hi = probe(3) > hi ? probe(3) : hi;
            }
        }
        CHECK(early <= 1 && lo < 450 && hi > 550, "the Vibrato knob: %ld early, %.3f .. %.3f after a second", early, lo / 1000.0, hi / 1000.0);
        en_desktop_lead_note(60, 0);
    }
    /* the envelope: none set, the plugin as it plays; a slow attack swells it; a short release cuts its tail */
    {
        inst_t a0, a1, r2;
        pc_init();
        pc_plug_load(2, path);
        a0 = inst(k, 69, 100, -1, 0, 0);
        env_stage = 0, env_value = 100;           /* (a long attack) */
        a1 = inst(k, 69, 100, -1, 0, 0);
        CHECK(a0.early > a0.late * 0.7 && a1.early < a1.late * 0.1 && a1.late > a0.late * 0.5,
              "a slow attack: %.3g early, %.3g late (as it plays: %.3g, %.3g)", a1.early, a1.late, a0.early, a0.late);
        env_stage = 3, env_value = 0, dry = 1;    /* (the shortest release, dry) */
        r2 = inst(k, 69, 100, -1, 0, 0);
        env_stage = -1;
        r0 = inst(k, 69, 100, -1, 0, 0);
        dry = 0;
        CHECK(r2.rel < r0.rel * 0.1 && r0.rel > 1e-3, "a short release leaves its tail (%.3g, as it plays %.3g)", r2.rel, r0.rel);
    }
    /* Quiet (a panic), and another sound after it */
    {
        int b, any = 0;
        n = probe(1);
        en_init();
        en_set(P_LVOICE, EN_NBV + k);
        en_set(P_LDREV, 0), en_set(P_LDECHO, 0), en_set(P_REVERB, 0), en_set(P_ECHO, 0);
        en_set(P_CHORD, 0), en_set(P_SEQ, 0), en_set(P_SEQ2, 0), en_set(P_CRACKLE, 0), en_set(P_SKLEVEL, 0), en_set(P_CLLEVEL, 0);
        en_desktop_lead_note(57, 100);
        for (b = 0; b < 40; b++)
            en_render(ob, 256, 2048);
        en_panic();
        for (b = 0; b < 16; b++)                 /* (the engine's own panic fade: 90 ms) */
            en_render(ob, 256, 2048);
        for (b = 0; b < 20; b++) {
            int j;
            en_render(ob, 256, 2048);
            for (j = 0; j < 512; j++)
                any |= ob[j] > 64 || ob[j] < -64;
        }
        CHECK(probe(1) > n && !any, "a panic leaves the plugin sounding (resets %ld)", probe(1) - n);
        n = probe(1);
        en_set(P_LVOICE, EN_NBV + 3);
        en_render(ob, 256, 2048);
        CHECK(probe(1) > n && !pt_is_plug(PT_LEAD), "another sound: the plugin not stopped");
    }
    printf("ok: a slot on the Lead: its label on the list, velocity (its own, no gain on top), level, mute, meter, Tone, "
           "reverb, echo, Gain, bend at its range, vibrato, the envelope when set, Quiet; an empty slot silent\n");
}

/* ---- the project */
static uint8_t file[1 << 21], file2[1 << 21], old[1 << 21];
static void put_le32(uint8_t *d, uint32_t v) { d[0] = (uint8_t)v, d[1] = (uint8_t)(v >> 8), d[2] = (uint8_t)(v >> 16), d[3] = (uint8_t)(v >> 24); }
static void project(const char *path)
{
    const int k = PT_NLEAD - 2;   /* (k + 1: the Lead's Surge, slot 2) */
    int n, n2, i, off;
    pc_init();
    pc_plug_load(2, path);
    edit(0.75);                                  /* (its sound: Level 0.75) */
    en_render(ob, 256, 2048);
    pc_plug_label_set(2, "Stratus");
    pc_plug_gain_set(2, -5);
    pc_plug_bend_set(2, 7);
    pc_set(P_LVOICE, EN_NBV + k + 1);
    n = pc_save_size();
    CHECK(pc_save(file, sizeof file) == n && file[4] == 17, "saved %d bytes, version %d", n, file[4]);
    CHECK(pc_save(file2, n - 1) == -1, "a save into too little room");
    pc_init();
    CHECK(pc_plug_status(2) == 0, "a new project keeps a plugin");
    CHECK(pc_load(file, n) == 0 && pc_plug_status(2) == 1 && !strcmp(pc_plug_path(2), path) && !strcmp(pc_plug_label(2), "Stratus") &&
          pc_plug_gain_get(2) == -5 && pc_plug_bend_get(2) == 7 && pc_get(P_LVOICE) == EN_NBV + k + 1 && probe(7) == 750 &&
          pc_plug_status(0) == 0, "v17: the Lead's slot not as saved (%d, %s, %d, %d, level %ld)", pc_plug_status(2), pc_plug_label(2),
          pc_plug_gain_get(2), pc_plug_bend_get(2), probe(7));
    {   /* v11 to v15: the slots with thirty scenes, read as saved; v16: every scene's (the Lead's Surge five on, as
         * v10 to v16 numbered it) */
        int ver, no;
        for (ver = 11; ver <= 16; ver++) {
            no = as_old(file, n, ver, old);
            pc_init();
            CHECK(pc_load(old, no) == 0 && pc_plug_status(2) == 1 && !strcmp(pc_plug_path(2), path) && !strcmp(pc_plug_label(2), "Stratus") &&
                  pc_plug_gain_get(2) == -5 && pc_plug_bend_get(2) == 7 && pc_get(P_LVOICE) == EN_NBV + k + 1 && probe(7) == 750,
                  "v%d: the Lead's slot not as saved (%d, %s, %d, %d, level %ld)", ver, pc_plug_status(2), pc_plug_label(2),
                  pc_plug_gain_get(2), pc_plug_bend_get(2), probe(7));
        }
    }
    {   /* a plugin not installed on this PC: what was saved kept, and saved again as it was */
        for (off = 16; off < n - 15 && memcmp(file + off, "Test Synth.vst3", 15); off++)
            ;
        CHECK(off < n - 15, "the path in the file");
        memcpy(file2, file, (size_t)n);
        file2[off + 9] = 'X';                    /* ("Test SyntX.vst3": nowhere) */
        seal(file2, 17u, n);
        pc_init();
        CHECK(pc_load(file2, n) == 0 && pc_plug_status(2) == 2 && strstr(pc_plug_error(2), "would not load") &&
              strstr(pc_plug_path(2), "SyntX"), "a missing plugin: %d, %s", pc_plug_status(2), pc_plug_error(2));
        en_set(P_LVOICE, EN_NBV + k + 1);
        en_desktop_lead_note(60, 100);
        en_render(ob, 256, 2048);                /* (a missing plugin: silence, nothing worse) */
        n2 = pc_save_size();
        for (i = n - 1; i > 16 && memcmp(file2 + i, "NCPL", 4); i--)
            ;
        CHECK(n2 == n && pc_save(file, sizeof file) == n && !memcmp(file + i, file2 + i, (size_t)(n - i)),
              "a missing plugin's part not saved as it was");
    }
    {   /* damaged plugin parts refused, the project as it was */
        int cut;
        pc_init();
        pc_load(file2, n);
        memcpy(file, file2, (size_t)n);
        for (cut = 1; cut < 140; cut += 23) {
            seal(file, 17u, n - cut);
            CHECK(pc_load(file, n - cut) != 0, "a v17 project %d bytes short opens", cut);
        }
        memcpy(file, file2, (size_t)n);
        for (i = n - 1; i > 16 && memcmp(file + i, "NCPL", 4); i--)
            ;
        file[i + 8] = 49;                         /* (slot 1's bend range: 49) */
        seal(file, 17u, n);
        CHECK(pc_load(file, n) != 0 && pc_plug_gain_get(2) == -5, "a bend range of 49 opens");
        memcpy(file, file2, (size_t)n);
        file[i + 16] = 1;                         /* (slot 1's label: a control character) */
        seal(file, 17u, n);
        CHECK(pc_load(file, n) != 0, "a label with a control character opens");
        memcpy(file, file2, (size_t)n);
        {   /* (slot 0's scene count, after its path and its state: 30 in a v16 file) */
            const int pl = (int)get32(file + i + 8 + 24), sl = (int)get32(file + i + 8 + 28 + pl);
            put32(file + i + 8 + 28 + pl + 4 + sl, 30u);
        }
        seal(file, 17u, n);
        CHECK(pc_load(file, n) != 0, "a v17 plugin part of thirty scenes opens");
    }
    {   /* v10: no plugins */
        pc_init();
        pc_plug_load(2, path);
        pc_set(P_LVOICE, EN_NBV + 5);
        n = pc_save(file, sizeof file);
        n2 = as_old(file, n, 10, old);          /* (v10: v9's base, no plugin part) */
        CHECK(pc_load(old, n2) == 0 && pc_plug_status(2) == 0 && pc_get(P_LVOICE) == EN_NBV + 5, "a v10 project keeps a plugin");
        pc_plug_load(2, path);
        n2 = as_old(file, n, AS_WEST10, old);   /* (the western test builds' v10: v16's base, no plugin part) */
        CHECK(pc_load(old, n2) == 0 && pc_plug_status(2) == 0 && pc_get(P_LVOICE) == EN_NBV + 5,
              "a western test build's v10 project keeps a plugin");
    }
    pc_plug_clear(2);
    CHECK(pc_plug_status(2) == 0 && !pc_plug_path(2)[0], "a cleared slot");
    printf("ok: v17, and v11 to v16 as saved, keep each slot's plugin, its sound, label, Gain and bend range; a plugin not installed keeps what was "
           "saved and saves it again unchanged; damaged plugin parts refused; v10 opens with none\n");
}


/* ---- Surge as the engine: every melodic track on its own slot (0 the Drone, 1 the Sequence, 2 the Lead, 3 Sequence
 * 2), whatever its voice is set to; the Drone in chords; a track's level and mute; each scene's own sound */
static void pc_render_test(int n)                /* (the app's render, into ob as the engine's integers) */
{
    static float f[512];
    int j;
    pc_render(f, n);
    for (j = 0; j < 2 * n; j++)
        ob[j] = (int32_t)(f[j] * 8388608.0f);
}
static long held_end;                            /* (the most notes held at a block's end, in track_run) */
static int chord_lo;                             /* (the lowest note of the chord as written, in track_run) */
static double track_run(int secs, int lvl_p, uint32_t mute)   /* (the piece playing, only lvl_p up: its RMS) */
{
    static const int LV[4] = {P_CHORD, P_SEQ, P_LEAD, P_SEQ2};
    double s = 0.0;
    int b, j, i;
    for (i = 0; i < 4; i++)
        pc_set(LV[i], LV[i] == lvl_p ? 70 : 0);
    pc_set(P_CRACKLE, 0), pc_set(P_SKLEVEL, 0), pc_set(P_CLLEVEL, 0);
    en_mute(mute);
    pc_play(1);
    held_end = 0;
    chord_lo = 128;
    for (b = 0; b < (int)((double)secs * SR / 256); b++) {
        pc_render_test(256);
        for (j = 0; j < EN_NPAD; j++)
            if (en_chord[j] && en_chord[j] < chord_lo)
                chord_lo = en_chord[j];
        if (probe(11) > held_end)
            held_end = probe(11);
        for (j = 0; j < 512; j++)
            s += (double)ob[j] / 8388608.0 * ((double)ob[j] / 8388608.0);
    }
    pc_play(0);
    pc_panic();
    for (b = 0; b < (int)(4.0 * SR / 256); b++)   /* (its tail let ring out before the next run) */
        pc_render_test(256);
    en_mute(0);
    return sqrt(s / ((double)secs * SR * 2));
}
static void tracks(const char *path)
{
    static const char *const NM[4] = {"Drone", "Sequence", "Lead", "Sequence 2"};
    static const int LV[4] = {P_CHORD, P_SEQ, P_LEAD, P_SEQ2}, VP[4] = {P_CVOICE, P_SVOICE, P_LVOICE, P_S2VOICE};
    static const uint32_t MU[4] = {EN_M_CHORD, EN_M_PINGS, EN_M_BASS, EN_M_KICK};
    int t;
    for (t = 0; t < 4; t++) {                     /* (one track's slot at a time: the test plugin's probes are its module's) */
        double on, off, mu;
        long n0;
        pc_init();
        pc_scene(0);
        CHECK(pc_plug_load(t, path) == 0, "%s's slot won't take the plugin", NM[t]);
        CHECK(pc_surge_start(path) == 0 && pc_surge_engine(), "Surge as the engine: slots left empty");
        for (n0 = 0; n0 < 4; n0++)
            if (n0 != t)
                pc_plug_clear((int)n0);           /* (only this track's, for its probes) */
        pc_set(VP[t], 3);                         /* (a knob turned to another voice: Surge plays on) */
        n0 = probe(10);
        probe_set(12, 0);                         /* (the most held at once, from here) */
        probe_set(13, 0);                         /* (the lowest note, from here) */
        on = track_run(t == 2 ? 60 : 30, LV[t], 0);   /* (the Lead comes in after its bars of Emerge) */
        CHECK(pt_is_plug(t) == t + 1, "%s plays slot %d, not its own", NM[t], pt_is_plug(t) - 1);
        CHECK(probe(10) > n0 && on > 1e-4, "%s: %ld notes reached its Surge, RMS %g", NM[t], probe(10) - n0, on);
        if (t == 0) {
            CHECK(probe(12) >= 3, "the Drone's chords: at most %ld notes held at once", probe(12));
            CHECK(probe(13) >= chord_lo && chord_lo < 128, "the Drone's chord reached its Surge at note %ld, under "
                  "the chord's lowest %d (the cellos' and sub pads' two octaves down)", probe(13), chord_lo);
        }
        if (t == 2)                               /* (legato: the next note on, then the last let go, in one block) */
            CHECK(probe(12) <= 2 && held_end == 1, "the Lead's one line: %ld notes held at once, %ld at a block's end",
                  probe(12), held_end);
        off = track_run(3, -1, 0);
        mu = track_run(3, LV[t], MU[t]);
        CHECK(off < on * 0.05 && mu < on * 0.05, "%s: level 0 or muted still sounds (%g, %g of %g)", NM[t], off, mu, on);
    }
    /* each scene's own sound: the Lead's slot, Level 0.25 in scene 0, 0.75 in scene 1 (its editor's knob) */
    pc_init();
    pc_scene(0);
    pc_plug_load(2, path);
    pc_surge_start(path);
    pc_plug_clear(0), pc_plug_clear(1), pc_plug_clear(3);
    edit(0.25);
    pc_render_test(256);
    pc_scene(1);
    pc_render_test(256);
    CHECK(probe(7) == 250, "a new scene with nothing kept: the sound plays on (%ld)", probe(7));
    edit(0.75);
    pc_render_test(256);
    pc_scene(0);
    pc_render_test(256);
    CHECK(probe(7) == 250, "back in scene 1: level %ld, not its 250", probe(7));
    pc_scene(1);
    pc_render_test(256);
    CHECK(probe(7) == 750, "back in scene 2: level %ld, not its 750", probe(7));
    {
        const int n = pc_save_size();
        CHECK(pc_save(file, sizeof file) == n, "saved");
        pc_init();
        CHECK(pc_load(file, n) == 0 && pc_scene_current() == 1, "a project with each scene's sound won't open");
        pc_surge_start(path);                    /* (its other slots filled and measured on hidden copies, which set the
                                                  * test instrument's shared probes: the Lead's own Level read instead) */
        pc_render_test(256);
        CHECK(fabs(pc_plug_value(2, "Level") - 0.75) < 1e-6, "opened in scene 2: level %.3f", pc_plug_value(2, "Level"));
        pc_scene(0);
        pc_render_test(256);
        CHECK(fabs(pc_plug_value(2, "Level") - 0.25) < 1e-6, "opened, scene 1: level %.3f", pc_plug_value(2, "Level"));
    }
    printf("ok: Surge as the engine: each melodic track plays its own slot whatever its voice is set to (the Drone in "
           "chords, the Lead one line), its level and mute; each scene keeps its own sound, in the project too\n");
}

/* ---- the patches' levels evened (22 November 2026): each patch measured as it comes in, its track's gain moved to
 * its first Surge patch's level (the Lead's: -16.7 dB), at most 24 down and 12 up, the Gain on top; one switch; kept
 * with each scene's sound and the project (v13 on); a v12 project's sounds measured */
#define LV_LEAD -16.7
static double lv_want(double level)              /* (the trim a sound of this level gets on the Lead) */
{
    double t = LV_LEAD - level;
    t = t < -24.0 ? -24.0 : t > 12.0 ? 12.0 : t;
    return floor(t * 10.0 + 0.5) / 10.0;
}
static double gain_db(void) { return 20.0 * log10(pc_plug_gain_now(2)); }   /* (the Lead's slot: on its output, dB) */
static void levels(const char *path)
{
    const int oc = 8 + 4 * (8 + 4 * EN_NPIECES) + 8 + 12 * EN_NPIECES;   /* (the octaves' part and after it, last, the
                                                  * designed creatures' part, none set) */
    const int lvl = 12 + 4 * (8 + 4 * EN_NPIECES), t2at = 12 + 2 * (8 + 4 * EN_NPIECES);   /* (the levels' part, before it) */
    double d0, d1, t0, t1, t2;
    int n, i;
    pc_init();
    pc_scene(0);
    CHECK(pc_plug_level_on() == 1 && pc_plug_trim(2) < -998.0, "a new project: levels not evened, or a trim on an empty slot");
    pc_plug_load(2, path);                       /* (the test instrument on its own first Level) */
    t0 = pc_plug_trim(2), d0 = pc_plug_level_db(2);
    CHECK(t0 > -998.0 && fabs(t0 - lv_want(d0)) < 0.15, "a new plugin's trim %.1f dB, its level %.1f: not %.1f", t0, d0, lv_want(d0));
    CHECK(fabs(pc_plug_level_db(2) - d0) < 0.01, "the test instrument measured twice: %.2f and %.2f dB", d0, pc_plug_level_db(2));
    /* (the gain on the slot's output: the trim and the Gain; the Gain's own reaching the output is checked in lead()) */
    CHECK(fabs(gain_db() - t0) < 0.01, "evened: %.3f dB on its output, not its trim %.1f", gain_db(), t0);
    pc_plug_level_on_set(0);
    CHECK(fabs(gain_db()) < 0.01, "the switch off: %.3f dB on its output, not 0", gain_db());
    pc_plug_gain_set(2, 6);
    CHECK(fabs(gain_db() - 6.0) < 0.01, "the switch off, Gain +6: %.3f dB", gain_db());
    pc_plug_level_on_set(1);
    CHECK(fabs(gain_db() - 6.0 - t0) < 0.01, "Gain +6 on the trim: %.3f dB, not %.1f", gain_db(), 6.0 + t0);
    pc_plug_gain_set(2, 0);
    edit(0.75);                                  /* (the plugin's own Level, 0.5 to 0.75: in its window, not measured again) */
    en_render(ob, 256, 2048);
    d1 = pc_plug_level_db(2);
    CHECK(pc_plug_trim(2) == t0 && fabs(d1 - d0 - 20.0 * log10(750.0 / 500.0)) < 0.2,
          "its own Level 0.5 to 0.75: trim %.1f (was %.1f), level up %.2f dB", pc_plug_trim(2), t0, d1 - d0);
    pc_plug_level_measure(2);
    t1 = pc_plug_trim(2);
    CHECK(fabs(t1 - lv_want(d1)) < 0.15, "measured again: %.1f, not %.1f", t1, lv_want(d1));
    pc_scene(1);                                 /* (nothing kept there: plays on, as it was) */
    CHECK(pc_plug_trim(2) == t1, "a new scene with nothing kept: trim %.1f, not %.1f", pc_plug_trim(2), t1);
    edit(0.25);
    en_render(ob, 256, 2048);
    pc_plug_level_measure(2);
    t2 = pc_plug_trim(2);
    pc_scene(0);
    CHECK(pc_plug_trim(2) == t1 && probe(7) == 750, "back in scene 1: trim %.1f, level %ld (not %.1f, 750)", pc_plug_trim(2), probe(7), t1);
    pc_scene(1);
    CHECK(pc_plug_trim(2) == t2 && probe(7) == 250, "back in scene 2: trim %.1f, level %ld (not %.1f, 250)", pc_plug_trim(2), probe(7), t2);
    n = pc_save_size();
    CHECK(pc_save(file, sizeof file) == n && file[4] == 17 && !memcmp(file + n - oc - lvl, "NCLV", 4), "saved: version %d", file[4]);
    pc_init();
    CHECK(pc_load(file, n) == 0 && pc_plug_level_on() == 1 && pc_plug_trim(2) == t2, "opened: trim %.1f, not %.1f", pc_plug_trim(2), t2);
    pc_scene(0);
    CHECK(pc_plug_trim(2) == t1, "opened, scene 1: trim %.1f, not %.1f", pc_plug_trim(2), t1);
    pc_plug_level_on_set(0);
    n = pc_save(file, sizeof file);
    pc_init();
    CHECK(pc_load(file, n) == 0 && pc_plug_level_on() == 0, "saved off: opened on");
    pc_plug_level_on_set(1);
    n = pc_save(file, sizeof file);
    i = as_old(file, n, 13, file2);              /* (v13, thirty scenes: scene 1 playing, trim t1; scene 2's kept, t2) */
    pc_init();
    CHECK(pc_load(file2, i) == 0 && pc_plug_trim(2) == t1, "a v13 project: trim %.1f, not %.1f", pc_plug_trim(2), t1);
    pc_scene(1);
    CHECK(pc_plug_trim(2) == t2, "a v13 project's scene 2: trim %.1f, not %.1f", pc_plug_trim(2), t2);
    i = as_old(file, n, 12, file2);              /* v12: no levels. Each sound measured: now, and a scene's when entered */
    pc_init();
    CHECK(pc_load(file2, i) == 0 && pc_plug_level_on() == 1 && fabs(pc_plug_trim(2) - t1) < 0.15,
          "a v12 project: on %d, trim %.1f, not measured as %.1f", pc_plug_level_on(), pc_plug_trim(2), t1);
    pc_scene(1);
    CHECK(fabs(pc_plug_trim(2) - t2) < 0.15, "a v12 project's scene 2: trim %.1f, not measured as %.1f", pc_plug_trim(2), t2);
    {   /* damaged levels refused */
        static const struct { int at; uint8_t v; const char *what; } BAD[] = {
            {0, 'X', "its name"}, {4, 2, "the switch 2"}, {8, 5, "five slots"}, {16, 9, "another scene count"}};
        for (i = 0; i < (int)(sizeof BAD / sizeof BAD[0]); i++) {
            memcpy(file2, file, (size_t)n);
            file2[n - oc - lvl + BAD[i].at] = BAD[i].v;
            seal(file2, 17u, n);
            CHECK(pc_load(file2, n) != 0, "levels with %s open", BAD[i].what);
        }
        memcpy(file2, file, (size_t)n);
        put_le32(file2 + n - oc - lvl + t2at, 121u);
        seal(file2, 17u, n);
        CHECK(pc_load(file2, n) != 0, "a trim of +12.1 dB opens");
        memcpy(file2, file, (size_t)n);
        put_le32(file2 + n - oc - lvl + t2at, (uint32_t)(int32_t)-241);
        seal(file2, 17u, n);
        CHECK(pc_load(file2, n) != 0, "a trim of -24.1 dB opens");
        memcpy(file2, file, (size_t)n);
        put_le32(file2 + n - oc - lvl + t2at, (uint32_t)(int32_t)-35);
        seal(file2, 17u, n);
        CHECK(pc_load(file2, n) == 0 && pc_plug_trim(2) == -3.5, "a trim of -3.5 dB opened as %.1f", pc_plug_trim(2));
    }
    pc_plug_clear(2);
    CHECK(pc_plug_trim(2) < -998.0, "a cleared slot keeps its trim");
    printf("ok: patches' levels evened: a new plugin measured, its trim the difference from the track's first patch, applied "
           "with the Gain on top, the switch; its own edits not measured again; each scene's kept; v17 and v13 keep them and "
           "the switch; a v12 project's sounds measured; damaged levels refused (trims %.1f, %.1f, %.1f dB)\n", t0, t1, t2);
}

/* ---- each track's octave (25 November 2026): its notes reach its plugin that many octaves up or down (Sequence 2 one
 * up, the others as written), a note let go in the octave it went out in, the notes held let go when it moves; -2..2;
 * kept with each scene's sound and the project (v14); a v13 project opens with the first octaves */
static void oct_note(int on, int note)            /* (Sequence 2's own note, the music stopped; one block to its plugin) */
{
    if (on)
        pt_note_on(PT_SEQ2, note, 90, 0);
    else
        pt_note_off(PT_SEQ2, note);
    pc_render_test(256);
}
static void octaves(const char *path)
{
    const int oc = 8 + 4 * (8 + 4 * EN_NPIECES), s3 = 8 + 3 * (8 + 4 * EN_NPIECES);   /* (the octaves' part, slot 3's) */
    const int des = 8 + 12 * EN_NPIECES;          /* (after it, last: the designed creatures' part, none set) */
    int n, t, i;
    pc_init();
    pc_scene(0);
    for (t = 0; t < 4; t++)
        CHECK(pc_plug_octave_get(t) == (t == 3), "a new project: track %d's octave %d", t, pc_plug_octave_get(t));
    CHECK(pc_plug_load(3, path) == 0 && pc_surge_start(path) == 0, "Sequence 2's slot");
    pc_plug_clear(0), pc_plug_clear(1), pc_plug_clear(2);   /* (only Sequence 2's, for its probes) */
    pc_play(0);
    pc_render_test(256);
    probe_set(13, 0);
    oct_note(1, 50);
    CHECK(probe(13) == 62 && probe(11) == 1, "Sequence 2's D3 reached its plugin as %ld (%ld held), not an octave up, 62",
          probe(13), probe(11));
    oct_note(0, 50);
    CHECK(probe(11) == 0, "let go: %ld still held (its note-off not in its octave)", probe(11));
    oct_note(1, 50);
    pc_plug_octave_set(3, 0);
    pc_render_test(256);
    CHECK(probe(11) == 0, "the octave moved: %ld notes still held", probe(11));
    probe_set(13, 0);
    oct_note(1, 50);
    CHECK(probe(13) == 50, "octave 0: %ld, not 50", probe(13));
    oct_note(0, 50);
    pc_plug_octave_set(3, -2);
    probe_set(13, 0);
    oct_note(1, 50);
    CHECK(probe(13) == 26, "octave -2: %ld, not 26", probe(13));
    oct_note(0, 50);
    pc_plug_octave_set(3, 9);
    CHECK(pc_plug_octave_get(3) == 2, "octave 9 taken as %d, not 2", pc_plug_octave_get(3));
    pc_plug_octave_set(3, -9);
    CHECK(pc_plug_octave_get(3) == -2, "octave -9 taken as %d, not -2", pc_plug_octave_get(3));
    pc_plug_octave_set(3, 2);
    probe_set(10, 0);
    oct_note(1, 120);                             /* (past the top: not sent, nothing worse) */
    oct_note(0, 120);
    CHECK(probe(10) == 0, "note 120 two octaves up reached the plugin");
    CHECK(pc_plug_trim(3) > -998.0, "Sequence 2's level not measured in its octave");
    pc_scene(1);                                  /* (nothing kept there: plays on, as it was) */
    CHECK(pc_plug_octave_get(3) == 2, "a new scene with nothing kept: octave %d, not 2", pc_plug_octave_get(3));
    pc_plug_octave_set(3, -1);
    pc_scene(0);
    CHECK(pc_plug_octave_get(3) == 2, "back in scene 1: octave %d, not 2", pc_plug_octave_get(3));
    pc_scene(1);
    CHECK(pc_plug_octave_get(3) == -1, "back in scene 2: octave %d, not -1", pc_plug_octave_get(3));
    n = pc_save_size();
    CHECK(pc_save(file, sizeof file) == n && file[4] == 17 && !memcmp(file + n - des - oc, "NCOC", 4), "saved: version %d", file[4]);
    pc_init();
    CHECK(pc_load(file, n) == 0 && pc_plug_octave_get(3) == -1 && pc_plug_octave_get(0) == 0, "opened: octave %d, not -1",
          pc_plug_octave_get(3));
    pc_scene(0);
    CHECK(pc_plug_octave_get(3) == 2, "opened, scene 1: octave %d, not 2", pc_plug_octave_get(3));
    i = as_old(file, n, 14, file2);               /* (v14, thirty scenes: kept as saved) */
    pc_init();
    CHECK(pc_load(file2, i) == 0 && pc_plug_octave_get(3) == -1, "a v14 project: octave %d, not -1", pc_plug_octave_get(3));
    pc_scene(0);
    CHECK(pc_plug_octave_get(3) == 2, "a v14 project's scene 1: octave %d, not 2", pc_plug_octave_get(3));
    i = as_old(file, n, 13, file2);               /* v13: no octaves, the first ones */
    pc_init();
    pc_plug_octave_set(3, -2);
    CHECK(pc_load(file2, i) == 0 && pc_plug_octave_get(3) == 1 && pc_plug_octave_get(2) == 0 && pc_plug_trim(3) > -998.0,
          "a v13 project: Sequence 2's octave %d, the Lead's %d, trim %.1f", pc_plug_octave_get(3), pc_plug_octave_get(2), pc_plug_trim(3));
    pc_scene(1);
    CHECK(pc_plug_octave_get(3) == 1, "a v13 project's scene 2: octave %d, not 1", pc_plug_octave_get(3));
    {   /* damaged octaves refused */
        static const struct { int at; uint32_t v; const char *what; } BAD[] = {
            {4, 5, "five slots"}, {s3, 3, "Sequence 2 at +3"}, {s3, (uint32_t)-3, "Sequence 2 at -3"},
            {s3 + 4, 9, "another scene count"}, {s3 + 8, 3, "a scene at +3"}};
        for (i = 0; i < (int)(sizeof BAD / sizeof BAD[0]); i++) {
            memcpy(file2, file, (size_t)n);
            put_le32(file2 + n - des - oc + BAD[i].at, BAD[i].v);
            seal(file2, 17u, n);
            CHECK(pc_load(file2, n) != 0, "octaves with %s open", BAD[i].what);
        }
        memcpy(file2, file, (size_t)n);
        file2[n - des - oc] = 'X';
        seal(file2, 17u, n);
        CHECK(pc_load(file2, n) != 0, "octaves under another name open");
        i = as_old(file, n, 14, file2);           /* (as v14, its octaves last, 4 bytes short) */
        seal(file2, 14u, i - 4);
        CHECK(pc_load(file2, i - 4) != 0, "octaves 4 bytes short open");
    }
    printf("ok: each track's octave: Sequence 2 an octave up, the others as written; notes let go in their octave, the "
           "held ones when it moves; -2..2; each scene's kept; v17 and v14 keep them; a v13 project the first ones, measured; "
           "damaged octaves refused\n");
}

/* ---- the patches' levels evened with real Surge: each track's first patch at its own level (its trim near 0), other
 * factory patches brought to it (the trim the difference, within a patch's own randomness: two measures of one
 * patch, its random phases and modulation, here up to 1.7 dB apart; at most 24 down and 12 up), the time a measure
 * takes */
static double now_s(void);
static void surge_levels(const char *path)
{
    static const char *const NM[4] = {"Drone", "Sequence", "Lead", "Sequence 2"};
    static const double TARGET[4] = {-24.2, -19.3, -16.7, -16.9};   /* (pc_plugins.c LV_T0..3) */
    static const char *const P[4][3] = {{"Pads/Bell Pad", "Pads/Choir Pad Thing", "Pads/Bright"},
                                        {"Sequences/Acid Seq 1", "Sequences/Bell Seq", "Sequences/Barrelish"},
                                        {"Leads/Acidofil", "Leads/Asymptote", "Leads/Tolk"},
                                        {"Basses/Rumble", "Basses/Bass 2", "Basses/FM Bass 5"}};
    char dir[1200], fx[1400];
    const char *slash = strrchr(path, '/');
    double worst = 0.0, slow[2] = {0.0, 0.0};
    int t, k;
    snprintf(dir, sizeof dir, "%.*s/SurgeXTData/patches_factory", slash ? (int)(slash - path) : 0, path);
    pc_init();
    pc_scene(0);
    CHECK(pc_surge_start(path) == 0, "Surge on every track");
    for (t = 0; t < 4; t++)
        CHECK(fabs(pc_plug_trim(t)) <= 1.0, "%s's first patch %s: trim %.1f dB, not within 1 of 0", NM[t], pc_plug_patch(t), pc_plug_trim(t));
    for (t = 0; t < 4; t++)
        for (k = 0; k < 3; k++) {
            double t0, lv, want, e;
            snprintf(fx, sizeof fx, "%s/%s.fxp", dir, P[t][k]);
            t0 = now_s();
            CHECK(pc_plug_preset(t, fx) == 0, "%s: %s won't load", NM[t], P[t][k]);
            t0 = now_s() - t0;
            if (t0 > slow[t != 0])
                slow[t != 0] = t0;
            lv = pc_plug_level_db(t);
            want = TARGET[t] - lv;
            want = want < -24.0 ? -24.0 : want > 12.0 ? 12.0 : want;
            e = fabs(pc_plug_trim(t) - want);
            if (e > worst)
                worst = e;
            CHECK(e < 2.0, "%s, %s: level %.1f dB, trim %.1f, not about %.1f", NM[t], P[t][k], lv, pc_plug_trim(t), want);
        }
    printf("ok: patches' levels evened with real Surge: each track's first patch near its own level, twelve others brought "
           "to it within %.2f dB of a second measure; a patch chosen in %.0f ms at most (the Drone's 4 s hold), %.0f the others\n",
           worst, slow[0] * 1000.0, slow[1] * 1000.0);
}

/* ---- another plugin (Surge XT): loads, plays in tune, its state round trip */
static void other(const char *path)
{
    char err[256];
    vh_inst *p = vh_create(path, 32, err, sizeof err);
    uint8_t *st;
    int n, i;
    double f;
    clock_t c0;
    CHECK(p != 0, "%s won't load: %s", path, err);
    if (!p)
        return;
    vh_note(p, 57, 100, 1);
    c0 = clock();
    for (i = 0; i < 2; i++)
        run(p, SR);
    f = freq(L + SR / 2, SR / 4);
    CHECK(rms(L + SR / 2, SR / 2) > 1e-3, "%s silent", vh_name(p));
    CHECK(!vh_get_state(p, &st, &n) && n > 64 && !vh_set_state(p, st, n), "%s: its state (%d bytes)", vh_name(p), n);
    printf("ok: %s (%s) plays (note 57: %.1f Hz by crossings, %.4f RMS), its state %d bytes, %.2f s CPU for 2 s, bend %d mod %d\n",
           vh_name(p), vh_vendor(p), f, rms(L + SR / 2, SR / 2), n, (double)(clock() - c0) / CLOCKS_PER_SEC, vh_has_bend(p),
           vh_has_mod(p));
    free(st);
    vh_destroy(p);
}

/* ---- Surge XT as the engine: a copy on every melodic track, each heard on its own; a scene change's time */
static double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
static void surge_engine(const char *path)
{
    static const char *const NM[4] = {"Drone", "Sequence", "Lead", "Sequence 2"};
    static const int LV[4] = {P_CHORD, P_SEQ, P_LEAD, P_SEQ2};
    double t0, start, cpu, sw = 0.0, r[4];
    clock_t c0;
    int t, k;
    pc_init();
    pc_scene(0);
    t0 = now_s();
    CHECK(pc_surge_start(path) == 0, "Surge on every track: slots left empty");
    start = now_s() - t0;
    for (t = 0; t < 4; t++) {
        static const char *const FIRST[4] = {"Pad 1", "Calm", "Classical", "Sub 1"};   /* (not Init Saw: dark ones) */
        CHECK(pc_plug_status(t) == 1 && pt_is_plug(t) == t + 1, "%s isn't on its Surge", NM[t]);
        CHECK(!strcmp(pc_plug_patch(t), FIRST[t]), "%s starts on \"%s\", not %s", NM[t], pc_plug_patch(t), FIRST[t]);
    }
    c0 = clock();
    for (t = 0; t < 4; t++) {
        r[t] = track_run(t == 2 ? 60 : 30, LV[t], 0);
        CHECK(r[t] > 1e-4, "%s's Surge silent (%g)", NM[t], r[t]);
    }
    /* (22 November 2026: the Drone's Surge was 25 dB under the Sequence, heard as silent; at the same level its Pad 1
     * a little under the Sequence's Calm, never far under, never over) */
    CHECK(db(r[0], r[1]) > -10.0 && db(r[0], r[1]) < 3.0, "the Drone's Surge %.1f dB against the Sequence's at the "
          "same level (-10 .. +3)", db(r[0], r[1]));
    printf("  Surge levels at 70: Drone %.1f, Sequence %.1f, Lead %.1f, Sequence 2 %.1f dB\n", db(r[0], 1), db(r[1], 1),
           db(r[2], 1), db(r[3], 1));
    cpu = (double)(clock() - c0) / CLOCKS_PER_SEC / (150.0 + 16.0);   /* (CPU per second of music, tails included) */
    for (k = 0; k < 6; k++) {                     /* (scene changes: every track's sound kept and the next put in) */
        t0 = now_s();
        pc_scene((k + 1) % 2);
        sw = fmax(sw, now_s() - t0);
    }
    {                                             /* a factory patch on the Lead: its name, its sound, kept in the scene */
        char fx[1200];
        const char *slash = strrchr(path, '/');
        double tr;
        char fx2[1200];
        snprintf(fx, sizeof fx, "%.*s/SurgeXTData/patches_factory/Leads/Tolk.fxp", (int)(slash - path), path);
        snprintf(fx2, sizeof fx2, "%.*s/SurgeXTData/patches_factory/Templates/Init Saw.fxp", (int)(slash - path), path);
        CHECK(pc_plug_preset(2, fx) == 0, "a Surge patch (%s) won't load", fx);
        CHECK(!strcmp(pc_plug_patch(2), "Tolk"), "the Lead's patch is \"%s\", not Tolk", pc_plug_patch(2));
        CHECK(pc_plug_preset(2, path) == -1 && pc_plug_preset(0, "/no/such.fxp") == -1, "not a patch, taken");
        {                                         /* (a key on the Lead: Tolk sounds) */
            int b2, j;
            double q = 0.0;
            pc_set(P_LEAD, 70);
            en_mute(0);
            pc_play(1);
            en_desktop_lead_note(57, 100);
            for (b2 = 0; b2 < 3 * SR / 256; b2++) {   /* (its attack, then a second and more of it held) */
                pc_render_test(256);
                for (j = 0; j < 512 && b2 >= SR / 256; j++)
                    q += (double)ob[j] / 8388608.0 * ((double)ob[j] / 8388608.0);
            }
            en_desktop_lead_note(57, 0);
            pc_play(0);
            pc_panic();
            tr = sqrt(q / (2 * SR / 256 * 512));
        }
        CHECK(tr > 1e-4, "Tolk on the Lead silent (%g)", tr);
        pc_scene(1);                              /* (a scene with no sound kept: Tolk plays on there) */
        pc_plug_preset(2, fx2);
        pc_render_test(256);                      /* (a patch while Surge plays: taken in its next block) */
        CHECK(!strcmp(pc_plug_patch(2), "Init Saw"), "scene 2's Lead is \"%s\", not Init Saw", pc_plug_patch(2));
        pc_scene(0);
        CHECK(!strcmp(pc_plug_patch(2), "Tolk"), "back in scene 1: the Lead is \"%s\", not Tolk", pc_plug_patch(2));
        /* a project saved with Surge in another folder (its path in the file changed: a folder never loaded) opens
         * with this Surge, its sounds kept */
        {
            static uint8_t moved[sizeof file];
            const char *gone = "/no/such/folder/Surge/Surge XT.vst3";
            const int pl = (int)strlen(path), gl = (int)strlen(gone);
            int n = pc_save_size(), m = 0, k, swaps = 0;
            uint32_t h = 2166136261u;
            CHECK(pc_save(file, sizeof file) == n, "saved");
            for (k = 0; k < n;) {
                if (k + 4 + pl <= n && file[k] == (uint8_t)pl && !file[k + 1] && !file[k + 2] && !file[k + 3] &&
                    !memcmp(file + k + 4, path, (size_t)pl)) {
                    moved[m] = (uint8_t)gl, moved[m + 1] = moved[m + 2] = moved[m + 3] = 0;
                    memcpy(moved + m + 4, gone, (size_t)gl);
                    m += 4 + gl, k += 4 + pl, swaps++;
                } else
                    moved[m++] = file[k++];
            }
            moved[8] = (uint8_t)m, moved[9] = (uint8_t)(m >> 8), moved[10] = (uint8_t)(m >> 16), moved[11] = (uint8_t)(m >> 24);
            for (k = 16; k < m; k++)
                h = (h ^ moved[k]) * 16777619u;
            moved[12] = (uint8_t)h, moved[13] = (uint8_t)(h >> 8), moved[14] = (uint8_t)(h >> 16), moved[15] = (uint8_t)(h >> 24);
            CHECK(swaps == 4, "the saved project's four Surge paths (%d)", swaps);
            pc_init();
            pc_surge_start(path);
            CHECK(pc_load(moved, m) == 0, "a project with Surge elsewhere won't open");
            for (t = 0; t < 4; t++)
                CHECK(pc_plug_status(t) == 1 && !strcmp(pc_plug_path(t), path), "%s: not on this Surge (%d, %s)", NM[t],
                      pc_plug_status(t), pc_plug_path(t));
            CHECK(!strcmp(pc_plug_patch(2), "Tolk"), "opened here: the Lead is \"%s\", not Tolk", pc_plug_patch(2));
        }
    }
    printf("ok: Surge XT as the engine: a copy on every track (%.2f s to start all four), each heard (RMS %.4f %.4f "
           "%.4f %.4f), %.2f s CPU a second, a scene change at most %.0f ms; a factory patch by its file, its name, kept "
           "in its scene; a project saved with Surge elsewhere opens on this one, its sounds kept\n", start, r[0], r[1],
           r[2], r[3], cpu, sw * 1000.0);
}

/* a key on the Lead (its Surge), held secs then let go: its RMS over the first 40 ms, over the held part after 0.5 s,
 * over the 0.3 s after it is let go, and its brightness (the RMS of its first difference against its RMS) */
static double spread;                             /* (lead_key's: its brightness's most over its least, 0.1 s at a time) */
static void lead_key(int note, double secs, double *atk, double *held, double *tail, double *bright)
{
    double a = 0.0, h = 0.0, t = 0.0, d = 0.0, prev = 0.0, wx = 0.0, wd = 0.0, bmax = 0.0, bmin = 1e9;
    int b, j, na = 0, nh = 0, nt = 0, wn = 0;
    const int nb = (int)(secs * SR / 256), nr = (int)(0.3 * SR / 256);
    pc_set(P_LEAD, 100), pc_set(P_CHORD, 0), pc_set(P_SEQ, 0), pc_set(P_SEQ2, 0);
    pc_set(P_CRACKLE, 0), pc_set(P_SKLEVEL, 0), pc_set(P_CLLEVEL, 0);
    en_mute(0);
    pc_play(0);                                   /* (stopped: the key alone, none of the Conductor's Lead) */
    en_desktop_lead_note(note, 100);
    for (b = 0; b < nb + nr; b++) {
        if (b == nb)
            en_desktop_lead_note(note, 0);
        pc_render_test(256);
        for (j = 0; j < 256; j++) {
            const double x = ((double)ob[2 * j] + (double)ob[2 * j + 1]) / 16777216.0;
            const int at = b * 256 + j;
            if (at < SR * 40 / 1000)
                a += x * x, na++;
            else if (b >= SR / 2 / 256 && b < nb) {
                h += x * x, d += (x - prev) * (x - prev), nh++;
                wx += x * x, wd += (x - prev) * (x - prev);
                if (++wn == SR / 10) {
                    const double br = sqrt(wd / (wx + 1e-18));
                    bmax = fmax(bmax, br), bmin = fmin(bmin, br), wx = wd = 0.0, wn = 0;
                }
            }
            else if (b >= nb)
                t += x * x, nt++;
            prev = x;
        }
    }
    pc_play(0);
    pc_panic();
    for (b = 0; b < 3 * SR / 256; b++)
        pc_render_test(256);
    *atk = sqrt(a / (na ? na : 1)), *held = sqrt(h / (nh ? nh : 1)), *tail = sqrt(t / (nt ? nt : 1));
    *bright = sqrt(d / (nh ? nh : 1)) / (*held + 1e-12);
    spread = bmin < 1e9 && bmin > 0.0 ? bmax / bmin : 1.0;
}
/* NightClaw's knobs as Surge's own controls (step 2, 21 November 2026) */
static void surge_controls(const char *path)
{
    const char *slash = strrchr(path, '/');
    char fx[1200], t[128];
    double a0, h0, t0, b0, a1, h1, t1, b1, v, w;
    int i, k;
    pc_init();
    pc_scene(0);
    CHECK(pc_surge_start(path) == 0, "Surge on every track");
    for (i = 0; i < 4; i++)
        CHECK(pc_plug_mapped(i) && pt_plug_own[i], "track %d's knobs aren't its Surge's", i);
    /* the knobs read from the patch: the Lead's Tone is Surge's cutoff, its text Surge's */
    v = pc_plug_value(2, "A Filter 1 Cutoff");
    k = (int)floor(v * 127.0 + 0.5);              /* (P_LTONE 0..127 over Surge's cutoff) */
    CHECK(abs(pc_get(P_LTONE) - (pc_min(P_LTONE) + (int)floor(v * (pc_max(P_LTONE) - pc_min(P_LTONE)) + 0.5))) <= 0, "the Lead's Tone (%d) isn't its patch's cutoff (%.4f)", pc_get(P_LTONE), v);
    (void)k;
    pc_value_text(P_LTONE, pc_get(P_LTONE), t);
    CHECK(strstr(t, "Hz") != 0, "the Lead's Tone reads \"%s\", not Surge's cutoff", t);
    printf("  Lead patch %s: Tone %d = %s", pc_plug_patch(2), pc_get(P_LTONE), t);
    printf("; filter 1 %s", pc_plug_value_text(2, "A Filter 1 Type"));
    printf("; attack %s", pc_plug_value_text(2, "A Amp EG Attack"));
    printf(", release %s\n", pc_plug_value_text(2, "A Amp EG Release"));
    /* another patch in: Tolk (its filter 1 a high-pass, 2 a low-pass: the Tone the low-pass's) */
    snprintf(fx, sizeof fx, "%.*s/SurgeXTData/patches_factory/Leads/Tolk.fxp", (int)(slash - path), path);
    CHECK(pc_plug_preset(2, fx) == 0, "Tolk won't load");
    printf("  Tolk: filter 1 %s", pc_plug_value_text(2, "A Filter 1 Type"));
    printf(" %s", pc_plug_value_text(2, "A Filter 1 Cutoff"));
    printf(", scene mode %s", pc_plug_value_text(2, "Scene Mode"));
    printf(", amp EG mode %s", pc_plug_value_text(2, "A Amp EG Envelope Mode"));
    printf(", attack %s; Tone %d\n", pc_plug_value_text(2, "A Amp EG Attack"), pc_get(P_LTONE));
    printf("  Tolk: filter 2 %s", pc_plug_value_text(2, "A Filter 2 Type"));
    printf(" %s\n", pc_plug_value_text(2, "A Filter 2 Cutoff"));
    v = pc_plug_value(2, "A Filter 2 Cutoff");
    CHECK(pc_get(P_LTONE) == pc_min(P_LTONE) + (int)floor(v * (pc_max(P_LTONE) - pc_min(P_LTONE)) + 0.5), "Tolk in: the Tone (%d) isn't its low-pass's cutoff", pc_get(P_LTONE));
    snprintf(fx, sizeof fx, "%.*s/SurgeXTData/patches_factory/Leads/Classical.fxp", (int)(slash - path), path);
    CHECK(pc_plug_preset(2, fx) == 0, "Classical won't load");   /* (a low-pass in filter 1, its sound the Amp EG's) */
    pc_set(P_MW2, 0);                             /* (no Movement: the Tone alone) */
    pc_set(P_LTONE, 110);
    lead_key(57, 1.5, &a0, &h0, &t0, &b0);
    v = pc_plug_value(2, "A Filter 1 Cutoff");
    w = (double)((pc_max(P_LTONE) < 110 ? pc_max(P_LTONE) : 110) - pc_min(P_LTONE)) / (pc_max(P_LTONE) - pc_min(P_LTONE));
    CHECK(fabs(v - w) < 0.01, "Tone 110 (its most, %d): Surge's cutoff %.4f, not %.4f", pc_max(P_LTONE), v, w);
    pc_set(P_LTONE, 50);
    lead_key(57, 1.5, &a1, &h1, &t1, &b1);
    v = pc_plug_value(2, "A Filter 1 Cutoff");
    w = (double)(50 - pc_min(P_LTONE)) / (pc_max(P_LTONE) - pc_min(P_LTONE));
    CHECK(fabs(v - w) < 0.01, "Tone 50: Surge's cutoff %.4f, not %.4f", v, w);
    printf("  Tone 110: brightness %.3f, level %.4f; Tone 50: %.3f, %.4f\n", b0, h0, b1, h1);
    CHECK(b1 < b0 * 0.85, "Tone down: no darker (%.3f against %.3f)", b1, b0);
    /* the envelope: Attack and Release are Surge's Amp EG (Init Saw: nothing in it but the Amp EG's saw) */
    snprintf(fx, sizeof fx, "%.*s/SurgeXTData/patches_factory/Templates/Init Saw.fxp", (int)(slash - path), path);
    CHECK(pc_plug_preset(2, fx) == 0, "Init Saw won't load");
    pc_envelope_set(2, 0, 0), pc_envelope_set(2, 3, 0);
    lead_key(57, 1.0, &a0, &h0, &t0, &b0);
    pc_envelope_set(2, 0, 110), pc_envelope_set(2, 3, 110);
    snprintf(t, sizeof t, "%s", pc_plug_value_text(2, "A Amp EG Attack"));
    lead_key(57, 1.0, &a1, &h1, &t1, &b1);
    printf("  Attack 0: first 40 ms %.4f, tail %.4f; Attack and Release 110 (%s, %u ms): %.4f, %.4f\n", a0, t0, t, pt_envelope_ms10(110) / 10, a1, t1);
    CHECK(a1 < a0 * 0.5, "a long Attack: no slower (%.4f against %.4f)", a1, a0);
    pc_envelope_set(2, 0, 0);                     /* (the Release alone: the note full when let go) */
    lead_key(57, 1.0, &a1, &h1, &t1, &b1);
    printf("  Release 110: tail %.4f against %.4f\n", t1, t0);
    CHECK(t1 > t0 * 1.5 + 1e-5, "a long Release: no longer tail (%.4f against %.4f)", t1, t0);
    pc_envelope_set(2, 0, 110);
    CHECK(fabs(pc_plug_value(2, "A Amp EG Attack") - (log2(pt_envelope_ms10(110) / 10000.0) + 8.0) / 13.0) < 0.01, "Attack 110 isn't Surge's %s", t);
    pc_envelope_set(2, 2, 64);
    CHECK(fabs(pc_plug_value(2, "A Amp EG Sustain") - 64.0 / 127.0) < 0.01, "Sustain 64 isn't Surge's (%.3f)", pc_plug_value(2, "A Amp EG Sustain"));
    /* the Glide, the bend range, the Drone's Colour and Reso */
    pc_set(P_GLIDE, 40);
    pc_render_test(256);
    printf("  Glide 40 (%d ms): Surge's %s\n", 1 + 60, pc_plug_value_text(2, "A Portamento"));
    CHECK(fabs(pc_plug_value(2, "A Portamento") - (log2(0.061) + 8.0) / 10.0) < 0.01, "Glide 40 isn't Surge's 61 ms (%s)", pc_plug_value_text(2, "A Portamento"));
    pc_plug_bend_set(2, 12);
    pc_render_test(256);
    CHECK(!strcmp(pc_plug_value_text(2, "A Pitch Bend Up Range"), "12 semitones") && !strcmp(pc_plug_value_text(2, "A Pitch Bend Down Range"), "12 semitones"),
          "bend range 12: Surge's %s", pc_plug_value_text(2, "A Pitch Bend Up Range"));
    pc_plug_bend_set(2, 30);
    CHECK(pc_plug_bend_get(2) == 24, "Surge's bend range past 24 (%d)", pc_plug_bend_get(2));
    pc_set(P_CCOL, pc_min(P_CCOL)), pc_set(P_CRES, pc_max(P_CRES));
    pc_render_test(256);
    CHECK(pc_plug_value(0, "A Filter 1 Cutoff") < 0.01 || pc_plug_value(0, "A Filter 2 Cutoff") < 0.01, "the Drone's Colour at its least isn't Surge's least cutoff");
    CHECK(pc_plug_value(0, "A Filter 1 Resonance") > 0.99 || pc_plug_value(0, "A Filter 2 Resonance") > 0.99, "the Drone's Reso at its most isn't Surge's most");
    /* the Tone's motion: on Surge's cutoff while it plays; kept out of what a scene keeps */
    pc_envelope_set(2, 0, 0), pc_envelope_set(2, 3, 0);
    pc_set(P_LTONE, 60);
    for (k = 0; k < 2; k++) {                     /* (the Lead's Movement, none then its most: its filter motion, sent) */
        double lo = 2.0, hi = -1.0;
        int b;
        pc_set(P_MW2, k ? pc_max(P_MW2) : 0);
        pc_set(P_LEAD, 100);
        pc_play(1);
        for (b = 0; b < 16 * SR / 256; b++) {
            pc_render_test(256);
            lo = fmin(lo, pc_plug_sent(2)), hi = fmax(hi, pc_plug_sent(2));
        }
        pc_play(0);
        pc_panic();
        printf("  Tone 60, Movement %d: Surge's cutoff sent %.4f .. %.4f\n", pc_get(P_MW2), lo, hi);
        if (k)
            CHECK(fmax(hi - 0.6, 0.6 - lo) > 0.01, "the Movement doesn't move Surge's cutoff (%.4f .. %.4f)", lo, hi);
        else
            CHECK(hi - lo < 1e-4, "no Movement, but Surge's cutoff moved (%.4f .. %.4f)", lo, hi);
    }
    w = pc_plug_value(2, "A Filter 1 Cutoff");
    CHECK(fabs(w - (60.0 - pc_min(P_LTONE)) / (pc_max(P_LTONE) - pc_min(P_LTONE))) < 0.01, "its window shows the motion (%.4f), not the knob", w);
    pc_play(1);                                   /* (moving while the scene changes) */
    en_desktop_lead_note(57, 100);
    for (k = 0; k < SR / 256; k++)
        pc_render_test(256);
    pc_scene(1);                                  /* (scene 1 keeps the Lead at Tone 60, not the octave up) */
    pc_set(P_LTONE, 90);
    pc_scene(0);
    CHECK(pc_get(P_LTONE) == 60, "back in scene 1: the Tone %d, not the 60 it was left at", pc_get(P_LTONE));
    pc_scene(1);
    CHECK(pc_get(P_LTONE) == 90, "back in scene 2: the Tone %d, not 90", pc_get(P_LTONE));
    CHECK(!strcmp(pc_plug_patch(2), "Init Saw"), "scene 2's Lead: %s, not Init Saw", pc_plug_patch(2));
    en_desktop_lead_note(57, 0);
    pc_play(0);
    pc_panic();
    pc_set(P_MW2, 0);
    /* the project keeps them: saved and opened, the knobs Surge's */
    {
        int n = pc_save_size();
        CHECK(pc_save(file, sizeof file) == n, "saved");
        pc_init();
        CHECK(pc_load(file, n) == 0, "opened");
        CHECK(pc_get(P_LTONE) == 90 && pc_plug_bend_get(2) == 24 && pc_envelope_get(2, 0) == 0, "opened: Tone %d, bend %d, Attack %d (90, 24, 0)",
              pc_get(P_LTONE), pc_plug_bend_get(2), pc_envelope_get(2, 0));
    }
}

/* ---- step 3: the shared space, Surge XT Effects' Delay, Reverb 2, Nimbus and Phaser (pc_space.c) */
static double sp_rms[EN_NSB];
static void sp_run(double secs)                   /* (the piece playing: each bus's mean level over secs) */
{
    static float f[512];
    double a[EN_NSB] = {0};
    int b, k, m = 0;
    for (b = 0; b < (int)(secs * SR / 256); b++) {
        pc_render(f, 256);
        if (b % 8 == 7) {
            for (k = 0; k < EN_NSB; k++)
                a[k] += pc_space_rms(k) * pc_space_rms(k);
            m++;
        }
    }
    for (k = 0; k < EN_NSB; k++)
        sp_rms[k] = sqrt(a[k] / (m ? m : 1));
}
static void sp_quiet(double secs) { static float f[512]; int b; for (b = 0; b < (int)(secs * SR / 256); b++) pc_render(f, 256); }
static double sp_num(int b, int k)                /* (a control as Surge writes it: seconds, Hz, %, cents) */
{
    const char *t = pc_space_text(b, k);
    double v = atof(t);
    return strstr(t, " ms") ? v / 1000.0 : strstr(t, "kHz") ? v * 1000.0 : v;
}
static void space(const char *surge, const char *fx)
{
    static const char *const BUS[EN_NSB] = {"echo", "reverb", "Cloud", "Drone phaser"};
    double on, t1, t2, a, b2;
    int k, sc;
    static uint8_t keep[1 << 21];
    int len;
    const int fails0 = fails;
    pc_init();
    pc_scene(0);
    CHECK(pc_surge_start(surge) == 0, "Surge on every track");
    CHECK(pc_space_start(fx) == 0 && pc_space_surge(), "the space isn't Surge's: %s", pc_space_error());
    CHECK(pc_space_start("/nonexistent/Surge XT Effects.vst3") != 0 && pc_space_error()[0] && pc_space_surge(),
          "a missing effects plugin isn't refused with its reason, the space kept");
    /* each bus is the effect it should be (its controls read back by their names) */
    CHECK(strstr(pc_space_text(EN_SB_ECHO, 1), "s") != 0, "the echo's time reads \"%s\"", pc_space_text(EN_SB_ECHO, 1));
    CHECK(strstr(pc_space_text(EN_SB_PHASER, 4), "6 stages") != 0, "the phaser has \"%s\", not 6 stages", pc_space_text(EN_SB_PHASER, 4));
    CHECK(strstr(pc_space_text(EN_SB_CLOUD, 0), "Granularizer") != 0, "the Cloud is \"%s\"", pc_space_text(EN_SB_CLOUD, 0));
    pc_scene(3);
    pc_set(P_CHORD, 70), pc_set(P_ECHO, 60), pc_set(P_REVERB, 60), pc_set(P_CLOUD, 40), pc_set(P_PHASER, 50);
    pc_set(P_DRECHO, 60), pc_set(P_SQECHO, 60), pc_set(P_LDECHO, 60);
    pc_play(1);
    sp_run(20.0);
    for (k = 0; k < EN_NSB; k++)
        CHECK(sp_rms[k] > 1e-5, "the %s bus is silent (%g)", BUS[k], sp_rms[k]);
    printf("  space, scene 4: echo %.1f, reverb %.1f, Cloud %.1f dB; the Drone %.1f dB\n", db(sp_rms[0], 1), db(sp_rms[1], 1), db(sp_rms[2], 1), db(sp_rms[3], 1));
    /* the sends: each bus's own knob takes it away */
    on = sp_rms[EN_SB_ECHO];
    pc_set(P_ECHO, 0), pc_set(P_DRECHO, 0), pc_set(P_SQECHO, 0), pc_set(P_S2ECHO, 0), pc_set(P_LDECHO, 0), pc_set(P_NECHO, 0);
    sp_run(10.0);                                 /* (its repeats die away, then measured) */
    sp_run(6.0);
    CHECK(db(sp_rms[EN_SB_ECHO], on) < -20.0, "Echo 0 leaves the echo bus at %.1f dB", db(sp_rms[EN_SB_ECHO], on));
    pc_set(P_ECHO, 60), pc_set(P_DRECHO, 60), pc_set(P_SQECHO, 60), pc_set(P_LDECHO, 60);
    on = sp_rms[EN_SB_CLOUD];
    sp_run(6.0);
    on = sp_rms[EN_SB_CLOUD];
    pc_set(P_CLOUD, 0);
    sp_run(8.0);
    sp_run(6.0);
    CHECK(db(sp_rms[EN_SB_CLOUD], on) < -20.0, "Cloud 0 leaves the Cloud at %.1f dB", db(sp_rms[EN_SB_CLOUD], on));
    pc_set(P_CLOUD, 40);
    on = sp_rms[EN_SB_REVERB];
    sp_run(6.0);
    on = sp_rms[EN_SB_REVERB];
    pc_set(P_REVERB, 0), pc_set(P_CLOUD, 0);
    sp_run(14.0);                                 /* (its tail, up to ~11 s, dies away) */
    sp_run(6.0);
    CHECK(db(sp_rms[EN_SB_REVERB], on) < -20.0, "Reverb 0 leaves the reverb at %.1f dB", db(sp_rms[EN_SB_REVERB], on));
    pc_set(P_REVERB, 60), pc_set(P_CLOUD, 40);
    /* the echo: its time the tempo's (Time in beats), its feedback, ping-pong, its band, its wow */
    sp_run(1.0);
    pc_set(P_TEMPO, 60);
    sp_run(4.0);
    t1 = sp_num(EN_SB_ECHO, 1);
    pc_set(P_TEMPO, 120);
    sp_run(4.0);
    t2 = sp_num(EN_SB_ECHO, 1);
    CHECK(fabs(t2 / t1 - 0.5) < 0.02, "the tempo doubled: the echo's time %.3f s from %.3f s, not half", t2, t1);
    CHECK(fabs(sp_num(EN_SB_ECHO, 2) - t2) < 1e-3, "the echo's right time %.3f s, not the left's", sp_num(EN_SB_ECHO, 2));
    pc_set(P_ETIME, 1);
    sp_run(4.0);
    t1 = sp_num(EN_SB_ECHO, 1);
    pc_set(P_ETIME, 4);
    sp_run(5.0);
    CHECK(sp_num(EN_SB_ECHO, 1) > t1 * 1.4, "Time 1 to 4: the echo %.3f s from %.3f s", sp_num(EN_SB_ECHO, 1), t1);
    en_fx(1u << EN_FX_TIME);                      /* the grid's Time: twice as long (eased, the tape's way) */
    t1 = sp_num(EN_SB_ECHO, 1);
    sp_run(12.0);
    CHECK(fabs(sp_num(EN_SB_ECHO, 1) / t1 - 2.0) < 0.1 || fabs(sp_num(EN_SB_ECHO, 1) / t1 - 0.5) < 0.05, "the grid's Time: the echo %.3f s from %.3f s", sp_num(EN_SB_ECHO, 1), t1);
    en_fx(0);
    sp_run(12.0);
    en_fx(1u << EN_FX_TAPESTOP);                  /* Tape stop: slowing, longer */
    t1 = sp_num(EN_SB_ECHO, 1);
    sp_run(1.5);
    CHECK(sp_num(EN_SB_ECHO, 1) > t1 * 1.5, "Tape stop: the echo %.3f s from %.3f s", sp_num(EN_SB_ECHO, 1), t1);
    en_fx(0);
    sp_run(10.0);
    pc_set(P_FEEDBACK, 20);
    sp_run(1.0);
    a = sp_num(EN_SB_ECHO, 4);                    /* (Width 50: it ping-pongs, the feedback all crossing over) */
    CHECK(sp_num(EN_SB_ECHO, 3) < 0.5, "Width 50: the echo's own feedback %.2f %%, not ping-pong's 0", sp_num(EN_SB_ECHO, 3));
    pc_set(P_FEEDBACK, 90);
    sp_run(1.0);
    b2 = sp_num(EN_SB_ECHO, 4);
    CHECK(b2 > a + 10.0, "Feedback 20 to 90: the echo's crossfeed %.1f %% from %.1f %%", b2, a);
    en_fx(1u << EN_FX_REPEAT);                    /* Repeat: more of it */
    sp_run(0.5);
    CHECK(sp_num(EN_SB_ECHO, 4) > b2 + 3.0, "Repeat: the echo's feedback %.1f %% from %.1f %%", sp_num(EN_SB_ECHO, 4), b2);
    en_fx(1u << EN_FX_SUPERNOVA);                 /* (Supernova: +0.35 a repeat, as the tape's) */
    sp_run(1.5);
    CHECK(sp_num(EN_SB_ECHO, 4) > b2 + 8.0, "Supernova: the echo's feedback %.1f %% from %.1f %%", sp_num(EN_SB_ECHO, 4), b2);
    en_fx(0);
    sp_run(1.0);
    pc_set(P_EWIDTH, 0);
    sp_run(0.5);
    CHECK(sp_num(EN_SB_ECHO, 4) < 0.5 && sp_num(EN_SB_ECHO, 3) > 10.0, "Width 0: the echo's crossfeed %.1f %%, its own %.1f %%", sp_num(EN_SB_ECHO, 4), sp_num(EN_SB_ECHO, 3));
    pc_set(P_EWIDTH, 50), pc_set(P_FEEDBACK, 45);
    pc_set(P_ETONE, 20);
    sp_run(0.5);
    a = sp_num(EN_SB_ECHO, 6);
    pc_set(P_ETONE, 80);
    sp_run(0.5);
    CHECK(sp_num(EN_SB_ECHO, 6) > a * 1.5, "Tone 20 to 80: the echo's top %.0f Hz from %.0f Hz", sp_num(EN_SB_ECHO, 6), a);
    pc_set(P_ETONE, 50), pc_set(P_EBLUR, 0), pc_set(P_MOTION, 0);
    sp_run(0.5);
    a = sp_num(EN_SB_ECHO, 8);
    pc_set(P_EBLUR, 100);
    sp_run(0.5);
    CHECK(sp_num(EN_SB_ECHO, 8) > a + 10.0, "Blur 0 to 100: the echo's wow %.1f cents from %.1f", sp_num(EN_SB_ECHO, 8), a);
    pc_set(P_EBLUR, 50);
    /* the reverb: Size its decay and room, Motion its modulation */
    a = sp_num(EN_SB_REVERB, 5);
    pc_set(P_MOTION, 100);
    sp_run(0.5);
    CHECK(sp_num(EN_SB_REVERB, 5) > a + 20.0, "Motion 0 to 100: the reverb's modulation %.0f %% from %.0f %%", sp_num(EN_SB_REVERB, 5), a);
    pc_set(P_SIZE, 10);
    sp_run(8.0);
    a = sp_num(EN_SB_REVERB, 2), b2 = sp_num(EN_SB_REVERB, 1);
    pc_set(P_SIZE, 90);
    sp_run(8.0);
    CHECK(sp_num(EN_SB_REVERB, 2) > 3.0 * a && sp_num(EN_SB_REVERB, 1) > b2 + 20.0, "Size 10 to 90: the reverb's decay %.2f s from %.2f s, its room %.0f %% from %.0f %%",
          sp_num(EN_SB_REVERB, 2), a, sp_num(EN_SB_REVERB, 1), b2);
    CHECK(sp_num(EN_SB_REVERB, 7) >= 50.0, "the reverb's HF damping %.0f %%: not dark", sp_num(EN_SB_REVERB, 7));
    /* Reverb throw and Wash: more into it */
    pc_set(P_SIZE, 50);
    sp_run(6.0);
    on = sp_rms[EN_SB_REVERB];
    en_fx(1u << EN_FX_REVERB);
    sp_run(3.0);
    CHECK(db(sp_rms[EN_SB_REVERB], on) > 3.0, "Reverb throw: the reverb %.1f dB up only", db(sp_rms[EN_SB_REVERB], on));
    en_fx(0);
    sp_run(6.0);
    on = sp_rms[EN_SB_REVERB];
    en_fx(1u << EN_FX_WASH);
    sp_run(3.0);
    CHECK(db(sp_rms[EN_SB_REVERB], on) > 3.0, "Wash: the reverb %.1f dB up only", db(sp_rms[EN_SB_REVERB], on));
    en_fx(0);
    /* the Cloud: Cloud its grains, Freeze its freeze; dub hold holds all three */
    pc_set(P_CLOUD, 10);
    sp_run(1.0);
    a = sp_num(EN_SB_CLOUD, 5);
    pc_set(P_CLOUD, 90);
    sp_run(1.0);
    CHECK(sp_num(EN_SB_CLOUD, 5) > a + 15.0 && sp_num(EN_SB_CLOUD, 5) > 0.0, "Cloud 10 to 90: its grains %.0f %% from %.0f %%", sp_num(EN_SB_CLOUD, 5), a);
    pc_set(P_CLOUD, 40);
    CHECK(sp_num(EN_SB_CLOUD, 8) < 0.05, "the Cloud's freeze %.2f with nothing held", sp_num(EN_SB_CLOUD, 8));
    en_fx(1u << EN_FX_FREEZE);
    sp_run(1.0);
    CHECK(sp_num(EN_SB_CLOUD, 8) > 0.95, "Freeze: the Cloud's freeze %.2f", sp_num(EN_SB_CLOUD, 8));
    en_fx(0);
    sp_run(1.0);
    en_freeze(1);                                 /* dub hold */
    sp_run(1.0);
    CHECK(sp_num(EN_SB_ECHO, 3) + sp_num(EN_SB_ECHO, 4) > 99.0 && sp_num(EN_SB_REVERB, 2) > 60.0 && sp_num(EN_SB_CLOUD, 8) > 0.99,
          "dub hold: the echo's feedback %.0f+%.0f %%, the reverb's decay %.1f s, the Cloud's freeze %.2f", sp_num(EN_SB_ECHO, 3), sp_num(EN_SB_ECHO, 4), sp_num(EN_SB_REVERB, 2), sp_num(EN_SB_CLOUD, 8));
    en_freeze(0);
    sp_run(1.0);
    /* the Drone's phaser: the knob its mix */
    pc_set(P_PHASER, 0);
    sp_run(0.5);
    CHECK(sp_num(EN_SB_PHASER, 11) < 0.5, "Phaser 0: its mix %.1f %%", sp_num(EN_SB_PHASER, 11));
    pc_set(P_PHASER, 100);
    sp_run(0.5);
    CHECK(fabs(sp_num(EN_SB_PHASER, 11) - 50.0) < 1.0 && sp_num(EN_SB_PHASER, 8) > 20.0, "Phaser 100: its mix %.1f %%, feedback %.1f %%", sp_num(EN_SB_PHASER, 11), sp_num(EN_SB_PHASER, 8));
    pc_set(P_PHASER, 50);
    /* Quiet lets the space ring out, as NightClaw's own; a new start (pc_init) has no tails; every bus still its effect */
    {
        double was[EN_NSB];
        sp_run(3.0);
        memcpy(was, sp_rms, sizeof was);
        pc_panic();
        en_mute(~0u);                             /* (nothing more into it: only what rings) */
        sp_run(0.3);
        CHECK(db(sp_rms[EN_SB_REVERB], was[EN_SB_REVERB]) > -20.0, "Quiet cuts the reverb's tail (%.1f dB)", db(sp_rms[EN_SB_REVERB], was[EN_SB_REVERB]));
        pc_init();
        en_mute(~0u);
        sp_run(0.3);
        for (k = 0; k < EN_NSB - 1; k++)
            CHECK(sp_rms[k] < 1e-6, "a new start leaves the %s at %.1f dB", BUS[k], db(sp_rms[k], 1));
        en_mute(0);
    }
    CHECK(pc_space_surge() && strstr(pc_space_text(EN_SB_REVERB, 2), "s") != 0 && strstr(pc_space_text(EN_SB_PHASER, 4), "6 stages") != 0,
          "after a new start, the reverb's decay reads \"%s\", the phaser's stages \"%s\"", pc_space_text(EN_SB_REVERB, 2), pc_space_text(EN_SB_PHASER, 4));
    /* scenes and saving: the knobs are NightClaw's, kept as they are; Surge's follow them */
    pc_set(P_SIZE, 20);
    sp_run(10.0);
    a = sp_num(EN_SB_REVERB, 2);
    len = pc_save(keep, sizeof keep);
    CHECK(len > 0, "the project didn't save");
    pc_set(P_SIZE, 95);
    sp_run(10.0);
    CHECK(sp_num(EN_SB_REVERB, 2) > 2.0 * a, "Size 95: decay %.2f s", sp_num(EN_SB_REVERB, 2));
    CHECK(pc_load(keep, len) == 0, "the project didn't load");
    sp_run(10.0);
    CHECK(fabs(sp_num(EN_SB_REVERB, 2) / a - 1.0) < 0.08, "loaded: the reverb's decay %.2f s, saved at %.2f s", sp_num(EN_SB_REVERB, 2), a);
    for (sc = 0; sc < 3; sc++) {                  /* each scene's Size its reverb's */
        pc_scene(sc);
        sp_run(10.0);
        t1 = 0.7 * pow(2.0, 8.9 * (0.45 * pc_get(P_SIZE) / 100.0));
        CHECK(fabs(sp_num(EN_SB_REVERB, 2) / t1 - 1.0) < 0.1, "scene %d, Size %d: the reverb's decay %.2f s, not %.2f s", sc + 1, pc_get(P_SIZE), sp_num(EN_SB_REVERB, 2), t1);
    }
    /* NightClaw's own space back when the effects go */
    pc_space_stop();
    CHECK(!pc_space_surge(), "the space still Surge's after it stopped");
    pc_set(P_ECHO, 60), pc_set(P_REVERB, 60);
    pc_play(1);
    sp_run(8.0);
    CHECK(sp_rms[EN_SB_REVERB] > 1e-5, "NightClaw's own reverb silent after the effects went (%g)", sp_rms[EN_SB_REVERB]);
    pc_play(0);
    pc_panic();
    if (fails == fails0)
        printf("ok: the space from Surge XT Effects: its Delay, Reverb 2, Nimbus and Phaser on the four buses, each heard and each send taking it away; every Space and Echo knob, the tempo, the grid's Time and Tape stop, Repeat, Supernova, Reverb throw, Wash, Freeze and dub hold on the controls they move; Quiet rings out, a new start doesn't; saved, loaded and in each scene; NightClaw's own space when it goes\n");
}

/* (10 December 2026) the Lead's five electric guitars gone (v17): a v10 to v16 project's scene that played one plays
 * the Lead's Surge on Lead Guitar, Dylan's preset beside Surge (here beside the test plugin, standing in for Surge as
 * the engine), measured as it is first entered; its other scenes as saved. With the patch not there, or the Lead's
 * slot another plugin's, the Nylon Gtr */
static void guitar_scenes(const char *path)
{
    static const char *const SUB[4] = {"SurgeXTUserData", "Patches", "Dylan", "Lead Guitar.fxp"};
    const int surge = EN_NBV + PT_NLEAD - 1, g_old = EN_NBV + 22 + PT_NMD_LEAD;   /* (MetalGtr's place, v10 to v16) */
    const char *slash = strrchr(path, '/');
    const int head = 16 + (int)offsetof(project_t, par) + P_LVOICE * 2,
              slot0 = 16 + (int)offsetof(project_t, slot) + (int)offsetof(slot_t, par) + P_LVOICE * 2;
    const int16_t g = (int16_t)g_old;
    char fx[2048];
    int n, n16, n10, k, i, nylon = -1, ok = 1;
    FILE *in, *out;
    for (k = 0; k < PT_NLEAD; k++)
        if (!strcmp(pt_name(PT_LEAD, k), "Nylon Gtr"))
            nylon = EN_NBV + k;
    snprintf(fx, sizeof fx, "%.*s", slash ? (int)(slash - path) : 0, path);
    for (k = 0; k < 4; k++) {                    /* (Lead Guitar.fxp beside it, as the app's Surge folder has it) */
        strcat(fx, "/"), strcat(fx, SUB[k]);
        if (k < 3)
            mkdir(fx, 0755);
    }
    in = fopen("desktop/surge/Dylan/Lead Guitar.fxp", "rb"), out = fopen(fx, "wb");
    CHECK(in && out, "Lead Guitar.fxp not copied beside the plugin (%s)", fx);
    if (in && out) {
        int c;
        while ((c = fgetc(in)) != EOF)
            fputc(c, out);
    } else
        ok = 0;
    if (in)
        fclose(in);
    if (out)
        fclose(out);
    if (!ok || nylon < 0)
        return;
    pc_init();
    CHECK(pc_surge_start(path) == 0, "the test plugin as Surge");
    pc_scene(6);
    pc_set(P_LVOICE, EN_NBV + 3);
    pc_scene(2);
    n = pc_save(file, sizeof file);
    n16 = as_old(file, n, 16, file2);           /* (v16, a guitar in the scene playing, 2, and in scene 4) */
    memcpy(file2 + head, &g, 2), memcpy(file2 + slot0 + 2 * (int)sizeof(slot_t), &g, 2);
    memcpy(file2 + slot0 + 4 * (int)sizeof(slot_t), &g, 2);
    seal(file2, 16u, n16);
    pc_init();
    CHECK(pc_load(file2, n16) == 0 && pc_get(P_LVOICE) == surge, "v16: a guitar opens as %d, not the Lead's Surge (%d)",
          pc_get(P_LVOICE), surge);
    n = pc_save(file, sizeof file);
    {   /* (scene 4's Lead sound kept as Lead Guitar: the patch's own name in it; scene 2's, the one playing, is the
         * plugin's as it is, and the test plugin takes no Surge patch) */
        const char *key = "<meta name=\"Lead Guitar\"";
        int found = 0;
        for (i = 0; i + (int)strlen(key) <= n; i++)
            found += !memcmp(file + i, key, strlen(key));
        CHECK(found == 1, "Lead Guitar kept in %d scenes' sounds, not 1 (scene 4's)", found);
    }
    pc_scene(4);
    CHECK(pc_get(P_LVOICE) == surge && strstr(pc_plug_error(2), "would not load"),
          "scene 4: %d, not the Lead's Surge on Lead Guitar (the test plugin refuses a Surge patch: %s)", pc_get(P_LVOICE),
          pc_plug_error(2));
    pc_scene(6);
    CHECK(pc_get(P_LVOICE) == EN_NBV + 3, "scene 6's Lead voice moved (%d)", pc_get(P_LVOICE));
    n10 = as_old(file, n, 10, old);              /* (v10: no plugin part; the slot filled with Surge on loading) */
    {
        const int h9 = 16 + (int)offsetof(project30_t, par) + P_LVOICE * 2;
        memcpy(old + h9, &g, 2);
        seal(old, 10u, n10);
    }
    pc_init();
    CHECK(pc_load(old, n10) == 0 && pc_get(P_LVOICE) == surge, "v10: a guitar opens as %d, not the Lead's Surge", pc_get(P_LVOICE));
    {   /* (the Lead's slot another plugin's: the third path in the plugin part, the Lead's, "Test SyntX.vst3") */
        int seen = 0;
        for (i = 16; i < n16 - 15; i++)
            if (!memcmp(file2 + i, "Test Synth.vst3", 15) && seen++ == 2)
                break;
        CHECK(seen == 3 && i < n16 - 15, "the Lead's plugin path in the file (%d paths)", seen);
        file2[i + 9] = 'X';
    }
    seal(file2, 16u, n16);
    pc_init();
    CHECK(pc_load(file2, n16) == 0 && pc_get(P_LVOICE) == nylon, "v16, the Lead's slot another plugin's: a guitar opens as %d, "
          "not the Nylon Gtr", pc_get(P_LVOICE));
    remove(fx);
    file2[i + 9] = 'h';                          /* (the path as it was) */
    seal(file2, 16u, n16);
    pc_init();
    CHECK(pc_load(file2, n16) == 0 && pc_get(P_LVOICE) == nylon, "v16, no Lead Guitar beside Surge: a guitar opens as %d, "
          "not the Nylon Gtr", pc_get(P_LVOICE));
    pc_surge_stop();
    pc_init();
    printf("ok: a v16 or v10 project's guitar opens as the Lead's Surge on Lead Guitar, in each scene that played one; "
           "the Nylon Gtr with the Lead's slot another plugin's or the patch not beside Surge\n");
}
int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "build/host/plug/NightClaw Test Synth.vst3";
    char *abs_path = realpath(path, 0);
    if (!abs_path) {
        printf("FAIL: no test plugin at %s\n", path);
        return 1;
    }
    host(abs_path);
    if (probe) {
        lead(abs_path);
        project(abs_path);
        tracks(abs_path);
        levels(abs_path);
        octaves(abs_path);
        guitar_scenes(abs_path);
    }
    if (argc > 2) {
        char *surge = realpath(argv[2], 0);
        other(argv[2]);
        if (surge)
            surge_engine(surge), surge_controls(surge), surge_levels(surge);
        if (surge && argc > 3) {
            char *fx = realpath(argv[3], 0);
            CHECK(fx != 0, "no Surge XT Effects at %s", argv[3]);
            if (fx)
                space(surge, fx);
            free(fx);
        }
        free(surge);
    }
    printf("%d checks, %s\n", checks, fails ? "FAILED" : "all passed");
    free(abs_path);
    return fails != 0;
}
