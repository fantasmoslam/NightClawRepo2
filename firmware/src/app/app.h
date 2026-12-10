/* SPDX-License-Identifier: GPL-3.0-only */
/* BERLIN app: the project (everything that is saved) and the app's entry points. Included by the unity
 * build after gfx.c (drawing helpers in scope) and by the host simulator. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "../dsp/amb.h"

#ifndef EN_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define EN_VERSION "DEV"
#endif
#define PROJ_MAGIC 0x314C5242u           /* "BRL1": DUB-1's ("DUB1") and AMB-1's ("ENO1") projects give the recipes */
#define PROJ_FORMAT 11u                  /* clean dinosynth bank; prior formats reset */
#define NPIECES EN_NPIECES

typedef struct {
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint8_t pings[EN_SEQ_N];             /* its patterns as they were left (en_seq_get) */
    uint8_t pings_ok;                    /* 0: none kept (a recipe, or a project from 1.0.0): grown afresh */
    uint8_t screen;                      /* its screen view, 0..2: ripples, scope, spectrum (before 1.2.0: 0) */
} slot_t;

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];              /* the piece playing, as it is now (amb.h P_*) */
    uint16_t pool;                       /* its scale, relative to the root (bit 0 = the root) */
    uint8_t leds;                        /* lights: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint8_t piece;                       /* which piece */
    uint8_t screen;                      /* the Dub page's middle: 0 ripples, 1 scope, 2 spectrum (HOME again) */
    uint8_t rsv0;
    slot_t slot[NPIECES];                /* every piece as it was left (Tune and MIDI out are global) */
    uint8_t envelope[NPIECES][EN_ENV_LAYERS][4]; /* 0: instrument, 1..128: manual */
    uint8_t rsv[16];                     /* room to grow */
#ifdef EN_DESKTOP
    uint8_t beat[NPIECES];               /* (NightClaw PC, 19 November 2026) each scene's beat; the hardware keeps its
                                          * in rsv's nibbles, which held the desktop's first thirty */
#endif
} project_t;

extern project_t proj;

int project_drum_pattern(void);
void project_drum_pattern_set(int i);
void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
int project_save(void);                  /* 0 = saved and verified */
void project_apply(void);                /* every value to the engine (boot, load) */
const char *piece_name(int i);
void project_piece(int i);               /* the playing piece kept, piece i taken up as it was left */
void project_piece_reset(void);          /* the playing piece back to its recipe */

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);
#define UI_SPLASH_HOLD_MS 3000u
#define UI_SPLASH_N 1                    /* static title: only frame zero is drawn */
void ui_splash(int f);                   /* frame f of the launch screen (the last: as it stays) */

int project_envelope(int layer,int stage);
void project_envelope_set(int layer,int stage,int value);
