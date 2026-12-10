/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC's VST3 host (20 November 2026): a plugin instrument (Surge XT, RipplerX, any VST3 instrument) played as
 * one of the Lead's sounds. vst_host.c loads a .vst3, plays it notes, its pitch bend and mod wheel, gives it the
 * scene's tempo, and renders it in the engine's blocks; its state (its patch and every setting) is kept as bytes for the
 * project file; on Windows its own editor opens in a window the app gives it.
 *
 * Threads: vh_create, vh_destroy, the state calls and the editor run on the app's thread (the window's); vh_note,
 * vh_bend, vh_mod, vh_tempo, vh_reset and vh_process on the engine's (the audio callback, or the app's while it holds
 * the engine's lock). An instance is handed to the engine only once vh_create has returned it, and taken away before
 * vh_destroy (pc_engine.c swaps them under its lock). The editor's own edits reach the plugin's processor through a
 * queue the engine's thread empties at its next block. */
#pragma once
#include <stdint.h>

typedef struct vh_inst vh_inst;

/* a .vst3 (its bundle folder or the module file itself, UTF-8): its first instrument (else its first audio class),
 * set up for 44100 Hz stereo out, blocks up to max_block. 0 and err filled in on failure */
vh_inst *vh_create(const char *path, int max_block, char *err, int errcap);
void vh_destroy(vh_inst *p);
const char *vh_name(const vh_inst *p);          /* the class's name, as the plugin gives it ("Surge XT") */
const char *vh_vendor(const vh_inst *p);
int vh_has_bend(const vh_inst *p);              /* 1: it maps MIDI pitch bend to a parameter (pitch bend reaches it) */
int vh_has_mod(const vh_inst *p);               /* 1: the mod wheel too */

/* its state: the processor's and the controller's, together (malloc'd; free it). 0 on success */
int vh_get_state(vh_inst *p, uint8_t **out, int *len);
int vh_set_state(vh_inst *p, const uint8_t *data, int len);

/* the engine's thread */
void vh_note(vh_inst *p, int note, int vel, int on);   /* MIDI note 0..127, velocity 1..127; note -1, off: all */
void vh_bend(vh_inst *p, float x);              /* -1..1, the plugin's own bend range at the ends */
void vh_mod(vh_inst *p, float x);               /* 0..1 */
void vh_tempo(vh_inst *p, double bpm);
void vh_reset(vh_inst *p);                      /* every note let go and its sound stopped (its tails too) */
int vh_process(vh_inst *p, float *l, float *r, int n);   /* n <= max_block; 1: it sounded (l and r written either way) */
/* an effect (Surge XT Effects): il and ir its input (ir 0: il to both), its output to l and r; they may be the same */
int vh_process_in(vh_inst *p, const float *il, const float *ir, float *l, float *r, int n);
int vh_pending(const vh_inst *p);               /* 1: its editor's edits wait for a block (vh_process) to reach it */

/* its parameters (the app's thread, but vh_param_live the engine's): k an index into its list, a
 * value normalised 0..1 as VST3 has them. vh_param_find: by its title ("A Filter 1 Cutoff"), -1 if none;
 * vh_param_get: its value now, as its controller has it; vh_param_text: a value as the plugin writes it ("1.2 kHz");
 * vh_param_live: set at its next block (the processor's; the controller is not told directly) */
int vh_param_count(const vh_inst *p);
const char *vh_param_title(const vh_inst *p, int k);
int vh_param_find(const vh_inst *p, const char *title);
double vh_param_get(vh_inst *p, int k);
int vh_param_text(vh_inst *p, int k, double v, char *out, int cap);
void vh_param_live(vh_inst *p, int k, double v, int before_notes);   /* (before_notes 1: this block's notes wait for it) */
void vh_param_show(vh_inst *p, int k, double v);   /* (the app's thread: its controller told, its editor shows it) */
void vh_sync(vh_inst *p);
void vh_param_retitle(vh_inst *p);              /* (the app's thread: titles read again; an effect's change with its type) */                       /* (the app's thread: its controller told the processor's state now) */

/* its editor (Windows: parent an HWND; elsewhere none). vh_editor_open: 0 and its size in pixels, the window to be
 * that size inside; the plugin may ask for another (vh_editor_resized's callback) */
int vh_editor_open(vh_inst *p, void *parent, int *w, int *h);
void vh_editor_close(vh_inst *p);
int vh_editor_is_open(const vh_inst *p);
typedef void (*vh_resize_fn)(void *parent, int w, int h);
void vh_editor_resized(vh_resize_fn fn);        /* (called on the app's thread when a plugin asks for a new size) */
