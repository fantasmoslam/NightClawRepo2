/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: designed creatures (the SAURUS tab's Creatures, stage 1, 5 December 2026), the engine's side.
 *
 * The registry: every designed creature the app knows by name (its .saurus file's), each with its rendered takes
 * (copied in by the app from its render or its cache; none: not rendered, or missing, and silent). Each scene's three
 * creature slots (its own creature, Creature 2, Creature 3) may each hold one in place of its legacy creature; amb.c
 * plays it (en_desktop_designed). A project keeps them by name (v15, its "NCSD" part: after the octaves' part, the scene
 * count, then each scene's three slots, each a name's length and the name, UTF-8, length 0 the legacy creature); a name
 * the app doesn't have shows as missing and stays silent.
 *
 * Audition: a take played on its own, outside the scene (no distance, reverb or Call tone), through the master level.
 *
 * The designer's offline work for the app (pc_sd_*, desktop/saurus/sd.h): its designs and audio by handle, the
 * importer, the throat and noise, the render (one at a time, in the app's background, its progress and cancel here).
 * Included by pc_engine.c. */
#include "saurus/sd.h"
_Static_assert(PT_NCALL == 43, "sd_dsp.c's SD_THROATS: the legacy creatures the throat offers");
#define DES_MAX 128                               /* (designed creatures the registry holds) */
typedef struct { char name[SD_NAME]; en_designed_t e; float *buf[SD_TAKES]; } des_entry;
static des_entry des_tab[DES_MAX];
static int des_count;
static int16_t des_of[NPIECES][3];                /* (each scene's slots' designed creature, -1: its legacy one) */
static const float *aud_x;                        /* (the take auditioned, its length and place; -1 its creature none) */
static int32_t aud_n, aud_pos;
static int aud_id = -1;

static int name_eq(const char *a, const char *b)  /* (as Windows names files: ASCII letters in either case alike) */
{
    for (; *a && *b; a++, b++) {
        const char x = (char)(*a >= 'A' && *a <= 'Z' ? *a + 32 : *a), y = (char)(*b >= 'A' && *b <= 'Z' ? *b + 32 : *b);
        if (x != y) return 0;
    }
    return *a == *b;
}
static int des_find(const char *name)
{
    int i;
    for (i = 0; i < des_count; i++) if (name_eq(des_tab[i].name, name)) return i;
    return -1;
}
static int des_add(const char *name)              /* (its id, the one it has if known; -1: a bad name, or full) */
{
    int i = des_find(name);
    if (i >= 0) return i;
    if (!sd_name_ok(name) || des_count >= DES_MAX) return -1;
    i = des_count++;
    memset(&des_tab[i], 0, sizeof des_tab[i]);
    strcpy(des_tab[i].name, name);
    des_tab[i].e.id = i, des_tab[i].e.last = -1;
    return i;
}
static void apply_designed(void)
{
    int s;
    for (s = 0; s < 3; s++) {
        const int id = des_of[proj.piece][s];
        en_desktop_designed(s, id >= 0 && id < des_count ? &des_tab[id].e : 0);
    }
}
static void designed_clear(void) { memset(des_of, -1, sizeof des_of); }
static void designed_piece_clear(int piece) { des_of[piece][0] = des_of[piece][1] = des_of[piece][2] = -1; }
static void designed_cast_clear(void) { int i; for (i = 0; i < NPIECES; i++) des_of[i][1] = des_of[i][2] = -1; apply_designed(); }
static void designed_slot_legacy(int slot) { if (slot >= 0 && slot < 3 && des_of[proj.piece][slot] >= 0) des_of[proj.piece][slot] = -1, apply_designed(); }
API int pc_des_count(void) { return des_count; }
API int pc_des_register(const char *utf8_name) { int id; pc_lock(); id = des_add(utf8_name); pc_unlock(); return id; }
API int pc_des_name(int id, char *out, int cap)   /* (UTF-8; its length) */
{
    int n;
    if (id < 0 || id >= des_count || cap < 1) return -1;
    n = (int)strlen(des_tab[id].name);
    if (n >= cap) n = cap - 1;
    memcpy(out, des_tab[id].name, (size_t)n);
    out[n] = 0;
    return n;
}
API int pc_des_takes(int id) { return id >= 0 && id < des_count ? des_tab[id].e.n : 0; }
API int pc_des_take_length(int id, int t) { return id >= 0 && id < des_count && t >= 0 && t < des_tab[id].e.n ? (int)des_tab[id].e.len[t] : 0; }
static void des_free_takes(des_entry *d)
{
    int t;
    en_desktop_designed_drop(&d->e);              /* (under the lock: nothing of them plays on) */
    if (aud_id == d->e.id) aud_x = 0, aud_id = -1;
    for (t = 0; t < SD_TAKES; t++) {
        free(d->buf[t]);
        d->buf[t] = 0, d->e.take[t] = 0, d->e.len[t] = 0;
    }
    d->e.n = 0, d->e.last = -1;
}
API void pc_des_clear(int id) { if (id < 0 || id >= des_count) return; pc_lock(); des_free_takes(&des_tab[id]); pc_unlock(); }
/* take t of it (0 .. its count: the next, or one again); n samples, at most 30 s. 0 good */
API int pc_des_set_take(int id, int t, const float *x, int n)
{
    des_entry *d;
    float *b;
    if (id < 0 || id >= des_count || t < 0 || t >= SD_TAKES || n <= 0 || n > SD_MAX || !x) return -1;
    d = &des_tab[id];
    if (t > d->e.n) return -1;
    if (!(b = (float *)malloc(sizeof(float) * (size_t)n))) return -1;
    memcpy(b, x, sizeof(float) * (size_t)n);
    pc_lock();
    en_desktop_designed_drop(&d->e);
    if (aud_id == id) aud_x = 0, aud_id = -1;
    free(d->buf[t]);
    d->buf[t] = b, d->e.take[t] = b, d->e.len[t] = (uint32_t)n;
    if (t == d->e.n) d->e.n++;
    d->e.last = -1;
    pc_unlock();
    return 0;
}
/* the slots: 0 the scene's creature, 1 Creature 2, 2 Creature 3; -1 its legacy creature */
API int pc_des_slot_get(int slot) { return slot >= 0 && slot < 3 ? des_of[proj.piece][slot] : -1; }
API int pc_des_scene_slot(int scene, int slot) { return scene >= 0 && scene < NPIECES && slot >= 0 && slot < 3 ? des_of[scene][slot] : -1; }
API void pc_des_slot_set(int slot, int id)
{
    if (slot < 0 || slot > 2 || id < -1 || id >= des_count) return;
    pc_lock();
    if (id >= 0 && slot > 0) {                    /* (a designed Creature 2 or 3: no legacy one under it) */
        if (cast[proj.piece][slot - 1] >= 0) saurus_set_own(4 + slot);
        cast[proj.piece][slot - 1] = -1;
        apply_cast();
    }
    des_of[proj.piece][slot] = (int16_t)id;
    apply_designed();
    pc_unlock();
}
/* Audition: take t of it, on its own (-1 t: one at random, never the last); stop: id -1 */
API void pc_des_audition(int id, int t)
{
    pc_lock();
    aud_x = 0, aud_id = -1;
    if (id >= 0 && id < des_count && des_tab[id].e.n > 0) {
        en_designed_t *e = &des_tab[id].e;
        if (t < 0 || t >= e->n) {
            static uint32_t r = 0x6A09E667u;
            r ^= r << 13, r ^= r >> 17, r ^= r << 5;
            t = e->n == 1 ? 0 : (int)(r % (uint32_t)e->n);
            if (e->n > 1 && t == e->last) t = (t + 1) % e->n;
            e->last = t;
        }
        aud_x = e->take[t], aud_n = (int32_t)e->len[t], aud_pos = 0, aud_id = id;
    }
    pc_unlock();
}
API int pc_des_auditioning(void) { return aud_x ? aud_id : -1; }
extern volatile uint32_t en_des_calls, en_des_over;
API int pc_des_calls(int over) { return (int)(over ? en_des_over : en_des_calls); }   /* (the self-test's: designed calls begun; over: begun over one sounding) */
static void audition_mix(float *out, int n)       /* (pc_render, the lock held: added in after the scene) */
{
    const float g = (float)master_gain * (1.0f / 4096.0f);
    int j;
    for (j = 0; j < n && aud_x; j++) {
        float l = out[2 * j] + aud_x[aud_pos] * g, r = out[2 * j + 1] + aud_x[aud_pos] * g;
        out[2 * j] = l > 1.0f ? 1.0f : l < -1.0f ? -1.0f : l;
        out[2 * j + 1] = r > 1.0f ? 1.0f : r < -1.0f ? -1.0f : r;
        if (++aud_pos >= aud_n) aud_x = 0, aud_id = -1;
    }
}

/* ---- the project's part (v15) ---- */
typedef struct { char name[NPIECES][3][SD_NAME]; } des_read_t;
static int des_size(void)
{
    int i, s, n = 8;
    for (i = 0; i < NPIECES; i++)
        for (s = 0; s < 3; s++) n += 4 + (des_of[i][s] >= 0 ? (int)strlen(des_tab[des_of[i][s]].name) : 0);
    return n;
}
static void des_write(uint8_t *d)
{
    int i, s;
    memcpy(d, "NCSD", 4), d += 4;
    w32(&d, NPIECES);
    for (i = 0; i < NPIECES; i++)
        for (s = 0; s < 3; s++) {
            const char *nm = des_of[i][s] >= 0 ? des_tab[des_of[i][s]].name : "";
            const uint32_t n = (uint32_t)strlen(nm);
            w32(&d, n);
            memcpy(d, nm, n), d += n;
        }
}
static int des_parse(const uint8_t *d, int len, int ns, des_read_t *out)   /* (checked whole: 0 good; ns: the file's
                                                  * scenes, 30 before v16; the scenes it hasn't, their legacy creatures) */
{
    const uint8_t *e = d + len;
    int i, s;
    if (ns > NPIECES || len < 8 || memcmp(d, "NCSD", 4) || r32(d + 4) != (uint32_t)ns) return -1;
    d += 8;
    memset(out, 0, sizeof *out);
    for (i = 0; i < ns; i++)
        for (s = 0; s < 3; s++) {
            uint32_t n;
            if (e - d < 4 || (n = r32(d)) >= SD_NAME || (uint32_t)(e - d - 4) < n) return -1;
            memcpy(out->name[i][s], d + 4, n);
            out->name[i][s][n] = 0;
            if (n && (memchr(out->name[i][s], 0, n) || !sd_name_ok(out->name[i][s]))) return -1;
            d += 4 + n;
        }
    return d == e ? 0 : -1;
}
static void des_apply(const des_read_t *in)       /* (the lock held; 0: a project before v15, every slot its legacy one) */
{
    int i, s;
    designed_clear();
    if (in)
        for (i = 0; i < NPIECES; i++)
            for (s = 0; s < 3; s++)
                if (in->name[i][s][0]) des_of[i][s] = (int16_t)des_add(in->name[i][s]);   /* (a new name: known now, no
                                                                                          * takes: missing until the app
                                                                                          * finds its file) */
    apply_designed();
}

/* ---- the designer's offline work, for the app ---- */
#ifdef _WIN32
static CRITICAL_SECTION sd_guard;
static int sd_guard_ready;
static void sd_lock(void) { if (!sd_guard_ready) { InitializeCriticalSection(&sd_guard); sd_guard_ready = 1; } EnterCriticalSection(&sd_guard); }
static void sd_unlock(void) { LeaveCriticalSection(&sd_guard); }
#else
static void sd_lock(void) {}
static void sd_unlock(void) {}
#endif
#define SD_HANDLES 512
static sd_audio sd_aud[SD_HANDLES];
static uint8_t sd_aud_used[SD_HANDLES];
static sd_design *sd_des[64];
static sd_job sd_job_now;
static int sd_aud_keep(sd_audio *a)               /* (a handle for it; -1: none left, freed) */
{
    int i;
    sd_lock();
    for (i = 0; i < SD_HANDLES && sd_aud_used[i]; i++) {}
    if (i < SD_HANDLES) sd_aud[i] = *a, sd_aud_used[i] = 1;
    sd_unlock();
    if (i == SD_HANDLES) { sd_audio_free(a); return -1; }
    return i;
}
static sd_audio *sd_aud_of(int h) { return h >= 0 && h < SD_HANDLES && sd_aud_used[h] ? &sd_aud[h] : 0; }
static sd_design *sd_des_of(int h) { return h >= 0 && h < 64 ? sd_des[h] : 0; }
static void designer_init(void)
{
#ifdef _WIN32
    HMODULE self = 0;
    if (!sd_guard_ready) InitializeCriticalSection(&sd_guard), sd_guard_ready = 1;
    wchar_t w[1024];
    char u[1024];
    DWORD n;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(void *)designer_init, &self) &&
        (n = GetModuleFileNameW(self, w, 1000)) > 0 && n < 1000) {
        wchar_t *slash = wcsrchr(w, L'\\');
        if (slash) {
            wcscpy(slash + 1, L"nightclaw-throat.dll");
            if (WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, 0, 0)) sd_throat_module(u);
        }
    }
#endif
}
API void pc_sd_throat_module(const char *utf8_path) { sd_throat_module(utf8_path); }   /* (the tests'; the app finds its own) */
/* designs */
API int pc_sd_new(void)
{
    int h;
    sd_lock();
    for (h = 0; h < 64 && sd_des[h]; h++) {}
    if (h < 64 && (sd_des[h] = (sd_design *)malloc(sizeof(sd_design)))) sd_design_init(sd_des[h]);
    else h = -1;
    sd_unlock();
    return h;
}
API void pc_sd_free(int h) { sd_lock(); if (sd_des_of(h)) { free(sd_des[h]); sd_des[h] = 0; } sd_unlock(); }
API int pc_sd_parse(int h, const char *text, int n) { sd_design *d = sd_des_of(h); return d && text && n >= 0 ? sd_parse(d, text, n) : -1; }
API int pc_sd_write(int h, char *out, int cap) { sd_design *d = sd_des_of(h); return d ? sd_write(d, cap > 0 ? out : 0, cap) : -1; }
API int pc_sd_get(int h, int layer, int f) { sd_design *d = sd_des_of(h); return d ? sd_get(d, layer, f) : 0; }
API int pc_sd_set(int h, int layer, int f, int v) { sd_design *d = sd_des_of(h); return d ? sd_set(d, layer, f, v) : 0; }
API int pc_sd_field_min(int layer, int f) { return sd_field_min(layer, f); }
API int pc_sd_field_max(int layer, int f) { return sd_field_max(layer, f); }
API int pc_sd_field_default(int layer, int f) { return sd_field_default(layer, f); }
/* the strings: 0 the name, 1 a layer's file, 2 its checksum; set: 0 good, -1 refused */
API int pc_sd_str_get(int h, int which, int layer, char *out, int cap)
{
    sd_design *d = sd_des_of(h);
    const char *s;
    int n;
    if (!d || cap < 1 || (which && (layer < 0 || layer >= SD_LAYERS))) return -1;
    s = which == 0 ? d->name : which == 1 ? d->l[layer].file : d->l[layer].sum;
    n = (int)strlen(s);
    if (n >= cap) n = cap - 1;
    memcpy(out, s, (size_t)n);
    out[n] = 0;
    return n;
}
API int pc_sd_str_set(int h, int which, int layer, const char *s)
{
    sd_design *d = sd_des_of(h);
    char t[SD_FILE + 64];
    size_t n;
    if (!d || !s || (which && (layer < 0 || layer >= SD_LAYERS)) || (n = strlen(s)) >= SD_FILE) return -1;
    if (which == 0) {
        if (!sd_name_ok(s)) return -1;
        strcpy(d->name, s);
        return 0;
    }
    if (which == 2) {
        size_t i;
        if (n != 16 && n != 0) return -1;
        for (i = 0; i < n; i++) if (!strchr("0123456789abcdef", s[i])) return -1;
        strcpy(d->l[layer].sum, s);
        return 0;
    }
    /* (a file: checked as a file read back would be) */
    snprintf(t, sizeof t, "NightClaw SAURUS creature 1\nname x\nlayer 1\nfile %s\nend\n", s);
    {
        sd_design probe;
        if (n && sd_parse(&probe, t, (int)strlen(t))) return -1;
    }
    strcpy(d->l[layer].file, s);
    return 0;
}
API int pc_sd_curve_count(int h, int c) { sd_design *d = sd_des_of(h); return d && c >= 0 && c < SD_CURVES ? d->cv[c].n : 0; }
API int pc_sd_curve_point(int h, int c, int i, int field)   /* (field 0 its time, ms; 1 its value; 2 1: glide) */
{
    sd_design *d = sd_des_of(h);
    if (!d || c < 0 || c >= SD_CURVES || i < 0 || i >= d->cv[c].n) return 0;
    return field == 0 ? d->cv[c].p[i].t : field == 1 ? d->cv[c].p[i].v : d->cv[c].p[i].glide;
}
API int pc_sd_curve_set(int h, int c, int n, const int *t, const int *v, const int *glide)
{
    sd_design *d = sd_des_of(h);
    sd_point p[SD_POINTS];
    int i;
    if (!d || n < 0 || n > SD_POINTS) return -1;
    for (i = 0; i < n; i++) p[i].t = t[i], p[i].v = v[i], p[i].glide = (uint8_t)(glide[i] ? 1 : 0);
    return sd_curve_set(d, c, n, p);
}
API double pc_sd_curve_at(int h, int c, double ms) { sd_design *d = sd_des_of(h); return d && c >= 0 && c < SD_CURVES ? sd_curve_at(&d->cv[c], c, ms) : 0.0; }
API int pc_sd_curve_min(int c) { return sd_curve_min(c); }
API int pc_sd_curve_max(int c) { return sd_curve_max(c); }
API int pc_sd_curve_neutral(int c) { return sd_curve_neutral(c); }
/* audio */
API int pc_sd_decode(const void *data, int n, int channel, int *info)   /* (info: rate, channels, frames, format) */
{
    sd_audio a;
    sd_info in = {0, 0, 0, 0};
    int rc = sd_decode(data, n, channel, 20 * 60, &a, &in);   /* (a source at most 20 minutes) */
    if (info) info[0] = in.rate, info[1] = in.channels, info[2] = (int)(in.frames > 0x7fffffff ? 0x7fffffff : in.frames), info[3] = in.format;
    if (rc) return rc == -2 ? -2 : -1;
    return sd_aud_keep(&a);
}
API int pc_sd_from(const float *x, int n)          /* (44.1 kHz mono floats: a mic take as recorded) */
{
    sd_audio a;
    if (!x || n <= 0) return -1;
    if (!(a.x = (float *)malloc(sizeof(float) * (size_t)n))) return -1;
    memcpy(a.x, x, sizeof(float) * (size_t)n);
    a.n = n;
    return sd_aud_keep(&a);
}
API int pc_sd_noise(int color, int ms, int seed) { sd_audio a; return sd_noise(color, ms, (uint32_t)seed, &a) ? -1 : sd_aud_keep(&a); }
API int pc_sd_throat(int creature, int note, int hold_ms, int len_ms)
{
    sd_audio a;
    int rc;
    sd_lock();                                    /* (the throat's module: one render at a time) */
    rc = sd_throat(creature, note, hold_ms, len_ms, &a);
    sd_unlock();
    return rc ? (rc == -2 ? -2 : -1) : sd_aud_keep(&a);
}
API int pc_sd_length(int h) { sd_audio *a = sd_aud_of(h); return a ? a->n : 0; }
API int pc_sd_copy(int h, int from, float *out, int n)   /* (samples from, as many as there are of n; how many) */
{
    sd_audio *a = sd_aud_of(h);
    if (!a || from < 0 || n < 0 || from > a->n) return 0;
    if (n > a->n - from) n = a->n - from;
    memcpy(out, a->x + from, sizeof(float) * (size_t)n);
    return n;
}
API void pc_sd_peaks(int h, int from, int to, int cols, float *minmax) { sd_audio *a = sd_aud_of(h); if (a && cols > 0) sd_peaks(a->x, a->n, from, to, cols, minmax); }
API int pc_sd_onsets(int h, int *out, int max) { sd_audio *a = sd_aud_of(h); return a ? sd_onsets(a->x, a->n, out, max) : 0; }
API void pc_sd_audio_free(int h)
{
    sd_lock();
    if (sd_aud_of(h)) sd_audio_free(&sd_aud[h]), sd_aud_used[h] = 0;
    sd_unlock();
}
API long long pc_sd_checksum(const void *p, int n) { return (long long)sd_checksum(p, n); }
/* the render: design h from sources src[4] (handles, -1 none) into takes out[8] (handles, -1 none); the takes made, or
 * sd_render's -1 bad, -2 memory, -3 cancelled. One at a time, in the app's background; progress 0..1000 */
API int pc_sd_render(int h, const int *src, int *out)
{
    sd_design d;
    sd_audio s[SD_LAYERS], o[SD_TAKES];
    int l, t, rc;
    sd_design *dp = sd_des_of(h);
    for (t = 0; t < SD_TAKES; t++) out[t] = -1;
    if (!dp) return -1;
    d = *dp;                                      /* (its own copy: the app may change the design while it renders) */
    for (l = 0; l < SD_LAYERS; l++) {
        sd_audio *a = sd_aud_of(src[l]);
        s[l].x = a ? a->x : 0, s[l].n = a ? a->n : 0;
    }
    sd_job_now.cancel = 0, sd_job_now.progress = 0;
    rc = sd_render(&d, s, o, &sd_job_now);
    for (t = 0; rc > 0 && t < rc; t++) out[t] = sd_aud_keep(&o[t]);
    return rc;
}
API int pc_sd_call_length(int h, const int *src)
{
    sd_audio s[SD_LAYERS];
    int l;
    sd_design *d = sd_des_of(h);
    if (!d) return 0;
    for (l = 0; l < SD_LAYERS; l++) {
        sd_audio *a = sd_aud_of(src[l]);
        s[l].x = a ? a->x : 0, s[l].n = a ? a->n : 0;
    }
    return sd_call_length(d, s);
}
API int pc_sd_progress(void) { return sd_job_now.progress; }
API void pc_sd_cancel(void) { sd_job_now.cancel = 1; }
