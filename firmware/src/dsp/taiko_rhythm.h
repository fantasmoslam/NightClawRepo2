/* SPDX-License-Identifier: GPL-3.0-only */
/* Beat-only extraction from Paleotone/GHOULBOX eng_gurdy.c, source blob 8955075588e9494aeb26569e1ccef63dae3ef7be.
 * Original GHOULBOX/DINOBOX work on Felucca by Leo Kuroshita, Hugelton Instruments.
 * No oscillator, drone, rosin or Gurdy audio is included. Step phase belongs to the transport.
 * For the first eleven entries, seed zero reproduces the original event logic.
 * Three T-WRECKS variations are appended. Other seeds vary ghosts/CHAOS, not the core grid. */
#pragma once
#include <stdint.h>
#define TAIKO_RHYTHM 8u
#define TAIKO_CHAOS 18u
#define TAIKO_N_IMPORTED 11u
#ifdef EN_DESKTOP
#define TAIKO_N_RHYTHMS 38u                      /* (NightClaw PC: 24 more, after the hardware's fourteen) */
#else
#define TAIKO_N_RHYTHMS 14u
#endif
enum { TAIKO_GALOP, TAIKO_TRES, TAIKO_WAR, TAIKO_RAIN, TAIKO_QUAKE, TAIKO_WAR2,
       TAIKO_TALK, TAIKO_SEVEN, TAIKO_PENTA, TAIKO_SPIRAL, TAIKO_CHAOTIC,
       TAIKO_TRAIL, TAIKO_OUTRIDER, TAIKO_HUNT };
static const struct { uint8_t len, v[32]; } TAIKO_RHY[] = {
    {16, {2, 0, 1, 1, 2, 0, 1, 1, 2, 0, 1, 1, 2, 0, 1, 1}},                   /* GALOP: a herd running, da-da-DUM */
    {16, {2, 0, 0, 1, 0, 0, 1, 0, 2, 0, 0, 1, 0, 0, 1, 0}},                   /* TRES: 3-3-2 */
    {16, {2, 0, 0, 0, 1, 0, 1, 0, 2, 0, 0, 0, 1, 0, 1, 1}},                   /* WAR: a march, a boom on the halves */
    {16, {2, 1, 1, 2, 1, 1, 2, 1, 1, 1, 2, 1, 2, 1, 1, 1}},                   /* RAIN: hands never stopping */
    {16, {2, 0, 1, 0, 0, 0, 0, 0, 2, 0, 1, 0, 0, 0, 0, 0}},                   /* QUAKE: a slow heartbeat */
    {32, {2, 0, 0, 2, 0, 0, 3, 0, 2, 0, 1, 1, 3, 0, 0, 0,                     /* WAR2: war drums, two bars, low and */
          2, 0, 0, 2, 0, 0, 3, 0, 2, 0, 3, 0, 2, 3, 2, 3}},                   /* high answering */
    {16, {4, 0, 1, 4, 0, 3, 0, 1, 4, 0, 0, 4, 1, 0, 3, 1}},                   /* TALK: talking drums */
    {14, {2, 0, 1, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0}},                         /* SEVEN: 7/8, 2+2+3 */
    {20, {2, 0, 0, 0, 3, 0, 0, 0, 1, 0, 0, 0, 3, 0, 0, 0, 1, 0, 0, 0}},       /* PENTA: five hits over four beats .. */
    {32, {2, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 3, 0, 0, 0, 1, 0, 0, 3,   /* SPIRL: hits closing in, a roll into */
          0, 1, 0, 3, 1, 3, 1, 3, 4, 4}},                                     /* the downbeat */
    {16, {2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0}},                   /* CHAOS: the downbeats, the rest by chance */
    /* T-WRECKS originals: independent western/tribal beat variations.
     * The original eleven entries and their event logic remain unchanged. */
    {32, {2, 0, 1, 1, 2, 0, 1, 0, 2, 0, 1, 1, 3, 0, 1, 0,
          2, 0, 1, 1, 2, 0, 1, 0, 2, 0, 1, 1, 3, 1, 2, 0}},               /* TRAIL: gallop, answering low/mid accents */
    {32, {2, 0, 1, 0, 0, 1, 2, 0, 3, 0, 1, 1, 2, 0, 1, 0,
          2, 0, 1, 0, 0, 1, 2, 1, 3, 0, 1, 0, 2, 1, 3, 1}},               /* OUTRIDER: displaced accents over a continuing pulse */
    {32, {2, 0, 1, 1, 3, 0, 2, 0, 2, 1, 0, 1, 3, 0, 1, 1,
          2, 0, 1, 1, 3, 1, 2, 0, 2, 0, 1, 2, 3, 1, 2, 1}},               /* HUNT: denser low ensemble and a turnaround */
#ifdef EN_DESKTOP
    /* NightClaw PC (21 November 2026): 2 the heavy hit, 1 the light, 3 the high, 4 the bend */
    {16, {2, 1, 1, 1, 3, 1, 1, 1, 2, 1, 1, 1, 3, 1, 1, 1}},                   /* TRAIN: the train beat, chugging 16ths */
    {16, {2, 0, 0, 1, 3, 0, 0, 1, 2, 0, 0, 1, 3, 0, 0, 1}},                   /* SHUFFLE: long-short, the backbeat high */
    {16, {2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 2, 0, 3, 0, 1, 0}},                   /* BACKBEAT: rock and roll, 2 and 4 */
    {32, {2, 0, 0, 0, 3, 0, 0, 1, 4, 0, 0, 0, 3, 0, 0, 0,                     /* TWOSTEP: boom-chick, the low drum */
          2, 0, 0, 0, 3, 0, 0, 1, 4, 0, 0, 0, 3, 0, 1, 1}},                   /* and the accent taking turns */
    {16, {2, 0, 1, 1, 3, 0, 1, 0, 2, 0, 1, 1, 3, 1, 3, 1}},                   /* MARCH: a cavalry march, the high drum's */
    {16, {2, 0, 2, 0, 3, 0, 0, 0, 2, 0, 2, 0, 3, 0, 0, 0}},                   /* STOMP: stomp, stomp, the high one */
    /* (Dylan, 21 November 2026: "not every beat needs to be so driving"; a handful of trip-hop, at least 15 in all)
     * trip-hop, half-time and swung (TAIKO_SWING): the heavy on 1, the high on 3, lazy light hits between */
    {32, {2, 0, 0, 1, 0, 0, 1, 0, 3, 0, 0, 1, 0, 1, 0, 0,
          2, 0, 0, 1, 0, 0, 2, 0, 3, 0, 0, 1, 0, 0, 1, 1}},               /* DRIFT: the heavy pushed on in the second bar */
    {32, {2, 0, 0, 0, 0, 0, 0, 1, 3, 0, 0, 0, 0, 0, 1, 0,
          2, 0, 1, 0, 0, 0, 0, 0, 3, 0, 0, 1, 0, 0, 0, 0}},               /* SMOKE: almost nothing between the two */
    {32, {2, 0, 0, 0, 0, 0, 2, 0, 3, 0, 0, 0, 0, 1, 0, 0,
          2, 0, 0, 1, 0, 0, 2, 0, 3, 0, 0, 0, 4, 0, 0, 0}},               /* HAZE: the heavy twice, the bend after the high */
    {32, {2, 0, 0, 1, 0, 0, 0, 0, 3, 0, 1, 0, 0, 0, 0, 1,
          0, 0, 2, 1, 0, 0, 0, 0, 3, 0, 0, 0, 0, 1, 1, 0}},               /* MURK: the second bar's heavy late */
    {32, {2, 0, 0, 0, 1, 0, 0, 0, 3, 0, 0, 0, 1, 0, 0, 1,
          2, 0, 0, 0, 1, 0, 2, 0, 3, 0, 0, 0, 1, 0, 0, 0}},               /* SLUMP: light hits dragging on the beats */
    {32, {2, 0, 1, 0, 0, 0, 1, 0, 3, 0, 0, 1, 0, 0, 1, 0,
          2, 0, 1, 0, 0, 1, 0, 0, 3, 0, 0, 0, 4, 0, 0, 0}},               /* ASH: the busiest, a bend to close */
    /* sparse: a few hits a bar, room around them (straight) */
    {32, {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
          0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0}},               /* EMBER: a boom, a tap, a sigh */
    {32, {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
          0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 1, 0}},               /* STILL: one boom in two bars, a high answer */
    {32, {2, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0,
          2, 0, 0, 0, 0, 0, 1, 0, 4, 0, 0, 0, 0, 0, 0, 0}},               /* SIGH: the bend on 3, each bar */
    {32, {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0,
          0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},               /* CAVERN: two booms, a far high, a tap */
    {32, {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
          2, 0, 0, 0, 0, 0, 1, 0, 0, 0, 3, 0, 0, 0, 0, 0}},               /* DRIP: light drops, the heavy in the second bar */
    {16, {2, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 3, 0, 0, 0}},                   /* MOSS: a boom, a pickup, a high */
    /* laid-back grooves: two bars, the second answering the first (straight) */
    {32, {2, 0, 0, 1, 0, 0, 1, 0, 3, 0, 0, 0, 1, 0, 0, 0,
          2, 0, 0, 1, 0, 0, 1, 0, 3, 0, 1, 0, 0, 0, 4, 0}},               /* AMBLE: an easy walk, a bend at the end */
    {32, {2, 0, 1, 0, 0, 0, 3, 0, 0, 0, 1, 0, 2, 0, 0, 0,
          2, 0, 1, 0, 0, 0, 3, 0, 0, 1, 0, 0, 3, 0, 1, 0}},               /* ROAM: the high off the beat */
    {32, {2, 0, 0, 0, 1, 0, 1, 0, 3, 0, 0, 0, 1, 0, 0, 0,
          2, 0, 0, 0, 1, 0, 1, 0, 3, 0, 0, 1, 0, 0, 1, 0}},               /* GRAZE: light hits around a steady boom-high */
    {32, {2, 0, 0, 0, 0, 0, 1, 1, 2, 0, 0, 0, 3, 0, 0, 0,
          2, 0, 0, 0, 0, 0, 1, 1, 4, 0, 0, 0, 3, 0, 1, 0}},               /* TIDE: a swell into the heavy, then the bend */
    {24, {2, 0, 0, 1, 0, 0, 3, 0, 0, 1, 0, 0, 2, 0, 0, 1, 0, 1, 3, 0, 0, 0, 1, 0}},   /* NOMAD: in six, two bars of 6/8 */
    {32, {2, 0, 0, 1, 3, 0, 0, 1, 0, 0, 2, 0, 3, 0, 0, 0,
          2, 0, 0, 1, 3, 0, 0, 1, 0, 1, 2, 0, 4, 0, 0, 0}},               /* LOPE: a slow lope, the heavy late */
#endif
};
#ifdef EN_DESKTOP
/* each rhythm's swing (NightClaw PC: the Skins' alone): how late each off sixteenth plays, in hundredths of a sixteenth
 * (20: an MPC's 60%; 33: triplets); 0 straight. The trip-hop six only. */
static const uint8_t TAIKO_SWING[TAIKO_N_RHYTHMS] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,     /* (the hardware's fourteen) */
    0, 0, 0, 0, 0, 0,                             /* (TRAIN .. STOMP) */
    20, 22, 18, 24, 16, 26,                       /* (DRIFT .. ASH) */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
#endif
static inline uint32_t taiko_rhythm_hash(uint32_t x)
{
    x = (x + 0x9E3779B9u) * 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    return x ^ (x >> 16);
}
/* rhythm r's hit on step st (from the note-on): 0 none, else its kind (1 .. 4) */
static inline uint32_t taiko_rhythm_hit(uint32_t r, uint32_t st, int32_t wobl, uint32_t seed)
{
    if (r >= TAIKO_N_RHYTHMS) return 0;
    wobl = wobl < 0 ? 0 : wobl > 127 ? 127 : wobl;
    uint32_t len = TAIKO_RHY[r].len, pos = st % len, v = TAIKO_RHY[r].v[pos], h = taiko_rhythm_hash(st ^ seed);
    if (r + TAIKO_RHYTHM == TAIKO_CHAOS && !v && (h >> 28) < 7u)
        v = (h >> 28) < 3u ? 1u : (h >> 28) < 5u ? 3u : (h >> 28) < 6u ? 4u : 2u;
    if (((st / len) & 3u) == 3u && pos + 4u >= len)     /* the fill: the bar's last four steps a roll */
        v = pos + 1u == len ? 2u : (pos & 1u) ? 3u : 1u;
    if (!v && (int32_t)(h >> 25) < wobl / 3)            /* a ghost note */
        v = 1;
    return v;
}
