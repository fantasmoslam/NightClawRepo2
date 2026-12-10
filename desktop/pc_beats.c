/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: the Skins' PC beats in projects saved from 21 November to 5 December 2026 (v12 to v15). The hardware
 * has fourteen beats and a project kept one in four bits (proj.rsv); the PC has 24 more after them (taiko_rhythm.h:
 * TRAIN .. STOMP, then the trip-hop, the sparse and the laid-back beats), and those projects kept each scene's beat past
 * the fourteen apart, in their "NCKT" part. Since v16 (9 December 2026, the twelve western scenes) every scene's beat,
 * any of the 38, is in proj.beat (app.h), and the part is read, never written. The part was made for the Surge kits
 * (step 4, taken out at Dylan's word the same day: "it's completely wrong for the synth"); its layout is read whole so
 * projects saved with a kit still open (on the taiko, their beats kept): "NCKT", the scene count, then each scene's kit
 * name (its length, then it; empty after step 4), its PC beat (-1 none), and four drums' sounds (each its length, then
 * it; 0 after step 4). Included by pc_engine.c. */
#define KD 4                                      /* (the part's four drum sounds a scene, from the kits) */
#define KIT_NAME 48
static int beats_size(int ns) { return 8 + ns * (4 + 4 + 4 * KD); }   /* (the part with every kit empty) */
typedef struct { int beat[NPIECES]; } beats_read_t;
/* the part of a file of ns scenes, checked whole (0 good): each scene's PC beat, -1 none (the scenes the file hasn't, -1) */
static int beats_parse(const uint8_t *d, int len, int ns, beats_read_t *out)
{
    const uint8_t *e = d + len;
    int s, i;
    if (ns > NPIECES || len < 8 || memcmp(d, "NCKT", 4) || r32(d + 4) != (uint32_t)ns)
        return -1;
    d += 8;
    for (s = 0; s < NPIECES; s++)
        out->beat[s] = -1;
    for (s = 0; s < ns; s++) {
        uint32_t nl, sl;
        int b, k;
        if (e - d < 4 || (nl = r32(d)) >= KIT_NAME || (uint32_t)(e - d - 4) < nl + 4)
            return -1;
        for (k = 0; k < (int)nl; k++)            /* (a kit's name, as step 4 wrote it: no longer used) */
            if (d[4 + k] < 32 || strchr("/\\:*?\"<>|", d[4 + k]))
                return -1;
        if (nl && d[4] == '.')
            return -1;
        d += 4 + nl;
        b = (int)(int32_t)r32(d), d += 4;
        if (b != -1 && (b < EN_NBEAT_HW || b >= EN_NBEAT))
            return -1;
        out->beat[s] = b;
        for (i = 0; i < KD; i++) {               /* (a drum's sound: skipped) */
            if (e - d < 4 || (uint32_t)(e - d - 4) < (sl = r32(d)) || (sl && !nl))
                return -1;
            d += 4 + sl;
        }
    }
    return d == e ? 0 : -1;
}
/* (after the project is in place, before project_apply: each scene's PC beat into proj.beat, its nibble's otherwise) */
static void beats_take(const beats_read_t *in)
{
    int s;
    for (s = 0; s < NPIECES; s++)
        if (in->beat[s] >= 0)
            proj.beat[s] = (uint8_t)in->beat[s];
}
#undef KD
#undef KIT_NAME
