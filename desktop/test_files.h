/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC's tests (test_models.c, test_saurus.c, test_beats.c, test_plugins.c, test_designer_play.c): the project
 * files of the versions before today's written from today's (pc_engine.c's layouts), to check pc_load opens each as it
 * was saved. Today's is v17 (forty-two scenes, each one's beat in project_t.beat, then the plugin slots, the levels, the
 * octaves and the designed creatures, each with every scene; v16's layout, the Lead's list without the five electric
 * guitars, as v9's). as_old writes any older version from it:
 *   v16: as it is, its Lead's sounds after the Whistler (Rex Roar, the Surge) five places on (tf_lead_v10), as v10 to
 *     v16 numbered them;
 *   v11 to v15: v9's thirty-scene base (below), then the parts of their day, each with thirty scenes: the plugin slots
 *     (v11), the PC beats' "NCKT" (v12: a scene's beat past the hardware's fourteen there, its nibble 0), the levels
 *     (v13), the octaves (v14), the designed creatures (v15);
 *   v10: v9's base as it is (the guitars' version: the Lead's sounds five on, as v16);
 *   v9: the first thirty scenes' slots and envelopes (project30.h), their beats in rsv's nibbles (the 20 factory
 *     scenes' in rsv[0..9], the ten desktop scenes' in rsv[11..15]), their casts and SAURUS controls; v8 without the
 *     SAURUS controls, v7 without the casts and Answers, v6 the twenty-scene project20.h;
 *   AS_WEST10: the western scenes' test builds' "v10" (19 to 20 November 2026): v16's base alone, marked 10.
 * A scene's beat past the fourteen can't be written below v12 (those files had none): as_old writes the nibble 0. */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/src/pt/pt.h"
#include "project20.h"
#include "project30.h"
#include "planner.h"
#include "conductor.h"
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t fnv(const uint8_t *p, int n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
static void seal(uint8_t *d, uint32_t ver, int len) { put32(d + 4, ver); put32(d + 8, (uint32_t)len); put32(d + 12, fnv(d + 16, len - 16)); }
/* the save's tail after the project, per scene: its cast (2 bytes), then Answers (4), then SAURUS's controls (seven
 * sets of PT_NSAU, 2 bytes each) */
#define SAU_BYTES (7 * PT_NSAU * 2)
#define TF_MID ((int)(sizeof(pc_planner) + 4 + sizeof(pc_direction) + 16))   /* (the planner, gain, direction and Banks) */
#define TF_BASE16 (16 + (int)sizeof(project_t) + TF_MID + EN_NPIECES * 2 + 4 + EN_NPIECES * SAU_BYTES)   /* (v16's base) */
#define TF_BASE9 (16 + (int)sizeof(project30_t) + TF_MID + PROJECT30_N * 2 + 4 + PROJECT30_N * SAU_BYTES)
#define AS_WEST10 (-10)
static void tf_fail(const char *what) { printf("FAIL: test_files.h: %s\n", what); exit(1); }
/* v16's base as v9's (project30.h), sealed 9 */
static int tf_base9(const uint8_t *v16, uint8_t *out)
{
    static project_t P;
    static project30_t Q;
    const uint8_t *t = v16 + 16 + sizeof P + TF_MID;
    int i, o = 0;
    memcpy(&P, v16 + 16, sizeof P);
    memset(&Q, 0, sizeof Q);
    memcpy(&Q, &P, offsetof(project30_t, slot));
    for (i = 0; i < PROJECT30_N; i++) {
        unsigned b = i < 20 ? (unsigned)i / 2u : 11u + (unsigned)(i - 20) / 2u;
        Q.slot[i] = P.slot[i];
        memcpy(Q.envelope[i], P.envelope[i], sizeof Q.envelope[i]);
        Q.rsv[b] = (uint8_t)(Q.rsv[b] | (P.beat[i] < EN_NBEAT_HW ? P.beat[i] : 0u) << ((i & 1) * 4));
    }
    Q.rsv[10] = P.rsv[10];
    memcpy(out, v16, 16), o = 16;
    memcpy(out + o, &Q, sizeof Q), o += (int)sizeof Q;
    memcpy(out + o, v16 + 16 + sizeof P, (size_t)TF_MID), o += TF_MID;
    memcpy(out + o, t, PROJECT30_N * 2), o += PROJECT30_N * 2;
    memcpy(out + o, t + EN_NPIECES * 2, 4), o += 4;
    memcpy(out + o, t + EN_NPIECES * 2 + 4, (size_t)(PROJECT30_N * SAU_BYTES)), o += PROJECT30_N * SAU_BYTES;
    if (o != TF_BASE9)
        tf_fail("v9's base not its size");
    seal(out, 9u, o);
    return o;
}
/* the parts of a v16 file (after its base), each re-written for the first ns scenes into out (its length returned);
 * which: bit 0 the plugin slots, 1 the PC beats (from P's beats), 2 the levels, 3 the octaves, 4 the designed creatures */
static int tf_parts(const uint8_t *v16, int n16, int ns, unsigned which, uint8_t *out)
{
    static project_t P;
    const uint8_t *d = v16 + TF_BASE16, *e = v16 + n16;
    uint8_t *o = out;
    int i, k, s;
    memcpy(&P, v16 + 16, sizeof P);
    if (e - d < 8 || memcmp(d, "NCPL", 4) || get32(d + 4) != PT_NLAYER)
        tf_fail("no plugin part where v16's base ends");
    if (which & 1)
        memcpy(o, d, 8), o += 8;
    d += 8;
    for (i = 0; i < PT_NLAYER; i++) {           /* (each slot: bend, gain, label, path, state, then each scene's sound) */
        const uint8_t *h = d;
        uint32_t pl = get32(d + 24), sl;
        d += 28 + pl;
        sl = get32(d), d += 4 + sl;
        if (which & 1)
            memcpy(o, h, (size_t)(d - h)), o += d - h, put32(o, (uint32_t)ns), o += 4;
        if (get32(d) != EN_NPIECES)
            tf_fail("a plugin slot without every scene");
        d += 4;
        for (k = 0; k < EN_NPIECES; k++) {
            sl = get32(d);
            if (k < ns && (which & 1))
                memcpy(o, d, 4 + sl), o += 4 + sl;
            d += 4 + sl;
        }
    }
    if (which & 2) {                             /* (the PC beats as v12 to v15 kept them: no kits) */
        memcpy(o, "NCKT", 4), put32(o + 4, (uint32_t)ns), o += 8;
        for (s = 0; s < ns; s++) {
            put32(o, 0), put32(o + 4, P.beat[s] >= EN_NBEAT_HW ? (uint32_t)P.beat[s] : 0xFFFFFFFFu), o += 8;
            for (k = 0; k < 4; k++)
                put32(o, 0), o += 4;
        }
    }
    if (e - d < 12 || memcmp(d, "NCLV", 4))
        tf_fail("no levels' part after the plugins'");
    if (which & 4)
        memcpy(o, d, 12), o += 12;
    d += 12;
    for (i = 0; i < PT_NLAYER; i++, d += 8 + 4 * EN_NPIECES)
        if (which & 4)
            memcpy(o, d, 4), put32(o + 4, (uint32_t)ns), memcpy(o + 8, d + 8, (size_t)(4 * ns)), o += 8 + 4 * ns;
    if (e - d < 8 || memcmp(d, "NCOC", 4))
        tf_fail("no octaves' part after the levels'");
    if (which & 8)
        memcpy(o, d, 8), o += 8;
    d += 8;
    for (i = 0; i < PT_NLAYER; i++, d += 8 + 4 * EN_NPIECES)
        if (which & 8)
            memcpy(o, d, 4), put32(o + 4, (uint32_t)ns), memcpy(o + 8, d + 8, (size_t)(4 * ns)), o += 8 + 4 * ns;
    if (e - d < 8 || memcmp(d, "NCSD", 4) || get32(d + 4) != EN_NPIECES)
        tf_fail("no designed creatures' part after the octaves'");
    if (which & 16)
        memcpy(o, "NCSD", 4), put32(o + 4, (uint32_t)ns), o += 8;
    d += 8;
    for (s = 0; s < EN_NPIECES; s++)
        for (k = 0; k < 3; k++) {
            const uint32_t n = get32(d);
            if (s < ns && (which & 16))
                memcpy(o, d, 4 + n), o += 4 + n;
            d += 4 + n;
        }
    if (d != e)
        tf_fail("bytes after the designed creatures' part");
    return (int)(o - out);
}
/* a v9 file as v8: SAURUS's controls (each of its thirty scenes', four tracks and three cast slots) left out */
static int as_v8(const uint8_t *v9, int n9, uint8_t *out)
{
    const int n8 = n9 - PROJECT30_N * SAU_BYTES;
    memmove(out, v9, (size_t)n8);
    seal(out, 8u, n8);
    return n8;
}
/* a v8 file as v7: the creatures (each scene's cast, 2 bytes, and Answers, 4) left out */
static int as_v7(const uint8_t *v8, int n8, uint8_t *out)
{
    const int n7 = n8 - (PROJECT30_N * 2 + 4);
    memmove(out, v8, (size_t)n7);
    seal(out, 7u, n7);
    return n7;
}
/* a v7 file as the 20-scene v6 (project20.h): the ten desktop scenes' slots and envelopes left out */
static int as_v6(const uint8_t *v7, int n7, uint8_t *out)
{
    const int P = 16, S = (int)offsetof(project30_t, slot), E = (int)offsetof(project30_t, envelope),
              R = (int)offsetof(project30_t, rsv), SL = (int)sizeof(slot_t), EN = EN_ENV_LAYERS * 4;
    int o = 0;
    memcpy(out, v7, (size_t)(P + S)), o = P + S;
    memcpy(out + o, v7 + P + S, (size_t)(20 * SL)), o += 20 * SL;
    memcpy(out + o, v7 + P + E, (size_t)(20 * EN)), o += 20 * EN;
    memcpy(out + o, v7 + P + R, (size_t)(n7 - (P + R))), o += n7 - (P + R);
    seal(out, 6u, o);
    return o;
}
/* v10 to v16's Lead list (20 November to 10 December 2026): five electric guitars after the Whistler, so the sounds
 * after them five places on. In a file's project (at out + 16: project_t, or v9's project30_t), each Lead voice after
 * the Whistler (as today's numbers them) moved on, as those versions saved it */
#define TF_LEAD_FROM (EN_NBV + 22 + PT_NMD_LEAD)
static void tf_lead_v10_voice(int16_t *v) { if (*v >= TF_LEAD_FROM && *v < EN_NBV + PT_NLEAD) *v = (int16_t)(*v + 5); }
static void tf_lead_v10(uint8_t *out, int thirty)
{
    static project_t P;
    static project30_t Q;
    int i;
    if (thirty) {
        memcpy(&Q, out + 16, sizeof Q);
        tf_lead_v10_voice(&Q.par[P_LVOICE]);
        for (i = 0; i < PROJECT30_N; i++)
            tf_lead_v10_voice(&Q.slot[i].par[P_LVOICE]);
        memcpy(out + 16, &Q, sizeof Q);
    } else {
        memcpy(&P, out + 16, sizeof P);
        tf_lead_v10_voice(&P.par[P_LVOICE]);
        for (i = 0; i < EN_NPIECES; i++)
            tf_lead_v10_voice(&P.slot[i].par[P_LVOICE]);
        memcpy(out + 16, &P, sizeof P);
    }
}
/* a v17 file (pc_save's, n16 bytes) as version ver (6 to 16, or AS_WEST10) into out (not the file itself) */
static int as_old(const uint8_t *v16, int n16, int ver, uint8_t *out)
{
    static uint8_t parts[1 << 23];
    int n, m;
    if (n16 < TF_BASE16 + 8 || v16[4] != 17 || out == v16)
        tf_fail("as_old: not a v17 file (or written over itself)");
    if (ver == 16) {
        memcpy(out, v16, (size_t)n16);
        tf_lead_v10(out, 0);
        seal(out, 16u, n16);
        return n16;
    }
    if (ver == AS_WEST10) {
        memcpy(out, v16, (size_t)TF_BASE16);
        tf_parts(v16, n16, EN_NPIECES, 0, parts);   /* (its parts' layout checked) */
        seal(out, 10u, TF_BASE16);
        return TF_BASE16;
    }
    if (ver < 6 || ver > 15)
        tf_fail("as_old: a version it can't write");
    n = tf_base9(v16, out);
    if (ver == 10)
        tf_lead_v10(out, 1);
    if (ver == 9 || ver == 10)
        return seal(out, (uint32_t)ver, n), n;
    if (ver < 9) {
        n = as_v8(out, n, out);
        if (ver < 8)
            n = as_v7(out, n, out);
        if (ver < 7)
            n = as_v6(out, n, out);
        return n;
    }
    tf_lead_v10(out, 1);                         /* (v11 to v15: the guitars' numbering) */
    m = tf_parts(v16, n16, PROJECT30_N, ver == 11 ? 1u : ver == 12 ? 3u : ver == 13 ? 7u : ver == 14 ? 15u : 31u, parts);
    if (m > (int)sizeof parts)
        tf_fail("as_old: the parts too big");
    memcpy(out + n, parts, (size_t)m);
    seal(out, (uint32_t)ver, n + m);
    return n + m;
}
