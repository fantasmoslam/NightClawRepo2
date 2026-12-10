/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC (20 November 2026): each melodic track's Surge (pt.h PT_NPL: the last of the Drone's, Sequence's, Lead's
 * and Sequence 2's lists; slot l is layer l's), a VST3 instrument (vst_host.c) with the app's own settings around it: a
 * label (its name on the track's list, 9 characters), its Gain (dB, -24..+12: a patch levelled against the others) and
 * its bend range (the plugin's own, in semitones: pitch bend reaches it as that much of the plugin's bend). Kept with
 * the project (v11), its patch and every setting as the plugin keeps them. A slot whose plugin won't load (not on this
 * PC) keeps what was saved, and saves it again as it was. Part of pc_engine.c (its lock, its project). */
#include <stdio.h>
#include <stdlib.h>
#include "vst_host.h"
#define NSLOT PT_NLAYER                           /* (slot l: layer l's, pt.h: the Drone, Sequence, Lead, Sequence 2) */
#define PLUG_BLOCK 32                             /* (pt.c's CTL) */
/* the Surge controls NightClaw's knobs move (their titles after "A " or "B "): the Tone, the Drone's Reso, the
 * envelope's four stages, the Lead's Glide, the bend range up and down */
enum { SM_CUT, SM_RES, SM_ATK, SM_DEC, SM_SUS, SM_REL, SM_GLIDE, SM_PBU, SM_PBD, NSM };
static const char *const SM_TITLE[NSM] = {"Filter 1 Cutoff", "Filter 1 Resonance", "Amp EG Attack", "Amp EG Decay",
                                          "Amp EG Sustain", "Amp EG Release", "Portamento", "Pitch Bend Up Range",
                                          "Pitch Bend Down Range"};
#define SM_CUT_SEMIS 130.0                        /* (Surge's cutoff: -60 .. 70 semitones from 440 Hz, normalised) */
typedef struct {
    vh_inst *inst;
    char path[1024];
    char label[16];                               /* (the user's; "": the plugin's own name, else "Plugin n") */
    char shown[16];                               /* (as the list shows it) */
    char err[256];
    int bend;                                     /* 1..48 */
    int gain;                                     /* dB, -24..12 */
    float g;
    uint8_t *saved;                               /* (a slot that would not load: its saved state, kept) */
    int saved_len;
    uint8_t *snap;                                /* (pc_save_size's: the state pc_save writes) */
    int snap_len;
    uint8_t *sc[NPIECES];                         /* (each scene's sound: its state when the scene was last left or saved;
                                                   * 0: none kept, the sound plays on as it was) */
    int sc_len[NPIECES];
    float trim;                                   /* (22 November 2026: its patch's level evened, dB; LV_NONE: not
                                                   * measured, 0 used) */
    float sc_trim[NPIECES];                       /* (each kept scene sound's) */
    char lv_name[96];                             /* (the patch it was measured on: Surge's window choosing another) */
    int oct;                                      /* (25 November 2026: its notes moved this many octaves, -2..2) */
    int8_t sc_oct[NPIECES];                       /* (each kept scene sound's) */
    /* (21 November 2026) NightClaw's Surge: its controls Surge's own. map 1: every parameter below found in it; each
     * control's parameter in Surge's scene A and B (cutoff and resonance: filter 1's, or 2's where 1 is off); base, its
     * value as the knobs set it (normalised); sent, what was last sent (-1: nothing yet); hold 1: nothing sent (a
     * sound on its way in) */
    int map, hold;
    int mk[NSM][2], fk[2][2][3];                  /* (fk[scene][filter]: its type, cutoff, resonance) */
    double base[NSM][2], sent[NSM][2];
} plug_slot;
static plug_slot slots[NSLOT];

static void slot_shown(int i)
{
    plug_slot *s = &slots[i];
    const char *n = s->label[0] ? s->label : s->inst ? vh_name(s->inst) : "";
    int k = 0;
    while (n[k] && k < 9)
        s->shown[k] = n[k], k++;
    while (k && s->shown[k - 1] == ' ')
        k--;
    s->shown[k] = 0;
}
/* evening out the patches' levels (Dylan, 22 November 2026: "Go", after patches on one track came out up to 20 dB
 * apart): each patch's level is measured as it comes in, a held note on a hidden copy of the plugin, and the track's
 * gain moved by the difference from its first Surge patch's (LV_TARGET), at most 24 dB down and 12 up; the slot's own
 * Gain on top. One switch, the project's (lv_on). Measured once a patch is chosen (the menu, Surge's own window, a new
 * plugin), kept with each scene's sound and the project (v13); a sound from an older project measured when it is
 * first heard. NightClaw's knobs moving it (Tone, the envelope) don't measure it again: they are the music's */
#define LV_NONE -999.0f
/* (each track's first Surge patch's level, lv_measure's, the mean of ten with Surge XT 78f07b1: Pad 1 -24.2 dB, Calm
 * -19.3, Classical -16.7, Sub 1 -15.6 (an octave up, as Sequence 2 plays it: -16.9 in its own); one measure within
 * about 0.7 dB of another) */
#define LV_T0 -24.2f
#define LV_T1 -19.3f
#define LV_T2 -16.7f
#define LV_T3 -15.6f
static int lv_on = 1;
static void lv_update(int i);
static float lv_measure(int i);
/* each track's octave (Dylan, 24 November 2026: "Good, proceed"): its notes reach its plugin this many octaves up
 * or down, -2..2. Surge's basses mostly play an octave or more under the note they are given (53 of its 59 factory
 * basses), so Sequence 2 starts an octave up: its patch sounds where its part is written (in Tar Pit C#2 to D3), not
 * under 50 Hz, where studio monitors hardly reach. Kept with each scene's sound, as its trim is, and the project (v14);
 * a project saved before it opens with these */
static const int8_t OCT_FIRST[NSLOT] = {0, 0, 0, 1};
static int8_t held_oct[NSLOT][128];               /* (the octave each held note went out in: its note-off the same) */
static void slot_gain(plug_slot *s)
{
    const float t = lv_on && s->trim > LV_NONE ? s->trim : 0.0f;
    s->g = powf(10.0f, ((float)s->gain + t) / 20.0f);
}

/* pt.c's view of them (the engine's thread, under the lock) */
static void op_note(int i, int note, int vel, int on)
{
    int n;
    if (i < 0 || i >= NSLOT || note > 127)
        return;
    if (note < 0) {                               /* (-1: every note it holds) */
        vh_note(slots[i].inst, note, vel, on);
        return;
    }
    if (on)
        held_oct[i][note] = (int8_t)slots[i].oct;
    n = note + 12 * held_oct[i][note];
    if (n >= 0 && n <= 127)
        vh_note(slots[i].inst, n, vel, on);
}
static void op_bend(int i, float semis) { if (i >= 0 && i < NSLOT && slots[i].inst) vh_bend(slots[i].inst, semis / (float)slots[i].bend); }
static void op_tempo(int i, int bpm) { if (i >= 0 && i < NSLOT) vh_tempo(slots[i].inst, (double)bpm); }
static void op_reset(int i) { if (i >= 0 && i < NSLOT) vh_reset(slots[i].inst); }
/* the knobs' values to Surge, and the Tone's live motion on its cutoff (not while its window is open: what is set
 * there, or a patch chosen there, is then Surge's alone and the knobs follow it, pc_plug_pull) */
static void map_send(plug_slot *s, int moving, float mul)
{
    const double off = moving && mul > 0.0f && mul != 1.0f ? 12.0 * log2((double)mul) / SM_CUT_SEMIS : 0.0;
    int m, sc;
    if (!s->map || s->hold)
        return;
    for (m = 0; m < NSM; m++)
        for (sc = 0; sc < 2; sc++) {
            double v = s->base[m][sc] + (m == SM_CUT ? off : 0.0);
            v = v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
            if (s->mk[m][sc] >= 0 && fabs(v - s->sent[m][sc]) > 1e-5) {
                vh_param_live(s->inst, s->mk[m][sc], v, m != SM_CUT && m != SM_RES);   /* (a note starting now with its envelope) */
                s->sent[m][sc] = v;
            }
        }
}
static int op_render(int i, float *l, float *r, int n)
{
    int k, on;
    if (i < 0 || i >= NSLOT || !slots[i].inst)
        return 0;
    map_send(&slots[i], !vh_editor_is_open(slots[i].inst), pt_plug_cut_mul[i]);
    on = vh_process(slots[i].inst, l, r, n);
    for (k = 0; k < n; k++)
        l[k] *= slots[i].g, r[k] *= slots[i].g;
    return on;
}
static const char *op_name(int i) { return i >= 0 && i < NSLOT ? slots[i].shown : ""; }
static const pt_plug_ops_t PLUG_OPS = {op_note, op_bend, op_tempo, op_reset, op_render, op_name};

static void scenes_free(plug_slot *s)
{
    int k;
    for (k = 0; k < NPIECES; k++)
        free(s->sc[k]), s->sc[k] = 0, s->sc_len[k] = 0;
}
static void oct_first(int i)                      /* (a new project's) */
{
    int k;
    slots[i].oct = OCT_FIRST[i];
    for (k = 0; k < NPIECES; k++)
        slots[i].sc_oct[k] = OCT_FIRST[i];
}
static void oct_set(int i, int v)                 /* (its held notes let go: their note-offs went out in the old one) */
{
    pc_lock();
    if (slots[i].oct != v) {
        slots[i].oct = v;
        vh_note(slots[i].inst, -1, 0, 0);
    }
    pc_unlock();
}
static void lv_clear(plug_slot *s)
{
    int k;
    s->trim = LV_NONE, s->lv_name[0] = 0;
    for (k = 0; k < NPIECES; k++)
        s->sc_trim[k] = LV_NONE;
}
static void slot_free(int i)                      /* (the app's thread; the lock taken around the swap) */
{
    plug_slot *s = &slots[i];
    vh_inst *old;
    pc_lock();
    old = s->inst;
    s->inst = 0;
    s->map = 0, pt_plug_own[i] = 0;
    pc_unlock();
    vh_destroy(old);
    free(s->saved), s->saved = 0, s->saved_len = 0;
    free(s->snap), s->snap = 0, s->snap_len = 0;
    scenes_free(s);
    lv_clear(s);
}
static void plugins_init(void)                    /* (a new project: every slot empty) */
{
    int i;
    pt_plug_ops(&PLUG_OPS);
    lv_on = 1;
    for (i = 0; i < NSLOT; i++) {
        slot_free(i);
        memset(&slots[i], 0, sizeof slots[i]);
        slots[i].bend = 2, slots[i].gain = 0;
        oct_first(i);
        lv_clear(&slots[i]);
        slot_gain(&slots[i]);
        slot_shown(i);
    }
}
/* the slot's plugin: path's (0: none); state its saved patch (0: the plugin's own first sound). 0, or -1 and its error */
/* ---- the controls (the app's thread, the lock not held) */
static int surge_mirror(int i);                   /* (pc_engine.c's: the knobs set to what Surge has, 1 if any moved) */
static void slot_settle(int i);
static void map_find(int i)                       /* (a slot's new plugin: NightClaw's Surge, its controls found?) */
{
    plug_slot *s = &slots[i];
    char t[64];
    int m, sc, f, ok = s->inst && !strcmp(vh_name(s->inst), "Surge XT");
    pc_lock();
    s->map = 0, pt_plug_own[i] = 0;
    pc_unlock();
    for (sc = 0; sc < 2 && ok; sc++) {
        for (m = 0; m < NSM; m++) {
            snprintf(t, sizeof t, "%c %s", 'A' + sc, SM_TITLE[m]);
            ok &= (s->mk[m][sc] = vh_param_find(s->inst, t)) >= 0;
        }
        for (f = 0; f < 2; f++) {
            static const char *const W[3] = {"Type", "Cutoff", "Resonance"};
            int w;
            for (w = 0; w < 3; w++) {
                snprintf(t, sizeof t, "%c Filter %d %s", 'A' + sc, f + 1, W[w]);
                ok &= (s->fk[sc][f][w] = vh_param_find(s->inst, t)) >= 0;
            }
        }
    }
    pc_lock();
    s->map = ok, s->hold = 1;                     /* (nothing sent until map_pull has read it) */
    pc_unlock();
}
static void map_hold(int i)                       /* (a sound on its way in: nothing sent to it until map_pull) */
{
    pc_lock();
    slots[i].hold = 1;
    pc_unlock();
}
/* the slot's controls read from Surge as it is now (its patch just in, a scene's, the project's, or its window's), and
 * the knobs set to them; 1 if a knob moved */
static int map_pull(int i)
{
    plug_slot *s = &slots[i];
    double v[NSM][2];
    int m, sc, k[2][2];
    char t[32];
    if (!s->map) {
        pc_lock();
        s->hold = 0;
        pc_unlock();
        return 0;
    }
    for (sc = 0; sc < 2; sc++) {                  /* (its first low-pass filter, else its first filter that is on, else 1) */
        int f, lp = -1, on = -1;
        for (f = 0; f < 2; f++) {
            vh_param_text(s->inst, s->fk[sc][f][0], vh_param_get(s->inst, s->fk[sc][f][0]), t, sizeof t);
            if (lp < 0 && !strncmp(t, "LP", 2))
                lp = f;
            if (on < 0 && strcmp(t, "Off"))
                on = f;
        }
        f = lp >= 0 ? lp : on >= 0 ? on : 0;
        k[sc][0] = s->fk[sc][f][1], k[sc][1] = s->fk[sc][f][2];
    }
    for (m = 0; m < NSM; m++)
        for (sc = 0; sc < 2; sc++)
            v[m][sc] = vh_param_get(s->inst, m == SM_CUT ? k[sc][0] : m == SM_RES ? k[sc][1] : s->mk[m][sc]);
    pc_lock();
    for (sc = 0; sc < 2; sc++)
        s->mk[SM_CUT][sc] = k[sc][0], s->mk[SM_RES][sc] = k[sc][1];
    for (m = 0; m < NSM; m++)
        for (sc = 0; sc < 2; sc++)
            s->base[m][sc] = v[m][sc], s->sent[m][sc] = v[m][sc];   /* (as it is: nothing to send until a knob moves) */
    s->hold = 0;
    pt_plug_own[i] = 1;
    pc_unlock();
    return surge_mirror(i);
}
/* a knob: control m's value in scene A (normalised); scene B's moves as far (the bend range: the same in both) */
static void map_set(int i, int m, double v)
{
    plug_slot *s = &slots[i];
    if (i < 0 || i >= NSLOT || !s->map)
        return;
    v = v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
    pc_lock();
    if (m == SM_PBU || m == SM_PBD)
        s->base[m][1] = v;
    else {
        const double b = s->base[m][1] + v - s->base[m][0];
        s->base[m][1] = b < 0.0 ? 0.0 : b > 1.0 ? 1.0 : b;
    }
    s->base[m][0] = v;
    pc_unlock();
    vh_param_show(s->inst, s->mk[m][0], s->base[m][0]);   /* (its controller: the knob's value, its window shows it) */
    vh_param_show(s->inst, s->mk[m][1], s->base[m][1]);
}
/* the knobs as Surge's controls: each track's Tone (the Drone's Colour), the Drone's Reso, the envelope's stages (the
 * track's own envelope, its times in Surge's: 2^x seconds, x -8 .. 5), the Lead's Glide (1 + 1.5 a step ms; 0: none),
 * the slot's bend range */
static const int SM_TONE[NSLOT] = {P_CCOL, P_CUTOFF, P_LTONE, P_S2CUT};
static double lin_norm(int p, int v)
{
    const en_param_t *q = en_param_info(p);
    return q->hi > q->lo ? (double)(v - q->lo) / (double)(q->hi - q->lo) : 0.0;
}
static int lin_from(int p, double n)
{
    const en_param_t *q = en_param_info(p);
    return q->lo + (int)floor(n * (double)(q->hi - q->lo) + 0.5);
}
static double time_norm(double ms, double span)   /* (Surge's times: 2^x seconds, from x -8; span 13, or 10 its glide's) */
{
    const double x = (log2((ms < 3.9 ? 3.9 : ms) / 1000.0) + 8.0) / span;
    return x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x;
}
static double time_ms(double n, double span) { return 1000.0 * pow(2.0, n * span - 8.0); }
static double env_norm(int v) { return time_norm((double)pt_envelope_ms10(v < 0 ? 0 : v) / 10.0, 13.0); }
static int env_from(double n)                     /* (the step nearest Surge's time; Surge's shortest, 0) */
{
    const double want = log(time_ms(n, 13.0));
    int v, best = 0;
    double d = 1e9;
    if (n < 1e-4)
        return 0;
    for (v = 0; v < 128; v++) {
        const double ms = (double)pt_envelope_ms10(v) / 10.0, e = fabs(log(ms < 0.1 ? 0.1 : ms) - want);
        if (e < d)
            d = e, best = v;
    }
    return best;
}
static double glide_norm(int v) { return v <= 0 ? 0.0 : time_norm(1.0 + 1.5 * (double)v, 10.0); }
static int glide_from(double n)
{
    const en_param_t *q = en_param_info(P_GLIDE);
    int v = n < 0.01 ? 0 : (int)floor((time_ms(n, 10.0) - 1.0) / 1.5 + 0.5);
    return v < q->lo ? q->lo : v > q->hi ? q->hi : v;
}
static int bend_from(double n)
{
    const int b = (int)floor((n - 0.005) / 0.99 * 24.0 + 0.5);
    return b < 1 ? 1 : b > 24 ? 24 : b;
}
static int surge_mirror(int i)                    /* (the lock not held) */
{
    plug_slot *s = &slots[i];
    int moved = 0, st, v;
    if (!s->map)
        return 0;
    pc_lock();
#define MIRROR(p, val) do { v = (val); if (proj.par[p] != v) { proj.par[p] = (int16_t)v; en_set(p, v); moved = 1; } } while (0)
    MIRROR(SM_TONE[i], lin_from(SM_TONE[i], s->base[SM_CUT][0]));
    if (i == PT_DRONE)
        MIRROR(P_CRES, lin_from(P_CRES, s->base[SM_RES][0]));
    if (i == PT_LEAD)
        MIRROR(P_GLIDE, glide_from(s->base[SM_GLIDE][0]));
#undef MIRROR
    for (st = 0; st < 4; st++) {
        v = st == 2 ? (int)floor(s->base[SM_SUS][0] * 127.0 + 0.5) : env_from(s->base[SM_ATK + st][0]);
        if (project_envelope(i, st) != v)
            project_envelope_set(i, st, v), moved = 1;
    }
    v = bend_from(s->base[SM_PBU][0]);
    if (s->bend != v)
        s->bend = v, moved = 1;
    pc_unlock();
    return moved;
}
/* a knob moved (pc_set, pc_envelope_set: the lock not held): Surge's control with it */
static void surge_param_set(int p, int v)
{
    int i;
    for (i = 0; i < NSLOT; i++)
        if (slots[i].map) {
            if (p == SM_TONE[i])
                map_set(i, SM_CUT, lin_norm(p, v));
            else if (p == P_CRES && i == PT_DRONE)
                map_set(i, SM_RES, lin_norm(p, v));
            else if (p == P_GLIDE && i == PT_LEAD)
                map_set(i, SM_GLIDE, glide_norm(v));
        }
}
static void surge_env_set(int tr, int st, int v)
{
    if (tr >= 0 && tr < NSLOT && st >= 0 && st < 4 && v >= 0 && slots[tr].map)
        map_set(tr, SM_ATK + st, st == 2 ? (double)v / 127.0 : env_norm(v));
}
/* a knob's value as Surge writes its control ("1.20 kHz"); 0 if the knob isn't one of Surge's */
static int surge_param_text(int p, int v, char *out)
{
    int i, m = -1;
    double n = 0.0;
    for (i = 0; i < NSLOT && m < 0; i++)
        if (slots[i].map) {
            if (p == SM_TONE[i])
                m = SM_CUT, n = lin_norm(p, v);
            else if (p == P_CRES && i == PT_DRONE)
                m = SM_RES, n = lin_norm(p, v);
            else if (p == P_GLIDE && i == PT_LEAD)
                m = SM_GLIDE, n = glide_norm(v);
            if (m >= 0) {
                char t[64], u[16];
                double x;
                if (vh_param_text(slots[i].inst, slots[i].mk[m][0], n, t, sizeof t))
                    return 0;
                /* (short, for the slider's value: "2462.21 Hz" 2.5 kHz, "61.0 ms" as it is, "35.00 %" 35%) */
                if (sscanf(t, "%lf %15s", &x, u) == 2 && !strcmp(u, "Hz"))
                    snprintf(out, 32, x >= 10000.0 ? "%.0f kHz" : x >= 1000.0 ? "%.1f kHz" : "%.0f Hz", x >= 1000.0 ? x / 1000.0 : x);
                else if (sscanf(t, "%lf %15s", &x, u) == 2 && !strcmp(u, "%"))
                    snprintf(out, 32, "%.0f%%", x);
                else
                    snprintf(out, 32, "%s", t);
                return 1;
            }
        }
    return 0;
}
/* (a state to be read out, a scene's or the project's: the knobs' values in it, not the Tone's motion of the moment) */
static int map_resting;
static void map_rest(int on)
{
    float l[PLUG_BLOCK], r[PLUG_BLOCK];
    int i;
    if (on && map_resting++)
        return;
    if (!on && --map_resting)
        return;
    pc_lock();
    for (i = 0; i < NSLOT; i++)
        if (slots[i].map && slots[i].inst) {
            if (on) {
                map_send(&slots[i], 0, 1.0f);
                vh_process(slots[i].inst, l, r, PLUG_BLOCK);   /* (unheard: taken now) */
            }
            slots[i].hold = on;
        }
    pc_unlock();
}
static int slot_load(int i, const char *path, const uint8_t *state, int len)
{
    plug_slot *s = &slots[i];
    vh_inst *p, *old;
    char err[256];
    if (!path || !*path) {
        slot_free(i);
        s->path[0] = s->err[0] = 0;
        slot_shown(i);
        return 0;
    }
    vh_editor_close(s->inst);
    if (strcmp(path, s->path))
        scenes_free(s), lv_clear(s);              /* (another plugin: the scenes' sounds were the old one's) */
    p = vh_create(path, PLUG_BLOCK, err, sizeof err);
    if (p && state && len > 0 && vh_set_state(p, state, len)) {
        snprintf(err, sizeof err, "%s", "its saved sound would not load into it");
        vh_destroy(p);
        p = 0;
    }
    pc_lock();
    old = s->inst;
    s->inst = p;
    s->map = 0, pt_plug_own[i] = 0;
    if (p)
        vh_tempo(p, (double)proj.par[P_TEMPO]);
    slot_shown(i);
    pc_unlock();
    vh_destroy(old);
    free(s->snap), s->snap = 0, s->snap_len = 0;
    free(s->saved), s->saved = 0, s->saved_len = 0;
    snprintf(s->path, sizeof s->path, "%s", path);
    if (!p) {
        snprintf(s->err, sizeof s->err, "%s", err);
        if (state && len > 0 && (s->saved = malloc((size_t)len)))   /* (kept as it was, to be saved again) */
            memcpy(s->saved, state, (size_t)len), s->saved_len = len;
        return -1;
    }
    s->err[0] = 0;
    map_find(i);
    slot_settle(i);                               /* (its saved sound in: its controls read from it) */
    map_pull(i);
    return 0;
}

API int pc_plug_slots(void) { return NSLOT; }
/* Surge as the engine (20 November 2026): path, the Surge XT bundle beside NightClaw (its SurgeXTData folder beside it,
 * Surge's portable layout), loaded into every slot that has nothing yet, then every melodic track plays its slot
 * (amb.c en_desktop_surge). Returns how many slots have no plugin after it (0: all four play Surge) */
static int surge_engine;
static char surge_path[1024];
static void slot_settle(int i);
static const char *base_name(const char *p)
{
    const char *b = p;
    for (; *p; p++)
        if ((*p == '/' || *p == '\\') && p[1])
            b = p + 1;
    return b;
}
/* each track's first Surge patch, from Surge's factory set (Dylan, 21 November 2026: Surge's own first sound, Init Saw,
 * a bare saw, buzzed): dark ones, chosen by measuring a held note (above 2 kHz against below, against Init Saw's -27 dB:
 * Pad 1 -35, Calm -32, Classical -46, Sub 1 -44); nobody has heard them in the music yet */
static const char *const SURGE_FIRST[NSLOT] = {"Pads/Pad 1", "Sequences/Calm", "Leads/Classical", "Basses/Sub 1"};
API int pc_plug_preset(int i, const char *path);
static void surge_first(int i)                    /* (no file there: Surge's own first sound stays) */
{
    char fx[1200];
    const char *a = strrchr(surge_path, '/'), *b = strrchr(surge_path, '\\');
    const char *slash = !a ? b : !b ? a : a > b ? a : b;
    if (!slash)
        return;
    snprintf(fx, sizeof fx, "%.*s/SurgeXTData/patches_factory/%s.fxp", (int)(slash - surge_path), surge_path, SURGE_FIRST[i]);
    pc_plug_preset(i, fx);
}
static int surge_fill(void)                       /* (every empty slot Surge, on its first patch; a Surge saved
                                                   * elsewhere, this one) */
{
    int i, missing = 0;
    for (i = 0; i < NSLOT; i++) {
        plug_slot *s = &slots[i];
        if (!s->inst && !s->path[0]) {
            if (!slot_load(i, surge_path, 0, 0)) {
                surge_first(i);
                if (s->inst && s->trim <= LV_NONE)
                    lv_update(i);                 /* (no first patch there: Surge's own first sound, measured) */
            }
        }
        else if (!s->inst && !strcmp(base_name(s->path), base_name(surge_path)) && strcmp(s->path, surge_path)) {
            uint8_t *keep = s->saved;              /* (a project from another folder: its Surge, its sound, here) */
            const int n = s->saved_len;
            s->saved = 0, s->saved_len = 0;
            if (slot_load(i, surge_path, keep, n) && !s->saved)
                s->saved = keep, s->saved_len = n;
            else
                free(keep);
            if (s->inst)
                lv_update(i);                     /* (a sound from another folder's project: measured here) */
        }
        missing += !s->inst;
    }
    return missing;
}
API int pc_surge_start(const char *path)
{
    snprintf(surge_path, sizeof surge_path, "%s", path ? path : "");
    surge_engine = 1;
    en_desktop_surge(1);
    return surge_fill();
}
/* a Surge patch file (.fxp: "CcnK", "FPCh", "cjs3", 60 bytes, then the patch as Surge keeps it) as a slot's state, as
 * vh_set_state takes it ("NCV3", version 1, the patch, no controller): 0 and *out (malloc'd, *len bytes), or -1 (no
 * file, or not a Surge patch) */
static int fxp_state(const char *path, uint8_t **out, int *len)
{
    FILE *f;
    long n;
    uint8_t *h = 0, *o = 0;
    int r = -1;
    if (!path || !(f = fopen(path, "rb")))
        return -1;
    if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 60 && n < (64L << 20) && !fseek(f, 0, SEEK_SET) &&
        (h = malloc((size_t)n)) && fread(h, 1, (size_t)n, f) == (size_t)n) {
        const uint32_t cs = (uint32_t)h[56] << 24 | (uint32_t)h[57] << 16 | (uint32_t)h[58] << 8 | h[59];
        if (!memcmp(h, "CcnK", 4) && !memcmp(h + 8, "FPCh", 4) && !memcmp(h + 16, "cjs3", 4) && cs > 0 &&
            cs <= (uint32_t)n - 60 && (o = malloc((size_t)cs + 16))) {
            memcpy(o, "NCV3", 4);
            o[4] = 1, o[5] = o[6] = o[7] = 0;
            o[8] = (uint8_t)cs, o[9] = (uint8_t)(cs >> 8), o[10] = (uint8_t)(cs >> 16), o[11] = (uint8_t)(cs >> 24);
            memcpy(o + 12, h + 60, cs);
            memset(o + 12 + cs, 0, 4);
            *out = o, *len = (int)cs + 16, r = 0;
        }
    }
    free(h);
    fclose(f);
    return r;
}
/* a Surge patch file as the slot's sound: the app's thread, the lock not held. 0, or -1 (no plugin, not a Surge patch,
 * or it refused it) */
API int pc_plug_preset(int i, const char *path)
{
    uint8_t *o;
    int n, r;
    if (i < 0 || i >= NSLOT || !slots[i].inst || fxp_state(path, &o, &n))
        return -1;
    vh_note(slots[i].inst, -1, 0, 0);
    map_hold(i);
    r = vh_set_state(slots[i].inst, o, n);
    slot_settle(i);
    map_pull(i);                                  /* (the knobs: the patch's) */
    if (!r)
        lv_update(i);                             /* (its level evened) */
    free(o);
    return r;
}
/* (10 December 2026) the Lead's electric guitars are gone (their cabinets and recordings may not be shared): a project
 * scene that played one plays the Lead's Surge on Lead Guitar, one of Dylan's presets beside Surge, instead. Its file:
 * 0 and its path, or -1 (Surge not the engine, or the patch not there) */
static int lead_guitar_path(char *out, size_t cap)
{
    const char *a = strrchr(surge_path, '/'), *b = strrchr(surge_path, '\\');
    const char *slash = !a ? b : !b ? a : a > b ? a : b;
    FILE *f;
    if (!surge_engine || !slash)
        return -1;
    snprintf(out, cap, "%.*s/SurgeXTUserData/Patches/Dylan/Lead Guitar.fxp", (int)(slash - surge_path), surge_path);
    if (!(f = fopen(out, "rb")))
        return -1;
    fclose(f);
    return 0;
}
/* the Lead's slot as a project saved it (path: its plugin's, "" none) is Surge's: empty (surge_fill fills it with Surge)
 * or Surge from any folder (surge_fill moves it here) */
static int lead_slot_surge(const char *path)
{
    return !path[0] || !strcmp(base_name(path), base_name(surge_path));
}
/* the scenes marked (gtr[k]) keep Lead Guitar as the Lead's Surge sound, measured as each is first entered; now: the
 * scene playing is one of them, so the slot takes it at once (the app's thread, the lock not held) */
static void lead_guitar_scenes(const uint8_t *gtr, int now)
{
    plug_slot *s = &slots[PT_LEAD];
    char fx[1200];
    uint8_t *st;
    int n, k;
    if (lead_guitar_path(fx, sizeof fx) || fxp_state(fx, &st, &n))
        return;
    for (k = 0; k < NPIECES; k++)
        if (gtr[k]) {
            uint8_t *c = malloc((size_t)n);
            if (!c)
                continue;
            memcpy(c, st, (size_t)n);
            free(s->sc[k]);
            s->sc[k] = c, s->sc_len[k] = n, s->sc_trim[k] = LV_NONE;
        }
    free(st);
    if (now)
        pc_plug_preset(PT_LEAD, fx);
}
/* the slot's patch's name, as Surge keeps it in its patch (<meta name="...">); "" for another plugin or none */
API const char *pc_plug_patch(int i)
{
    static char name[NSLOT][96];
    uint8_t *d;
    int n, k;
    if (i < 0 || i >= NSLOT)
        return "";
    name[i][0] = 0;
    if (slots[i].inst && !vh_get_state(slots[i].inst, &d, &n)) {
        const char *key = "<meta name=\"";
        const int kl = (int)strlen(key);
        for (k = 0; k + kl < n && k < 4096; k++)
            if (!memcmp(d + k, key, (size_t)kl)) {
                int j = 0;
                for (k += kl; k < n && d[k] != '"' && j < (int)sizeof name[i] - 1; k++)
                    name[i][j++] = (char)d[k];
                name[i][j] = 0;
                break;
            }
        free(d);
    }
    return name[i];
}
API int pc_surge_engine(void) { return surge_engine; }
API void pc_surge_stop(void)                      /* (the tracks back on their own voices; the slots keep their plugins) */
{
    surge_engine = 0;
    en_desktop_surge(0);
}
static const int SLOT_OWN[NSLOT] = {EN_NCV, EN_NSV, EN_NBV, EN_NS2V};   /* (each layer's own voices, before its pt.c list) */
static const int SLOT_PARAM[NSLOT] = {P_CVOICE, P_SVOICE, P_LVOICE, P_S2VOICE};
API int pc_plug_voice(int i) { return i >= 0 && i < NSLOT ? SLOT_OWN[i] + PT_N[i] - 1 : -1; }   /* (its track's voice value) */
API int pc_plug_param(int i) { return i >= 0 && i < NSLOT ? SLOT_PARAM[i] : -1; }   /* (its track's voice parameter) */
API int pc_plug_load(int i, const char *path)
{
    const int r = i >= 0 && i < NSLOT ? slot_load(i, path, 0, 0) : -1;
    if (!r && slots[i].inst)
        lv_update(i);                             /* (a new plugin on its own first sound: its level evened) */
    return r;
}
API void pc_plug_clear(int i) { if (i >= 0 && i < NSLOT) slot_load(i, 0, 0, 0); }
/* 0 empty, 1 playing a plugin, 2 a plugin that would not load (pc_plug_error says why; its saved sound kept) */
API int pc_plug_status(int i) { return i < 0 || i >= NSLOT || !slots[i].path[0] ? 0 : slots[i].inst ? 1 : 2; }
API const char *pc_plug_path(int i) { return i >= 0 && i < NSLOT ? slots[i].path : ""; }
API const char *pc_plug_name(int i) { return i >= 0 && i < NSLOT && slots[i].inst ? vh_name(slots[i].inst) : ""; }
API const char *pc_plug_vendor(int i) { return i >= 0 && i < NSLOT && slots[i].inst ? vh_vendor(slots[i].inst) : ""; }
API const char *pc_plug_error(int i) { return i >= 0 && i < NSLOT ? slots[i].err : ""; }
API const char *pc_plug_label(int i) { return i >= 0 && i < NSLOT ? slots[i].label : ""; }
API const char *pc_plug_shown(int i) { return i >= 0 && i < NSLOT ? pt_name(i, PT_N[i] - 1) : ""; }
API void pc_plug_label_set(int i, const char *t)
{
    int k = 0;
    if (i < 0 || i >= NSLOT)
        return;
    pc_lock();
    while (t && t[k] && k < 9 && (unsigned char)t[k] >= 32 && (unsigned char)t[k] < 127)   /* (the screen's characters) */
        slots[i].label[k] = t[k], k++;
    slots[i].label[k] = 0;
    slot_shown(i);
    pc_unlock();
}
API int pc_plug_bend_get(int i) { return i >= 0 && i < NSLOT ? slots[i].bend : 0; }
API void pc_plug_bend_set(int i, int v)          /* (Surge's: its own bend range up and down, at most 24) */
{
    if (i < 0 || i >= NSLOT)
        return;
    if (slots[i].map && v > 24)
        v = 24;
    pc_lock();
    slots[i].bend = v < 1 ? 1 : v > 48 ? 48 : v;
    pc_unlock();
    map_set(i, SM_PBU, 0.005 + 0.99 * (double)slots[i].bend / 24.0);   /* (Surge's whole semitones, as it stores them) */
    map_set(i, SM_PBD, 0.005 + 0.99 * (double)slots[i].bend / 24.0);
}
/* the track's octave, -2..2 (its notes held let go; its patch's level measured again in it) */
API int pc_plug_octave_get(int i) { return i >= 0 && i < NSLOT ? slots[i].oct : 0; }
API void pc_plug_octave_set(int i, int v)
{
    if (i < 0 || i >= NSLOT)
        return;
    v = v < -2 ? -2 : v > 2 ? 2 : v;
    if (v == slots[i].oct)
        return;
    oct_set(i, v);
    if (slots[i].inst)
        lv_update(i);
}
/* Surge's own window open or just closed, or its patch chosen there: the knobs set to Surge's controls; 1 if any moved */
API int pc_plug_pull(int i)
{
    int moved;
    if (i < 0 || i >= NSLOT || !slots[i].inst)
        return 0;
    moved = map_pull(i);
    if (slots[i].map && strcmp(pc_plug_patch(i), slots[i].lv_name))
        lv_update(i);                             /* (another patch chosen in Surge's window: its level evened) */
    return moved;
}
/* the patches' levels evened (the project's switch); a slot's trim in dB (-999: not measured) */
API int pc_plug_level_on(void) { return lv_on; }
API void pc_plug_level_on_set(int on)
{
    int i;
    pc_lock();
    lv_on = on != 0;
    for (i = 0; i < NSLOT; i++)
        slot_gain(&slots[i]);
    pc_unlock();
}
API double pc_plug_trim(int i) { return i >= 0 && i < NSLOT ? (double)slots[i].trim : LV_NONE; }
/* (the tests': its sound's level now, in dB; and measured again, its trim set, as a new patch's) */
API double pc_plug_level_db(int i) { return i >= 0 && i < NSLOT ? (double)lv_measure(i) : LV_NONE; }
API void pc_plug_level_measure(int i) { if (i >= 0 && i < NSLOT && slots[i].inst) lv_update(i); }
API double pc_plug_gain_now(int i) { return i >= 0 && i < NSLOT ? (double)slots[i].g : 0.0; }   /* (the tests': the gain on its output now) */
API int pc_plug_mapped(int i) { return i >= 0 && i < NSLOT && slots[i].map; }
/* (the tests': a control of the slot's plugin by its title, normalised, as its controller has it now, and as it writes
 * it; -1 and "" if none) */
API double pc_plug_value(int i, const char *title)
{
    const int k = i >= 0 && i < NSLOT ? vh_param_find(slots[i].inst, title) : -1;
    return k < 0 ? -1.0 : vh_param_get(slots[i].inst, k);
}
API double pc_plug_sent(int i) { return i >= 0 && i < NSLOT ? slots[i].sent[SM_CUT][0] : -1.0; }   /* (the cutoff last sent) */
API const char *pc_plug_value_text(int i, const char *title)
{
    static char t[64];
    const int k = i >= 0 && i < NSLOT ? vh_param_find(slots[i].inst, title) : -1;
    t[0] = 0;
    if (k >= 0)
        vh_param_text(slots[i].inst, k, vh_param_get(slots[i].inst, k), t, sizeof t);
    return t;
}
API int pc_plug_gain_get(int i) { return i >= 0 && i < NSLOT ? slots[i].gain : 0; }
API void pc_plug_gain_set(int i, int v) { if (i >= 0 && i < NSLOT) { pc_lock(); slots[i].gain = v < -24 ? -24 : v > 12 ? 12 : v; slot_gain(&slots[i]); pc_unlock(); } }
API int pc_plug_has_bend(int i) { return i >= 0 && i < NSLOT && vh_has_bend(slots[i].inst); }
/* the mod wheel (the MPK's joystick up: CC 1), 0..127, to every slot's plugin */
API void pc_plug_mod(int v)
{
    int i;
    pc_lock();
    for (i = 0; i < NSLOT; i++)
        vh_mod(slots[i].inst, (float)(v < 0 ? 0 : v > 127 ? 127 : v) / 127.0f);
    pc_unlock();
}
/* its editor in the window parent (Windows: an HWND); 0 and its size */
static void (*editor_resize_cb)(void *, int, int);
static void editor_resize(void *parent, int w, int h) { if (editor_resize_cb) editor_resize_cb(parent, w, h); }
API void pc_plug_editor_resized(void (*fn)(void *, int, int)) { editor_resize_cb = fn; vh_editor_resized(editor_resize); }
API int pc_plug_editor_open(int i, void *parent, int *w, int *h) { return i >= 0 && i < NSLOT ? vh_editor_open(slots[i].inst, parent, w, h) : -1; }
API void pc_plug_editor_close(int i) { if (i >= 0 && i < NSLOT) vh_editor_close(slots[i].inst); }

/* ---- the project file's: after the fixed part, "NCPL", the slot count, then each slot's bend range, gain, label (16),
 * path (its length, then it), state (its length, then it). The state is the plugin's (vh_get_state) or, for a slot that
 * would not load, what it was saved with */
/* a slot's editor's edits to its processor, though the Lead isn't playing it (a block of it, unheard): the engine's
 * thread, under the lock, after each render; and before its state is taken */
static void plug_idle(int all)
{
    float l[PLUG_BLOCK], r[PLUG_BLOCK];
    int i;
    for (i = 0; i < NSLOT; i++)                   /* (slot i plays when its track plays its Surge) */
        if (slots[i].inst && (all || pt_is_plug(i) - 1 != i) && vh_pending(slots[i].inst))
            vh_process(slots[i].inst, l, r, PLUG_BLOCK);
}
/* a sound just set (a patch, a scene's): one block of the slot, unheard, under the lock, so the plugin takes it now
 * (Surge takes a new patch at its next block, and a note in that same block would be lost) and reads of it after see it */
static void slot_settle(int i)
{
    float l[PLUG_BLOCK], r[PLUG_BLOCK];
    if (i < 0 || i >= NSLOT || !slots[i].inst)
        return;
    pc_lock();
    vh_process(slots[i].inst, l, r, PLUG_BLOCK);
    pc_unlock();
    vh_sync(slots[i].inst);                       /* (its controller: the sound as it is now, its knobs read from it) */
}
/* ---- a patch's level (the app's thread, the lock not held): its state into a hidden copy of the slot's plugin, a held
 * note there (the Drone a chord, as it plays them), the level of both channels in dB. The Drone holds a chord for
 * half a minute to several minutes, so its patch is measured over 4 s (a patch that dies away while held measures
 * quiet, and stays quiet after its first seconds whatever the trim); the others' notes are short, half a second. Each
 * track's target is its first Surge patch's level so measured (Pad 1, Calm, Classical, Sub 1: those keep theirs) */
static const int8_t LV_NOTE[NSLOT][4] = {{50, 57, 60, 65}, {60, -1, -1, -1}, {57, -1, -1, -1}, {38, -1, -1, -1}};
static const int8_t LV_VEL[NSLOT] = {80, 90, 100, 80};
static const float LV_TARGET[NSLOT] = {LV_T0, LV_T1, LV_T2, LV_T3};
static const int LV_BLOCKS[NSLOT] = {5512, 689, 689, 689};   /* (4 s and half a second of 32-sample blocks) */
static const int LV_TIMES[NSLOT] = {1, 4, 4, 4};  /* (the short notes four times: a patch's randomness evened out) */
static vh_inst *lv_meter;
static char lv_meter_path[1024];
API const char *pc_plug_patch(int i);
static float lv_measure(int i)                    /* (dB; LV_NONE if it can't be measured) */
{
    plug_slot *s = &slots[i];
    float l[PLUG_BLOCK], r[PLUG_BLOCK];
    double sum = 0.0;
    uint8_t *d;
    int n, b, k, t;
    char err[256];
    if (!s->inst || !s->path[0])
        return LV_NONE;
    map_rest(1);                                  /* (the knobs' values in it, not the Tone's motion of the moment) */
    k = vh_get_state(s->inst, &d, &n);
    map_rest(0);
    if (k)
        return LV_NONE;
    if (!lv_meter || strcmp(lv_meter_path, s->path)) {
        vh_destroy(lv_meter);
        lv_meter = vh_create(s->path, PLUG_BLOCK, err, sizeof err);
        snprintf(lv_meter_path, sizeof lv_meter_path, "%s", lv_meter ? s->path : "");
    }
    if (!lv_meter || vh_set_state(lv_meter, d, n)) {
        free(d);
        return LV_NONE;
    }
    free(d);
    vh_tempo(lv_meter, (double)proj.par[P_TEMPO]);
    vh_mod(lv_meter, 0.0f);
    vh_bend(lv_meter, 0.0f);
    for (b = 0; b < 4; b++)                       /* (its patch taken, at rest) */
        vh_process(lv_meter, l, r, PLUG_BLOCK);
    for (t = 0; t < LV_TIMES[i]; t++) {
        vh_reset(lv_meter);
        vh_process(lv_meter, l, r, PLUG_BLOCK);
        for (k = 0; k < 4 && LV_NOTE[i][k] >= 0; k++)   /* (in the octave it plays in) */
            vh_note(lv_meter, LV_NOTE[i][k] + 12 * s->oct, LV_VEL[i], 1);
        for (b = 0; b < LV_BLOCKS[i]; b++) {
            vh_process(lv_meter, l, r, PLUG_BLOCK);
            for (k = 0; k < PLUG_BLOCK; k++)
                sum += (double)l[k] * l[k] + (double)r[k] * r[k];
        }
        vh_note(lv_meter, -1, 0, 0);
    }
    vh_reset(lv_meter);
    sum /= 2.0 * LV_TIMES[i] * LV_BLOCKS[i] * PLUG_BLOCK;
    return sum > 1e-12 ? (float)(10.0 * log10(sum)) : LV_NONE;   /* (silent to it: left as it is) */
}
static void lv_set(int i, float t)                /* (a trim, as kept or measured) */
{
    pc_lock();
    slots[i].trim = t;
    slot_gain(&slots[i]);
    pc_unlock();
}
static void lv_update(int i)                      /* (its patch just in: measured, its trim set) */
{
    const float db = lv_measure(i);
    float t = 0.0f;
    if (db > LV_NONE) {
        t = LV_TARGET[i] - db;
        t = t < -24.0f ? -24.0f : t > 12.0f ? 12.0f : t;
        t = floorf(t * 10.0f + 0.5f) / 10.0f;      /* (a tenth of a dB, as the project keeps it) */
    }
    snprintf(slots[i].lv_name, sizeof slots[i].lv_name, "%s", pc_plug_patch(i));
    lv_set(i, t);
}
/* the scenes' sounds (the app's thread, the lock not held: a plugin's state in or out can take a while, and the engine
 * plays on meanwhile; setState and getState are the app thread's by VST3's rules): the scene left keeps each slot's
 * sound as it is now; the scene entered plays the sound it kept, if it kept one */
static void scene_keep(int sc)
{
    int i;
    if (sc < 0 || sc >= NPIECES)
        return;
    pc_lock();
    plug_idle(1);
    pc_unlock();
    map_rest(1);
    for (i = 0; i < NSLOT; i++) {
        plug_slot *s = &slots[i];
        uint8_t *d;
        int n;
        if (s->inst && !vh_get_state(s->inst, &d, &n)) {
            free(s->sc[sc]);
            s->sc[sc] = d, s->sc_len[sc] = n;
            s->sc_trim[sc] = s->trim;
            s->sc_oct[sc] = (int8_t)s->oct;
        }
    }
    map_rest(0);
}
static void scene_enter(int sc)
{
    int i;
    if (sc < 0 || sc >= NPIECES)
        return;
    for (i = 0; i < NSLOT; i++) {
        plug_slot *s = &slots[i];
        if (s->inst && s->sc[sc]) {
            map_hold(i);
            if (vh_set_state(s->inst, s->sc[sc], s->sc_len[sc]))
                snprintf(s->err, sizeof s->err, "%s", "this scene's sound would not load into it");
            oct_set(i, s->sc_oct[sc]);
            slot_settle(i);
            if (s->sc_trim[sc] > LV_NONE)
                lv_set(i, s->sc_trim[sc]), snprintf(s->lv_name, sizeof s->lv_name, "%s", pc_plug_patch(i));
            else
                s->trim = LV_NONE;                /* (an older project's: measured below) */
        }
        if (s->inst)
            map_pull(i);                          /* (the knobs: this scene's sound's) */
        if (s->inst && s->trim <= LV_NONE)
            lv_update(i);
    }
}
static void plug_snapshot(void)
{
    int i;
    map_rest(1);
    scene_keep(proj.piece);                       /* (the scene playing: as it sounds now) */
    for (i = 0; i < NSLOT; i++) {
        plug_slot *s = &slots[i];
        free(s->snap), s->snap = 0, s->snap_len = 0;
        if (s->inst)
            vh_get_state(s->inst, &s->snap, &s->snap_len);
        else if (s->saved && (s->snap = malloc((size_t)s->saved_len)))
            memcpy(s->snap, s->saved, (size_t)s->saved_len), s->snap_len = s->saved_len;
    }
    map_rest(0);
}
static int plug_size(void)
{
    int i, n = 8;
    for (i = 0; i < NSLOT; i++)
    {
        int k;
        n += 4 + 4 + 16 + 4 + (int)strlen(slots[i].path) + 4 + slots[i].snap_len + 4;
        for (k = 0; k < NPIECES; k++)
            n += 4 + slots[i].sc_len[k];
    }
    return n;
}
static void w32(uint8_t **d, uint32_t v) { (*d)[0] = (uint8_t)v, (*d)[1] = (uint8_t)(v >> 8), (*d)[2] = (uint8_t)(v >> 16), (*d)[3] = (uint8_t)(v >> 24); *d += 4; }
static uint32_t r32(const uint8_t *d) { return d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24; }
static void plug_write(uint8_t *d)
{
    int i;
    memcpy(d, "NCPL", 4), d += 4;
    w32(&d, NSLOT);
    for (i = 0; i < NSLOT; i++) {
        const plug_slot *s = &slots[i];
        const uint32_t pl = (uint32_t)strlen(s->path);
        w32(&d, (uint32_t)s->bend);
        w32(&d, (uint32_t)(int32_t)s->gain);
        memset(d, 0, 16), memcpy(d, s->label, strlen(s->label)), d += 16;
        w32(&d, pl), memcpy(d, s->path, pl), d += pl;
        w32(&d, (uint32_t)s->snap_len);
        if (s->snap_len)
            memcpy(d, s->snap, (size_t)s->snap_len), d += s->snap_len;
        w32(&d, NPIECES);                         /* (each scene's sound) */
        {
            int k;
            for (k = 0; k < NPIECES; k++) {
                w32(&d, (uint32_t)s->sc_len[k]);
                if (s->sc_len[k])
                    memcpy(d, s->sc[k], (size_t)s->sc_len[k]), d += s->sc_len[k];
            }
        }
    }
}
/* a file's plugin part, checked whole before anything is taken (0: good, its slots in out; v12's kits after it) */
typedef struct {
    int bend, gain;
    char label[16];
    char path[1024];
    const uint8_t *state;
    int len;
    const uint8_t *sc[NPIECES];
    int sc_len[NPIECES];
} plug_read;
static int plug_parse(const uint8_t *d, int len, int ns, plug_read *out, int *used)   /* (used: its length, the kits'
                                                  * after; ns: the file's scenes, 30 before v16; the scenes it hasn't,
                                                  * no sound kept) */
{
    const uint8_t *const d0 = d, *e = d + len;
    int i, k;
    if (len < 8 || memcmp(d, "NCPL", 4) || r32(d + 4) != NSLOT)
        return -1;
    d += 8;
    for (i = 0; i < NSLOT; i++) {
        uint32_t pl, sl;
        if (e - d < 28)
            return -1;
        out[i].bend = (int)r32(d), out[i].gain = (int)(int32_t)r32(d + 4);
        if (out[i].bend < 1 || out[i].bend > 48 || out[i].gain < -24 || out[i].gain > 12)
            return -1;
        memcpy(out[i].label, d + 8, 16);
        if (out[i].label[15])
            return -1;
        for (k = 0; out[i].label[k]; k++)
            if ((unsigned char)out[i].label[k] < 32 || (unsigned char)out[i].label[k] >= 127 || k >= 9)
                return -1;
        pl = r32(d + 24), d += 28;
        if (pl >= sizeof out[i].path || (uint32_t)(e - d) < pl + 4)
            return -1;
        memcpy(out[i].path, d, pl), out[i].path[pl] = 0, d += pl;
        if (strlen(out[i].path) != pl)
            return -1;
        sl = r32(d), d += 4;
        if ((uint32_t)(e - d) < sl || (sl && !pl))
            return -1;
        out[i].state = sl ? d : 0, out[i].len = (int)sl, d += sl;
        if (ns > NPIECES || e - d < 4 || r32(d) != (uint32_t)ns)
            return -1;
        d += 4;
        for (k = ns; k < NPIECES; k++)
            out[i].sc[k] = 0, out[i].sc_len[k] = 0;
        for (k = 0; k < ns; k++) {
            if (e - d < 4)
                return -1;
            sl = r32(d), d += 4;
            if ((uint32_t)(e - d) < sl || (sl && !pl))
                return -1;
            out[i].sc[k] = sl ? d : 0, out[i].sc_len[k] = (int)sl, d += sl;
        }
    }
    *used = (int)(d - d0);
    return 0;
}
static void plug_apply(const plug_read *in)       /* (the app's thread, the lock not held: plugins load) */
{
    int i;
    for (i = 0; i < NSLOT; i++) {
        int k;
        slot_load(i, in[i].path, in[i].state, in[i].len);
        scenes_free(&slots[i]);
        lv_clear(&slots[i]);                      /* (its levels: the project's, lv_apply) */
        for (k = 0; k < NPIECES; k++)
            if (in[i].sc_len[k] && (slots[i].sc[k] = malloc((size_t)in[i].sc_len[k])))
                memcpy(slots[i].sc[k], in[i].sc[k], (size_t)in[i].sc_len[k]), slots[i].sc_len[k] = in[i].sc_len[k];
        pc_lock();
        slots[i].bend = in[i].bend, slots[i].gain = in[i].gain;
        memcpy(slots[i].label, in[i].label, sizeof slots[i].label);
        slot_gain(&slots[i]);
        slot_shown(i);
        pc_unlock();
    }
    if (surge_engine)
        surge_fill();                             /* (a track the project left empty, or its Surge elsewhere: Surge) */
}
/* ---- the project file's (v13), after the beats: "NCLV", the switch, the slot count, then each slot's trim and each
 * scene's (a tenth of a dB, -32768 not measured; the scene count first) */
#define LV_UNSET -32768
static int lv_size(int ns) { return 12 + NSLOT * (8 + 4 * ns); }   /* (ns: the scenes, NPIECES as written; 30 before v16) */
static int32_t lv_word(float t) { return t > LV_NONE ? (int32_t)floorf(t * 10.0f + 0.5f) : LV_UNSET; }
static void lv_write(uint8_t *d)
{
    int i, k;
    memcpy(d, "NCLV", 4), d += 4;
    w32(&d, (uint32_t)lv_on);
    w32(&d, NSLOT);
    for (i = 0; i < NSLOT; i++) {
        w32(&d, (uint32_t)lv_word(slots[i].trim));
        w32(&d, NPIECES);
        for (k = 0; k < NPIECES; k++)
            w32(&d, (uint32_t)lv_word(slots[i].sc_trim[k]));
    }
}
typedef struct {
    int on;
    float trim[NSLOT], sc[NSLOT][NPIECES];
} lv_read_t;
static int lv_value(int32_t v, float *out)      /* (0: a trim in range, or not measured) */
{
    if (v == LV_UNSET)
        return *out = LV_NONE, 0;
    if (v < -240 || v > 120)
        return -1;
    *out = (float)v / 10.0f;
    return 0;
}
static int lv_parse(const uint8_t *d, int len, int ns, lv_read_t *out)   /* (checked whole: 0 good; the scenes the
                                                  * file hasn't, not measured) */
{
    int i, k;
    if (ns > NPIECES || len != lv_size(ns) || memcmp(d, "NCLV", 4) || r32(d + 4) > 1u || r32(d + 8) != NSLOT)
        return -1;
    out->on = (int)r32(d + 4), d += 12;
    for (i = 0; i < NSLOT; i++) {
        if (lv_value((int32_t)r32(d), &out->trim[i]) || r32(d + 4) != (uint32_t)ns)
            return -1;
        d += 8;
        for (k = 0; k < ns; k++, d += 4)
            if (lv_value((int32_t)r32(d), &out->sc[i][k]))
                return -1;
        for (k = ns; k < NPIECES; k++)
            out->sc[i][k] = LV_NONE;
    }
    return 0;
}
static void lv_apply(const lv_read_t *in)        /* (after plug_apply; 0: an older project, every sound measured) */
{
    int i, k;
    pc_plug_level_on_set(in ? in->on : 1);
    for (i = 0; i < NSLOT; i++) {
        plug_slot *s = &slots[i];
        if (in && s->trim <= LV_NONE) {           /* (a slot surge_fill just filled keeps what it measured) */
            for (k = 0; k < NPIECES; k++)
                s->sc_trim[k] = s->sc[k] ? in->sc[i][k] : LV_NONE;
            if (in->trim[i] > LV_NONE) {
                lv_set(i, in->trim[i]);           /* (a plugin not on this PC: kept, to be saved again as it was) */
                if (s->inst)
                    snprintf(s->lv_name, sizeof s->lv_name, "%s", pc_plug_patch(i));
            }
        }
        if (s->inst && s->trim <= LV_NONE)
            lv_update(i);
    }
}
/* ---- the project file's (v14), after the levels: "NCOC", the slot count, then each slot's octave and each scene's
 * (the scene count first) */
static int oc_size(int ns) { return 8 + NSLOT * (8 + 4 * ns); }   /* (ns: the scenes, NPIECES as written; 30 before v16) */
static void oc_write(uint8_t *d)
{
    int i, k;
    memcpy(d, "NCOC", 4), d += 4;
    w32(&d, NSLOT);
    for (i = 0; i < NSLOT; i++) {
        w32(&d, (uint32_t)(int32_t)slots[i].oct);
        w32(&d, NPIECES);
        for (k = 0; k < NPIECES; k++)
            w32(&d, (uint32_t)(int32_t)slots[i].sc_oct[k]);
    }
}
typedef struct {
    int8_t oct[NSLOT], sc[NSLOT][NPIECES];
} oc_read_t;
static int oc_value(uint32_t w, int8_t *out)      /* (0: an octave in range) */
{
    const int32_t v = (int32_t)w;
    if (v < -2 || v > 2)
        return -1;
    *out = (int8_t)v;
    return 0;
}
static int oc_parse(const uint8_t *d, int len, int ns, oc_read_t *out)   /* (checked whole: 0 good; the scenes the
                                                  * file hasn't, the track's first octave) */
{
    int i, k;
    if (ns > NPIECES || len != oc_size(ns) || memcmp(d, "NCOC", 4) || r32(d + 4) != NSLOT)
        return -1;
    d += 8;
    for (i = 0; i < NSLOT; i++) {
        if (oc_value(r32(d), &out->oct[i]) || r32(d + 4) != (uint32_t)ns)
            return -1;
        d += 8;
        for (k = 0; k < ns; k++, d += 4)
            if (oc_value(r32(d), &out->sc[i][k]))
                return -1;
        for (k = ns; k < NPIECES; k++)
            out->sc[i][k] = (int8_t)OCT_FIRST[i];
    }
    return 0;
}
static void oc_apply(const oc_read_t *in)         /* (before plug_apply, which may measure; 0: an older project's, the
                                                   * first octaves) */
{
    int i, k;
    for (i = 0; i < NSLOT; i++) {
        if (!in) {
            oct_first(i);
            oct_set(i, OCT_FIRST[i]);
            continue;
        }
        for (k = 0; k < NPIECES; k++)
            slots[i].sc_oct[k] = in->sc[i][k];
        oct_set(i, in->oct[i]);
    }
}
static void oc_older(void)                        /* (after lv_apply, a project from before v14: a track it now plays
                                                   * in another octave was measured in its old one: measured again,
                                                   * its scenes' sounds as each is first entered) */
{
    int i, k;
    for (i = 0; i < NSLOT; i++)
        if (slots[i].oct && slots[i].inst) {
            for (k = 0; k < NPIECES; k++)
                slots[i].sc_trim[k] = LV_NONE;
            lv_update(i);
        }
}
