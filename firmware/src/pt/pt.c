/* SPDX-License-Identifier: GPL-3.0-only */
/* T-WRECKS: Paleotone's sounds as voices for NACHTFAHRT's layers (pt.h), a unit of its own.
 *
 * The files in this folder are Paleotone's synth: its engines, voices, parameters and presets, from
 * github.com/fantasmoslam/paleotone at 6f027f0 (on SLOOP and Felucca, by Leo Kuroshita and the others named in each
 * file), as they are there, but for:
 *   core.h        NSTEP may be set before it (here 16: no patterns are played, ~6 KB of RAM less); the parts (trk)
 *                 may go in a section of the includer's (here the pool)
 *   engines.c     the big engines' state (eng_arena) for the first ENG_ARENAS parts (here the four layers')
 *   eng_sample.c  a stub: the SAMPLE engine's recordings (205 KB) are not built; engine 4 keeps its number, silent
 *   eng_grain.c   a stub: GRAIN reads those recordings; engine 8 keeps its number, silent
 *   felucca_*.h   the tables Paleotone's build generates (tools/gen_tables.py, gen_fm6_patches.py, gen_drumkits.py)
 * Each layer with a Paleotone sound is a Paleotone part (track 0..3; Paleotone's shared budget of 8 voices across
 * them), rendered as Paleotone renders it (voice.c track_render, 32-sample blocks), its LEVEL and the sound's level
 * trim applied; its own sends, drive and insert are not: the layer's echo and plate are NACHTFAHRT's. The blocks are
 * read out as floats at whatever length the render asks (pt_render), so a note starts at the next block's edge
 * (0.7 ms at most). */
#include "pt.h"
#define memset pt_memset             /* (Paleotone's libc.c, renamed: the firmware has its own) */
#define memcpy pt_memcpy
#define memcmp pt_memcmp
#define bootguard pt_bootguard       /* (core.h's; the firmware's is its own) */
#ifndef NSTEP
#define NSTEP 16
#endif
#define ENG_ARENAS PT_NLAYER         /* (engines.c: the big engines' state, the four layers' parts only) */
#ifdef EN_HOST
#define TRK_SECTION
#else
#define TRK_SECTION __attribute__((section(".pool")))   /* (core.h's parts: RAM's .bss is full) */
#endif
#include "felucca_tables.h"
#include "libc.c"
#include "core.h"
#include "cpu1.h"
static int cpu1_run(cpu1_job_t fn, uint32_t arg) { (void)fn, (void)arg; return 0; }   /* (one core: voice.c never asks) */
static int cpu1_wait(void) { return 0; }
static int cpu1_on(void) { return 0; }
static uint32_t cpu1_ticks(void) { return 0; }
#include "engines.c"
#include "drums.c"
#include "params.c"
static uint8_t pt_env_custom[PT_NPART],pt_env_base[PT_NPART][4],pt_env_override[PT_NPART][4];
#ifdef EN_DESKTOP
static int pt_desktop_bend_range;                /* NightClaw PC: pt_bend's fixed range (12), 0 until it is used */
static int pt_lfo_bpm = 120;                     /* NightClaw PC: the scene's tempo, for an LFO's SYNC (voice.c; G_BPM
                                                  * stays as it was, for the delays' note values) */
static int16_t pt_sau_over[PT_NPART][PT_NSAU];   /* (pt_saurus: each layer's SAURUS controls; PT_SAU_OWN: the voice's) */
static float pt_bend_semis[PT_NPART];            /* (pt_bend's, for a plugin: its own pitch bend) */
#endif
#include "voice.c"
#ifdef EN_DESKTOP
void pt_bend(int layer, float semis)             /* NightClaw PC: a layer's pitch bend in semitones, -12..12 */
{
    float b;
    if ((unsigned)layer >= PT_NPART)
        return;
    pt_desktop_bend_range = 12;
    pt_bend_semis[layer] = semis < -12.0f ? -12.0f : semis > 12.0f ? 12.0f : semis;
    b = semis * (8192.0f / 12.0f);
    trk[layer].bend = (int16_t)(b < -8192.0f ? -8192 : b > 8191.0f ? 8191 : (int)b);
}
#endif

#ifdef EN_DESKTOP
#define PT_E_PLUG 0xFFu                          /* (a plugin slot's "engine": none of Paleotone's) */
#define PT_PLUG_G 0.45f
#endif
/* ---- the lists: each layer's sounds, in the order its knob turns through them (dark first: pads and drones for the
 * Drone, struck things for the Sequences, horns and voices for the Lead), each a preset of one engine by its name */
typedef struct {
    uint8_t e;                       /* the engine (core.h ENGI_*, the ENGINES[] index) */
    const char *preset, *name;       /* its preset's name in the engine, and the name the screen shows */
    float g;                         /* its level against the list's others (tests/host/twr_voice_test.c: by RMS, each
                                      * at its layer's median; 0: 1.0) */
} pt_snd_t;
static const pt_snd_t DRONE_SND[PT_NDRONE] = {
    {14, "TUNDRA", "Tundra", 2.065f}, {14, "EARTHQUAKE", "Quake", 1.905f}, {14, "PRIMEVAL", "Primeval", 1.818f}, {14, "SWAMP FIDDLE", "Fiddle", 2.618f},
    {10, "BOWED METAL", "Bow Metal", 5.702f}, {10, "BOWED BONE", "Bow Bone", 6.124f},
    {5, "DEEP CHANT", "Chant", 0.351f}, {5, "NIGHT WAIL", "Wail", 1.300f}, {5, "SPIRIT VOX", "Spirit", 0.850f},
    {5, "CHOIR AAH", "Aah Choir", 0.582f}, {5, "EPIC CHOIR", "Big Choir", 0.910f}, {3, "DINO CHOIR", "Dino Vox", 1.116f},
    {0, "ICE AGE PAD", "Ice Age", 5.598f}, {0, "JUNGLE PAD", "Jungle", 1.268f}, {0, "SOFT PAD", "Soft Pad", 1.143f},
    {0, "STRINGS", "Strings", 0.976f}, {0, "EPIC STRINGS", "Epic Str", 1.028f}, {0, "FERN SWELL", "Swell", 2.529f},
    {0, "STAR SKY", "Star Sky", 0.806f}, {2, "RESIN PAD", "Resin Pad", 1.019f}, {6, "PANGAEA PAD", "Pangaea", 1.149f},
    {6, "SKY STRINGS", "Sky Str", 0.877f}, {6, "SPORE CLOUD", "Spores", 1.271f}, {6, "AURORA PAD", "Aurora", 0.974f},
    {9, "GLACIER PAD", "Glacier", 2.556f}, {7, "TEMPLE ORGAN", "Temple", 1.327f},
    {0, "CONCERT CELLO", "Cello", 1.0f}, {0, "DARK CELLO", "Cello Low", 1.0f},
    {0, "DEEP SUB PAD", "Sub Pad", 0.65f}, {0, "FAT BASS PAD", "Fat Pad", 0.85f},
#ifdef EN_DESKTOP   /* (NightClaw PC: the instruments modelled on recordings, eng_model.c) */
    {ENGI_MODEL, "MD CELLOS", "Cellos", 1.517f}, {ENGI_MODEL, "MD CELLOS TREM", "Tremolo", 3.754f}, {ENGI_MODEL, "MD CELLO", "SoloCello", 2.165f},
    {ENGI_MODEL, "MD HARMONICA", "Harmonica", 2.404f}, {ENGI_MODEL, "MD SPECIAL20", "Special20", 2.168f}, {ENGI_MODEL, "MD SUPER64", "Super 64", 4.145f},
    {ENGI_MODEL, "MD TIMPANI ROLL", "Timp Roll", 2.087f}, {ENGI_MODEL, "MD GONG", "Gong", 8.000f},
    {ENGI_SAURUS2, "SAUROPOD BELLOW", "Sauropod", 1.184f},   /* (19 November 2026: the playable dinosaur Drone, eng_saurus2.c;
                                                  * pt_levels.py --desktop, 3 dB under the synth) */
    {PT_E_PLUG, "SURGE", "Surge", PT_PLUG_G},   /* (the Drone's Surge: chords) */
#endif
};
static const pt_snd_t SEQ_SND[PT_NSEQ] = {
    {10, "KALIMBA", "Kalimba", 1.975f}, {10, "LOG MARIMBA", "Log Bars", 2.848f}, {10, "MARIMBA", "Marimba", 3.886f},
    {10, "TUSK TINES", "Tusk Tine", 0.908f}, {10, "GEODE BELLS", "Geode", 0.788f}, {10, "BELL TREE", "Bell Tree", 1.142f},
    {10, "WATER DROPS", "Waterdrop", 0.942f}, {10, "HARP", "Harp", 1.811f}, {10, "VALLEY HARP", "Vale Harp", 2.415f},
    {10, "SITAR VINE", "Sitar", 0.969f}, {10, "PLUCK", "Pluck", 3.690f}, {9, "SLIT DRUM", "Slit Drum", 3.281f},
    {9, "AMBER BELLS", "Amber", 0.893f}, {9, "BELL", "FM Bell", 0.935f}, {9, "TINE EP", "Tine EP", 0.638f}, {2, "BELL", "Bell", 1.027f},
    {2, "WIRE", "Wire", 0.558f}, {2, "ICE CRYSTAL", "Crystal", 0.487f}, {3, "EGG ARP", "Egg Arp", 0.623f}, {6, "RING BELL", "Ring Bell", 2.323f},
    {6, "PRIMAL STAB", "Primal", 1.187f}, {0, "SINE KEY", "Sine Key", 0.815f},
    {0, "CONCERT CELLO", "Cello", 1.0f}, {0, "DARK CELLO", "Cello Low", 1.0f},
    {0, "DEEP SUB PAD", "Sub Pad", 0.65f}, {0, "FAT BASS PAD", "Fat Pad", 0.85f},
#ifdef EN_DESKTOP
    {ENGI_MODEL, "MD CELLOS PIZZ", "Pizz", 1.243f}, {ENGI_MODEL, "MD CELLOS SPIC", "Spiccato", 0.774f}, {ENGI_MODEL, "MD CELLO STAC", "Cello Stc", 1.024f},
    {ENGI_MODEL, "MD CELLO PIZZ", "Cello Plk", 1.189f}, {ENGI_MODEL, "MD GUITAR", "Nylon Gtr", 0.893f}, {ENGI_MODEL, "MD BASS6", "Bass VI", 0.590f},
    {ENGI_MODEL, "MD BASS6 FLAT", "VI Flat", 0.756f}, {ENGI_MODEL, "MD BASS6 MUTE", "VI Mute", 0.948f}, {ENGI_MODEL, "MD BASS6 FINGER", "VI Finger", 0.551f},
    {ENGI_MODEL, "MD TRUMPET STAC", "Tpt Stac", 1.013f}, {ENGI_MODEL, "MD TIMPANI", "Timpani", 1.315f}, {ENGI_MODEL, "MD BASS DRUM", "Bass Drum", 0.920f},
    {ENGI_MODEL, "MD FRAME DRUM", "Frame Drm", 0.909f}, {ENGI_MODEL, "MD TOM", "Tom", 1.240f}, {ENGI_MODEL, "MD SLIT DRUM", "Log Drum", 0.951f},
    {ENGI_MODEL, "MD ANVIL", "Anvil", 1.421f}, {ENGI_MODEL, "MD GONG", "Gong", 0.520f}, {ENGI_MODEL, "MD SLAPSTICK", "Slapstick", 1.811f},
    {PT_E_PLUG, "SURGE", "Surge", PT_PLUG_G},   /* (the Sequence's Surge, and Sequence 2's: the list's tail is theirs) */
#endif
};
static const pt_snd_t LEAD_SND[PT_NLEAD] = {
    {9, "MAMMOTH", "Mammoth", 2.097f}, {9, "MAMMOTH CALL", "Mammoth 2", 1.822f}, {6, "BRONTO HORN", "Bronto", 2.084f},
    {0, "CANYON HORN", "Canyon", 0.715f}, {3, "BONE WHISTLE", "Whistle", 1.048f}, {3, "CAVE ECHO", "Cave Echo", 1.094f},
    {5, "SHAMAN", "Shaman", 0.576f}, {5, "VOX LEAD", "Vox Lead", 0.592f}, {3, "FOSSIL LEAD", "Fossil", 1.242f}, {0, "WIND", "Wind", 0.711f},
    {2, "TITAN BRASS", "Titan", 1.146f}, {6, "LAVA BRASS", "Lava", 0.685f}, {9, "BRASS", "FM Brass", 1.766f},
    {0, "AMBER LEAD", "Amber", 0.617f}, {0, "SAW LEAD", "Saw Lead", 1.014f}, {2, "RESO", "Reso", 3.451f}, {3, "WAVE LEAD", "Wave Lead", 2.075f},
    {6, "SYNC LEAD", "Sync Lead", 1.059f},
    {0, "CONCERT CELLO", "Cello", 1.0f}, {0, "DARK CELLO", "Cello Low", 1.0f},
    {0, "DEEP SUB PAD", "Sub Pad", 0.65f}, {0, "FAT BASS PAD", "Fat Pad", 0.85f},
#ifdef EN_DESKTOP   /* (mono: legato, as the Lead's others) */
    {ENGI_MODEL, "MD TRUMPET L", "Trumpet", 1.090f}, {ENGI_MODEL, "MD TRUMPET VIB L", "Tpt Vib", 0.951f}, {ENGI_MODEL, "MD TRUMPET STRAIGHT L", "Tpt Mute", 1.290f},
    {ENGI_MODEL, "MD TRUMPET HARMON L", "Harmon", 1.112f}, {ENGI_MODEL, "MD TRUMPET STAC L", "Tpt Stac", 1.966f}, {ENGI_MODEL, "MD HARMONICA L", "Harmonica", 1.263f},
    {ENGI_MODEL, "MD SPECIAL20 L", "Special20", 1.371f}, {ENGI_MODEL, "MD SPECIAL20 VIB L", "Spec Vib", 1.424f}, {ENGI_MODEL, "MD SUPER64 L", "Super 64", 1.300f},
    {ENGI_MODEL, "MD SUPER64 VIB L", "Super Vib", 1.392f}, {ENGI_MODEL, "MD CELLOS L", "Cellos", 1.352f}, {ENGI_MODEL, "MD CELLOS TREM L", "Tremolo", 0.919f},
    {ENGI_MODEL, "MD CELLO L", "SoloCello", 1.629f}, {ENGI_MODEL, "MD CELLO STAC L", "Cello Stc", 1.742f}, {ENGI_MODEL, "MD CELLO PIZZ L", "Cello Plk", 2.972f},
    {ENGI_MODEL, "MD GUITAR L", "Nylon Gtr", 1.440f}, {ENGI_MODEL, "MD BASS6 L", "Bass VI", 1.044f}, {ENGI_MODEL, "MD BASS6 FLAT L", "VI Flat", 1.413f},
    {ENGI_MODEL, "MD WHISTLE L", "Whistler", 0.692f},   /* (synthesised: desktop/sound-library/synth/whistle.py;
                                                  * pt_levels.py --desktop's 0.977, then 3 dB under: a near-pure tone
                                                  * carries further than its RMS says, err quiet) */
    {ENGI_SAURUS2, "REX ROAR LEAD", "Rex Roar", 0.342f},   /* (19 November 2026: the playable dinosaur Lead, eng_saurus2.c;
                                                  * pt_levels.py --desktop, 3 dB under the synth) */
    {PT_E_PLUG, "SURGE", "Surge", PT_PLUG_G},   /* (20 November 2026: the layer's Surge, desktop/vst_host.c; Surge XT's eight
                                                  * electric guitar patches at 0.5 came within 1 dB of the modelled guitars'
                                                  * median on the Lead (-36 .. -26 dB), so 0.45, a little under) */
#endif
};
static const pt_snd_t BASS_SND[PT_NSEQ2 - PT_NSEQ] = {   /* (Sequence 2's: these, then the Sequence's) */
    {9, "TAR PIT BASS", "Tar Bass", 0.977f}, {9, "TAR GROWL", "Tar Growl", 1.142f}, {0, "SUB BASS", "Sub Bass", 0.590f},
    {0, "SWAMP BASS", "Swamp", 0.742f}, {0, "STOMP BASS", "Stomp", 0.486f}, {2, "DEEP PULSE", "Pulse", 0.434f},
    {3, "WAVE BASS", "Wave Bass", 1.552f}, {5, "WOW BASS", "Wow Bass", 0.638f}, {6, "FAT BASS", "Fat Bass", 1.439f}, {9, "FM BASS", "FM Bass", 1.308f},
    {0, "SQR BASS", "Sqr Bass", 1.016f}, {0, "ACID", "Acid", 1.627f},
};
static const pt_snd_t CALL_SND[PT_NCALL] = {
    {12, "DISTANT HERD", "Herd", 0.455f}, {12, "RAPTOR CHAT", "Raptor", 1.027f},
    {12, "CREST HOOT", "Hoot", 0.386f}, {12, "HERD MOAN", "Moan", 0.607f},
    {12, "NEST CHIRPS", "Nest", 1.717f}, {12, "SWAMP CROAK", "Croak", 1.030f},
    {12, "HADRO HORN", "Hadro", 0.366f}, {12, "SAURO SNORT", "Snort", 1.884f},
#ifdef EN_DESKTOP   /* (18 November 2026: the rest of SAURUS's creatures, for the scenes' casts; appended, so the eight keep
                     * their numbers; levelled by their loudest 50 ms against the eight's median, then 2 dB under) */
    {12, "LOW GROWL", "Growl", 0.377f}, {12, "DEEP RUMBLE", "Rumble", 0.334f}, {12, "BRACHIO CALL", "Brachio", 0.339f},
    {12, "TYRANT ROAR", "Tyrant", 0.424f}, {12, "RAPTOR BARK", "Bark", 0.586f}, {12, "PTERO SHRIEK", "Ptero", 0.627f},
    {12, "FRILL HISS", "Frill", 0.628f}, {12, "TITAN APE", "Titan Ape", 0.434f}, {12, "MONSTER ROAR", "Monster", 0.385f},
    {12, "BABY REX", "Baby Rex", 0.439f}, {12, "SEA MONSTER", "Sea Beast", 0.378f}, {12, "COMPY PACK", "Compy", 0.872f},
    /* (18 November 2026: Layered SAURUS 2, eng_saurus2.c, its 22 creatures after Classic's 20, which keep their numbers;
     * levelled as those were: the loudest 50 ms against the first eight's median, then 2 dB under) */
    {ENGI_SAURUS2, "BRACHIO CALL", "Brachio 2", 0.702f}, {ENGI_SAURUS2, "TYRANT ROAR", "Tyrant 2", 0.702f}, {ENGI_SAURUS2, "RAPTOR BARK", "Bark 2", 0.889f},
    {ENGI_SAURUS2, "RAPTOR CHAT", "Raptor 2", 1.536f}, {ENGI_SAURUS2, "CREST HOOT", "Hoot 2", 0.434f}, {ENGI_SAURUS2, "PTERO SHRIEK", "Ptero 2", 1.148f},
    {ENGI_SAURUS2, "HERD MOAN", "Moan 2", 0.732f}, {ENGI_SAURUS2, "FRILL HISS", "Frill 2", 1.280f}, {ENGI_SAURUS2, "SAURO SNORT", "Snort 2", 0.771f},
    {ENGI_SAURUS2, "DEEP RUMBLE", "Rumble 2", 0.553f}, {ENGI_SAURUS2, "TITAN APE", "Ape 2", 0.705f}, {ENGI_SAURUS2, "NEST CHIRPS", "Nest 2", 1.632f},
    {ENGI_SAURUS2, "SWAMP CROAK", "Croak 2", 0.509f}, {ENGI_SAURUS2, "MONSTER ROAR", "Monster 2", 0.597f}, {ENGI_SAURUS2, "DISTANT HERD", "Herd 2", 0.655f},
    {ENGI_SAURUS2, "LOW GROWL", "Growl 2", 0.434f}, {ENGI_SAURUS2, "BABY REX", "BabyRex 2", 0.937f}, {ENGI_SAURUS2, "SEA MONSTER", "Sea Bst 2", 0.602f},
    {ENGI_SAURUS2, "HADRO HORN", "Hadro 2", 0.463f}, {ENGI_SAURUS2, "COMPY PACK", "Compy 2", 1.381f}, {ENGI_SAURUS2, "RAPTOR CRY", "Rap Cry 2", 0.936f},
    {ENGI_SAURUS2, "TITAN BOOM", "Boom 2", 0.603f},
    /* (19 November 2026: Big Rex, matched to Dylan's own T-rex call (eng_saurus2.c REX); levelled as the others) */
    {ENGI_SAURUS2, "BIG REX", "Big Rex", 0.702f},
#endif
};
const uint8_t PT_N[PT_NPART] = {PT_NDRONE, PT_NSEQ, PT_NLEAD, PT_NSEQ2, PT_NCALL};
#ifdef EN_DESKTOP
_Static_assert(PT_NMD_DRONE == MD_N_DRONE && PT_NMD_SEQ == MD_N_SEQ && PT_NMD_LEAD == MD_N_LEAD, "pt.h's counts: manifest.py's lists");
#endif
static const pt_snd_t *snd_of(int layer, int k)
{
    if ((unsigned)layer >= PT_NPART || k < 0 || k >= PT_N[layer])
        return 0;
    switch (layer) {
    case PT_DRONE: return &DRONE_SND[k];
    case PT_SEQ: return &SEQ_SND[k];
    case PT_LEAD: return &LEAD_SND[k];
    case PT_CALLS: return &CALL_SND[k];
    default: return k < PT_NSEQ2 - PT_NSEQ ? &BASS_SND[k] : &SEQ_SND[k - (PT_NSEQ2 - PT_NSEQ)];
    }
}
static int preset_of(const pt_snd_t *s)          /* its preset's index in its engine, -1: none */
{
    const engine_t *e = ENGINES[s->e % NENGINES];
    uint32_t k;
    for (k = 0; k < e->npresets; k++)
        if (str_eq(e->presets[k].name, s->preset))
            return (int)k;
    return -1;
}
#ifdef EN_DESKTOP
static const pt_plug_ops_t *plug_ops;
void pt_plug_ops(const pt_plug_ops_t *ops) { plug_ops = ops; }
int pt_plug_slot(int layer, int k)
{
    const pt_snd_t *s = snd_of(layer, k);
    return s && s->e == PT_E_PLUG && layer < PT_NLAYER ? layer : -1;
}
#endif
const char *pt_name(int layer, int k)
{
    const pt_snd_t *s = snd_of(layer, k);
#ifdef EN_DESKTOP
    if (s && s->e == PT_E_PLUG && plug_ops && plug_ops->name) {   /* (a slot's label, as the app names it) */
        const char *n = plug_ops->name(pt_plug_slot(layer, k));
        if (n && *n)
            return n;
    }
#endif
    return s ? s->name : "-";
}
int pt_mono(int layer, int k)
{
    const pt_snd_t *s = snd_of(layer, k);
    int pi;
#ifdef EN_DESKTOP
    if (s && s->e == PT_E_PLUG)
        return layer == PT_LEAD;                  /* (the Lead's: one line, as its other sounds; the others' chords) */
#endif
    pi = s ? preset_of(s) : -1;
    return pi >= 0 && ENGINES[s->e % NENGINES]->presets[pi].mono;
}

/* ---- the layers as parts */
#define NGATE 8
typedef struct {
    uint8_t snd;                     /* its sound + 1, 0: none */
    uint8_t pos;                     /* where pt_render reads in buf (CTL: a block is due) */
    uint8_t live;                    /* 1: buf holds sound (0: the block was silent) */
    float tg;                        /* its sound's level (pt_snd_t g) */
#ifdef EN_DESKTOP
    uint8_t plug;                    /* its plugin slot + 1, 0: not a plugin (pt_plug_ops_t) */
    uint8_t pstage;                  /* its volume envelope's stage: 0 rest, 1 attack, 2 decay and sustain, 3 release */
    uint8_t pq_n;                    /* its notes on their way to the plugin, at its next block (the velocity then) */
    int16_t pheld;                   /* the notes it holds */
    struct { uint8_t note, on, vel; } pq[64];   /* (vel 0: the layer's velocity at the block, the Lead's) */
    float penv, pvt, pvph;           /* the envelope's level; the vibrato's time since the attack and its phase */
    float plp[2][4];                 /* the Tone's low-pass, left and right */
    float bufr[CTL];                 /* (the right, for pt_render2: a plugin's own; the others' buf again) */
#endif
    uint8_t gn[NGATE];               /* the notes that let go by themselves, and the samples left of each (0: free) */
    uint32_t gl[NGATE];
    float buf[CTL];
} pt_layer_t;
static pt_layer_t lay[PT_NPART];
#ifdef EN_DESKTOP
static int pt_plug_vel[PT_NPART] = {100, 100, 100, 100, 100};
uint8_t pt_plug_own[PT_NPART];
float pt_plug_cut_mul[PT_NPART] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
int pt_is_plug(int layer) { return (unsigned)layer < PT_NPART && lay[layer].snd ? lay[layer].plug : 0; }
void pt_desktop_note_vel(int layer, int vel)
{
    if ((unsigned)layer < PT_NPART)
        pt_plug_vel[layer] = vel < 1 ? 1 : vel > 127 ? 127 : vel;
}
static void plug_queue(int layer, int note, int on, int vel)
{
    pt_layer_t *L = &lay[layer];
    if (L->pq_n == sizeof L->pq / sizeof L->pq[0]) {   /* (full, the plugin not rendered: the oldest dropped) */
        int i;
        for (i = 1; i < L->pq_n; i++)
            L->pq[i - 1] = L->pq[i];
        L->pq_n--;
    }
    L->pq[L->pq_n].note = (uint8_t)(note < 0 ? 255 : note), L->pq[L->pq_n].on = (uint8_t)on;
    L->pq[L->pq_n].vel = (uint8_t)(layer == PT_LEAD || vel < 1 ? 0 : vel > 127 ? 127 : vel);
    L->pq_n++;
    if (on) {                                     /* (an attack from silence: the envelope from its start) */
        if (L->pheld <= 0)
            L->pstage = 1;
        L->pheld++;
        L->pvt = 0.0f;                            /* (and the vibrato from its start, as the Lead's synth's) */
    } else if (L->pheld > 0 && !--L->pheld)
        L->pstage = 3;
}
static void plug_stop(int layer)                 /* (the plugin let go and stopped, its queue and envelope at rest) */
{
    pt_layer_t *L = &lay[layer];
    if (L->plug && plug_ops && plug_ops->reset)
        plug_ops->reset(L->plug - 1);
    L->pq_n = 0, L->pheld = 0, L->pstage = 0, L->penv = 0.0f;
    memset(L->plp, 0, sizeof L->plp);
}
#endif

void pt_init(void)
{
    uint32_t i, k;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (i = 0; i < NTRK; i++)
        for (k = 0; k < P_E0; k++)
            trk[i].p[k] = TP[k].def;
    memset(pt_env_custom,0,sizeof pt_env_custom);memset(pt_env_override,0,sizeof pt_env_override);
#ifdef EN_DESKTOP
    for (i = 0; i < PT_NPART; i++)
        for (k = 0; k < PT_NSAU; k++)
            pt_sau_over[i][k] = PT_SAU_OWN;
    pt_lfo_bpm = 120;
#endif
    fm6_init();
    for (i = 0; i < PT_NPART; i++) {
        lay[i].snd = 0;
        lay[i].pos = CTL;
#ifdef EN_DESKTOP
        lay[i].plug = 0, lay[i].pq_n = 0, lay[i].pheld = 0, lay[i].pstage = 0, lay[i].penv = 0.0f;
#endif
    }
}

/* Paleotone's ui.c apply_preset_to and set_engine_of, for a part that plays no pattern and has no user presets, no
 * arpeggiator kept, no locks: the engine and its preset, the rest of the sound to its defaults; the mix (LEVEL) kept */
static void load(track_t *t, uint32_t ei, uint32_t pi)
{
    const engine_t *e = ENGINES[ei % NENGINES];
    const preset_t *pr = &e->presets[pi % e->npresets];
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {                  /* (the old sound's voices gone at once: the caller faded it) */
        t->v[i].active = t->v[i].gate = 0;
        t->v[i].stage = 0;
        t->v[i].env = t->v[i].env_out = 0;
        t->v[i].pend = 0;
        memset(t->v[i].s, 0, sizeof t->v[i].s);   /* (the new sound's filters and noise from rest: an engine reading
                                                  * the old one's state as its own (the hurdy-gurdy's) ran away with it) */
    }
    t->nmono = 0, t->mono_note = 0, t->xp_n = 0, t->xf_on = 0, t->xf = 0, t->pold = 0;
    for (i = 0; i < P_E0; i++)
        if (i != P_LEVEL)
            t->p[i] = TP[i].def;
    t->eng_req = t->engine = (uint8_t)(ei % NENGINES);
    t->preset = (uint8_t)(pi % e->npresets);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)pr->e[i];
    if (ei == ENGI_ROAR)
        t->p[P_FTYPE] = (int16_t)(pi < 32u && ((GURDY_RING >> pi) & 1u));
    t->p[P_ATK] = pr->env[0];
    t->p[P_DEC] = pr->env[1];
    t->p[P_SUS] = pr->env[2];
    t->p[P_REL] = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_ED_FX] = preset_trim(ei % NENGINES, pi);
    t->p[P_VOICE] = pr->mono ? V_LEGATO : V_POLY;
    for (i = 0; i < 4u; i++)                        /* (no arpeggiator: the layers play their own notes) */
        t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : 0);
    preset_extras(t->p, pr);
    t->p[P_AMODE] = 0;
    for (i = 0; i < 8u; i++)
        t->pe_old[i] = t->p[P_E0 + i];
    fm6_track_loaded(t);
    fm6_poll();
}

static void pt_env_apply(int layer){
    static const uint8_t ids[4]={P_ATK,P_DEC,P_SUS,P_REL};int s;
    pt_env_custom[layer]=0;
    for(s=0;s<4;s++){int v=pt_env_override[layer][s];trk[layer].p[ids[s]]=v?v-1:pt_env_base[layer][s];pt_env_custom[layer]|=v!=0;}
    if(pt_env_custom[layer])trk[layer].p[P_ESYNC]=0;
}
void pt_envelope(int layer,int stage,int value){
    if((unsigned)layer>=PT_NPART||(unsigned)stage>=4)return;
    pt_env_override[layer][stage]=(uint8_t)(value<0?0:value>127?128:value+1);pt_env_apply(layer);
}
int pt_envelope_value(int layer,int stage){
    if((unsigned)layer>=PT_NPART||(unsigned)stage>=4)return 0;
    return pt_env_override[layer][stage]?pt_env_override[layer][stage]-1:pt_env_base[layer][stage];
}
uint32_t pt_envelope_ms10(int value){return TIME_MS_X10[(unsigned)value<128?value:0];}

#ifdef EN_DESKTOP
/* NightClaw PC (19 November 2026): SAURUS's own controls on a layer playing a SAURUS voice (the dinosaur voices, Layered
 * SAURUS 2's; the creature calls, Classic's and SAURUS 2's): its eight (CALL .. WILD), its LFO (RATE, WAVE, SYNC, FADE;
 * to the pitch, the mouth, the level) and its envelope to the mouth, each the voice's own until it is set (PT_SAU_OWN).
 * Kept per layer whatever it plays, applied only while it plays a SAURUS voice: on the change, and again whenever such
 * a voice is loaded. (The calls' layer: amb.c sets the calling creature's before each call) */
static const uint8_t PT_SAU_ID[PT_NSAU] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
                                           P_LRATE, P_LWAVE, P_LSYNC, P_LFADE, P_LD_PIT, P_LD_FLT, P_LD_AMP, P_ED_FLT};
static int16_t pt_sau_base[PT_NPART][PT_NSAU];   /* the loaded voice's own */
static int pt_sau_engine(int e) { return e == ENGI_SAURUS2 || e == ENGI_SAURUS; }
static int pt_sau_on(int layer) { return lay[layer].snd && !lay[layer].plug && pt_sau_engine(trk[layer].eng_req); }
static const param_desc_t *pt_sau_desc_of(int layer, int snd, int k)   /* control k's range and names for sound snd of the
                                                  * layer's list (SAURUS 2's when it isn't a SAURUS voice) */
{
    const pt_snd_t *s = snd_of(layer, snd);
    const engine_t *e = s && pt_sau_engine(s->e) ? ENGINES[s->e] : &ENG_SAURUS2;
    return PT_SAU_ID[k] >= P_E0 ? &e->edit[PT_SAU_ID[k] - P_E0] : &TP[PT_SAU_ID[k]];
}
static const param_desc_t *pt_sau_desc(int layer, int k) { return track_desc(&trk[layer], PT_SAU_ID[k]); }
static void pt_sau_apply(int layer)
{
    int k;
    if (!pt_sau_on(layer))
        return;
    for (k = 0; k < PT_NSAU; k++) {
        const param_desc_t *d = pt_sau_desc(layer, k);
        const int v = pt_sau_over[layer][k];
        trk[layer].p[PT_SAU_ID[k]] = (int16_t)(v == PT_SAU_OWN ? pt_sau_base[layer][k] : clamp(v, d->min, d->max));
    }
}
int pt_is_saurus(int layer) { return (unsigned)layer < PT_NPART && pt_sau_on(layer); }
void pt_saurus(int layer, int k, int value)
{
    if ((unsigned)layer >= PT_NPART || (unsigned)k >= PT_NSAU)
        return;
    pt_sau_over[layer][k] = (int16_t)(value == PT_SAU_OWN ? PT_SAU_OWN : clamp(value, -64, 127));
    pt_sau_apply(layer);
}
int pt_saurus_value(int layer, int k)            /* what it plays now: the set value, else the voice's own */
{
    if ((unsigned)layer >= PT_NPART || (unsigned)k >= PT_NSAU || !pt_sau_on(layer))
        return 0;
    return trk[layer].p[PT_SAU_ID[k]];
}
int pt_saurus_own(int layer, int k)              /* the voice's own (0: none on the layer) */
{
    return (unsigned)layer < PT_NPART && (unsigned)k < PT_NSAU && pt_sau_on(layer) ? pt_sau_base[layer][k] : 0;
}
void pt_saurus_range(int layer, int snd, int k, int *lo, int *hi)   /* (CALL's: Classic's or SAURUS 2's) */
{
    const param_desc_t *d;
    *lo = *hi = 0;
    if ((unsigned)k >= PT_NSAU)
        return;
    d = pt_sau_desc_of(layer, snd, k);
    *lo = d->min, *hi = d->max;
}
void pt_saurus_text(int layer, int snd, int k, int value, char *out)   /* as the SAURUS screen shows it, its unit after a
                                                  * space (<= 11 bytes) */
{
    const param_desc_t *d;
    const char *unit;
    char v[12];
    out[0] = 0;
    if ((unsigned)k >= PT_NSAU)
        return;
    d = pt_sau_desc_of(layer, snd, k);
    param_format(d, clamp(value, d->min, d->max), v, &unit);
    str_cpy(out, v, 7);
    if (unit[0]) {
        int n = 0;
        while (out[n])
            n++;
        out[n] = ' ';
        str_cpy(out + n + 1, unit, 4);
    }
}
int pt_saurus_preset(int layer, int k, int ctl)   /* sound k of the layer's list: control ctl as its preset sets it,
                                                  * PT_SAU_OWN when it isn't a SAURUS voice (load's, without loading) */
{
    const pt_snd_t *s = snd_of(layer, k);
    const preset_t *pr;
    int16_t p[P_COUNT];
    int pi, i;
    if (!s || !pt_sau_engine(s->e) || (unsigned)ctl >= PT_NSAU || (pi = preset_of(s)) < 0)
        return PT_SAU_OWN;
    pr = &ENGINES[s->e]->presets[pi];
    for (i = 0; i < P_E0; i++)
        p[i] = TP[i].def;
    for (i = 0; i < 8; i++)
        p[P_E0 + i] = (int16_t)pr->e[i];
    p[P_ED_FLT] = pr->fenv;
    preset_extras(p, pr);
    return p[PT_SAU_ID[ctl]];
}
#ifdef EN_HOST
int pt_host_param(int layer, int id)             /* (a test's: the layer's sound's parameter as it plays) */
{
    return (unsigned)layer < PT_NPART && (unsigned)id < P_COUNT ? trk[layer].p[id] : 0;
}
int pt_host_nparam(void) { return P_COUNT; }
void pt_host_seed(uint32_t s) { rng_state = s ? s : 1u; }   /* (a test's: the voices' dice from a known place, whatever
                                                  * was played before) */
#endif
void pt_lfo_tempo(int bpm) { pt_lfo_bpm = bpm < 20 ? 20 : bpm > 300 ? 300 : bpm; }
#endif

void pt_sound(int layer, int k)
{
    const pt_snd_t *s;
    int pi;
    if ((unsigned)layer >= PT_NPART)
        return;
    s = snd_of(layer, k);
#ifdef EN_DESKTOP
    if (s && s->e == PT_E_PLUG) {                 /* a plugin slot: nothing of Paleotone's engines (the old sound gone) */
        if (lay[layer].snd == k + 1)
            return;
        plug_stop(layer);
        pt_quiet(layer);
        lay[layer].plug = (uint8_t)(pt_plug_slot(layer, k) + 1);
        lay[layer].tg = s->g;
        trk[layer].p[P_ED_FX] = 0;                /* (no preset's trim: the slot's PT_PLUG_G and its own Gain) */
        lay[layer].pos = CTL;
        memset(lay[layer].gl, 0, sizeof lay[layer].gl);
        {   /* (its envelope's own: none, the plugin's patch as it is: at once, full, held, no release of its own) */
            static const uint8_t own[4] = {0, 0, 127, 0};
            memcpy(pt_env_base[layer], own, 4);
            pt_env_custom[layer] = 0;
            for (pi = 0; pi < 4; pi++)
                pt_env_custom[layer] |= pt_env_override[layer][pi] != 0;
        }
        lay[layer].snd = (uint8_t)(k + 1);
        return;
    }
    if (lay[layer].plug) {                        /* (from a plugin to another sound: the plugin let go and stopped) */
        plug_stop(layer);
        lay[layer].plug = 0;
        lay[layer].snd = 0;
    }
#endif
    pi = s ? preset_of(s) : -1;
    if (pi < 0) {
        pt_quiet(layer);
        lay[layer].snd = 0;
        return;
    }
    if (lay[layer].snd == k + 1)
        return;
    load(&trk[layer], s->e, (uint32_t)pi);
    {static const uint8_t ids[4]={P_ATK,P_DEC,P_SUS,P_REL};int j;for(j=0;j<4;j++)pt_env_base[layer][j]=(uint8_t)trk[layer].p[ids[j]];pt_env_apply(layer);}
    if (layer == PT_CALLS) trk[layer].p[P_VOICE] = V_MONO;
    if (s->e == 0 && pi >= 21) trk[layer].p[P_ED_FX] = 0; /* new voices have explicit list gains */
    lay[layer].tg = s->g > 0.0f ? s->g : 1.0f;
    if (layer == PT_SEQ2 && k >= PT_NSEQ2 - PT_NSEQ)
        lay[layer].tg *= 1.62f;                     /* (the Sequence's sounds on Sequence 2, lower: +4.2 dB, their median
                                                     * there; tools/pt_levels.py levels them on the Sequence) */
    memset(lay[layer].gl, 0, sizeof lay[layer].gl);
    lay[layer].snd = (uint8_t)(k + 1);
#ifdef EN_DESKTOP
    if (pt_sau_on(layer)) {                       /* (a SAURUS voice: its own, then what was set) */
        int j;
        for (j = 0; j < PT_NSAU; j++)
            pt_sau_base[layer][j] = trk[layer].p[PT_SAU_ID[j]];
        pt_sau_apply(layer);
    }
#endif
}
void pt_clean_organ(int on)
{
    track_t *t=&trk[PT_DRONE];
    if(lay[PT_DRONE].snd!=26u)return;
    t->p[P_E1]=on?-8:6;t->p[P_E3]=on?-1:2;t->p[P_E5]=on?0:8;t->p[P_E6]=on?0:10;t->p[P_E7]=on?0:1;
}
int pt_is(int layer) { return (unsigned)layer < PT_NPART ? lay[layer].snd : 0; }
#ifdef EN_DESKTOP
int pt_is_model(int layer) { return (unsigned)layer < PT_NPART && lay[layer].snd && !lay[layer].plug && trk[layer].eng_req == ENGI_MODEL; }
#endif

/* Drone chords sit high in the composer: give the new lower instruments
 * their intended register. Keyboard and sequence notes keep their written pitch. */
static int instrument_note(int layer, int note)
{
#ifdef EN_DESKTOP
    if (layer == PT_DRONE && trk[layer].engine == ENGI_MODEL) {   /* (a modelled instrument: its own place, MD_DRONE_DOWN) */
        const int down = MD_DRONE_DOWN[(unsigned)trk[layer].p[P_E0] % MD_NMODEL];
        return note >= down ? note - down : 0;
    }
#endif
#ifdef EN_DESKTOP
    if (lay[layer].plug)                          /* (22 November 2026: never the Drone's Surge, last in the list: its
                                                  * chord where it is written, not under the rule below) */
        return note;
#endif
    if (layer == PT_DRONE && lay[layer].snd >= 27u) {
        int down = lay[layer].snd >= 29u ? 24 : 12;
        return note >= down ? note - down : 0;
    }
    return note;
}
void pt_note_on(int layer, int note, int vel, uint32_t gate)
{
    pt_layer_t *L;
    int i, f = -1;
    if ((unsigned)layer >= PT_NPART || !lay[layer].snd || note < 0 || note > 127)
        return;
    note = instrument_note(layer, note);
    L = &lay[layer];
    for (i = 0; i < NGATE; i++)                     /* (the same note again: its old gate gone) */
        if (L->gl[i] && L->gn[i] == note)
            L->gl[i] = 0;
#ifdef EN_DESKTOP
    if (L->plug) {
        plug_queue(layer, note, 1, vel);          /* (the Lead's velocity: pt_desktop_note_vel's, at its next block;
                                                  * the others' their notes' own) */
    } else
#endif
    trk_note_on(&trk[layer], (uint32_t)note, (uint32_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel));
    if (!gate)
        return;
    for (i = 0; i < NGATE; i++)
        if (!L->gl[i] && f < 0)
            f = i;
    if (f < 0) {                                    /* (every gate in use: the nearest to its end lets go now) */
        f = 0;
        for (i = 1; i < NGATE; i++)
            if (L->gl[i] < L->gl[f])
                f = i;
#ifdef EN_DESKTOP
        if (L->plug)
            plug_queue(layer, L->gn[f], 0, 0);
        else
#endif
        trk_note_off(&trk[layer], L->gn[f]);
    }
    L->gn[f] = (uint8_t)note;
    L->gl[f] = gate;
}
void pt_note_off(int layer, int note)
{
    int i;
    if ((unsigned)layer >= PT_NPART || !lay[layer].snd)
        return;
    note = instrument_note(layer, note);
    for (i = 0; i < NGATE; i++)
        if (lay[layer].gl[i] && lay[layer].gn[i] == note)
            lay[layer].gl[i] = 0;
#ifdef EN_DESKTOP
    if (lay[layer].plug) {
        plug_queue(layer, note, 0, 0);
        return;
    }
#endif
    trk_note_off(&trk[layer], (uint32_t)note);
}
void pt_notes_off(int layer)
{
    track_t *t;
    uint32_t i;
    if ((unsigned)layer >= PT_NPART)
        return;
    t = &trk[layer];
    memset(lay[layer].gl, 0, sizeof lay[layer].gl);
#ifdef EN_DESKTOP
    if (lay[layer].plug) {                        /* (every note it holds let go: its tails ring on) */
        plug_queue(layer, -1, 0, 0);                 /* (-1: every note the plugin holds) */
        lay[layer].pheld = 0;
        if (lay[layer].pstage == 1 || lay[layer].pstage == 2)
            lay[layer].pstage = 3;
        return;
    }
#endif
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate)
            trk_note_off(t, t->v[i].note);
    t->nmono = 0, t->mono_note = 0;
}
void pt_quiet(int layer)
{
    track_t *t;
    uint32_t i;
    if ((unsigned)layer >= PT_NPART)
        return;
    t = &trk[layer];
    memset(lay[layer].gl, 0, sizeof lay[layer].gl);
    for (i = 0; i < NVOICE; i++) {
        t->v[i].active = t->v[i].gate = 0;
        t->v[i].stage = 0;
        t->v[i].env = t->v[i].env_out = 0;
        t->v[i].pend = 0;
    }
    t->nmono = 0, t->mono_note = 0, t->xp_n = 0;
    lay[layer].pos = CTL;
    lay[layer].live = 0;
#ifdef EN_DESKTOP
    if (lay[layer].plug)
        plug_stop(layer);                         /* (the plugin's, its tails too) */
#endif
}

int pt_voices(void) { return (int)voices_busy(); }

#ifdef EN_DESKTOP
static float plug_lp(float *z, float x, float G)  /* (one TPT low-pass stage) */
{
    const float v = (x - *z) * G, y = v + *z;
    *z = y + v;
    return y;
}
/* a plugin slot's block: its notes (at the velocity now), its bend and the Lead's vibrato, the tempo; then around what
 * it plays, its envelope (the stages set: a volume envelope; none set: as it is), the Tone, LEVEL and the trim */
static int plug_block(int layer)
{
    pt_layer_t *L = &lay[layer];
    const track_t *t = &trk[layer];
    const int slot = L->plug - 1;
    float l[CTL], r[CTL], e0 = L->penv, e1, g, fc;
    uint32_t i;
    int live, k;
    if (!plug_ops || !plug_ops->render) {
        L->pq_n = 0;
        return 0;
    }
    for (i = 0; i < L->pq_n; i++)
        plug_ops->note(slot, L->pq[i].note == 255 ? -1 : L->pq[i].note, L->pq[i].vel ? L->pq[i].vel : pt_plug_vel[layer], L->pq[i].on);
    L->pq_n = 0;
    {   /* the bend, and the Vibrato knob as the Lead's synth's: 0.004 semitones a step at 5.5 Hz, coming in from 0.4 s
         * after the attack to 0.8 s */
        const float vk = md_x_vib[layer] > 0.0f ? md_x_vib[layer] : 0.0f,
                    ramp = L->pvt < 0.4f ? 0.0f : L->pvt > 0.8f ? 1.0f : (L->pvt - 0.4f) * 2.5f;
        plug_ops->bend(slot, pt_bend_semis[layer] + vk * 0.004f * ramp * sinf(6.28318531f * L->pvph));
        L->pvt += (float)CTL / 44100.0f;
        if ((L->pvph += (float)CTL * 5.5f / 44100.0f) >= 1.0f)
            L->pvph -= 1.0f;
    }
    plug_ops->tempo(slot, pt_lfo_bpm);
    live = plug_ops->render(slot, l, r, CTL);
    /* the envelope: each stage the plugin's own (at once, full, held, its own release) until it is set; Surge's own
     * always, its envelope NightClaw's knobs */
    if (!pt_env_custom[layer] || pt_plug_own[layer])
        e1 = L->penv = 1.0f;
    else {
        const float blk = (float)CTL / 44100.0f;
        float sus = pt_env_override[layer][2] ? (float)t->p[P_SUS] / 127.0f : 1.0f;
        switch (L->pstage) {
        case 1:
            if (!pt_env_override[layer][0])
                L->penv = 1.0f, L->pstage = 2;
            else {
                L->penv += blk / ((float)pt_envelope_ms10(t->p[P_ATK]) * 0.0001f + 1e-4f);
                if (L->penv >= 1.0f)
                    L->penv = 1.0f, L->pstage = 2;
            }
            break;
        case 2:
            L->penv = sus + (L->penv - sus) * expf(-4.6f * blk / ((float)pt_envelope_ms10(t->p[P_DEC]) * 0.0001f + 1e-4f));
            break;
        case 3:
            if (pt_env_override[layer][3])
                L->penv *= expf(-4.6f * blk / ((float)pt_envelope_ms10(t->p[P_REL]) * 0.0001f + 1e-4f));
            break;
        default: break;
        }
        e1 = L->penv;
    }
    if (!live)
        return 0;
    g = (float)LEVEL_Q12[t->p[P_LEVEL] ? clamp(t->p[P_LEVEL] + t->p[P_ED_FX], 1, 127) : 0] * (L->tg / 4096.0f);
    fc = md_x_tone[layer] > 0.0f && !pt_plug_own[layer] ? 6000.0f * md_x_tone[layer] * md_x_tone[layer] : 0.0f;   /* (Surge's: its own filter) */
    for (i = 0; i < CTL; i++) {
        const float e = (e0 + (e1 - e0) * (float)(i + 1) / (float)CTL) * g;
        L->buf[i] = l[i] * e, L->bufr[i] = r[i] * e;
    }
    if (fc > 0.0f && fc < 18000.0f) {             /* the Tone: 24 dB an octave, as the guitars' and the models' */
        const float w = tanf(3.14159265f * fc / 44100.0f), G = w / (1.0f + w);
        for (i = 0; i < CTL; i++) {
            float x = L->buf[i], y = L->bufr[i];
            for (k = 0; k < 4; k++)
                x = plug_lp(&L->plp[0][k], x, G), y = plug_lp(&L->plp[1][k], y, G);
            L->buf[i] = x, L->bufr[i] = y;
        }
    }
    return 1;
}
#endif
static int block(int layer)                         /* the layer's next 32 samples into its buf; 0: none sounding */
{
    pt_layer_t *L = &lay[layer];
    track_t *t = &trk[layer];
    int32_t b[CTL];
    uint32_t i;
    float g;
    for (i = 0; i < NGATE; i++)                     /* the gates run down: their notes let go */
        if (L->gl[i]) {
            if (L->gl[i] > CTL)
                L->gl[i] -= CTL;
            else {
                L->gl[i] = 0;
#ifdef EN_DESKTOP
                if (L->plug)
                    plug_queue(layer, L->gn[i], 0, 0);
                else
#endif
                trk_note_off(t, L->gn[i]);
            }
        }
#ifdef EN_DESKTOP
    if (L->plug)
        return plug_block(layer);
#endif
    engine_block(t);
    /* LEVEL and the sound's trim (fx.c mix_part_run: LEVEL_Q12, Q12), Paleotone's full voice (+-32767 at Q15) at 1.0 */
    if (!track_render(t, b, CTL))
        return 0;
    g = (float)LEVEL_Q12[t->p[P_LEVEL] ? clamp(t->p[P_LEVEL] + t->p[P_ED_FX], 1, 127) : 0] * (L->tg / (4096.0f * 32768.0f));
    for (i = 0; i < CTL; i++)
        L->buf[i] = (float)b[i] * g;
    return 1;
}

int pt_render(int layer, float *out, uint32_t n)
{
    pt_layer_t *L;
    int any = 0;
    uint32_t j = 0;
    if ((unsigned)layer >= PT_NPART || !lay[layer].snd)
        return 0;
    L = &lay[layer];
    while (j < n) {
        uint32_t k;
        if (L->pos >= CTL) {
            L->live = (uint8_t)block(layer);
            if (!L->live) {                         /* (nothing sounding this block: silence, the block's time passed) */
                uint32_t i;
                for (i = 0; i < CTL; i++)
                    L->buf[i] = 0.0f;
#ifdef EN_DESKTOP
                memset(L->bufr, 0, sizeof L->bufr);
#endif
            }
            L->pos = 0;
        }
        any |= L->live;
        k = CTL - L->pos;
        if (k > n - j)
            k = n - j;
        while (k--)
            out[j++] = L->buf[L->pos++];
    }
    return any;
}

#ifdef EN_DESKTOP
int pt_render2(int layer, float *l, float *r, uint32_t n)
{
    pt_layer_t *L;
    int any = 0;
    uint32_t j = 0;
    if ((unsigned)layer >= PT_NPART || !lay[layer].snd)
        return 0;
    L = &lay[layer];
    while (j < n) {
        uint32_t k;
        if (L->pos >= CTL) {
            L->live = (uint8_t)block(layer);
            if (!L->live) {
                memset(L->buf, 0, sizeof L->buf);
                memset(L->bufr, 0, sizeof L->bufr);
            }
            L->pos = 0;
        }
        any |= L->live;
        k = CTL - L->pos;
        if (k > n - j)
            k = n - j;
        while (k--) {
            l[j] = L->buf[L->pos];
            r[j++] = L->plug ? L->bufr[L->pos] : L->buf[L->pos];
            L->pos++;
        }
    }
    return any;
}
#endif

/* Reuse Paleotone's exact TRIBE lane models without allocating a fifth
 * general-purpose synth arena or consuming the eight melodic voices. */
static struct {
    dv_coef_t coef;
    dv_voice_t voice;
    float gain;
} skin[3];
static float skin_buf[CTL];
static uint32_t skin_pos = CTL;
void pt_skin_quiet(void)
{
    memset(skin, 0, sizeof skin);
    memset(skin_buf, 0, sizeof skin_buf);
    skin_pos = CTL;
}
void pt_skin_hit(int lane, int velocity, int tone, int decay)
{
    static const uint8_t role[3] = {DV_KICK, DV_SNARE, DV_TOM};
    dv_param_t p;
    uint32_t type;
    if ((unsigned)lane >= 3u) return;
    type = DV_KTYPE(DV_NKIT, role[lane]);
    dv_default(&p, type);
    p.tone = (uint8_t)clamp(tone * 127 / 100, 0, 127);
    p.decay = (uint8_t)clamp(decay * 127 / 100, 0, 127);
    dv_setup(&skin[lane].coef, &p);
    skin[lane].gain = (float)clamp(velocity, 1, 127) * (1.0f / (127.0f * 32768.0f));
    dv_trigger(&skin[lane].voice);
}
int pt_skin_render(float *out, uint32_t n)
{
    uint32_t j=0, i, l;
    int any=0;
    while (j<n) {
        if (skin_pos >= CTL) {
            int32_t y[CTL];
            for (i=0; i<CTL; i++) skin_buf[i]=0.0f;
            for (l=0; l<3; l++) {
                if (!skin[l].voice.live && !skin[l].voice.trig) continue;
                dv_run(&skin[l].coef, &skin[l].voice, 0, y, CTL);
                for (i=0; i<CTL; i++) skin_buf[i]+=(float)y[i]*skin[l].gain;
            }
            skin_pos=0;
        }
        out[j]=skin_buf[skin_pos++];
        if (out[j] != 0.0f) any=1;
        j++;
    }
    return any;
}
