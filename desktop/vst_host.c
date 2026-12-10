/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC's VST3 host (vst_host.h): Steinberg's C interface to VST3 (vst3/vst3_c_api.h), the host's side of it
 * written out here: the application object a plugin is initialised with, the streams its state goes through, the
 * messages its processor and controller send each other, the parameter changes and events of each block, the frame
 * its editor sits in. Built into nightclaw-engine.dll (Windows) and into the host tests (Linux, against
 * desktop/vst3/test_synth.c's plugin and, where it is built, Surge XT). */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#define _GNU_SOURCE
#include <dlfcn.h>
#include <sys/stat.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "vst3/vst3_c_api.h"
#include "vst_host.h"

typedef Steinberg_tresult tresult;
typedef Steinberg_uint32 u32;
#define OK Steinberg_kResultOk
#define NOIF Steinberg_kNoInterface
#define CALL SMTG_STDMETHODCALLTYPE
#define VT(o) ((o)->lpVtbl)
static int iid_eq(const Steinberg_TUID a, const Steinberg_TUID b) { return !memcmp(a, b, 16); }

/* ---- UTF-16 (VST3's strings) */
static void u16_from(Steinberg_char16 *d, int cap, const char *s)
{
    int i = 0;
    while (s && *s && i < cap - 1)
        d[i++] = (Steinberg_char16)(unsigned char)*s++;
    d[i] = 0;
}

/* ---- the objects the host gives a plugin: none is owned by it (their counts are for show), but a message and its
 * attribute list, which it may keep and releases */
static u32 CALL st_ref(void *t) { (void)t; return 1; }

/* the application */
typedef struct { Steinberg_Vst_IHostApplicationVtbl *lpVtbl; } host_app;
static tresult CALL app_qi(void *t, const Steinberg_TUID iid, void **o);
static tresult CALL app_name(void *t, Steinberg_Vst_String128 name) { (void)t; u16_from(name, 128, "NightClaw"); return OK; }
static tresult CALL app_create(void *t, Steinberg_TUID cid, Steinberg_TUID iid, void **o);
static Steinberg_Vst_IHostApplicationVtbl APP_VT = {app_qi, st_ref, st_ref, app_name, app_create};
static host_app APP = {&APP_VT};
static tresult CALL app_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_Vst_IHostApplication_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}

/* an attribute list (a message's): ints, floats, strings, bytes by name */
typedef struct {
    char id[64];
    int type;                                   /* 0 int, 1 float, 2 string, 3 binary */
    Steinberg_int64 i;
    double f;
    void *p;
    u32 n;
} attr_t;
typedef struct {
    Steinberg_Vst_IAttributeListVtbl *lpVtbl;
    int refs, n, cap;
    attr_t *a;
} attrs_t;
static attr_t *attr_at(attrs_t *l, const char *id, int make)
{
    int k;
    for (k = 0; k < l->n; k++)
        if (!strncmp(l->a[k].id, id, sizeof l->a[k].id - 1))
            return &l->a[k];
    if (!make)
        return 0;
    if (l->n == l->cap) {
        attr_t *na = realloc(l->a, (size_t)(l->cap ? l->cap * 2 : 8) * sizeof *na);
        if (!na)
            return 0;
        l->a = na, l->cap = l->cap ? l->cap * 2 : 8;
    }
    memset(&l->a[l->n], 0, sizeof l->a[0]);
    strncpy(l->a[l->n].id, id, sizeof l->a[0].id - 1);
    return &l->a[l->n++];
}
static tresult CALL at_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_Vst_IAttributeList_iid)) {
        ((attrs_t *)t)->refs++;
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static u32 CALL at_add(void *t) { return (u32)++((attrs_t *)t)->refs; }
static u32 CALL at_rel(void *t)
{
    attrs_t *l = t;
    int k;
    if (--l->refs > 0)
        return (u32)l->refs;
    for (k = 0; k < l->n; k++)
        free(l->a[k].p);
    free(l->a);
    free(l);
    return 0;
}
static tresult CALL at_seti(void *t, const char *id, Steinberg_int64 v)
{
    attr_t *a = attr_at(t, id, 1);
    if (!a)
        return Steinberg_kOutOfMemory;
    free(a->p), a->p = 0, a->type = 0, a->i = v;
    return OK;
}
static tresult CALL at_geti(void *t, const char *id, Steinberg_int64 *v)
{
    attr_t *a = attr_at(t, id, 0);
    if (!a || a->type)
        return Steinberg_kResultFalse;
    *v = a->i;
    return OK;
}
static tresult CALL at_setf(void *t, const char *id, double v)
{
    attr_t *a = attr_at(t, id, 1);
    if (!a)
        return Steinberg_kOutOfMemory;
    free(a->p), a->p = 0, a->type = 1, a->f = v;
    return OK;
}
static tresult CALL at_getf(void *t, const char *id, double *v)
{
    attr_t *a = attr_at(t, id, 0);
    if (!a || a->type != 1)
        return Steinberg_kResultFalse;
    *v = a->f;
    return OK;
}
static tresult CALL at_setb(void *t, const char *id, const void *d, u32 n);
static tresult CALL at_sets(void *t, const char *id, const Steinberg_Vst_TChar *s)
{
    u32 n = 0;
    tresult r;
    while (s && s[n])
        n++;
    r = at_setb(t, id, s, (n + 1) * (u32)sizeof *s);
    if (r == OK)
        attr_at(t, id, 0)->type = 2;
    return r;
}
static tresult CALL at_gets(void *t, const char *id, Steinberg_Vst_TChar *s, u32 bytes)
{
    attr_t *a = attr_at(t, id, 0);
    if (!a || a->type != 2 || !bytes)
        return Steinberg_kResultFalse;
    memcpy(s, a->p, a->n < bytes ? a->n : bytes);
    s[bytes / sizeof *s - 1] = 0;
    return OK;
}
static tresult CALL at_setb(void *t, const char *id, const void *d, u32 n)
{
    attr_t *a = attr_at(t, id, 1);
    void *p = malloc(n ? n : 1);
    if (!a || !p) {
        free(p);
        return Steinberg_kOutOfMemory;
    }
    if (n)
        memcpy(p, d, n);
    free(a->p), a->p = p, a->n = n, a->type = 3;
    return OK;
}
static tresult CALL at_getb(void *t, const char *id, const void **d, u32 *n)
{
    attr_t *a = attr_at(t, id, 0);
    if (!a || a->type != 3)
        return Steinberg_kResultFalse;
    *d = a->p, *n = a->n;
    return OK;
}
static Steinberg_Vst_IAttributeListVtbl AT_VT = {at_qi, at_add, at_rel, at_seti, at_geti, at_setf, at_getf, at_sets, at_gets, at_setb, at_getb};
static attrs_t *attrs_new(void)
{
    attrs_t *l = calloc(1, sizeof *l);
    if (l)
        l->lpVtbl = &AT_VT, l->refs = 1;
    return l;
}

/* a message */
typedef struct {
    Steinberg_Vst_IMessageVtbl *lpVtbl;
    int refs;
    char id[128];
    attrs_t *attrs;
} msg_t;
static tresult CALL msg_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_Vst_IMessage_iid)) {
        ((msg_t *)t)->refs++;
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static u32 CALL msg_add(void *t) { return (u32)++((msg_t *)t)->refs; }
static u32 CALL msg_rel(void *t)
{
    msg_t *m = t;
    if (--m->refs > 0)
        return (u32)m->refs;
    at_rel(m->attrs);
    free(m);
    return 0;
}
static Steinberg_FIDString CALL msg_getid(void *t) { return ((msg_t *)t)->id; }
static void CALL msg_setid(void *t, Steinberg_FIDString id)
{
    msg_t *m = t;
    m->id[0] = 0;
    if (id)
        strncpy(m->id, id, sizeof m->id - 1);
}
static struct Steinberg_Vst_IAttributeList *CALL msg_attrs(void *t) { return (struct Steinberg_Vst_IAttributeList *)((msg_t *)t)->attrs; }
static Steinberg_Vst_IMessageVtbl MSG_VT = {msg_qi, msg_add, msg_rel, msg_getid, msg_setid, msg_attrs};

static tresult CALL app_create(void *t, Steinberg_TUID cid, Steinberg_TUID iid, void **o)
{
    (void)t;
    *o = 0;
    if (iid_eq(cid, Steinberg_Vst_IMessage_iid) && iid_eq(iid, Steinberg_Vst_IMessage_iid)) {
        msg_t *m = calloc(1, sizeof *m);
        if (!m || !(m->attrs = attrs_new())) {
            free(m);
            return Steinberg_kOutOfMemory;
        }
        m->lpVtbl = &MSG_VT, m->refs = 1;
        *o = m;
        return OK;
    }
    if (iid_eq(cid, Steinberg_Vst_IAttributeList_iid) && iid_eq(iid, Steinberg_Vst_IAttributeList_iid)) {
        *o = attrs_new();
        return *o ? OK : Steinberg_kOutOfMemory;
    }
    return NOIF;
}

/* a stream in memory (a state, either way) */
typedef struct {
    Steinberg_IBStreamVtbl *lpVtbl;
    uint8_t *d;
    Steinberg_int64 n, cap, pos;
} mstream;
static tresult CALL ms_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_IBStream_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static tresult CALL ms_read(void *t, void *b, Steinberg_int32 n, Steinberg_int32 *got)
{
    mstream *s = t;
    Steinberg_int64 k = n < 0 ? 0 : n;
    if (k > s->n - s->pos)
        k = s->n - s->pos;
    if (k > 0)
        memcpy(b, s->d + s->pos, (size_t)k);
    s->pos += k;
    if (got)
        *got = (Steinberg_int32)k;
    return OK;
}
static tresult CALL ms_write(void *t, void *b, Steinberg_int32 n, Steinberg_int32 *put)
{
    mstream *s = t;
    if (n < 0)
        return Steinberg_kInvalidArgument;
    if (s->pos + n > s->cap) {
        Steinberg_int64 c = s->cap ? s->cap : 4096;
        uint8_t *nd;
        while (c < s->pos + n)
            c *= 2;
        if (!(nd = realloc(s->d, (size_t)c)))
            return Steinberg_kOutOfMemory;
        s->d = nd, s->cap = c;
    }
    if (s->pos > s->n)
        memset(s->d + s->n, 0, (size_t)(s->pos - s->n));
    memcpy(s->d + s->pos, b, (size_t)n);
    s->pos += n;
    if (s->pos > s->n)
        s->n = s->pos;
    if (put)
        *put = n;
    return OK;
}
static tresult CALL ms_seek(void *t, Steinberg_int64 pos, Steinberg_int32 mode, Steinberg_int64 *res)
{
    mstream *s = t;
    Steinberg_int64 p = mode == Steinberg_IBStream_IStreamSeekMode_kIBSeekSet ? pos
                        : mode == Steinberg_IBStream_IStreamSeekMode_kIBSeekCur ? s->pos + pos : s->n + pos;
    if (p < 0)
        return Steinberg_kInvalidArgument;
    s->pos = p;
    if (res)
        *res = p;
    return OK;
}
static tresult CALL ms_tell(void *t, Steinberg_int64 *pos) { *pos = ((mstream *)t)->pos; return OK; }
static Steinberg_IBStreamVtbl MS_VT = {ms_qi, st_ref, st_ref, ms_read, ms_write, ms_seek, ms_tell};

/* a block's parameter changes: queues by parameter, each its points */
#define NQ 64
#define NPT 16
typedef struct {
    Steinberg_Vst_IParamValueQueueVtbl *lpVtbl;
    Steinberg_Vst_ParamID id;
    int n;
    Steinberg_int32 off[NPT];
    double v[NPT];
} pqueue;
typedef struct {
    Steinberg_Vst_IParameterChangesVtbl *lpVtbl;
    int n;
    pqueue q[NQ];
} pchanges;
static tresult CALL pq_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_Vst_IParamValueQueue_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static Steinberg_Vst_ParamID CALL pq_id(void *t) { return ((pqueue *)t)->id; }
static Steinberg_int32 CALL pq_count(void *t) { return ((pqueue *)t)->n; }
static tresult CALL pq_get(void *t, Steinberg_int32 i, Steinberg_int32 *off, double *v)
{
    pqueue *q = t;
    if (i < 0 || i >= q->n)
        return Steinberg_kInvalidArgument;
    *off = q->off[i], *v = q->v[i];
    return OK;
}
static tresult CALL pq_add(void *t, Steinberg_int32 off, double v, Steinberg_int32 *idx)
{
    pqueue *q = t;
    int i;
    for (i = 0; i < q->n; i++)                  /* (the same offset again: its value replaced) */
        if (q->off[i] == off) {
            q->v[i] = v;
            if (idx)
                *idx = i;
            return OK;
        }
    if (q->n == NPT) {                          /* (full: the last point takes it) */
        q->v[NPT - 1] = v;
        if (idx)
            *idx = NPT - 1;
        return OK;
    }
    q->off[q->n] = off, q->v[q->n] = v;
    if (idx)
        *idx = q->n;
    q->n++;
    return OK;
}
static Steinberg_Vst_IParamValueQueueVtbl PQ_VT = {pq_qi, st_ref, st_ref, pq_id, pq_count, pq_get, pq_add};
static tresult CALL pc_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_Vst_IParameterChanges_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static Steinberg_int32 CALL pc_count(void *t) { return ((pchanges *)t)->n; }
static struct Steinberg_Vst_IParamValueQueue *CALL pc_data(void *t, Steinberg_int32 i)
{
    pchanges *c = t;
    return i >= 0 && i < c->n ? (struct Steinberg_Vst_IParamValueQueue *)&c->q[i] : 0;
}
static struct Steinberg_Vst_IParamValueQueue *CALL pc_adddata(void *t, const Steinberg_Vst_ParamID *id, Steinberg_int32 *idx)
{
    pchanges *c = t;
    int i;
    for (i = 0; i < c->n; i++)
        if (c->q[i].id == *id)
            break;
    if (i == c->n) {
        if (c->n == NQ)
            return 0;
        c->q[i].lpVtbl = &PQ_VT, c->q[i].id = *id, c->q[i].n = 0;
        c->n++;
    }
    if (idx)
        *idx = i;
    return (struct Steinberg_Vst_IParamValueQueue *)&c->q[i];
}
static Steinberg_Vst_IParameterChangesVtbl PC_VT = {pc_qi, st_ref, st_ref, pc_count, pc_data, pc_adddata};
static void pc_put(pchanges *c, Steinberg_Vst_ParamID id, double v)
{
    struct Steinberg_Vst_IParamValueQueue *q = pc_adddata(c, &id, 0);
    if (q)
        pq_add(q, 0, v, 0);
}

/* a block's events */
#define NEV 256
typedef struct {
    Steinberg_Vst_IEventListVtbl *lpVtbl;
    int n;
    struct Steinberg_Vst_Event e[NEV];
} events;
static tresult CALL ev_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_Vst_IEventList_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static Steinberg_int32 CALL ev_count(void *t) { return ((events *)t)->n; }
static tresult CALL ev_get(void *t, Steinberg_int32 i, struct Steinberg_Vst_Event *e)
{
    events *l = t;
    if (i < 0 || i >= l->n)
        return Steinberg_kInvalidArgument;
    *e = l->e[i];
    return OK;
}
static tresult CALL ev_add(void *t, struct Steinberg_Vst_Event *e)
{
    events *l = t;
    if (l->n == NEV)
        return Steinberg_kOutOfMemory;
    l->e[l->n++] = *e;
    return OK;
}
static Steinberg_Vst_IEventListVtbl EV_VT = {ev_qi, st_ref, st_ref, ev_count, ev_get, ev_add};

/* ---- the editor's edits, on their way to the processor: one writer (the app's thread), one reader (the engine's) */
#define NEDIT 256
#define VH_NLIVE 32
typedef struct {
    Steinberg_Vst_IComponentHandlerVtbl *lpVtbl;
    struct vh_inst *owner;
} handler_t;
typedef struct {
    Steinberg_IPlugFrameVtbl *lpVtbl;
    struct vh_inst *owner;
} frame_t;

struct vh_inst {
    char name[64], vendor[64];
    struct Steinberg_Vst_IComponent *comp;
    struct Steinberg_Vst_IAudioProcessor *proc;
    struct Steinberg_Vst_IEditController *ctrl;
    struct Steinberg_Vst_IConnectionPoint *cp_comp, *cp_ctrl;
    int separate;                               /* 1: its controller its own object (most: JUCE's, Steinberg's own) */
    Steinberg_Vst_ParamID bend_id, mod_id;
    int has_bend, has_mod;
    int nin, nout, max_block;
    struct Steinberg_Vst_AudioBusBuffers in[8], out[8];
    float *chans[64];                           /* (every bus's channels, then their pointers' arrays) */
    float **ptrs;
    float *scratch;
    pchanges pin, pout;
    events ein, eout, enone;                    /* (enone: always empty) */
    struct Steinberg_Vst_ProcessContext ctx;
    double bend, mod;
    int bend_due, mod_due;
    uint8_t held[128];
    handler_t handler;
    struct { Steinberg_Vst_ParamID id; double v; } edit[NEDIT];
    volatile unsigned edit_w, edit_r;
    struct Steinberg_IPlugView *view;
    frame_t frame;
    void *parent;
    int nparam;                                 /* its parameters, as its controller lists them (their ids, titles) */
    Steinberg_Vst_ParamID *pid;
    char (*ptitle)[64];
    struct { int k; double v; } live[VH_NLIVE];   /* (the engine's sets, for its next block) */
    int nlive, defer;                           /* (defer 1: its notes wait a block, the sets first: vh_param_live) */
};

static tresult CALL ch_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_Vst_IComponentHandler_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static tresult CALL ch_begin(void *t, Steinberg_Vst_ParamID id) { (void)t, (void)id; return OK; }
static tresult CALL ch_end(void *t, Steinberg_Vst_ParamID id) { (void)t, (void)id; return OK; }
static tresult CALL ch_perform(void *t, Steinberg_Vst_ParamID id, double v)
{
    struct vh_inst *p = ((handler_t *)t)->owner;
    const unsigned w = p->edit_w;
    if (w - __atomic_load_n(&p->edit_r, __ATOMIC_ACQUIRE) >= NEDIT)
        return Steinberg_kResultFalse;          /* (the queue full: the engine has stopped; the editor's own value stands) */
    p->edit[w % NEDIT].id = id, p->edit[w % NEDIT].v = v;
    __atomic_store_n(&p->edit_w, w + 1, __ATOMIC_RELEASE);
    return OK;
}
static tresult CALL ch_restart(void *t, Steinberg_int32 flags) { (void)t, (void)flags; return OK; }
static Steinberg_Vst_IComponentHandlerVtbl CH_VT = {ch_qi, st_ref, st_ref, ch_begin, ch_perform, ch_end, ch_restart};

/* ---- modules: each .vst3 loaded once and kept (a plugin unloaded and loaded again is a known way to crash a host) */
typedef struct {
    char path[1024];
    struct Steinberg_IPluginFactory *f;
} module_t;
static module_t mods[16];
static int nmods;

static void set_err(char *err, int cap, const char *what, const char *detail)
{
    if (err && cap > 0)
        snprintf(err, (size_t)cap, "%s%s%s", what, detail ? ": " : "", detail ? detail : "");
}
static const char *base_name(const char *path, char *out, int cap)   /* "C:/x/Surge XT.vst3" -> "Surge XT" */
{
    const char *b = path, *s;
    int n;
    for (s = path; *s; s++)
        if ((*s == '/' || *s == '\\') && s[1])
            b = s + 1;
    n = (int)strlen(b);
    while (n && (b[n - 1] == '/' || b[n - 1] == '\\'))
        n--;
    if (n > 5 && !strncmp(b + n - 5, ".vst3", 5))
        n -= 5;
    if (n >= cap)
        n = cap - 1;
    memcpy(out, b, (size_t)n);
    out[n] = 0;
    return out;
}
#ifdef _WIN32
static int is_dir(const char *path)
{
    wchar_t w[1024];
    DWORD a;
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024))
        return 0;
    a = GetFileAttributesW(w);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
#else
static int is_dir(const char *path)
{
    struct stat st;
    return !stat(path, &st) && S_ISDIR(st.st_mode);
}
#endif

static struct Steinberg_IPluginFactory *module_load(const char *path, char *err, int cap)
{
    char file[1200], bn[256];
    struct Steinberg_IPluginFactory *(*gpf)(void);
    int i;
    for (i = 0; i < nmods; i++)
        if (!strcmp(mods[i].path, path))
            return mods[i].f;
    if (nmods == (int)(sizeof mods / sizeof mods[0])) {
        set_err(err, cap, "too many plugin files loaded", 0);
        return 0;
    }
    base_name(path, bn, sizeof bn);
#ifdef _WIN32
    {
        wchar_t w[1200];
        HMODULE h;
        BOOL (*init)(void);
        if (is_dir(path))
            snprintf(file, sizeof file, "%s\\Contents\\x86_64-win\\%s.vst3", path, bn);
        else
            snprintf(file, sizeof file, "%s", path);
        if (!MultiByteToWideChar(CP_UTF8, 0, file, -1, w, 1200)) {
            set_err(err, cap, "the plugin's path is too long", 0);
            return 0;
        }
        h = LoadLibraryExW(w, 0, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!h) {
            char m[32];
            snprintf(m, sizeof m, "Windows error %lu", (unsigned long)GetLastError());
            set_err(err, cap, "the plugin's file would not load", m);
            return 0;
        }
        init = (BOOL (*)(void))(void *)GetProcAddress(h, "InitDll");
        if (init && !init()) {
            set_err(err, cap, "the plugin would not start (InitDll)", 0);
            return 0;
        }
        gpf = (struct Steinberg_IPluginFactory * (*)(void))(void *)GetProcAddress(h, "GetPluginFactory");
    }
#else
    {
        void *h;
        int (*entry)(void *);
        if (is_dir(path))
            snprintf(file, sizeof file, "%s/Contents/x86_64-linux/%s.so", path, bn);
        else
            snprintf(file, sizeof file, "%s", path);
        h = dlopen(file, RTLD_NOW | RTLD_LOCAL);
        if (!h) {
            set_err(err, cap, "the plugin's file would not load", dlerror());
            return 0;
        }
        entry = (int (*)(void *))dlsym(h, "ModuleEntry");
        if (entry && !entry(h)) {
            set_err(err, cap, "the plugin would not start (ModuleEntry)", 0);
            return 0;
        }
        gpf = (struct Steinberg_IPluginFactory * (*)(void))dlsym(h, "GetPluginFactory");
    }
#endif
    if (!gpf) {
        set_err(err, cap, "not a VST3 plugin (no GetPluginFactory)", 0);
        return 0;
    }
    if (!(mods[nmods].f = gpf())) {
        set_err(err, cap, "the plugin gave no factory", 0);
        return 0;
    }
    {                                           /* (a factory that takes the host: given it, as a host does) */
        struct Steinberg_IPluginFactory3 *f3 = 0;
        if (VT(mods[nmods].f)->queryInterface(mods[nmods].f, Steinberg_IPluginFactory3_iid, (void **)&f3) == OK && f3) {
            VT(f3)->setHostContext(f3, (struct Steinberg_FUnknown *)&APP);
            VT(f3)->release(f3);
        }
    }
    strncpy(mods[nmods].path, path, sizeof mods[0].path - 1);
    return mods[nmods++].f;
}

/* ---- an instance */
static int setup_buses(struct vh_inst *p)
{
    const Steinberg_Vst_SpeakerArrangement ST = 3;   /* (left and right) */
    Steinberg_Vst_SpeakerArrangement ia[8], oa[8];
    struct Steinberg_Vst_BusInfo bi;
    int i, c, nch = 0, k = 0;
    p->nin = VT(p->comp)->getBusCount(p->comp, Steinberg_Vst_MediaTypes_kAudio, Steinberg_Vst_BusDirections_kInput);
    p->nout = VT(p->comp)->getBusCount(p->comp, Steinberg_Vst_MediaTypes_kAudio, Steinberg_Vst_BusDirections_kOutput);
    if (p->nin < 0 || p->nin > 8 || p->nout < 1 || p->nout > 8)
        return -1;
    for (i = 0; i < p->nin; i++)
        ia[i] = ST;
    for (i = 0; i < p->nout; i++)
        oa[i] = ST;
    VT(p->proc)->setBusArrangements(p->proc, ia, p->nin, oa, p->nout);   /* (refused: its own arrangement stands) */
    for (i = 0; i < p->nin + p->nout; i++) {
        const int out = i >= p->nin, b = out ? i - p->nin : i;
        if (VT(p->comp)->getBusInfo(p->comp, Steinberg_Vst_MediaTypes_kAudio, out, b, &bi) != OK)
            return -1;
        c = bi.channelCount < 0 ? 0 : bi.channelCount > 8 ? 8 : bi.channelCount;
        (out ? &p->out[b] : &p->in[b])->numChannels = c;
        nch += c;
        /* the main output on (an instrument's sound), a side input off (nothing to give it), the rest as they come */
        if (out && b == 0)
            VT(p->comp)->activateBus(p->comp, Steinberg_Vst_MediaTypes_kAudio, Steinberg_Vst_BusDirections_kOutput, 0, 1);
        else if (!out && bi.busType == Steinberg_Vst_BusTypes_kAux)
            VT(p->comp)->activateBus(p->comp, Steinberg_Vst_MediaTypes_kAudio, Steinberg_Vst_BusDirections_kInput, b, 0);
        else if (!out && b == 0)                /* (an effect's main input: what vh_process_in gives it) */
            VT(p->comp)->activateBus(p->comp, Steinberg_Vst_MediaTypes_kAudio, Steinberg_Vst_BusDirections_kInput, 0, 1);
    }
    if (VT(p->comp)->getBusCount(p->comp, Steinberg_Vst_MediaTypes_kEvent, Steinberg_Vst_BusDirections_kInput) > 0)
        VT(p->comp)->activateBus(p->comp, Steinberg_Vst_MediaTypes_kEvent, Steinberg_Vst_BusDirections_kInput, 0, 1);
    if (nch > 64)
        return -1;
    p->scratch = calloc((size_t)(nch ? nch : 1) * (size_t)p->max_block, sizeof(float));
    p->ptrs = calloc((size_t)(nch ? nch : 1), sizeof(float *));
    if (!p->scratch || !p->ptrs)
        return -1;
    for (i = 0; i < p->nin + p->nout; i++) {
        struct Steinberg_Vst_AudioBusBuffers *b = i < p->nin ? &p->in[i] : &p->out[i - p->nin];
        b->Steinberg_Vst_AudioBusBuffers_channelBuffers32 = p->ptrs + k;
        for (c = 0; c < b->numChannels; c++, k++)
            p->ptrs[k] = p->chans[k] = p->scratch + (size_t)k * (size_t)p->max_block;
    }
    return p->out[0].numChannels > 0 ? 0 : -1;
}

static void midi_map(struct vh_inst *p)          /* pitch bend and the mod wheel, by the controller's MIDI mapping */
{
    struct Steinberg_Vst_IMidiMapping *mm = 0;
    if (VT(p->ctrl)->queryInterface(p->ctrl, Steinberg_Vst_IMidiMapping_iid, (void **)&mm) != OK || !mm)
        return;
    p->has_bend = VT(mm)->getMidiControllerAssignment(mm, 0, 0, Steinberg_Vst_ControllerNumbers_kPitchBend, &p->bend_id) == OK;
    p->has_mod = VT(mm)->getMidiControllerAssignment(mm, 0, 0, Steinberg_Vst_ControllerNumbers_kCtrlModWheel, &p->mod_id) == OK;
    VT(mm)->release(mm);
}

static void ascii_from(char *d, int cap, const Steinberg_char16 *s)   /* (a UTF-16 name, its ASCII; others '?') */
{
    int i;
    for (i = 0; i < cap - 1 && s[i]; i++)
        d[i] = s[i] < 128 ? (char)s[i] : '?';
    d[i] = 0;
}
static void params_list(struct vh_inst *p)       /* its parameters' ids and titles ("A Filter 1 Cutoff", Surge's) */
{
    struct Steinberg_Vst_ParameterInfo info;
    int i, n = VT(p->ctrl)->getParameterCount(p->ctrl);
    if (n <= 0 || n > 100000 || !(p->pid = malloc((size_t)n * sizeof *p->pid)) || !(p->ptitle = malloc((size_t)n * sizeof *p->ptitle))) {
        free(p->pid), p->pid = 0;
        return;
    }
    for (i = 0; i < n; i++) {
        memset(&info, 0, sizeof info);
        if (VT(p->ctrl)->getParameterInfo(p->ctrl, i, &info) != OK)
            info.id = (Steinberg_Vst_ParamID)-1, info.title[0] = 0;
        p->pid[i] = info.id;
        ascii_from(p->ptitle[i], 64, info.title);
    }
    p->nparam = n;
}

static void sync_controller(struct vh_inst *p)   /* the processor's state to the controller (its knobs as they play) */
{
    mstream s = {&MS_VT, 0, 0, 0, 0};
    if (!p->separate)
        return;
    if (VT(p->comp)->getState(p->comp, (struct Steinberg_IBStream *)&s) == OK) {
        s.pos = 0;
        VT(p->ctrl)->setComponentState(p->ctrl, (struct Steinberg_IBStream *)&s);
    }
    free(s.d);
}

vh_inst *vh_create(const char *path, int max_block, char *err, int cap)
{
    struct Steinberg_IPluginFactory *f;
    struct Steinberg_IPluginFactory2 *f2 = 0;
    struct Steinberg_PClassInfo ci;
    struct Steinberg_PClassInfo2 c2;
    struct Steinberg_Vst_ProcessSetup ps;
    Steinberg_TUID cid, ccid;
    struct vh_inst *p;
    int i, n, pick = -1, instrument = 0;
    if (err && cap > 0)
        err[0] = 0;
    if (!path || !*path || max_block < 1) {
        set_err(err, cap, "no plugin file given", 0);
        return 0;
    }
    if (!(f = module_load(path, err, cap)))
        return 0;
    VT(f)->queryInterface(f, Steinberg_IPluginFactory2_iid, (void **)&f2);
    n = VT(f)->countClasses(f);
    for (i = 0; i < n; i++) {                   /* its first instrument, else its first audio class */
        if (VT(f)->getClassInfo(f, i, &ci) != OK || strncmp(ci.category, "Audio Module Class", sizeof ci.category))
            continue;
        if (f2 && VT(f2)->getClassInfo2(f2, i, &c2) == OK && strstr(c2.subCategories, "Instrument")) {
            if (!instrument)
                pick = i, instrument = 1;
        } else if (pick < 0)
            pick = i;
    }
    if (pick < 0) {
        if (f2)
            VT(f2)->release(f2);
        set_err(err, cap, "the plugin has no audio processor in it", 0);
        return 0;
    }
    VT(f)->getClassInfo(f, pick, &ci);
    memcpy(cid, ci.cid, 16);
    if (!(p = calloc(1, sizeof *p))) {
        if (f2)
            VT(f2)->release(f2);
        set_err(err, cap, "out of memory", 0);
        return 0;
    }
    snprintf(p->name, sizeof p->name, "%.63s", ci.name);
    if (f2 && VT(f2)->getClassInfo2(f2, pick, &c2) == OK)
        snprintf(p->vendor, sizeof p->vendor, "%.63s", c2.vendor);
    if (f2)
        VT(f2)->release(f2);
    p->max_block = max_block;
    p->handler.lpVtbl = &CH_VT, p->handler.owner = p;
    p->pin.lpVtbl = p->pout.lpVtbl = &PC_VT;
    p->ein.lpVtbl = p->eout.lpVtbl = p->enone.lpVtbl = &EV_VT;
    p->bend = 0.5;
    if (VT(f)->createInstance(f, cid, Steinberg_Vst_IComponent_iid, (void **)&p->comp) != OK || !p->comp) {
        set_err(err, cap, "the plugin would not make its processor", 0);
        free(p);
        return 0;
    }
    if (VT(p->comp)->initialize(p->comp, (struct Steinberg_FUnknown *)&APP) != OK) {
        set_err(err, cap, "the plugin's processor would not start", 0);
        VT(p->comp)->release(p->comp);
        free(p);
        return 0;
    }
    if (VT(p->comp)->queryInterface(p->comp, Steinberg_Vst_IAudioProcessor_iid, (void **)&p->proc) != OK || !p->proc) {
        set_err(err, cap, "not an audio processor", 0);
        vh_destroy(p);
        return 0;
    }
    if (VT(p->proc)->canProcessSampleSize(p->proc, Steinberg_Vst_SymbolicSampleSizes_kSample32) != OK) {
        set_err(err, cap, "the plugin can't work in 32-bit floats", 0);
        vh_destroy(p);
        return 0;
    }
    if (VT(p->comp)->getControllerClassId(p->comp, ccid) == OK &&
        VT(f)->createInstance(f, ccid, Steinberg_Vst_IEditController_iid, (void **)&p->ctrl) == OK && p->ctrl) {
        p->separate = 1;
        if (VT(p->ctrl)->initialize(p->ctrl, (struct Steinberg_FUnknown *)&APP) != OK) {
            VT(p->ctrl)->release(p->ctrl);
            p->ctrl = 0;
            set_err(err, cap, "the plugin's controller would not start", 0);
            vh_destroy(p);
            return 0;
        }
    } else if (VT(p->comp)->queryInterface(p->comp, Steinberg_Vst_IEditController_iid, (void **)&p->ctrl) != OK)
        p->ctrl = 0;                            /* (no controller at all: it plays, with no editor and no bend) */
    if (p->ctrl && p->separate &&
        VT(p->comp)->queryInterface(p->comp, Steinberg_Vst_IConnectionPoint_iid, (void **)&p->cp_comp) == OK &&
        VT(p->ctrl)->queryInterface(p->ctrl, Steinberg_Vst_IConnectionPoint_iid, (void **)&p->cp_ctrl) == OK) {
        VT(p->cp_comp)->connect(p->cp_comp, p->cp_ctrl);
        VT(p->cp_ctrl)->connect(p->cp_ctrl, p->cp_comp);
    }
    if (p->ctrl) {
        sync_controller(p);
        VT(p->ctrl)->setComponentHandler(p->ctrl, (struct Steinberg_Vst_IComponentHandler *)&p->handler);
        midi_map(p);
        params_list(p);
    }
    if (setup_buses(p)) {
        set_err(err, cap, "the plugin has no output to play", 0);
        vh_destroy(p);
        return 0;
    }
    ps.processMode = Steinberg_Vst_ProcessModes_kRealtime;
    ps.symbolicSampleSize = Steinberg_Vst_SymbolicSampleSizes_kSample32;
    ps.maxSamplesPerBlock = max_block;
    ps.sampleRate = 44100.0;
    if (VT(p->proc)->setupProcessing(p->proc, &ps) != OK) {
        set_err(err, cap, "the plugin won't play at 44100 Hz", 0);
        vh_destroy(p);
        return 0;
    }
    if (VT(p->comp)->setActive(p->comp, 1) != OK) {
        set_err(err, cap, "the plugin would not switch on", 0);
        vh_destroy(p);
        return 0;
    }
    VT(p->proc)->setProcessing(p->proc, 1);     /* (kNotImplemented is allowed) */
    p->ctx.sampleRate = 44100.0;
    p->ctx.tempo = 120.0;
    p->ctx.timeSigNumerator = p->ctx.timeSigDenominator = 4;
    p->ctx.state = Steinberg_Vst_ProcessContext_StatesAndFlags_kPlaying | Steinberg_Vst_ProcessContext_StatesAndFlags_kTempoValid |
                   Steinberg_Vst_ProcessContext_StatesAndFlags_kProjectTimeMusicValid |
                   Steinberg_Vst_ProcessContext_StatesAndFlags_kTimeSigValid;
    return p;
}

void vh_destroy(vh_inst *p)
{
    if (!p)
        return;
    vh_editor_close(p);
    if (p->proc) {
        VT(p->proc)->setProcessing(p->proc, 0);
        VT(p->comp)->setActive(p->comp, 0);
    }
    if (p->cp_comp && p->cp_ctrl) {
        VT(p->cp_comp)->disconnect(p->cp_comp, p->cp_ctrl);
        VT(p->cp_ctrl)->disconnect(p->cp_ctrl, p->cp_comp);
    }
    if (p->cp_comp)
        VT(p->cp_comp)->release(p->cp_comp);
    if (p->cp_ctrl)
        VT(p->cp_ctrl)->release(p->cp_ctrl);
    if (p->ctrl) {
        VT(p->ctrl)->setComponentHandler(p->ctrl, 0);
        if (p->separate)
            VT(p->ctrl)->terminate(p->ctrl);
        VT(p->ctrl)->release(p->ctrl);
    }
    if (p->proc)
        VT(p->proc)->release(p->proc);
    if (p->comp) {
        VT(p->comp)->terminate(p->comp);
        VT(p->comp)->release(p->comp);
    }
    free(p->scratch);
    free(p->ptrs);
    free(p->pid);
    free(p->ptitle);
    free(p);
}
const char *vh_name(const vh_inst *p) { return p ? p->name : ""; }
const char *vh_vendor(const vh_inst *p) { return p ? p->vendor : ""; }
int vh_has_bend(const vh_inst *p) { return p && p->has_bend; }
int vh_has_mod(const vh_inst *p) { return p && p->has_mod; }

/* ---- its parameters */
void vh_sync(vh_inst *p) { if (p && p->ctrl) sync_controller(p); }
void vh_param_show(vh_inst *p, int k, double v)
{
    if (p && p->ctrl && k >= 0 && k < p->nparam)
        VT(p->ctrl)->setParamNormalized(p->ctrl, p->pid[k], v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v);
}
int vh_param_count(const vh_inst *p) { return p ? p->nparam : 0; }
void vh_param_retitle(vh_inst *p)
{
    struct Steinberg_Vst_ParameterInfo info;
    int i;
    for (i = 0; p && p->ctrl && i < p->nparam; i++) {
        memset(&info, 0, sizeof info);
        if (VT(p->ctrl)->getParameterInfo(p->ctrl, i, &info) == OK && info.id == p->pid[i])
            ascii_from(p->ptitle[i], 64, info.title);
    }
}
const char *vh_param_title(const vh_inst *p, int k) { return p && k >= 0 && k < p->nparam ? p->ptitle[k] : ""; }
int vh_param_find(const vh_inst *p, const char *title)
{
    int k;
    for (k = 0; p && title && k < p->nparam; k++)
        if (!strcmp(p->ptitle[k], title))
            return k;
    return -1;
}
double vh_param_get(vh_inst *p, int k)
{
    return p && p->ctrl && k >= 0 && k < p->nparam ? VT(p->ctrl)->getParamNormalized(p->ctrl, p->pid[k]) : 0.0;
}
int vh_param_text(vh_inst *p, int k, double v, char *out, int cap)
{
    Steinberg_Vst_String128 t;
    if (!out || cap < 1)
        return -1;
    out[0] = 0;
    if (!p || !p->ctrl || k < 0 || k >= p->nparam)
        return -1;
    memset(t, 0, sizeof t);
    if (VT(p->ctrl)->getParamStringByValue(p->ctrl, p->pid[k], v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v, t) != OK)
        return -1;
    ascii_from(out, cap, t);
    return 0;
}
void vh_param_live(vh_inst *p, int k, double v, int before_notes)
{
    int i;
    if (!p || k < 0 || k >= p->nparam)
        return;
    p->defer |= before_notes;
    v = v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
    for (i = 0; i < p->nlive; i++)             /* (a parameter set twice before a block: its last) */
        if (p->live[i].k == k) {
            p->live[i].v = v;
            return;
        }
    if (p->nlive < VH_NLIVE)
        p->live[p->nlive].k = k, p->live[p->nlive].v = v, p->nlive++;
}

/* ---- state: "NCV3", version 1, the processor's bytes and the controller's, each after its length (little-endian) */
static void put32(uint8_t *d, uint32_t v) { d[0] = (uint8_t)v, d[1] = (uint8_t)(v >> 8), d[2] = (uint8_t)(v >> 16), d[3] = (uint8_t)(v >> 24); }
static uint32_t get32(const uint8_t *d) { return d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24; }
int vh_get_state(vh_inst *p, uint8_t **out, int *len)
{
    mstream a = {&MS_VT, 0, 0, 0, 0}, b = {&MS_VT, 0, 0, 0, 0};
    uint8_t *d;
    *out = 0, *len = 0;
    if (!p || VT(p->comp)->getState(p->comp, (struct Steinberg_IBStream *)&a) != OK) {
        free(a.d);
        return -1;
    }
    if (p->ctrl && p->separate && VT(p->ctrl)->getState(p->ctrl, (struct Steinberg_IBStream *)&b) != OK)
        b.n = 0;                                /* (a controller with nothing of its own to keep) */
    if (a.n + b.n > 0x7fff0000 || !(d = malloc((size_t)(16 + a.n + b.n)))) {
        free(a.d), free(b.d);
        return -1;
    }
    memcpy(d, "NCV3", 4);
    put32(d + 4, 1);
    put32(d + 8, (uint32_t)a.n);
    if (a.n)
        memcpy(d + 12, a.d, (size_t)a.n);
    put32(d + 12 + a.n, (uint32_t)b.n);
    if (b.n)
        memcpy(d + 16 + a.n, b.d, (size_t)b.n);
    free(a.d), free(b.d);
    *out = d, *len = (int)(16 + a.n + b.n);
    return 0;
}
int vh_set_state(vh_inst *p, const uint8_t *d, int len)
{
    mstream a = {&MS_VT, 0, 0, 0, 0}, b = {&MS_VT, 0, 0, 0, 0};
    uint32_t na, nb;
    if (!p || len < 16 || memcmp(d, "NCV3", 4) || get32(d + 4) != 1)
        return -1;
    na = get32(d + 8);
    if (na > (uint32_t)len - 16)
        return -1;
    nb = get32(d + 12 + na);
    if (nb != (uint32_t)len - 16 - na)
        return -1;
    a.d = (uint8_t *)d + 12, a.n = a.cap = na;   /* (read only: never written to) */
    b.d = (uint8_t *)d + 16 + na, b.n = b.cap = nb;
    if (VT(p->comp)->setState(p->comp, (struct Steinberg_IBStream *)&a) != OK)
        return -1;
    if (p->ctrl && p->separate) {
        a.pos = 0;
        VT(p->ctrl)->setComponentState(p->ctrl, (struct Steinberg_IBStream *)&a);
        if (nb)
            VT(p->ctrl)->setState(p->ctrl, (struct Steinberg_IBStream *)&b);
    }
    return 0;
}

/* ---- playing */
void vh_note(vh_inst *p, int note, int vel, int on)
{
    struct Steinberg_Vst_Event e;
    if (p && note == -1 && !on) {               /* (every note it holds) */
        for (note = 0; note < 128; note++)
            if (p->held[note])
                vh_note(p, note, 0, 0);
        return;
    }
    if (!p || note < 0 || note > 127 || p->ein.n >= NEV)
        return;
    memset(&e, 0, sizeof e);
    if (on) {
        e.type = Steinberg_Vst_Event_EventTypes_kNoteOnEvent;
        e.Steinberg_Vst_Event_noteOn.pitch = (Steinberg_int16)note;
        e.Steinberg_Vst_Event_noteOn.velocity = (float)(vel < 1 ? 1 : vel > 127 ? 127 : vel) / 127.0f;
        e.Steinberg_Vst_Event_noteOn.noteId = -1;
        p->held[note] = 1;
    } else {
        e.type = Steinberg_Vst_Event_EventTypes_kNoteOffEvent;
        e.Steinberg_Vst_Event_noteOff.pitch = (Steinberg_int16)note;
        e.Steinberg_Vst_Event_noteOff.velocity = 0.5f;
        e.Steinberg_Vst_Event_noteOff.noteId = -1;
        p->held[note] = 0;
    }
    p->ein.e[p->ein.n++] = e;
}
void vh_bend(vh_inst *p, float x)
{
    double v;
    if (!p)
        return;
    v = 0.5 + 0.5 * (x < -1.0f ? -1.0 : x > 1.0f ? 1.0 : (double)x);
    if (v != p->bend)
        p->bend = v, p->bend_due = 1;
}
void vh_mod(vh_inst *p, float x)
{
    double v;
    if (!p)
        return;
    v = x < 0.0f ? 0.0 : x > 1.0f ? 1.0 : (double)x;
    if (v != p->mod)
        p->mod = v, p->mod_due = 1;
}
void vh_tempo(vh_inst *p, double bpm)
{
    if (p && bpm >= 20.0 && bpm <= 300.0)
        p->ctx.tempo = bpm;
}
void vh_reset(vh_inst *p)
{
    if (!p)
        return;
    memset(p->held, 0, sizeof p->held);
    p->ein.n = 0;                               /* (no note of before reaches it after) */
    VT(p->proc)->setProcessing(p->proc, 0);     /* (stopped: its voices and tails gone; on again for the next note) */
    VT(p->proc)->setProcessing(p->proc, 1);
}
int vh_pending(const vh_inst *p) { return p && __atomic_load_n(&p->edit_w, __ATOMIC_ACQUIRE) != p->edit_r; }

int vh_process(vh_inst *p, float *l, float *r, int n) { return vh_process_in(p, 0, 0, l, r, n); }

int vh_process_in(vh_inst *p, const float *il, const float *ir, float *l, float *r, int n)
{
    struct Steinberg_Vst_ProcessData d;
    float pk = 0.0f;
    int i, c, wait;
    unsigned w;
    if (!p || n < 1 || n > p->max_block) {
        for (i = 0; p && i < n; i++)
            l[i] = r[i] = 0.0f;
        return 0;
    }
    p->pin.n = p->pout.n = p->eout.n = 0;
    w = __atomic_load_n(&p->edit_w, __ATOMIC_ACQUIRE);   /* the editor's edits, to the processor */
    while (p->edit_r != w) {
        pc_put(&p->pin, p->edit[p->edit_r % NEDIT].id, p->edit[p->edit_r % NEDIT].v);
        __atomic_store_n(&p->edit_r, p->edit_r + 1, __ATOMIC_RELEASE);
    }
    if (p->bend_due && p->has_bend) {
        pc_put(&p->pin, p->bend_id, p->bend);
        if (p->ctrl)
            VT(p->ctrl)->setParamNormalized(p->ctrl, p->bend_id, p->bend);   /* (as a host does: its editor shows it) */
    }
    if (p->mod_due && p->has_mod) {
        pc_put(&p->pin, p->mod_id, p->mod);
        if (p->ctrl)
            VT(p->ctrl)->setParamNormalized(p->ctrl, p->mod_id, p->mod);
    }
    p->bend_due = p->mod_due = 0;
    for (i = 0; i < p->nlive; i++)              /* (the engine's own sets) */
        pc_put(&p->pin, p->pid[p->live[i].k], p->live[i].v);
    p->nlive = 0;
    for (i = 0; i < p->nin; i++)
        for (c = 0; c < p->in[i].numChannels; c++)
            memset(p->in[i].Steinberg_Vst_AudioBusBuffers_channelBuffers32[c], 0, (size_t)n * sizeof(float));
    for (i = 0; i < p->nin; i++)
        p->in[i].silenceFlags = ((uint64_t)1 << p->in[i].numChannels) - 1;
    if (il && p->nin > 0 && p->in[0].numChannels > 0) {   /* (an effect's input: its main bus, left and right) */
        float **ch = p->in[0].Steinberg_Vst_AudioBusBuffers_channelBuffers32;
        memcpy(ch[0], il, (size_t)n * sizeof(float));
        if (p->in[0].numChannels > 1)
            memcpy(ch[1], ir ? ir : il, (size_t)n * sizeof(float));
        p->in[0].silenceFlags = 0;
    }
    for (i = 0; i < p->nout; i++)
        p->out[i].silenceFlags = 0;
    p->ctx.projectTimeMusic = (double)p->ctx.projectTimeSamples * p->ctx.tempo / (60.0 * 44100.0);
    p->ctx.barPositionMusic = floor(p->ctx.projectTimeMusic / 4.0) * 4.0;
    memset(&d, 0, sizeof d);
    d.processMode = Steinberg_Vst_ProcessModes_kRealtime;
    d.symbolicSampleSize = Steinberg_Vst_SymbolicSampleSizes_kSample32;
    d.numSamples = n;
    d.numInputs = p->nin, d.numOutputs = p->nout;
    d.inputs = p->nin ? p->in : 0, d.outputs = p->out;
    d.inputParameterChanges = (struct Steinberg_Vst_IParameterChanges *)&p->pin;
    d.outputParameterChanges = (struct Steinberg_Vst_IParameterChanges *)&p->pout;
    /* (a set that a note starting now must see first, its envelope's say: Surge takes a set at its next block, so
     * the notes wait for that one, a block) */
    wait = p->defer && p->ein.n;
    p->defer = 0;
    d.inputEvents = (struct Steinberg_Vst_IEventList *)(wait ? &p->enone : &p->ein);
    d.outputEvents = (struct Steinberg_Vst_IEventList *)&p->eout;
    d.processContext = &p->ctx;
    if (VT(p->proc)->process(p->proc, &d) != OK) {
        for (i = 0; i < n; i++)
            l[i] = r[i] = 0.0f;
        p->ein.n = 0;
        return 0;
    }
    if (!wait)
        p->ein.n = 0;
    p->ctx.projectTimeSamples += n;
    p->ctx.continousTimeSamples += n;
    {
        float *a = p->out[0].Steinberg_Vst_AudioBusBuffers_channelBuffers32[0],
              *b = p->out[0].numChannels > 1 ? p->out[0].Steinberg_Vst_AudioBusBuffers_channelBuffers32[1] : a;
        for (i = 0; i < n; i++) {
            float x = a[i], y = b[i];
            if (!(x == x) || x > 8.0f || x < -8.0f)   /* (a plugin's NaN or a blow-up: no further than the mix) */
                x = 0.0f;
            if (!(y == y) || y > 8.0f || y < -8.0f)
                y = 0.0f;
            l[i] = x, r[i] = y;
            pk = fmaxf(pk, fmaxf(fabsf(x), fabsf(y)));
        }
    }
    return pk > 1e-6f;
}

/* ---- the editor */
static vh_resize_fn resize_fn;
void vh_editor_resized(vh_resize_fn fn) { resize_fn = fn; }
static tresult CALL fr_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (iid_eq(iid, Steinberg_FUnknown_iid) || iid_eq(iid, Steinberg_IPlugFrame_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return NOIF;
}
static tresult CALL fr_resize(void *t, struct Steinberg_IPlugView *view, struct Steinberg_ViewRect *r)
{
    struct vh_inst *p = ((frame_t *)t)->owner;
    if (!r || !view)
        return Steinberg_kInvalidArgument;
    if (resize_fn && p->parent)
        resize_fn(p->parent, r->right - r->left, r->bottom - r->top);
    VT(view)->onSize(view, r);
    return OK;
}
static Steinberg_IPlugFrameVtbl FR_VT = {fr_qi, st_ref, st_ref, fr_resize};
int vh_editor_open(vh_inst *p, void *parent, int *w, int *h)
{
#ifdef _WIN32
    struct Steinberg_ViewRect r;
    if (!p || !p->ctrl || !parent)
        return -1;
    if (p->view)
        vh_editor_close(p);
    if (!(p->view = VT(p->ctrl)->createView(p->ctrl, "editor")))
        return -1;
    if (VT(p->view)->isPlatformTypeSupported(p->view, "HWND") != OK) {
        VT(p->view)->release(p->view);
        p->view = 0;
        return -1;
    }
    p->frame.lpVtbl = &FR_VT, p->frame.owner = p;
    p->parent = parent;
    VT(p->view)->setFrame(p->view, (struct Steinberg_IPlugFrame *)&p->frame);
    memset(&r, 0, sizeof r);
    VT(p->view)->getSize(p->view, &r);
    if (VT(p->view)->attached(p->view, parent, "HWND") != OK) {
        VT(p->view)->setFrame(p->view, 0);
        VT(p->view)->release(p->view);
        p->view = 0, p->parent = 0;
        return -1;
    }
    VT(p->view)->getSize(p->view, &r);          /* (some know their size only once attached) */
    *w = r.right - r.left, *h = r.bottom - r.top;
    return 0;
#else
    (void)p, (void)parent, (void)w, (void)h, (void)FR_VT;
    return -1;
#endif
}
void vh_editor_close(vh_inst *p)
{
    if (!p || !p->view)
        return;
    VT(p->view)->removed(p->view);
    VT(p->view)->setFrame(p->view, 0);
    VT(p->view)->release(p->view);
    p->view = 0, p->parent = 0;
}
int vh_editor_is_open(const vh_inst *p) { return p && p->view; }
