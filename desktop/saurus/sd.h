/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: the SAURUS creature designer (stage 1, December 2026), the offline part. A designed creature is up to
 * four layers (Body, Character, Detail, Breath), each a stretch of a source (a library recording, a mic take, the SAURUS
 * throat or noise) trimmed, reversed, gated, shifted in pitch and size, filtered, levelled and limited, placed at its
 * offset in the call; a call shape (pitch, loudness, size, brightness over the call) moves the layers that follow it.
 * Rendered offline at 44.1 kHz into 1-8 takes, the same settings always giving the same takes. Nothing here runs on the
 * audio thread; the engine plays the finished takes (amb.c des_, desktop/pc_designer.c).
 *
 *   sd_decode.c  WAV, MP3 and FLAC from memory (dr_wav, dr_mp3, dr_flac), to 44.1 kHz mono
 *   sd_dsp.c     the FFT, the resampler, onset markers, the filters, gate and limiter, the pitch and size shift, the
 *                design and its file, the render
 *   sd_throat.c  the SAURUS throat as a source: a legacy creature's call rendered by the synth built as a module of its
 *                own (throat_module.c), loaded fresh for each render */
#pragma once
#include <stdint.h>

#define SD_SR 44100
#define SD_MAX_SECONDS 30
#define SD_MAX (SD_MAX_SECONDS * SD_SR)           /* a call, and a layer's stretch of its source, at most 30 s */
#define SD_LAYERS 4
#define SD_TAKES 8
#define SD_CURVES 4
#define SD_POINTS 32
#define SD_NAME 64                                /* a creature's name, bytes with the 0 */
#define SD_FILE 260                               /* a source's file name (UTF-8), bytes with the 0 */
#define SD_FADE 64                                /* the anti-click fade at each end of a layer's stretch, samples */

enum { SD_SRC_NONE, SD_SRC_LIBRARY, SD_SRC_TAKE, SD_SRC_THROAT, SD_SRC_NOISE, SD_NSRC };
enum { SD_CV_PITCH, SD_CV_LOUD, SD_CV_SIZE, SD_CV_BRIGHT };
/* a layer's settings (each an integer; sd_field_* give their ranges, defaults and names) */
enum {
    SD_L_SOURCE,      /* SD_SRC_* */
    SD_L_CHANNEL,     /* a stereo file: 0 both mixed, 1 left, 2 right */
    SD_L_THROAT,      /* the throat: which legacy creature (0..PT_NCALL-1) */
    SD_L_NOTE,        /* the throat: its note (MIDI) */
    SD_L_HOLD,        /* the throat: how long its call is held, ms */
    SD_L_NOISE,       /* noise: 0 white, 1 pink, 2 brown */
    SD_L_LENGTH,      /* noise: its length, ms; the throat: the longest it may ring, ms */
    SD_L_IN,          /* the stretch of the source, in samples at 44.1 kHz: its first */
    SD_L_OUT,         /* ... and one past its last (0: the source's end) */
    SD_L_REVERSE,     /* 1: the stretch backwards */
    SD_L_LEVEL,       /* tenths of a dB */
    SD_L_OFFSET,      /* where it starts in the call, ms */
    SD_L_PITCH,       /* cents */
    SD_L_SIZE,        /* percent: 200 twice the size (its resonances an octave down), 50 half */
    SD_L_VARISPEED,   /* 1: tape-style, pitch and size together (and its length with them) */
    SD_L_FOLLOW,      /* 1: the call shape moves it (the Character layer always) */
    SD_L_LOWCUT,      /* Hz, 20: off */
    SD_L_HIGHCUT,     /* Hz, 20000: off */
    SD_L_GATE,        /* dB (of full scale), -96: off */
    SD_L_LIMIT,       /* dB (of full scale), 0: off */
    SD_L_N
};
enum { SD_C_TAKES, SD_C_VARIATION, SD_C_N };
enum { SD_S_NAME, SD_S_FILE, SD_S_SUM };          /* the strings: the creature's name, a layer's file and checksum */
#define SD_CHARACTER 1                            /* the layer whose call shape the others may follow */

typedef struct { int32_t t, v; uint8_t glide; } sd_point;       /* t ms into the call; glide 0: a jump to the next */
typedef struct { int32_t n; sd_point p[SD_POINTS]; } sd_curve;
typedef struct { int32_t v[SD_L_N]; char file[SD_FILE]; char sum[17]; } sd_layer;
typedef struct { char name[SD_NAME]; int32_t c[SD_C_N]; sd_layer l[SD_LAYERS]; sd_curve cv[SD_CURVES]; } sd_design;

/* the fields: layer -1 the creature's (SD_C_*), else a layer's (SD_L_*) */
int sd_field_min(int layer, int f);
int sd_field_max(int layer, int f);
int sd_field_default(int layer, int f);
const char *sd_field_key(int layer, int f);       /* its word in the file */
int sd_curve_min(int c);
int sd_curve_max(int c);
int sd_curve_neutral(int c);                      /* its value with no points: pitch 0, loudness 0 dB, size 100, brightness 100 */
const char *sd_curve_key(int c);

void sd_design_init(sd_design *d);                /* a new creature: one Character layer, no source yet */
int sd_name_ok(const char *name);                 /* 1: usable as a creature's name (and its file's) */
int sd_set(sd_design *d, int layer, int f, int v);   /* clamped into range; returns what was set */
int sd_get(const sd_design *d, int layer, int f);
int sd_curve_set(sd_design *d, int c, int n, const sd_point *p);   /* sorted by time, at most SD_POINTS; -1 bad */
double sd_curve_at(const sd_curve *cv, int c, double ms);   /* the curve's value at that time */
/* the .saurus file: text, UTF-8. write returns its length (out may be 0 to ask), parse 0 good, -1 not a creature */
int sd_write(const sd_design *d, char *out, int cap);
int sd_parse(sd_design *d, const char *text, int n);
uint64_t sd_checksum(const void *p, int n);       /* FNV-1a, 64-bit: a source file's (its "sum") */

/* audio: 44.1 kHz mono floats */
typedef struct { float *x; int32_t n; } sd_audio;
void sd_audio_free(sd_audio *a);
/* decode a WAV, MP3 or FLAC file's bytes (sd_decode.c): channel 0 both mixed, 1 left, 2 right; info (may be 0) its
 * rate, channels and frames as found. 0 good, -1 not a file it reads, -2 longer than max_seconds */
typedef struct { int32_t rate, channels; int64_t frames; int32_t format; } sd_info;   /* format: 1 WAV, 2 MP3, 3 FLAC */
int sd_decode(const void *data, int n, int channel, int max_seconds, sd_audio *out, sd_info *info);
/* channels to mono: 0 mixed (the mean), 1 the first, 2 the second; then the rate to 44.1 kHz */
int sd_to_mono(const float *interleaved, int64_t frames, int channels, int channel, float *out);
int64_t sd_resampled_length(int64_t n, int from_rate);
int sd_resample(const float *x, int64_t n, int from_rate, float *out, int64_t cap);   /* windowed sinc; -> 44.1 kHz */
/* loud events (spectral-flux onsets): their sample positions, at most max; returns how many */
int sd_onsets(const float *x, int32_t n, int32_t *out, int max);
/* the waveform's outline: cols columns over [from, to), each its min and max */
void sd_peaks(const float *x, int32_t n, int32_t from, int32_t to, int cols, float *minmax);
/* noise: 0 white, 1 pink, 2 brown; ms long; the same seed the same noise */
int sd_noise(int color, int ms, uint32_t seed, sd_audio *out);
/* the throat (sd_throat.c): legacy creature k's call, its note held hold_ms, rung out to at most len_ms. 0 good, -1 a bad
 * ask, -2 the module would not load. sd_throat_module: the module's file (UTF-8) */
int sd_throat(int creature, int note, int hold_ms, int len_ms, sd_audio *out);
void sd_throat_module(const char *path);

/* the parts of the render, each on its own (the tests' and the render's) */
void sd_butter(float *x, int32_t n, float hz, int high);   /* 24 dB an octave Butterworth, low-pass or high-pass */
void sd_gate(float *x, int32_t n, float threshold_db);
void sd_limit(float *x, int32_t n, float ceiling_db);      /* look-ahead: no sample over the ceiling */
/* the pitch and size shift (a phase vocoder keeping the spectral envelope, after Roebel & Rodet; the shift itself after
 * Laroche & Dolson): pitch and size over the stretch (cents, size factor) as functions of the sample */
typedef struct sd_shifter sd_shifter;
sd_shifter *sd_shift_new(const float *x, int32_t n);         /* analyses x once (its spectral envelopes) */
void sd_shift_free(sd_shifter *s);
typedef void (*sd_shape_fn)(void *ctx, int32_t at, double *cents, double *size);
int sd_shift(sd_shifter *s, sd_shape_fn shape, void *ctx, float *out);   /* n samples out, as long as x */
int sd_shift_order(const sd_shifter *s);          /* the envelope's cepstral order it chose (the tests') */
/* tape-style: x read at a rate of 2^(cents/1200) as shape says (at the output sample); returns its length */
int32_t sd_varispeed(const float *x, int32_t n, sd_shape_fn shape, void *ctx, float *out, int32_t cap);

/* the render: the sources each layer reads (as sd_decode and the others made them), every take (d's Takes) into out;
 * progress 0..1000 as it goes, cancel set to stop it. Returns the takes made, -1 a bad design, -2 out of memory,
 * -3 cancelled */
typedef struct { volatile int32_t progress, cancel; } sd_job;
int sd_render(const sd_design *d, const sd_audio src[SD_LAYERS], sd_audio out[SD_TAKES], sd_job *job);
int32_t sd_call_length(const sd_design *d, const sd_audio src[SD_LAYERS]);   /* take 1's length, samples */
