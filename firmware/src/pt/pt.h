/* SPDX-License-Identifier: GPL-3.0-only */
/* T-WRECKS: Paleotone's sounds as voices for the layers (pt.c). Each layer that has one is a Paleotone part: its
 * sound one of its list (PT_N[layer]), its notes the layer's, its output read as floats (mono, about +-1 at a full
 * voice). Everything here runs where amb.c's render runs (the audio interrupt), after pt_init. */
#pragma once
#include <stdint.h>

enum { PT_DRONE, PT_SEQ, PT_LEAD, PT_SEQ2, PT_NLAYER };
enum { PT_CALLS = PT_NLAYER, PT_NPART };
#ifdef EN_DESKTOP                               /* (NightClaw PC: SAURUS's other twelve creatures after the eight, then
                                                 * Layered SAURUS 2's twenty-two, then Big Rex) */
#define PT_NCALL 43
#else
#define PT_NCALL 8
#endif
/* the sounds each layer offers (pt.c PT_LIST's); a layer's voice knob has them after its own voices */
#ifdef EN_DESKTOP                               /* NightClaw PC: the modelled instruments after them (pt.c) */
#define PT_NMD_DRONE 8
#define PT_NMD_SEQ 18
#define PT_NMD_LEAD 19
#else
#define PT_NMD_DRONE 0
#define PT_NMD_SEQ 0
#define PT_NMD_LEAD 0
#endif
#ifdef EN_DESKTOP                               /* NightClaw PC: the playable dinosaur voices (Layered SAURUS 2), last */
#define PT_NDN_DRONE 1
#define PT_NDN_LEAD 1
#else
#define PT_NDN_DRONE 0
#define PT_NDN_LEAD 0
#endif
#ifdef EN_DESKTOP                               /* NightClaw PC: each melodic layer's Surge (a VST3 plugin, desktop/vst_host.c),
                                                 * last on its list; the plugin of layer l is slot l */
#define PT_NPL 1
#else
#define PT_NPL 0
#endif
#define PT_NDRONE (30 + PT_NMD_DRONE + PT_NDN_DRONE + PT_NPL)
#define PT_NSEQ (26 + PT_NMD_SEQ + PT_NPL)
#define PT_NLEAD (22 + PT_NMD_LEAD + PT_NDN_LEAD + PT_NPL)
#define PT_NSEQ2 (38 + PT_NMD_SEQ + PT_NPL)
extern const uint8_t PT_N[PT_NPART];

void pt_init(void);
void pt_clean_organ(int on); /* clean Temple support in the approved taiko scene */
const char *pt_name(int layer, int k);          /* its name as the screen shows it (9 characters at most) */
int pt_mono(int layer, int k);                  /* 1: a mono sound (one note at a time) */
void pt_sound(int layer, int k);                /* the layer plays sound k of its list; k < 0: none (its own voice) */
int pt_is(int layer);                           /* the sound the layer plays + 1, 0: none */
/* a note (MIDI 0..127, velocity 1..127); gate: samples until it lets go by itself (0: until pt_note_off) */
void pt_note_on(int layer, int note, int vel, uint32_t gate);
void pt_note_off(int layer, int note);
#ifdef EN_DESKTOP
void pt_bend(int layer, float semis);            /* NightClaw PC: pitch bend, semitones */
/* NightClaw PC: what the modelled instruments (MODEL) take from the layer: its Tone (1 at the knob's middle, moved by
 * its Movement; 0: none, the Drone's Colour filters it as every Drone sound), the Lead's Vibrato knob (-1: none), its
 * glide (ms), its key velocity (0..1). Other sounds ignore it */
void pt_desktop_expr(int layer, float tone, float vib, float glide_ms, float vel);
int pt_is_model(int layer);                     /* 1: the layer plays a modelled instrument */
/* NightClaw PC (20 November 2026): each melodic layer's plugin, last on its list ("Surge"), a VST3 instrument the app
 * loads for it (pc_plugins.c, vst_host.c); layer l's plugin is slot l. The Lead's plays one line, the others chords. pt.c plays them through these, set once by the app (none set,
 * or a slot empty: silence). The plugin's own patch is its sound; around it the Lead's Level and the slot's trim, its
 * Tone (a 24 dB an octave low-pass, as the guitars'), its envelope (a volume envelope, each stage the plugin's own until
 * it is set), the key's velocity, the pitch bend and the Vibrato knob (both as the plugin's pitch bend), the scene's
 * tempo; mono legato, as the Lead's other sounds (a note's new attack, then the old one let go) */
typedef struct {
    void (*note)(int slot, int note, int vel, int on);   /* note -1, off: every note it holds */
    void (*bend)(int slot, float semis);         /* the bend and vibrato together, semitones */
    void (*tempo)(int slot, int bpm);
    void (*reset)(int slot);                     /* every note let go and its sound stopped */
    int (*render)(int slot, float *l, float *r, int n);   /* 1: it sounded */
    const char *(*name)(int slot);               /* its label, 0 or "": the list's own ("Surge") */
} pt_plug_ops_t;
void pt_plug_ops(const pt_plug_ops_t *ops);
int pt_plug_slot(int layer, int k);             /* sound k of the layer's list: its plugin slot (the layer), -1: not one */
int pt_is_plug(int layer);                      /* the slot the layer plays + 1, 0: not a plugin */
void pt_desktop_note_vel(int layer, int vel);   /* the velocity its next notes reach a plugin at (1..127) */
/* the next n samples of the layer in stereo (a plugin's own stereo; any other sound the same on both) */
int pt_render2(int layer, float *l, float *r, uint32_t n);
/* (21 November 2026) a layer whose plugin is NightClaw's Surge, its controls Surge's own (desktop/pc_plugins.c): its
 * envelope and Tone are the plugin's, none of pt.c's around it (pt_plug_own 1); the Tone's live factor (its Movement,
 * the sweeps: 1, none) moves the plugin's own cutoff (amb.c sets it, pc_plugins.c reads it) */
extern uint8_t pt_plug_own[PT_NPART];
extern float pt_plug_cut_mul[PT_NPART];
#endif
void pt_notes_off(int layer);                   /* everything it holds let go (its tails ring on) */
void pt_quiet(int layer);                       /* everything it plays, now (a voice change, a panic) */
/* the next n samples of the layer into out (written, not added); 0: nothing sounds (out left as it was) */
int pt_render(int layer, float *out, uint32_t n);
int pt_voices(void);                            /* Paleotone's voices sounding now, every layer's (of 8) */

/* Original TRIBE kit's BOOM, SKIN and LOG models, independent of melodic voices. */
void pt_skin_hit(int lane, int velocity, int tone, int decay);
int pt_skin_render(float *out, uint32_t n);
void pt_skin_quiet(void);

void pt_envelope(int layer,int stage,int value);
int pt_envelope_value(int layer,int stage);
uint32_t pt_envelope_ms10(int value);
#ifdef EN_DESKTOP
/* NightClaw PC: SAURUS's controls on a layer playing a SAURUS voice (pt.c): CALL SIZE SWOOP LEN GROWL BRTH MOUTH WILD,
 * the LFO's RATE WAVE SYNC FADE, its depth to the pitch, the mouth and the level, the envelope's to the mouth */
enum { PT_NSAU = 16, PT_SAU_OWN = -32768 };
int pt_is_saurus(int layer);                    /* 1: it plays a SAURUS voice (Classic or SAURUS 2) */
void pt_saurus(int layer, int k, int value);    /* set control k (PT_SAU_OWN: the voice's own again) */
int pt_saurus_value(int layer, int k);          /* what it plays now */
int pt_saurus_own(int layer, int k);            /* the voice's own */
void pt_saurus_range(int layer, int snd, int k, int *lo, int *hi);   /* for sound snd of the layer's list */
void pt_saurus_text(int layer, int snd, int k, int value, char *out);   /* as SAURUS shows it (12 bytes) */
int pt_saurus_preset(int layer, int k, int ctl); /* sound k's own control ctl, PT_SAU_OWN: not a SAURUS voice */
void pt_lfo_tempo(int bpm);                     /* the scene's tempo, for an LFO's SYNC */
#endif
