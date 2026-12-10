/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw's test plugin: a VST3 instrument in plain C, for the host's tests (desktop/test_plugin_host.c, and the
 * Windows self-test). Built the way most plugins are: a processor and a separate controller that find each other
 * through the host's messages, the controller mapping MIDI pitch bend and the mod wheel to parameters. It plays sine
 * notes (eight at once) at their velocity, its Level parameter and its bend (two semitones), and keeps its Level as its
 * state. What it was given is kept for the tests to read (ts_probe), and ts_edit moves its Level as an editor would.
 *   Linux:   gcc -std=gnu99 -O2 -shared -fPIC -Idesktop -o "NightClaw Test Synth.vst3/Contents/x86_64-linux/NightClaw Test Synth.so" desktop/vst3/test_synth.c -lm
 *   Windows: x86_64-w64-mingw32-gcc -std=gnu99 -O2 -shared -Idesktop -o "NightClaw Test Synth.vst3" desktop/vst3/test_synth.c -lm */
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "vst3_c_api.h"
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif
typedef Steinberg_tresult tresult;
typedef Steinberg_uint32 u32;
#define OK Steinberg_kResultOk
#define CALL SMTG_STDMETHODCALLTYPE
#define VT(o) ((o)->lpVtbl)
static int eq(const Steinberg_TUID a, const Steinberg_TUID b) { return !memcmp(a, b, 16); }
static const Steinberg_TUID PROC_CID = SMTG_INLINE_UID(0x4E43544Cu, 0x53594E54u, 0x50524F43u, 0x00000001u);
static const Steinberg_TUID CTRL_CID = SMTG_INLINE_UID(0x4E43544Cu, 0x53594E54u, 0x4354524Cu, 0x00000001u);
enum { P_LEVEL, P_BEND, P_MOD };

/* what the host did, for the tests: hello (the controller heard the processor), resets, the last velocity (x1000),
 * the bend (x1000), the mod (x1000), the tempo, edits (Level changes the processor took from the host's queue), the
 * level (x1000), the controller's own state seen on loading, the sample rate */
static long probe[16];
EXPORT long ts_probe(int k) { return k >= 0 && k < 16 ? probe[k] : 0; }
EXPORT void ts_probe_set(int k, long v) { if (k >= 0 && k < 16) probe[k] = v; }

/* ---- the processor */
typedef struct {
    Steinberg_Vst_IComponentVtbl *c;
    Steinberg_Vst_IAudioProcessorVtbl *a;
    Steinberg_Vst_IConnectionPointVtbl *p;
    int refs;
    struct Steinberg_FUnknown *host;
    struct Steinberg_Vst_IConnectionPoint *peer;
    double level, bend, mod, sr;
    struct { int note, on; float ph, amp, env; } v[8];
} proc_t;
#define PROC_OF(t, m) ((proc_t *)((char *)(t) - offsetof(proc_t, m)))
static tresult qi_proc(proc_t *s, const Steinberg_TUID iid, void **o)
{
    if (eq(iid, Steinberg_FUnknown_iid) || eq(iid, Steinberg_IPluginBase_iid) || eq(iid, Steinberg_Vst_IComponent_iid))
        *o = &s->c;
    else if (eq(iid, Steinberg_Vst_IAudioProcessor_iid))
        *o = &s->a;
    else if (eq(iid, Steinberg_Vst_IConnectionPoint_iid))
        *o = &s->p;
    else {
        *o = 0;
        return Steinberg_kNoInterface;
    }
    s->refs++;
    return OK;
}
static u32 rel_proc(proc_t *s)
{
    if (--s->refs > 0)
        return (u32)s->refs;
    free(s);
    return 0;
}
/* IComponent */
static tresult CALL c_qi(void *t, const Steinberg_TUID iid, void **o) { return qi_proc(PROC_OF(t, c), iid, o); }
static u32 CALL c_add(void *t) { return (u32)++PROC_OF(t, c)->refs; }
static u32 CALL c_rel(void *t) { return rel_proc(PROC_OF(t, c)); }
static tresult CALL c_init(void *t, struct Steinberg_FUnknown *ctx) { PROC_OF(t, c)->host = ctx; return OK; }
static tresult CALL c_term(void *t) { PROC_OF(t, c)->host = 0; return OK; }
static tresult CALL c_ctrl(void *t, Steinberg_TUID id) { (void)t; memcpy(id, CTRL_CID, 16); return OK; }
static tresult CALL c_io(void *t, Steinberg_Vst_IoMode m) { (void)t, (void)m; return OK; }
static Steinberg_int32 CALL c_nbus(void *t, Steinberg_Vst_MediaType ty, Steinberg_Vst_BusDirection d)
{
    (void)t;
    return (ty == Steinberg_Vst_MediaTypes_kAudio && d == Steinberg_Vst_BusDirections_kOutput) ||
           (ty == Steinberg_Vst_MediaTypes_kEvent && d == Steinberg_Vst_BusDirections_kInput);
}
static tresult CALL c_bus(void *t, Steinberg_Vst_MediaType ty, Steinberg_Vst_BusDirection d, Steinberg_int32 i, struct Steinberg_Vst_BusInfo *b)
{
    (void)t;
    if (i || c_nbus(t, ty, d) != 1)
        return Steinberg_kInvalidArgument;
    memset(b, 0, sizeof *b);
    b->mediaType = ty, b->direction = d, b->channelCount = ty == Steinberg_Vst_MediaTypes_kAudio ? 2 : 16;
    b->busType = Steinberg_Vst_BusTypes_kMain, b->flags = Steinberg_Vst_BusInfo_BusFlags_kDefaultActive;
    return OK;
}
static tresult CALL c_route(void *t, struct Steinberg_Vst_RoutingInfo *a, struct Steinberg_Vst_RoutingInfo *b) { (void)t, (void)a, (void)b; return Steinberg_kNotImplemented; }
static tresult CALL c_actbus(void *t, Steinberg_Vst_MediaType ty, Steinberg_Vst_BusDirection d, Steinberg_int32 i, Steinberg_TBool s) { (void)t, (void)ty, (void)d, (void)i, (void)s; return OK; }
static tresult CALL c_active(void *t, Steinberg_TBool s) { (void)t, (void)s; return OK; }
static tresult CALL c_setstate(void *t, struct Steinberg_IBStream *st)
{
    proc_t *s = PROC_OF(t, c);
    char m[4];
    double lv;
    Steinberg_int32 got = 0;
    VT(st)->read(st, m, 4, &got);
    if (got != 4 || memcmp(m, "TSYN", 4))
        return Steinberg_kResultFalse;
    VT(st)->read(st, &lv, sizeof lv, &got);
    if (got != (Steinberg_int32)sizeof lv)
        return Steinberg_kResultFalse;
    s->level = lv;
    probe[7] = (long)(lv * 1000.0 + 0.5);
    return OK;
}
static tresult CALL c_getstate(void *t, struct Steinberg_IBStream *st)
{
    proc_t *s = PROC_OF(t, c);
    VT(st)->write(st, "TSYN", 4, 0);
    VT(st)->write(st, &s->level, sizeof s->level, 0);
    return OK;
}
static Steinberg_Vst_IComponentVtbl C_VT = {c_qi, c_add, c_rel, c_init, c_term, c_ctrl, c_io, c_nbus, c_bus, c_route, c_actbus, c_active, c_setstate, c_getstate};
/* IAudioProcessor */
static tresult CALL a_qi(void *t, const Steinberg_TUID iid, void **o) { return qi_proc(PROC_OF(t, a), iid, o); }
static u32 CALL a_add(void *t) { return (u32)++PROC_OF(t, a)->refs; }
static u32 CALL a_rel(void *t) { return rel_proc(PROC_OF(t, a)); }
static tresult CALL a_arr(void *t, Steinberg_Vst_SpeakerArrangement *i, Steinberg_int32 ni, Steinberg_Vst_SpeakerArrangement *o, Steinberg_int32 no)
{
    (void)t, (void)i;
    return ni == 0 && no == 1 && o[0] == 3 ? OK : Steinberg_kResultFalse;
}
static tresult CALL a_getarr(void *t, Steinberg_Vst_BusDirection d, Steinberg_int32 i, Steinberg_Vst_SpeakerArrangement *a)
{
    (void)t;
    if (d != Steinberg_Vst_BusDirections_kOutput || i)
        return Steinberg_kInvalidArgument;
    *a = 3;
    return OK;
}
static tresult CALL a_size(void *t, Steinberg_int32 s) { (void)t; return s == Steinberg_Vst_SymbolicSampleSizes_kSample32 ? OK : Steinberg_kResultFalse; }
static u32 CALL a_lat(void *t) { (void)t; return 0; }
static tresult CALL a_setup(void *t, struct Steinberg_Vst_ProcessSetup *s) { PROC_OF(t, a)->sr = s->sampleRate; probe[9] = (long)s->sampleRate; return OK; }
static tresult CALL a_processing(void *t, Steinberg_TBool on)
{
    proc_t *s = PROC_OF(t, a);
    if (!on) {
        memset(s->v, 0, sizeof s->v);           /* (stopped: every voice gone) */
        probe[1]++;
    }
    return OK;
}
static tresult CALL a_process(void *t, struct Steinberg_Vst_ProcessData *d)
{
    proc_t *s = PROC_OF(t, a);
    int i, j, k;
    if (d->inputParameterChanges) {
        struct Steinberg_Vst_IParameterChanges *pc = d->inputParameterChanges;
        for (i = 0; i < VT(pc)->getParameterCount(pc); i++) {
            struct Steinberg_Vst_IParamValueQueue *q = VT(pc)->getParameterData(pc, i);
            Steinberg_int32 off, n = VT(q)->getPointCount(q);
            double v;
            if (n < 1 || VT(q)->getPoint(q, n - 1, &off, &v) != OK)
                continue;
            switch (VT(q)->getParameterId(q)) {
            case P_LEVEL: s->level = v, probe[6]++, probe[7] = (long)(v * 1000.0 + 0.5); break;
            case P_BEND: s->bend = v, probe[3] = (long)(v * 1000.0 + 0.5); break;
            case P_MOD: s->mod = v, probe[4] = (long)(v * 1000.0 + 0.5); break;
            }
        }
    }
    if (d->processContext)
        probe[5] = (long)(d->processContext->tempo + 0.5);
    if (d->inputEvents) {
        struct Steinberg_Vst_IEventList *el = d->inputEvents;
        struct Steinberg_Vst_Event e;
        for (i = 0; i < VT(el)->getEventCount(el); i++) {
            if (VT(el)->getEvent(el, i, &e) != OK)
                continue;
            if (e.type == Steinberg_Vst_Event_EventTypes_kNoteOnEvent) {
                const struct Steinberg_Vst_NoteOnEvent *n = &e.Steinberg_Vst_Event_noteOn;
                for (k = 0; k < 8 && s->v[k].amp > 0.0f; k++)
                    ;
                if (k == 8)
                    k = 0;
                s->v[k].note = n->pitch, s->v[k].on = 1, s->v[k].ph = 0.0f, s->v[k].amp = n->velocity, s->v[k].env = 1.0f;
                probe[2] = (long)(n->velocity * 1000.0f + 0.5f);
                probe[10]++;
                if (!probe[13] || n->pitch < probe[13])   /* (the lowest note it was given, from 0 set) */
                    probe[13] = n->pitch;
            } else if (e.type == Steinberg_Vst_Event_EventTypes_kNoteOffEvent)
                for (k = 0; k < 8; k++)
                    if (s->v[k].on && s->v[k].note == e.Steinberg_Vst_Event_noteOff.pitch)
                        s->v[k].on = 0;
            {   /* (how many it holds now, and the most at once) */
                int held = 0;
                for (k = 0; k < 8; k++)
                    held += s->v[k].on;
                probe[11] = held;
                if (held > probe[12])
                    probe[12] = held;
            }
        }
    }
    if (d->numOutputs < 1 || d->outputs[0].numChannels < 1)
        return OK;
    {
        float *l = d->outputs[0].Steinberg_Vst_AudioBusBuffers_channelBuffers32[0],
              *r = d->outputs[0].numChannels > 1 ? d->outputs[0].Steinberg_Vst_AudioBusBuffers_channelBuffers32[1] : 0;
        const float semis = (float)((s->bend - 0.5) * 4.0);
        for (j = 0; j < d->numSamples; j++)
            l[j] = 0.0f;
        for (k = 0; k < 8; k++) {
            float f, dph;
            if (s->v[k].amp <= 0.0f)
                continue;
            f = 440.0f * powf(2.0f, ((float)s->v[k].note - 69.0f + semis) / 12.0f);
            dph = 6.2831853f * f / (float)(s->sr > 0.0 ? s->sr : 44100.0);
            for (j = 0; j < d->numSamples; j++) {
                if (!s->v[k].on && (s->v[k].env *= 0.9995f) < 1e-4f) {
                    s->v[k].amp = 0.0f;
                    break;
                }
                l[j] += 0.3f * (float)s->level * s->v[k].amp * s->v[k].env * sinf(s->v[k].ph);
                if ((s->v[k].ph += dph) > 6.2831853f)
                    s->v[k].ph -= 6.2831853f;
            }
        }
        if (r)
            memcpy(r, l, (size_t)d->numSamples * sizeof *l);
    }
    return OK;
}
static u32 CALL a_tail(void *t) { (void)t; return 0; }
static Steinberg_Vst_IAudioProcessorVtbl A_VT = {a_qi, a_add, a_rel, a_arr, a_getarr, a_size, a_lat, a_setup, a_processing, a_process, a_tail};
/* IConnectionPoint: on connecting, a hello to the controller, in a message the host makes */
static tresult CALL p_qi(void *t, const Steinberg_TUID iid, void **o) { return qi_proc(PROC_OF(t, p), iid, o); }
static u32 CALL p_add(void *t) { return (u32)++PROC_OF(t, p)->refs; }
static u32 CALL p_rel(void *t) { return rel_proc(PROC_OF(t, p)); }
static tresult CALL p_connect(void *t, struct Steinberg_Vst_IConnectionPoint *o)
{
    proc_t *s = PROC_OF(t, p);
    struct Steinberg_Vst_IHostApplication *h = 0;
    struct Steinberg_Vst_IMessage *m = 0;
    s->peer = o;
    if (!s->host || VT(s->host)->queryInterface(s->host, Steinberg_Vst_IHostApplication_iid, (void **)&h) != OK || !h)
        return OK;
    if (VT(h)->createInstance(h, (char *)Steinberg_Vst_IMessage_iid, (char *)Steinberg_Vst_IMessage_iid, (void **)&m) == OK && m) {
        struct Steinberg_Vst_IAttributeList *a;
        VT(m)->setMessageID(m, "hello");
        a = VT(m)->getAttributes(m);
        VT(a)->setInt(a, "answer", 42);
        VT(a)->setBinary(a, "bytes", "abc", 3);
        VT(o)->notify(o, m);
        VT(m)->release(m);
    }
    VT(h)->release(h);
    return OK;
}
static tresult CALL p_disconnect(void *t, struct Steinberg_Vst_IConnectionPoint *o) { (void)o; PROC_OF(t, p)->peer = 0; return OK; }
static tresult CALL p_notify(void *t, struct Steinberg_Vst_IMessage *m) { (void)t, (void)m; return OK; }
static Steinberg_Vst_IConnectionPointVtbl P_VT = {p_qi, p_add, p_rel, p_connect, p_disconnect, p_notify};

/* ---- the controller */
typedef struct {
    Steinberg_Vst_IEditControllerVtbl *e;
    Steinberg_Vst_IMidiMappingVtbl *m;
    Steinberg_Vst_IConnectionPointVtbl *p;
    int refs;
    struct Steinberg_Vst_IComponentHandler *handler;
    double v[3];
} ctrl_t;
#define CTRL_OF(t, m) ((ctrl_t *)((char *)(t) - offsetof(ctrl_t, m)))
static ctrl_t *the_ctrl;                        /* (for ts_edit: the newest controller still alive) */
static ctrl_t *live[16];
static int nlive;
static tresult qi_ctrl(ctrl_t *s, const Steinberg_TUID iid, void **o)
{
    if (eq(iid, Steinberg_FUnknown_iid) || eq(iid, Steinberg_IPluginBase_iid) || eq(iid, Steinberg_Vst_IEditController_iid))
        *o = &s->e;
    else if (eq(iid, Steinberg_Vst_IMidiMapping_iid))
        *o = &s->m;
    else if (eq(iid, Steinberg_Vst_IConnectionPoint_iid))
        *o = &s->p;
    else {
        *o = 0;
        return Steinberg_kNoInterface;
    }
    s->refs++;
    return OK;
}
static u32 rel_ctrl(ctrl_t *s)
{
    if (--s->refs > 0)
        return (u32)s->refs;
    {
        int i, j = 0;
        for (i = 0; i < nlive; i++)
            if (live[i] != s)
                live[j++] = live[i];
        nlive = j;
        the_ctrl = nlive ? live[nlive - 1] : 0;
    }
    free(s);
    return 0;
}
static tresult CALL e_qi(void *t, const Steinberg_TUID iid, void **o) { return qi_ctrl(CTRL_OF(t, e), iid, o); }
static u32 CALL e_add(void *t) { return (u32)++CTRL_OF(t, e)->refs; }
static u32 CALL e_rel(void *t) { return rel_ctrl(CTRL_OF(t, e)); }
static tresult CALL e_init(void *t, struct Steinberg_FUnknown *c)
{
    (void)c;
    the_ctrl = CTRL_OF(t, e);
    if (nlive < 16)
        live[nlive++] = the_ctrl;
    return OK;
}
static tresult CALL e_term(void *t) { (void)t; return OK; }
static tresult CALL e_setcomp(void *t, struct Steinberg_IBStream *st)
{
    ctrl_t *s = CTRL_OF(t, e);
    char m[4];
    double lv;
    Steinberg_int32 got = 0;
    VT(st)->read(st, m, 4, &got);
    if (got == 4 && !memcmp(m, "TSYN", 4)) {
        VT(st)->read(st, &lv, sizeof lv, &got);
        if (got == (Steinberg_int32)sizeof lv)
            s->v[P_LEVEL] = lv;
    }
    return OK;
}
static tresult CALL e_setstate(void *t, struct Steinberg_IBStream *st)
{
    char m[8];
    Steinberg_int32 got = 0;
    (void)t;
    VT(st)->read(st, m, 8, &got);
    if (got == 8 && !memcmp(m, "TCTLview", 8))
        probe[8]++;
    return OK;
}
static tresult CALL e_getstate(void *t, struct Steinberg_IBStream *st) { (void)t; VT(st)->write(st, "TCTLview", 8, 0); return OK; }
static Steinberg_int32 CALL e_count(void *t) { (void)t; return 3; }
static tresult CALL e_info(void *t, Steinberg_int32 i, struct Steinberg_Vst_ParameterInfo *p)
{
    (void)t;
    if (i < 0 || i > 2)
        return Steinberg_kInvalidArgument;
    memset(p, 0, sizeof *p);
    p->id = (Steinberg_Vst_ParamID)i;
    p->defaultNormalizedValue = i == P_LEVEL ? 0.5 : i == P_BEND ? 0.5 : 0.0;
    {   /* (its title, for a host's own reading of one instance: "Level", "Bend", "Mod") */
        static const char *const T[3] = {"Level", "Bend", "Mod"};
        int k;
        for (k = 0; T[i][k]; k++)
            p->title[k] = (Steinberg_char16)T[i][k];
    }
    return OK;
}
static tresult CALL e_tostr(void *t, Steinberg_Vst_ParamID id, double v, Steinberg_Vst_String128 s) { (void)t, (void)id, (void)v; s[0] = 0; return OK; }
static tresult CALL e_fromstr(void *t, Steinberg_Vst_ParamID id, Steinberg_Vst_TChar *s, double *v) { (void)t, (void)id, (void)s, (void)v; return Steinberg_kResultFalse; }
static double CALL e_toplain(void *t, Steinberg_Vst_ParamID id, double v) { (void)t, (void)id; return v; }
static double CALL e_tonorm(void *t, Steinberg_Vst_ParamID id, double v) { (void)t, (void)id; return v; }
static double CALL e_get(void *t, Steinberg_Vst_ParamID id) { return id < 3 ? CTRL_OF(t, e)->v[id] : 0.0; }
static tresult CALL e_set(void *t, Steinberg_Vst_ParamID id, double v)
{
    if (id >= 3)
        return Steinberg_kInvalidArgument;
    CTRL_OF(t, e)->v[id] = v;
    return OK;
}
static tresult CALL e_handler(void *t, struct Steinberg_Vst_IComponentHandler *h) { CTRL_OF(t, e)->handler = h; return OK; }
static struct Steinberg_IPlugView *CALL e_view(void *t, Steinberg_FIDString n) { (void)t, (void)n; return 0; }
static Steinberg_Vst_IEditControllerVtbl E_VT = {e_qi, e_add, e_rel, e_init, e_term, e_setcomp, e_setstate, e_getstate, e_count, e_info, e_tostr, e_fromstr, e_toplain, e_tonorm, e_get, e_set, e_handler, e_view};
static tresult CALL m_qi(void *t, const Steinberg_TUID iid, void **o) { return qi_ctrl(CTRL_OF(t, m), iid, o); }
static u32 CALL m_add(void *t) { return (u32)++CTRL_OF(t, m)->refs; }
static u32 CALL m_rel(void *t) { return rel_ctrl(CTRL_OF(t, m)); }
static tresult CALL m_map(void *t, Steinberg_int32 bus, Steinberg_int16 ch, Steinberg_Vst_CtrlNumber cc, Steinberg_Vst_ParamID *id)
{
    (void)t;
    if (bus || ch)
        return Steinberg_kResultFalse;
    if (cc == Steinberg_Vst_ControllerNumbers_kPitchBend)
        *id = P_BEND;
    else if (cc == Steinberg_Vst_ControllerNumbers_kCtrlModWheel)
        *id = P_MOD;
    else
        return Steinberg_kResultFalse;
    return OK;
}
static Steinberg_Vst_IMidiMappingVtbl M_VT = {m_qi, m_add, m_rel, m_map};
static tresult CALL q_qi(void *t, const Steinberg_TUID iid, void **o) { return qi_ctrl(CTRL_OF(t, p), iid, o); }
static u32 CALL q_add(void *t) { return (u32)++CTRL_OF(t, p)->refs; }
static u32 CALL q_rel(void *t) { return rel_ctrl(CTRL_OF(t, p)); }
static tresult CALL q_connect(void *t, struct Steinberg_Vst_IConnectionPoint *o) { (void)t, (void)o; return OK; }
static tresult CALL q_disconnect(void *t, struct Steinberg_Vst_IConnectionPoint *o) { (void)t, (void)o; return OK; }
static tresult CALL q_notify(void *t, struct Steinberg_Vst_IMessage *m)
{
    struct Steinberg_Vst_IAttributeList *a = VT(m)->getAttributes(m);
    Steinberg_int64 v = 0;
    const void *b = 0;
    u32 n = 0;
    (void)t;
    if (!strcmp(VT(m)->getMessageID(m), "hello") && VT(a)->getInt(a, "answer", &v) == OK && v == 42 &&
        VT(a)->getBinary(a, "bytes", &b, &n) == OK && n == 3 && !memcmp(b, "abc", 3))
        probe[0] = 1;
    return OK;
}
static Steinberg_Vst_IConnectionPointVtbl Q_VT = {q_qi, q_add, q_rel, q_connect, q_disconnect, q_notify};
EXPORT int ts_edit(double level)                /* (an editor's knob: the controller tells the host) */
{
    ctrl_t *s = the_ctrl;
    if (!s || !s->handler)
        return -1;
    s->v[P_LEVEL] = level;
    VT(s->handler)->beginEdit(s->handler, P_LEVEL);
    VT(s->handler)->performEdit(s->handler, P_LEVEL, level);
    VT(s->handler)->endEdit(s->handler, P_LEVEL);
    return 0;
}

/* ---- the factory */
static tresult CALL f_qi(void *t, const Steinberg_TUID iid, void **o)
{
    if (eq(iid, Steinberg_FUnknown_iid) || eq(iid, Steinberg_IPluginFactory_iid) || eq(iid, Steinberg_IPluginFactory2_iid)) {
        *o = t;
        return OK;
    }
    *o = 0;
    return Steinberg_kNoInterface;
}
static u32 CALL f_ref(void *t) { (void)t; return 1; }
static tresult CALL f_info(void *t, struct Steinberg_PFactoryInfo *i) { (void)t; memset(i, 0, sizeof *i); strcpy(i->vendor, "NightClaw"); return OK; }
static Steinberg_int32 CALL f_count(void *t) { (void)t; return 2; }
static tresult CALL f_class(void *t, Steinberg_int32 i, struct Steinberg_PClassInfo *c)
{
    (void)t;
    if (i < 0 || i > 1)
        return Steinberg_kInvalidArgument;
    memset(c, 0, sizeof *c);
    memcpy(c->cid, i ? CTRL_CID : PROC_CID, 16);
    c->cardinality = 0x7FFFFFFF;
    strcpy(c->category, i ? "Component Controller Class" : "Audio Module Class");
    strcpy(c->name, "NightClaw Test Synth");
    return OK;
}
static tresult CALL f_create(void *t, Steinberg_FIDString cid, Steinberg_FIDString iid, void **o)
{
    (void)t;
    *o = 0;
    if (eq(cid, PROC_CID)) {
        proc_t *s = calloc(1, sizeof *s);
        tresult r;
        if (!s)
            return Steinberg_kOutOfMemory;
        s->c = &C_VT, s->a = &A_VT, s->p = &P_VT, s->level = 0.5, s->bend = 0.5, s->refs = 1;
        r = qi_proc(s, iid, o);
        rel_proc(s);
        return r;
    }
    if (eq(cid, CTRL_CID)) {
        ctrl_t *s = calloc(1, sizeof *s);
        tresult r;
        if (!s)
            return Steinberg_kOutOfMemory;
        s->e = &E_VT, s->m = &M_VT, s->p = &Q_VT, s->v[P_LEVEL] = 0.5, s->v[P_BEND] = 0.5, s->refs = 1;
        r = qi_ctrl(s, iid, o);
        rel_ctrl(s);
        return r;
    }
    return Steinberg_kNoInterface;
}
static tresult CALL f_class2(void *t, Steinberg_int32 i, struct Steinberg_PClassInfo2 *c)
{
    struct Steinberg_PClassInfo b;
    tresult r = f_class(t, i, &b);
    if (r != OK)
        return r;
    memset(c, 0, sizeof *c);
    memcpy(c->cid, b.cid, 16);
    c->cardinality = b.cardinality;
    strcpy(c->category, b.category);
    strcpy(c->name, b.name);
    strcpy(c->subCategories, i ? "" : "Instrument|Synth");
    strcpy(c->vendor, "NightClaw");
    strcpy(c->version, "1.0");
    strcpy(c->sdkVersion, "VST 3.7");
    return OK;
}
static Steinberg_IPluginFactory2Vtbl F_VT = {f_qi, f_ref, f_ref, f_info, f_count, f_class, f_create, f_class2};
static struct { Steinberg_IPluginFactory2Vtbl *v; } FACTORY = {&F_VT};
EXPORT struct Steinberg_IPluginFactory *GetPluginFactory(void) { return (struct Steinberg_IPluginFactory *)&FACTORY; }
#ifdef _WIN32
EXPORT int InitDll(void) { return 1; }
EXPORT int ExitDll(void) { return 1; }
#else
EXPORT int ModuleEntry(void *h) { (void)h; return 1; }
EXPORT int ModuleExit(void) { return 1; }
#endif
