/* SPDX-License-Identifier: GPL-3.0-only */
/* MODEL (NightClaw PC only, EN_DESKTOP): acoustic instruments resynthesised from measurements of recordings
 * (desktop/sound-library/model/analyze.py writes model_data.h; the recordings themselves are not used or shipped).
 * A voice is up to 128 sine partials and 16 bands of filtered noise:
 *   - each partial's level follows what was measured along a time line from the note's start (the attack's own
 *     shape, the swell, the decay), then holds (bowed, blown, rolled) or keeps dying at its measured rate (plucked,
 *     struck);
 *   - the recording's dynamic layers are morphed by how hard the note is played; on a bowed or blown sound also by
 *     the track's envelope as it goes, so a slow attack is a crescendo and a release darkens as it dies, as the real
 *     instrument does (not the attack of a loud note turned up and down);
 *   - between and beyond the recorded notes the partials keep the instrument's body colour (its measured frequency
 *     response), and vibrato and bends move them through it;
 *   - the measured vibrato, pitch wander, level flutter (a tremolo, a roll) and each partial's own shimmer; a
 *     section's players drift apart by the measured wander;
 *   - the Tone of the track (pt_desktop_expr: the Sequences', the Lead's, moved by their Movement) as a gentle
 *     low-pass over partials and noise; the Drone's Colour filters it in amb.c as every Drone sound.
 * The track's ADSR, velocity, glide, pitch bend, LFO and level come from voice.c as for every engine. */
#include <math.h>
#include "model_data.h"

#define MD_MAXP 128
#define MD_MAXL 4
#define MD_SINE 4096
typedef struct {
    int model, np, nl, kind, harmonic;
    float t, f, note;                    /* seconds since the note began; the frequency now (Hz, glided); the note */
    float line0;                         /* where its time line starts (s): bowed and blown, the track's attack's length */
    float dyn_vel;                       /* how hard it was played, 0..1 */
    float dyn[MD_MAXL];
    float ratio[MD_MAXP], fnom[MD_MAXP]; /* each partial: its ratio to the note, its frequency at the note (Hz) */
    float pdb[MD_MAXL][MD_MAXP][MD_NT], ptail[MD_MAXL][MD_MAXP];
    float ndb[MD_MAXL][MD_NB][MD_NT], ntail[MD_MAXL][MD_NB];
    uint32_t ph[MD_MAXP];
    float amp[MD_MAXP], shim[MD_MAXP], shim1[MD_MAXP], fj[MD_MAXP], fj1[MD_MAXP];   /* (each: two one-poles) */
    float nst[MD_NB][4], nlev[MD_NB];
    float tz[2][2];                      /* the Tone's two low-passes (their states) */
    float vibph, vibhz, wander, wv, flph;
    float bnext, bat, ev;                /* the next breath or bow change (s on the note's clock), when this one
                                          * began (< 0: none now), the level it leaves (1: none) */
    uint32_t rng;
} md_voice_t;
static md_voice_t md_vs[NPART][NVOICE];
#ifdef EN_HOST
volatile unsigned md_legatos;             /* (a test's: the legato notes retuned) */
volatile int md_legato_off;               /* (a test's: 1, the old way, the first note's tables kept) */
#endif
/* (voice.c's: each track's ATK step this block, the tables' or ENV SYNC's; defined there, after the engines) */
static uint32_t esync_k[NTRK][3];
static float md_sine[MD_SINE + 1];
static int md_ready;
static uint32_t md_seed = 0x2545F491u;
/* the expression amb.c hands each layer (pt_desktop_expr): Tone (0: none), the Lead's vibrato knob (-1: none),
 * its glide (ms), its key velocity (1: full) */
static float md_x_tone[NPART], md_x_vib[NPART] = {-1, -1, -1, -1, -1}, md_x_glide[NPART], md_x_vel[NPART] = {1, 1, 1, 1, 1};
void pt_desktop_expr(int layer, float tone, float vib, float glide_ms, float vel)
{
    if ((unsigned)layer >= NPART)
        return;
    md_x_tone[layer] = tone, md_x_vib[layer] = vib, md_x_glide[layer] = glide_ms, md_x_vel[layer] = vel;
}

/* the noise bands: each white noise through two state-variable band-passes (unit gain at the centre; together the
 * band wide at -3 dB, 12 dB an octave outside it: little of a loud band spills into a quiet one; analyze.py solves
 * the levels for what still does, from this same response). Their 1/Q, centres (the tan of) and gains for the
 * band's RMS: the noise's power through the pair, summed over the frequencies (on a log grid) */
static float md_nk, md_ng[MD_NB], md_ngain[MD_NB];
static void md_init(void)
{
    const float r = powf(MD_BAND_HI / MD_BAND_LO, 1.0f / MD_NB);
    int i, b;
    for (i = 0; i <= MD_SINE; i++)
        md_sine[i] = sinf(6.28318531f * (float)i / MD_SINE);
    md_nk = (r - 1.0f) / sqrtf(r) / sqrtf(sqrtf(2.0f) - 1.0f);
    for (b = 0; b < MD_NB; b++) {
        const float cf = MD_BAND_LO * powf(r, (float)b + 0.5f), g = tanf(3.14159265f * cf / (float)FS);
        const int NG = 4096;
        double sum = 0.0;
        md_ng[b] = g;
        for (i = 0; i < NG; i++) {               /* 1 Hz .. Nyquist */
            const double lf = log(1.0) + (log((double)FS * 0.5) - log(1.0)) * (i + 0.5) / NG, f = exp(lf);
            const double w = tan(3.14159265358979 * f / (double)FS) / g, k2w2 = (double)md_nk * md_nk * w * w;
            const double h2 = k2w2 / ((1.0 - w * w) * (1.0 - w * w) + k2w2);
            sum += h2 * h2 * f * (log((double)FS * 0.5) / NG);
        }
        md_ngain[b] = (float)(1.0 / sqrt((1.0 / 3.0) * sum * 2.0 / (double)FS));
    }
    md_ready = 1;
}
static inline float md_sin(uint32_t ph)
{
    const uint32_t i = ph >> 20;
    const float fr = (float)(ph & 0xFFFFFu) * (1.0f / 1048576.0f);
    return md_sine[i] + (md_sine[i + 1] - md_sine[i]) * fr;
}
static inline float md_rand(uint32_t *s)          /* -1..1 */
{
    *s = *s * 1664525u + 1013904223u;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}
static inline float md_gauss(uint32_t *s)         /* about unit variance */
{
    return (md_rand(s) + md_rand(s) + md_rand(s)) * 1.0f;
}
static inline float md_db_of(uint8_t q) { return q ? (float)q * 0.5f - 100.0f : -200.0f; }
/* breath and bow (17 November 2026): a blown or bowed model's note held past what a player can hold in one breath or
 * one bow (desktop/phrases/profile.py's longest and gap, the same numbers; test_profiles checks them): a blown one
 * breathes, its sound let go over 40 ms, silent for the gap, then tongued again (its time line, the recorded attack,
 * from the start); a bowed one changes bow, its level dipping for twice the gap, by 6 dB for a soloist and 2.5 dB for
 * a section (its players change at different times), the bow's noise up as it turns. Each next one 85 to 115% of the
 * longest, the note's own dice. Only while the note is held; plucked, struck and rolled kinds as ever */
enum { MD_ART_NONE, MD_ART_BREATH, MD_ART_BOW };
static int md_art(int model, float *longest, float *gap)
{
    switch (model) {
    case MD_TRUMPET_VIB:                                       /* (its vibrato recordings held 5.5 s) */
        *longest = 5.5f, *gap = 0.25f;
        return MD_ART_BREATH;
    case MD_TRUMPET: case MD_TRUMPET_STRAIGHT: case MD_TRUMPET_HARMON:
        *longest = 9.0f, *gap = 0.25f;
        return MD_ART_BREATH;
    case MD_HARMONICA: case MD_SPECIAL20: case MD_SPECIAL20_VIB: case MD_SUPER64: case MD_SUPER64_VIB:
        *longest = 4.5f, *gap = 0.15f;
        return MD_ART_BREATH;
    case MD_WHISTLE:                                            /* (a whistler's comfortable held note) */
        *longest = 6.0f, *gap = 0.30f;
        return MD_ART_BREATH;
    case MD_CELLOS: case MD_CELLOS_TREM: case MD_CELLO:
        *longest = 9.0f, *gap = 0.06f;
        return MD_ART_BOW;
    default:
        *longest = *gap = 0.0f;
        return MD_ART_NONE;
    }
}
#ifdef EN_HOST
void md_art_of(int model, float *longest, float *gap) { md_art(model, longest, gap); }   /* (test_profiles') */
int md_model_of(const char *name)                /* (test_profiles': a model by its name, -1 none) */
{
    int m, i;
    for (m = 0; m < MD_NMODEL; m++) {
        const char *a = MD_MODEL[m].name;
        for (i = 0; a[i] && a[i] == name[i]; i++)
            ;
        if (a[i] == name[i])
            return m;
    }
    return -1;
}
volatile unsigned md_breaths, md_bows;           /* (tests': the breaths taken, the bows changed) */
#endif
static float md_body(const md_model_t *m, float f)   /* the body's colour at f (dB) */
{
    float x;
    int i;
    if (f <= MD_BODY_LO)
        return (float)m->body[0] * 0.5f;
    x = logf(f / MD_BODY_LO) / logf(MD_BODY_HI / MD_BODY_LO) * (MD_NBODY - 1);
    if (x >= MD_NBODY - 1)
        return (float)m->body[MD_NBODY - 1] * 0.5f;
    i = (int)x;
    return ((float)m->body[i] + ((float)m->body[i + 1] - (float)m->body[i]) * (x - (float)i)) * 0.5f;
}
static float md_midi_hz(float n) { return 440.0f * powf(2.0f, (n - 69.0f) / 12.0f); }

/* a layer of zone z's partial with harmonic number k (for the harmonic kinds; -1: none) */
static int md_find_k(const md_layer_t *L, int k)
{
    uint32_t i;
    for (i = 0; i < L->np; i++)
        if (MD_PARTIAL[L->p0 + i].k == k)
            return (int)(L->p0 + i);
    return -1;
}
/* zone z's layer l of nl, by rank (its layers run softest to loudest): the same place in each zone's dynamics, so
 * two notes' soft layers meet, whatever their measured loudness */
static const md_layer_t *md_layer_rank(const md_zone_t *z, uint32_t l, int nl)
{
    const uint32_t i = nl > 1 ? (uint32_t)((float)l * (float)(z->nl - 1) / (float)(nl - 1) + 0.5f) : z->nl - 1u;
    return &MD_LAYER[z->l0 + (i < z->nl ? i : z->nl - 1u)];
}

/* the voice's own tables for its note: the two recorded notes around it, each partial's level carried to the
 * note's frequency through the body, weighted by how near each is (the struck kinds: the nearest note, its modes) */
static void md_setup(md_voice_t *s, int model, float note, int legato)
{
    const md_model_t *m = &MD_MODEL[model % MD_NMODEL];
    const md_zone_t *za = &MD_ZONE[m->z0], *zb = za;
    float w = 0.0f, fnote = md_midi_hz(note);
    uint32_t i, l;
    int j, b, t;
    s->model = model;
    s->kind = m->kind;
    s->harmonic = m->kind == MD_SUSTAIN || m->kind == MD_PLUCK;
    for (i = 0; i < m->nz; i++) {                     /* za: the nearest at or below, zb: above (or the same) */
        const md_zone_t *z = &MD_ZONE[m->z0 + i];
        if (z->root <= note)
            za = z;
    }
    zb = za;
    for (i = 0; i < m->nz; i++) {
        const md_zone_t *z = &MD_ZONE[m->z0 + i];
        if (z->root > note) {
            zb = z;
            break;
        }
    }
    if (za->root > note)                              /* (below every recorded note) */
        zb = za;
    if (!s->harmonic) {                               /* the struck kinds: the nearest drum or bar */
        if (fabsf(zb->root - note) < fabsf(za->root - note))
            za = zb;
        zb = za;
    }
    if (zb != za)
        w = (note - za->root) / (zb->root - za->root);
    s->nl = (int)(za->nl > zb->nl ? za->nl : zb->nl);
    if (s->nl > MD_MAXL)
        s->nl = MD_MAXL;
    for (l = 0; l < (uint32_t)s->nl; l++) {           /* the voice's layers: the two notes' dynamics, weighted */
        const float da = md_layer_rank(za, l, s->nl)->dyn, db = md_layer_rank(zb, l, s->nl)->dyn;
        s->dyn[l] = da + (db - da) * w;
        if (l && s->dyn[l] < s->dyn[l - 1] + 0.005f)  /* (rising: two measured alike, a hair apart) */
            s->dyn[l] = s->dyn[l - 1] + 0.005f;
    }
    if (s->harmonic) {
        int kmax = 0;
        for (l = 0; l < (uint32_t)s->nl; l++) {
            const md_layer_t *A = md_layer_rank(za, l, s->nl), *B = md_layer_rank(zb, l, s->nl);
            for (i = 0; i < A->np; i++)
                if (MD_PARTIAL[A->p0 + i].k > kmax)
                    kmax = MD_PARTIAL[A->p0 + i].k;
            for (i = 0; i < B->np; i++)
                if (MD_PARTIAL[B->p0 + i].k > kmax)
                    kmax = MD_PARTIAL[B->p0 + i].k;
        }
        if (kmax > MD_MAXP)
            kmax = MD_MAXP;
        s->np = kmax;
        for (j = 0; j < kmax; j++) {
            float ra = 0.0f, rb = 0.0f;
            for (l = 0; l < (uint32_t)s->nl; l++) {
                const md_layer_t *A = md_layer_rank(za, l, s->nl), *B = md_layer_rank(zb, l, s->nl);
                const int ia = md_find_k(A, j + 1), ib = md_find_k(B, j + 1);
                const float rA = ia >= 0 ? MD_PARTIAL[ia].ratio : (float)(j + 1), rB = ib >= 0 ? MD_PARTIAL[ib].ratio : rA;
                const float r = rA + (rB - rA) * w, f = fnote * r;
                const float ca = md_body(m, f) - md_body(m, A->f0 * rA), cb = md_body(m, f) - md_body(m, B->f0 * rB);
                for (t = 0; t < MD_NT; t++) {
                    const float a = ia >= 0 ? md_db_of(MD_PARTIAL[ia].db[t]) + ca : -200.0f;
                    const float bb = ib >= 0 ? md_db_of(MD_PARTIAL[ib].db[t]) + cb : -200.0f;
                    s->pdb[l][j][t] = ia < 0 && ib < 0 ? -200.0f : ia < 0 ? bb - 12.0f * (1.0f - w) :
                                      ib < 0 ? a - 12.0f * w : a + (bb - a) * w;
                }
                s->ptail[l][j] = (ia >= 0 ? MD_PARTIAL[ia].tail : 0.0f) * (1.0f - w) + (ib >= 0 ? MD_PARTIAL[ib].tail : 0.0f) * w;
                if (ia < 0 && ib >= 0)
                    s->ptail[l][j] = MD_PARTIAL[ib].tail;
                if (ib < 0 && ia >= 0)
                    s->ptail[l][j] = MD_PARTIAL[ia].tail;
                if (!l)
                    ra = rA, rb = rB;
            }
            s->ratio[j] = ra + (rb - ra) * w;
        }
    } else {
        const md_layer_t *A = md_layer_rank(za, (uint32_t)s->nl - 1u, s->nl);
        s->np = (int)(A->np < MD_MAXP ? A->np : MD_MAXP);
        for (j = 0; j < s->np; j++)
            s->ratio[j] = MD_PARTIAL[A->p0 + j].ratio;
        for (l = 0; l < (uint32_t)s->nl; l++) {
            const md_layer_t *L = md_layer_rank(za, l, s->nl);
            for (j = 0; j < s->np; j++) {
                const int ix = j < (int)L->np ? (int)L->p0 + j : -1;
                for (t = 0; t < MD_NT; t++)
                    s->pdb[l][j][t] = ix >= 0 ? md_db_of(MD_PARTIAL[ix].db[t]) : -200.0f;
                s->ptail[l][j] = ix >= 0 ? MD_PARTIAL[ix].tail : 0.0f;
                if (ix >= 0)
                    s->ratio[j] = MD_PARTIAL[ix].ratio;
            }
        }
    }
    for (l = 0; l < (uint32_t)s->nl; l++) {           /* the noise: the two notes' bands, weighted */
        const md_layer_t *A = md_layer_rank(za, l, s->nl), *B = md_layer_rank(zb, l, s->nl);
        for (b = 0; b < MD_NB; b++) {
            for (t = 0; t < MD_NT; t++) {
                const float a = md_db_of(A->noise[b][t]), bb = md_db_of(B->noise[b][t]);
                s->ndb[l][b][t] = a + (bb - a) * w;
            }
            s->ntail[l][b] = A->ntail[b] + (B->ntail[b] - A->ntail[b]) * w;
        }
    }
    if (!legato)
        for (b = 0; b < MD_NB; b++)               /* (the noise bands' filters, from rest; legato: as they are) */
            s->nst[b][0] = s->nst[b][1] = s->nst[b][2] = s->nst[b][3] = 0.0f;
}

static void model_note_on(track_t *t, voice_t *v)
{
    const uint32_t part = (uint32_t)(t - trk) % NPART, vi = (uint32_t)(v - t->v) % NVOICE;
    md_voice_t *s = &md_vs[part][vi];
    const int model = (int)t->p[P_E0];
    float note;
    int j;
    if (!md_ready)
        md_init();
    note = (float)v->note + 12.0f * (float)t->p[P_E6];
    md_setup(s, model, note, 0);
    s->note = note;
    s->t = 0.0f;
    s->f = 0.0f;
    s->line0 = 0.0f;
    s->tz[0][0] = s->tz[0][1] = s->tz[1][0] = s->tz[1][1] = 0.0f;
    s->dyn_vel = (float)v->vel / 127.0f;
    md_seed = md_seed * 747796405u + 2891336453u + (uint32_t)v->note * 2654435761u;
    s->rng = md_seed ^ (part << 24) ^ (vi << 16);
    {   /* breath and bow: the first after 85 to 115% of the longest (the note's seed; here, not in md_setup, so a
         * legato note goes on with the breath it is on) */
        float longest, gap;
        md_art(s->model, &longest, &gap);
        s->bnext = longest * (1.0f + 0.15f * ((float)(md_seed >> 22) * (2.0f / 1023.0f) - 1.0f));
        s->bat = -1.0f;
        s->ev = 1.0f;
    }
    for (j = 0; j < s->np; j++) {                     /* every partial from a phase of its own; nothing sounding yet */
        s->ph[j] = (uint32_t)(int64_t)(md_rand(&s->rng) * 2147483647.0f) * 2u;   /* (through int64_t: a negative
                                                  * float to an unsigned is undefined in C, and 2^31 overflows int32_t) */
        s->amp[j] = 0.0f;
        s->shim[j] = s->shim1[j] = 0.0f;
        s->fj[j] = s->fj1[j] = 0.0f;
    }
    for (j = 0; j < MD_NB; j++)
        s->nlev[j] = 0.0f;
    s->vibph = md_rand(&s->rng) * 3.14159265f;
    s->vibhz = MD_MODEL[s->model].vib_hz > 0.0f ? MD_MODEL[s->model].vib_hz : 5.5f;
    s->wander = s->wv = 0.0f;
    s->flph = md_rand(&s->rng) * 3.14159265f;
}

/* where t (ms) falls on the time line: the segment (i - 1 .. i) and the way along it; past the end i = MD_NT and
 * past: the seconds after the last point */
typedef struct { int i; float fr, past; } md_at_t;
static md_at_t md_at(float tms)
{
    md_at_t a = {MD_NT, 0.0f, 0.0f};
    int i;
    if (tms >= (float)MD_T_MS[MD_NT - 1]) {
        a.past = (tms - (float)MD_T_MS[MD_NT - 1]) * 0.001f;
        return a;
    }
    for (i = 1; i < MD_NT; i++)
        if (tms < (float)MD_T_MS[i])
            break;
    a.i = i;
    a.fr = (tms - (float)MD_T_MS[i - 1]) / (float)(MD_T_MS[i] - MD_T_MS[i - 1]);
    return a;
}
/* a time line's value there: the measured points, then held or dying at the tail's rate (dB/s) */
static inline float md_line(const float *pts, float tail, md_at_t a, int hold)
{
    if (a.i >= MD_NT)
        return pts[MD_NT - 1] + (hold ? 0.0f : tail * a.past);
    return pts[a.i - 1] + (pts[a.i] - pts[a.i - 1]) * a.fr;
}
/* the layers' morph at dynamics d (dB), each layer's value given: between two layers, linear; below the softest,
 * on along the softest-to-loudest difference (darker still), at most 30 dB; one layer (or layers within 6 dB): a tilt
 * of 9 dB an octave of the partial's number, per unit of d below it */
/* the random drifts (wander, shimmer, a section's players apart): white noise through two one-poles, a, a (12 dB an
 * octave above: a smooth drift, no rough edge of sidebands around the partials); the 1/e time of its correlation that
 * of one one-pole at hz (as measured), its spread sd */
static inline float md_lp2_a(float hz, float dt) { return 1.0f - expf(-6.28318531f * 2.146f * hz * dt); }
static inline float md_lp2_in(float a, float sd)   /* the white noise's spread for sd out */
{
    const float b = 1.0f - a, b2 = b * b, q = 1.0f - b2;
    return sd * sqrtf(q * q * q / (a * a * a * a * (1.0f + b2)));
}
static inline float md_lp2(float *y1, float *y2, float x, float a)
{
    *y1 += (x - *y1) * a;
    *y2 += (*y1 - *y2) * a;
    return *y2;
}
static inline float md_morph(const md_voice_t *s, const float *val, float d, int k)
{
    int l;
    if (s->nl == 1)
        return val[0] + (d < 1.0f ? 9.0f * log2f((float)(k + 1)) * (d - 1.0f) : 0.0f);
    if (d >= s->dyn[s->nl - 1])
        return val[s->nl - 1];
    if (d <= s->dyn[0]) {
        /* (layers measured nearly as loud, under 6 dB apart, say nothing of how it darkens: the one-layer tilt) */
        const float span = s->dyn[s->nl - 1] - s->dyn[0];
        const float sl = span >= 0.15f ? (val[s->nl - 1] - val[0]) / span : 9.0f * log2f((float)(k + 1));
        float x = sl > 0.0f ? sl * (d - s->dyn[0]) : 0.0f;
        return val[0] + (x < -30.0f ? -30.0f : x);
    }
    for (l = 1; l < s->nl; l++)
        if (d <= s->dyn[l])
            break;
    return val[l - 1] + (val[l] - val[l - 1]) * (d - s->dyn[l - 1]) / (s->dyn[l] - s->dyn[l - 1]);
}

static void model_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const uint32_t part = (uint32_t)(t - trk) % NPART, vi = (uint32_t)(v - t->v) % NVOICE;
    md_voice_t *s = &md_vs[part][vi];
    const md_model_t *md = &MD_MODEL[s->model % MD_NMODEL];
    const int16_t *p = t->p;
    const int hold = s->kind == MD_SUSTAIN || s->kind == MD_ROLL;
    const float dt = (float)n / (float)FS;
    md_at_t at;
    float ftarget = (float)m->inc * ((float)FS / 4294967296.0f), envl = (float)m->envq15 * (1.0f / 32767.0f);
    float d, cents, bright = (float)p[P_E1] * (6.0f / 64.0f), noise_db, shim_k, fc, fmax = (float)FS * 0.45f;
    float a0[MD_MAXP], a1[MD_MAXP], val[MD_MAXL], nl0[MD_NB], nl1[MD_NB];
    float ev0 = 1.0f, ev1 = 1.0f, bownoise = 0.0f;   /* (breath and bow: the level over the block; the bow's noise, dB) */
    uint32_t inc[MD_MAXP];
    int j, l, b;
    uint32_t i;
    {   /* legato (voice.c's mono_play: a new note, the same envelope, no note-on): the new note's own partials and
         * noise, from the recordings around it, as a note-on's; its time line, phases and levels go on (no new
         * attack), so the old note's sound becomes the new one's over the block, and a partial the new note has
         * that the old didn't comes in from silence (before 17 November 2026 the first note's tables stayed: a
         * leap played the first note's timbre at the new pitch) */
        const float want = (float)v->note + 12.0f * (float)p[P_E6];
        if (want != s->note
#ifdef EN_HOST
            && !md_legato_off
#endif
        ) {
            const int np0 = s->np;
            md_setup(s, s->model, want, 1);
            s->note = want;
            for (j = np0; j < s->np; j++) {
                s->ph[j] = (uint32_t)(int64_t)(md_rand(&s->rng) * 2147483647.0f) * 2u;
                s->amp[j] = 0.0f;
                s->shim[j] = s->shim1[j] = 0.0f;
                s->fj[j] = s->fj1[j] = 0.0f;
            }
#ifdef EN_HOST
            md_legatos++;
#endif
        }
    }
    if (s->t <= 0.0f && hold) {   /* (its first block: this block's ATK step, esync_coef's, is the track's now) */
        /* a bowed or blown one under a slow attack is a swell from nothing, not the recording's attack played
         * quietly: its time line starts as far in as the attack lasts (ATK 0, the voice's own: about 1 ms) */
        const uint32_t k = esync_k[(uint32_t)(t - trk) % NTRK][0];
        const float a = k ? (float)(1u << 24) / (float)k * (float)CTL / (float)FS : 0.0f;
        s->line0 = a < 4.0f ? a : 4.0f;
    }
    {   /* breath and bow (md_art): this block's level, from where the last left it (ev0) to ev1 */
        float longest, gap;
        const int art = md_art(s->model, &longest, &gap);
        ev0 = s->ev;
        if (art && v->gate && s->bat < 0.0f && s->t >= s->bnext) {
            s->bat = s->t;
#ifdef EN_HOST
            if (art == MD_ART_BREATH)
                md_breaths++;
            else
                md_bows++;
#endif
        }
        if (art && s->bat >= 0.0f) {
            const float x = s->t - s->bat + dt, jit = 1.0f + 0.15f * sinf(s->bnext * 12.9898f + (float)vi);
            if (art == MD_ART_BREATH) {
                if (x < 0.04f)
                    ev1 = 1.0f - x / 0.04f;
                else if (x < 0.04f + gap || !v->gate)   /* (let go in the gap: the note is over, not tongued again) */
                    ev1 = 0.0f;
                else {                           /* tongued again: the time line (the recorded attack) from the start */
                    s->t = 0.0f;
                    s->line0 = 0.0f;
                    s->bat = -1.0f;
                    s->bnext = longest * jit;
                    ev1 = 1.0f;
                }
            } else {
                const float y = x / (2.0f * gap);
                if (y >= 1.0f) {
                    s->bat = -1.0f;
                    s->bnext = s->t + longest * jit;
                } else {
                    ev1 = 1.0f - (md->section ? 0.25f : 0.5f) * sinf(3.14159265f * y);
                    bownoise = 6.0f * sinf(3.14159265f * y);
                }
            }
        }
        s->ev = ev1;
    }
    at = md_at((s->t + s->line0) * 1000.0f);
    if (ftarget < 10.0f)
        ftarget = 10.0f;
    ftarget *= powf(2.0f, (float)p[P_E6]);            /* (OCT) */
    if (s->f <= 0.0f || md_x_glide[part] <= 0.0f)     /* glide: the Lead's, from note to note (legato) */
        s->f = ftarget;
    else
        s->f += (ftarget - s->f) * (1.0f - expf(-dt / (md_x_glide[part] * 0.001f)));
    /* how hard: the velocity (the Lead's key velocity too), DYN's depth; bowed and blown, also the envelope's level */
    d = s->dyn_vel * md_x_vel[part];
    if (hold)
        d *= sqrtf(envl > 0.0f ? envl : 0.0f);
    d = 1.0f + (d - 1.0f) * (float)p[P_E5] / 64.0f;
    if (d < 0.0f)
        d = 0.0f;
    /* the pitch: vibrato (the Lead's knob: 40 as recorded), wander; in cents */
    {
        float depth = md->vib_ct, ramp = 1.0f, vk = md_x_vib[part];
        if (vk >= 0.0f)
            depth = md->vib_ct > 0.0f ? md->vib_ct * vk / 40.0f : (vk > 40.0f ? (vk - 40.0f) * 0.5f : 0.0f);
        if (s->t < md->vib_on)
            ramp = 0.0f;
        else if (s->t < md->vib_on + 0.3f)
            ramp = (s->t - md->vib_on) / 0.3f;
        s->vibph += 6.28318531f * s->vibhz * dt;
        if (s->vibph > 6.28318531f) {
            s->vibph -= 6.28318531f;
            s->vibhz = (md->vib_hz > 0.0f ? md->vib_hz : 5.5f) * (1.0f + 0.04f * md_rand(&s->rng));
        }
        {   /* wander: a slow drift (about 3 Hz wide) of the measured spread */
            const float a = md_lp2_a(3.0f, dt);
            /* (a section's measured wander is its players apart, not the pitch of them all: each partial's own, below) */
            md_lp2(&s->wv, &s->wander, md_gauss(&s->rng) * md_lp2_in(a, md->section ? 0.0f : md->wander_ct), a);
        }
        cents = depth * ramp * sinf(s->vibph) + s->wander;
    }
    {
        const float fl = md->flutter_db * (hold ? 1.0f : 0.0f);
        s->flph += 6.28318531f * (md->flutter_hz > 0.0f ? md->flutter_hz : 6.0f) * dt;
        if (s->flph > 6.28318531f)
            s->flph -= 6.28318531f;
        noise_db = fl * sinf(s->flph);                /* (the flutter, on partials and noise alike) */
    }
    /* the Tone: a 24 dB an octave low-pass on the voice (as the synth's two filters: the partials, the noise and the
     * note's onset alike), 6 kHz at the knob's middle (a little dark), its square either way (the Sequence's knob:
     * about 130 Hz .. open; the Lead's: 375 Hz .. open) */
    fc = md_x_tone[part] > 0.0f ? 6000.0f * md_x_tone[part] * md_x_tone[part] : 0.0f;
    if (fc > fmax)
        fc = fmax;
    shim_k = md_lp2_a(md->shimmer_hz > 0.0f ? md->shimmer_hz : 4.0f, dt);
    {
        const float fnow = s->f * powf(2.0f, cents / 1200.0f), sh = md->shimmer_db * (float)p[P_E4] / 64.0f;
        const float shs = md_lp2_in(shim_k, sh), fjs = md_lp2_in(shim_k, md->section ? fminf(md->wander_ct, 12.0f) : 0.0f);
        for (j = 0; j < s->np; j++) {
            float dbv, f;
            for (l = 0; l < s->nl; l++)
                val[l] = md_line(s->pdb[l][j], s->ptail[l][j], at, hold);
            dbv = md_morph(s, val, d, j);
            f = fnow * s->ratio[j] * (s->fj[j] != 0.0f ? powf(2.0f, s->fj[j] / 1200.0f) : 1.0f);
            inc[j] = (uint32_t)(f * (4294967296.0f / (float)FS));
            a0[j] = s->amp[j];
            if (dbv < -150.0f || f >= fmax) {
                a1[j] = s->amp[j] = 0.0f;
                continue;
            }
            if (hold) {                               /* each partial's own shimmer; a section's players apart */
                md_lp2(&s->shim1[j], &s->shim[j], md_gauss(&s->rng) * shs, shim_k);
                if (fjs > 0.0f)
                    md_lp2(&s->fj1[j], &s->fj[j], md_gauss(&s->rng) * fjs, shim_k);
            }
            dbv += s->shim[j] + noise_db + bright * log2f((float)(j + 1));
            if (s->harmonic)                          /* vibrato and bends move the partial through the body */
                dbv += md_body(md, f) - md_body(md, s->f * s->ratio[j]);
            a1[j] = powf(10.0f, dbv / 20.0f) * (f > fmax * 0.9f ? (fmax - f) / (fmax * 0.1f) : 1.0f);
            s->amp[j] = a1[j];
        }
    }
    for (b = 0; b < MD_NB; b++) {                     /* the noise bands' levels (NOISE: 64 as measured) */
        float dbv;
        for (l = 0; l < s->nl; l++)
            val[l] = md_line(s->ndb[l][b], s->ntail[l][b], at, hold);
        dbv = md_morph(s, val, d, 0) + noise_db + bownoise + 20.0f * log10f((float)p[P_E2] / 64.0f + 1e-4f);
        nl0[b] = s->nlev[b];
        nl1[b] = dbv > -140.0f ? powf(10.0f, dbv / 20.0f) * md_ngain[b] : 0.0f;
        s->nlev[b] = nl1[b];
    }
    {
        const float kq = md_nk;
        const float tg = fc > 0.0f ? tanf(3.14159265f * fc / (float)FS) : 0.0f;
        static const float TK[2] = {1.8477591f, 0.76536686f};   /* (a fourth-order Butterworth: its two 1/Q) */
        int on[MD_NB];
        for (b = 0; b < MD_NB; b++)
            on[b] = nl0[b] > 0.0f || nl1[b] > 0.0f;
        for (i = 0; i < n; i++) {
            const float fr = (float)i / (float)n;
            const float amp = (float)amp_at(m, i) * (1.0f / 32768.0f);
            float x = 0.0f;
            for (j = 0; j < s->np; j++) {
                if (a0[j] == 0.0f && a1[j] == 0.0f)
                    continue;
                x += md_sin(s->ph[j]) * (a0[j] + (a1[j] - a0[j]) * fr);
                s->ph[j] += inc[j];
            }
            for (b = 0; b < MD_NB; b++) {             /* two TPT state-variable band-passes, unit gain at the centre */
                const float g = md_ng[b], a1c = 1.0f / (1.0f + g * (g + kq));
                float y;
                int q;
                if (!on[b])
                    continue;
                y = md_rand(&s->rng);                 /* (each band its own noise: their powers add) */
                for (q = 0; q < 4; q += 2) {
                    const float hp = (y - (kq + g) * s->nst[b][q] - s->nst[b][q + 1]) * a1c;
                    const float bp = g * hp + s->nst[b][q], lp = g * bp + s->nst[b][q + 1];
                    s->nst[b][q] = g * hp + bp;
                    s->nst[b][q + 1] = g * bp + lp;
                    y = bp * kq;
                }
                x += y * (nl0[b] + (nl1[b] - nl0[b]) * fr);
            }
            x *= amp * (ev0 + (ev1 - ev0) * fr);     /* (the envelope's onset, too, through the Tone; a breath, a bow) */
            if (tg > 0.0f) {
                int q;
                for (q = 0; q < 2; q++) {             /* TPT state-variable low-passes */
                    const float hp = (x - (TK[q] + tg) * s->tz[q][0] - s->tz[q][1]) / (1.0f + tg * (tg + TK[q]));
                    const float bp = tg * hp + s->tz[q][0], lp = tg * bp + s->tz[q][1];
                    s->tz[q][0] = tg * hp + bp;
                    s->tz[q][1] = tg * bp + lp;
                    x = lp;
                }
            }
            out[i] += (int32_t)(x * 0.25f * 32767.0f * ((float)VOICE_FS / 32768.0f) * 2.0f);
        }
        for (b = 0; b < 2; b++)
            if (fabsf(s->tz[b][0]) < 1e-20f && fabsf(s->tz[b][1]) < 1e-20f)
                s->tz[b][0] = s->tz[b][1] = 0.0f;
        for (b = 0; b < MD_NB; b++)
            if (fabsf(s->nst[b][0]) < 1e-20f && fabsf(s->nst[b][1]) < 1e-20f && fabsf(s->nst[b][2]) < 1e-20f && fabsf(s->nst[b][3]) < 1e-20f)
                s->nst[b][0] = s->nst[b][1] = s->nst[b][2] = s->nst[b][3] = 0.0f;
    }
    s->t += dt;
}

static const char *const N_MD_MODEL[MD_NMODEL] = MD_MODEL_NAMES;
#include "model_presets.h"
static const engine_t ENG_MODEL = {
    "MODEL", {"MDL", "-"},
    {
        {"MODEL", F_ENUM, 0, MD_NMODEL - 1, 0, N_MD_MODEL, 0},
        {"BRIGHT", F_INT, -64, 63, 0, 0, 0},
        {"NOISE", F_PCT, 0, 127, 64, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"SHIMMER", F_PCT, 0, 127, 64, 0, 0},
        {"DYN", F_PCT, 0, 127, 64, 0, 0},
        {"OCT", F_INT, -2, 2, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    MODEL_PRESETS, sizeof(MODEL_PRESETS) / sizeof(MODEL_PRESETS[0]), -1, model_note_on, model_render,
    0x8410, {P_E1, P_E2, P_E4, P_REL},
};
