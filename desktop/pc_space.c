/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC, Surge as the engine, step 3 (Dylan's go, 21 November 2026: option B, one shared space from Surge's
 * effects). Surge XT Effects (Surge's effects as a plugin of their own, built from the same code) loaded four times,
 * one copy a bus of amb.c's space (amb.h en_desktop_space):
 *   the echo    Surge's Delay      its time NightClaw's (Time, in beats of the tempo; the grid's Time and Tape stop),
 *                                  its feedback (Feedback; Repeat, the Echo key, Supernova to 100%), ping-pong (Width),
 *                                  its band (the tape's, moving with Motion and the sweep; Tone its top), wow (Motion,
 *                                  Blur); held in dub hold
 *   the reverb  Surge's Reverb 2   its decay and room (Size; 64 s in dub hold), modulation (Motion); dark (HF damping)
 *   the Cloud   Surge's Nimbus     its grains (Cloud, Freeze), its freeze (Freeze, dub hold), what goes round (Cloud)
 *   the phaser  Surge's Phaser     on the Drone (the Phaser knob: its mix and feedback)
 * What goes into each (every track's sends, the throws, Wash, the Shimmer's octave) and what comes out stay amb.c's.
 * Each copy's type and every control are set through its state (Surge XT Effects takes a type only that way without
 * its window's thread), then its controls are moved by amb.c's en_space once a block on the engine's thread.
 * Included by pc_engine.c, after pc_plugins.c. */

#define SB_NPAR 12
typedef struct {
    vh_inst *inst;
    double sent[SB_NPAR];                        /* (the last value each control was given, -1: none yet) */
} space_bus;
static space_bus space[EN_NSB];
static char space_err[256];
static int space_on;
static const int SB_TYPE[EN_NSB] = {1, 11, 22, 3};   /* (Surge's fxt_delay, fxt_reverb2, fxt_nimbus, fxt_phaser) */
static const char *const SB_NAME[EN_NSB] = {"Delay", "Reverb 2", "Nimbus", "Phaser"};
/* what each control's title holds, to know the plugin is the one this was written for (index k: the plugin's
 * parameter 5k, Surge XT Effects' fx_parm_k) */
static const char *const SB_TITLE[EN_NSB][SB_NPAR] = {
    {"Input Channel", "Delay Time Left", "Delay Time Right", "Feedback", "Crossfeed", "Low Cut", "High Cut",
     "Modulation Rate", "Modulation Depth", "Width", "Mix", 0},
    {"Pre-Delay", "Room Size", "Decay Time", "Diffusion", "Buildup", "Modulation", "LF Damping", "HF Damping", "Width",
     "Mix", 0, 0},
    {"Mode", "Quality", "Position", "Size", "Pitch", "Density", "Texture", "Spread", "Freeze", "Feedback", "Reverb",
     "Mix"},
    {"Waveform", "Modulation Rate", "Modulation Depth", "Modulation Stereo", "Stages Count", "Stages Spread",
     "Stages Center", "Sharpness", "Stages Feedback", "Filter Tone", "Width", "Mix"}};
static double ph_stages = 0.35;                  /* (six stages, read from the plugin at load) */

/* ---- the plugin's scales (as Surge XT Effects writes them: checked against its text in test_plugins.c) */
static double sb_clamp(double v) { return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v; }
static double sb_time(double s, double lo, double span)   /* seconds as 2^x, x from lo over span */
{
    return sb_clamp((log2(s > 1e-6 ? s : 1e-6) - lo) / span);
}
static double sb_freq(double hz) { return sb_clamp(12.0 * log2((hz > 1.0 ? hz : 1.0) / 13.75) / 130.0); }
static double sb_rate(double hz) { return sb_clamp((log2(hz > 1e-4 ? hz : 1e-4) + 7.0) / 16.0); }
static double sb_bi(double x) { return sb_clamp(0.5 + 0.5 * x); }   /* (a bipolar control, -1..1) */

/* bus b's controls now, from amb.c's en_space (and its fixed ones) */
static void space_values(int b, double *v)
{
    const en_space_t *e = &en_space;
    switch (b) {
    case EN_SB_ECHO:
        v[0] = 0.5;                              /* (its input as it comes, stereo) */
        v[1] = v[2] = sb_time(e->echo_s, -8.0, 13.0);
        v[3] = cbrt(e->echo_fb * (1.0 - e->echo_pp));   /* (Surge's gain is the control cubed) */
        v[4] = cbrt(e->echo_fb * e->echo_pp);
        v[5] = sb_freq(e->echo_lo);
        v[6] = sb_freq(e->echo_hi);
        v[7] = sb_rate(0.3);
        v[8] = sb_clamp(e->echo_mod / 200.0);
        v[9] = 0.5, v[10] = 1.0, v[11] = 0.0;    /* (its width as it is; all wet) */
        break;
    case EN_SB_REVERB:
        v[0] = sb_time(0.015, -8.0, 9.0);
        v[1] = sb_bi(-0.2 + 0.5 * e->rev_size);
        v[2] = sb_time(e->rev_decay, -4.0, 10.0);
        v[3] = 0.75, v[4] = 0.6;
        v[5] = sb_clamp(e->rev_mod);
        v[6] = 0.15, v[7] = 0.6;                 /* (dark: the highs damped more than the lows) */
        v[8] = 0.5, v[9] = 1.0, v[10] = v[11] = 0.0;
        break;
    case EN_SB_CLOUD:
        v[0] = 0.0, v[1] = 0.0;                  /* (Granularizer, 32k 16-bit stereo) */
        v[2] = 0.4, v[3] = 0.5, v[4] = 0.5;
        v[5] = sb_bi(0.25 + 0.65 * e->cl_density);   /* (Nimbus's grains: none at its middle; to the right, more and
                                                  * at random, as NightClaw's) */
        v[6] = 0.5, v[7] = 0.7;
        v[8] = sb_clamp(e->cl_freeze);
        v[9] = sb_clamp(e->cl_feedback);
        v[10] = 0.25, v[11] = 1.0;
        break;
    default:
        v[0] = 0.0;                              /* (sine) */
        v[1] = sb_rate(0.07);                    /* (a turn in ~14 s, as NightClaw's) */
        v[2] = 0.75, v[3] = 0.25;
        v[4] = ph_stages;
        v[5] = 0.3, v[6] = sb_bi(-0.2), v[7] = 0.5;
        v[8] = sb_bi(e->ph_fb);
        v[9] = 0.5, v[10] = 0.5;
        v[11] = sb_clamp(e->ph_mix);
        break;
    }
}

/* the engine's thread: a block of bus b (n 0: its reset) */
static int space_process(int b, const float *il, const float *ir, float *l, float *r, int n)
{
    space_bus *s;
    double v[SB_NPAR];
    int k;
    if (b < 0 || b >= EN_NSB || !(s = &space[b])->inst)
        return 0;
    if (!n) {
        vh_reset(s->inst);
        return 1;
    }
    space_values(b, v);
    for (k = 0; k < SB_NPAR; k++)
        if (SB_TITLE[b][k] && fabs(v[k] - s->sent[k]) > 1e-5) {
            vh_param_live(s->inst, 5 * k, v[k], 0);
            s->sent[k] = v[k];
        }
    vh_process_in(s->inst, il, ir, l, r, n);
    return 1;
}

static void sb_put32(uint8_t *d, uint32_t v) { d[0] = (uint8_t)v, d[1] = (uint8_t)(v >> 8), d[2] = (uint8_t)(v >> 16), d[3] = (uint8_t)(v >> 24); }
/* its type and every control, as Surge XT Effects' own state (JUCE's binary XML, "VC2!"), in vh_host's wrapping */
static int space_state(vh_inst *p, int b)
{
    char x[2048];
    uint8_t st[2200];
    double v[SB_NPAR];
    int k, o, xl;
    space_values(b, v);
    o = snprintf(x, sizeof x, "<?xml version=\"1.0\" encoding=\"UTF-8\"?> <surgefx streamingVersion=\"3\"");
    for (k = 0; k < SB_NPAR; k++)
        o += snprintf(x + o, sizeof x - (size_t)o, " fxp_%d=\"%.6f\" fxp_param_features_%d=\"0\"", k, v[k], k);
    o += snprintf(x + o, sizeof x - (size_t)o, " fxt=\"%d\"/>", SB_TYPE[b]);
    xl = o + 1;
    if (xl + 24 > (int)sizeof st)
        return -1;
    memcpy(st, "NCV3", 4);
    sb_put32(st + 4, 1);
    sb_put32(st + 8, (uint32_t)(8 + xl));
    memcpy(st + 12, "VC2!", 4);
    sb_put32(st + 16, (uint32_t)xl);
    memcpy(st + 20, x, (size_t)xl);
    sb_put32(st + 20 + xl, 0);                   /* (no controller state of its own) */
    return vh_set_state(p, st, 24 + xl);
}

static vh_inst *space_load(int b, const char *path)
{
    char err[256];
    float l[EN_SB_BLOCK], r[EN_SB_BLOCK];
    int k;
    vh_inst *p = vh_create(path, EN_SB_BLOCK, err, sizeof err);
    if (!p) {
        snprintf(space_err, sizeof space_err, "%s", err);
        return 0;
    }
    if (strcmp(vh_name(p), "Surge XT Effects") || space_state(p, b)) {
        snprintf(space_err, sizeof space_err, "%s: not Surge XT Effects, or it refused its %s", path, SB_NAME[b]);
        vh_destroy(p);
        return 0;
    }
    memset(l, 0, sizeof l), memset(r, 0, sizeof r);
    vh_process_in(p, l, r, l, r, EN_SB_BLOCK);   /* (its type in place: its controls named for it) */
    vh_sync(p);
    vh_param_retitle(p);
    for (k = 0; k < SB_NPAR; k++)
        if (SB_TITLE[b][k] && !strstr(vh_param_title(p, 5 * k), SB_TITLE[b][k])) {
            snprintf(space_err, sizeof space_err, "its %s's control %d is \"%s\", not %s", SB_NAME[b], k,
                     vh_param_title(p, 5 * k), SB_TITLE[b][k]);
            vh_destroy(p);
            return 0;
        }
    if (b == EN_SB_PHASER) {                     /* (six stages: where the plugin writes "6 stages") */
        double v;
        char t[64];
        for (v = 0.0; v <= 1.0; v += 0.0025)
            if (!vh_param_text(p, 20, v, t, sizeof t) && !strncmp(t, "6 stages", 8)) {
                ph_stages = v;
                break;
            }
        if (space_state(p, b)) {
            vh_destroy(p);
            return 0;
        }
    }
    for (k = 0; k < SB_NPAR; k++)
        space[b].sent[k] = -1.0;
    return p;
}

/* a new start (pc_init, the lock held; en_init clears NightClaw's own space the same way): each bus's tails gone.
 * Surge's effects keep their lines through a reset, so each copy is given its type and controls again, which makes
 * the effect anew (a few ms, once). Quiet (pc_panic) lets the space ring out, as NightClaw's own does */
static void space_quiet(void)
{
    int b, k;
    for (b = 0; b < EN_NSB; b++)
        if (space[b].inst && !space_state(space[b].inst, b))
            for (k = 0; k < SB_NPAR; k++)
                space[b].sent[k] = -1.0;
}

/* Surge XT Effects at path as the space (the app's thread, the lock not held): 0, all four buses Surge's; -1, none
 * (pc_space_error says why; NightClaw's own space plays) */
API int pc_space_start(const char *path)
{
    vh_inst *p[EN_NSB], *old[EN_NSB];
    int b, ok = 1;
    space_err[0] = 0;
    for (b = 0; b < EN_NSB; b++)
        ok &= (p[b] = path && *path ? space_load(b, path) : 0) != 0;
    if (!ok) {
        for (b = 0; b < EN_NSB; b++)
            vh_destroy(p[b]);
        if (!space_err[0])
            snprintf(space_err, sizeof space_err, "%s", "no Surge XT Effects");
        return -1;
    }
    pc_lock();
    for (b = 0; b < EN_NSB; b++)
        old[b] = space[b].inst, space[b].inst = p[b];
    en_desktop_space(space_process, (1u << EN_NSB) - 1u);
    space_on = 1;
    pc_unlock();
    for (b = 0; b < EN_NSB; b++)
        vh_destroy(old[b]);
    return 0;
}
API void pc_space_stop(void)                     /* (NightClaw's own space again) */
{
    vh_inst *old[EN_NSB];
    int b;
    pc_lock();
    en_desktop_space(0, 0);
    for (b = 0; b < EN_NSB; b++)
        old[b] = space[b].inst, space[b].inst = 0;
    space_on = 0;
    pc_unlock();
    for (b = 0; b < EN_NSB; b++)
        vh_destroy(old[b]);
}
API int pc_space_surge(void) { return space_on; }   /* 1: the space is Surge's */
API const char *pc_space_error(void) { return space_err; }
/* for the tests: bus b's control k, as its plugin has it now (its controller, after a sync), and as it writes it */
API double pc_space_value(int b, int k)
{
    double v;
    if (b < 0 || b >= EN_NSB || k < 0 || k >= SB_NPAR || !space[b].inst)
        return -1.0;
    vh_sync(space[b].inst);
    v = vh_param_get(space[b].inst, 5 * k);
    return v;
}
API const char *pc_space_text(int b, int k)
{
    static char t[64];
    t[0] = 0;
    if (b >= 0 && b < EN_NSB && k >= 0 && k < SB_NPAR && space[b].inst)
        vh_param_text(space[b].inst, 5 * k, pc_space_value(b, k), t, sizeof t);
    return t;
}
API double pc_space_rms(int b) { return b >= 0 && b < EN_NSB ? en_space.rms[b] : 0.0; }
