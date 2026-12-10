/* SPDX-License-Identifier: GPL-3.0-only */
/* The phrase bank's five-note reading (desktop/phrases/FORMAT.md, "Five-note scenes"), the C twin of phrasec.py's
 * pent_map, which the checker plays every family through: the two must agree note for note (tests/test_pent.c, its
 * vectors from phrasec.py). Each degree is read in the scale's seven-note parent over the chord root's parent degree;
 * a note the scale lacks moves to its scale neighbour the way the line goes (to its next different note, else from
 * the one before; down if neither), or to the other neighbour if that one keeps the line's way into and out of the
 * note and the first doesn't; a repeated note goes where the one before it went; if neither neighbour keeps the
 * line's way the note is let go (PB_GONE: the note before it held through its time), but a first note always maps. */
#pragma once
#include <stdint.h>
#define PB_GONE (-32768)

static int pb_floordiv7(int a) { return a >= 0 ? a / 7 : -((-a + 6) / 7); }
static int pb_sign(int x) { return (x > 0) - (x < 0); }
static int pb_inscale(int s, const int8_t *scale, int ns)
{
    const int c = ((s % 12) + 12) % 12;
    int k;
    for (k = 0; k < ns; k++)
        if (scale[k] == c)
            return 1;
    return 0;
}
/* degs[0..n-1] (notes only, no rests; -14..14 over the chord root) in a scale of ns notes (semitones over its root,
 * ascending; the five-note scales, or any other a player sets up) on chord root croot (0..ns-1, the scale's degree),
 * its seven-note parent (semitones); out: semitones over the scale's root, or PB_GONE. Returns the notes let go */
static int pb_pent_map(const int8_t *degs, int n, const int8_t *scale, int ns, const int8_t *parent, int croot,
                       int16_t *out)
{
    int p0 = 0, i, gone = 0;
    int semis[32];
    if (n > 32)
        n = 32;
    while (p0 < 7 && parent[p0] != scale[croot])
        p0++;
    if (p0 == 7)                                 /* (a root outside the parent: the parent's degree under it) */
        for (p0 = 6; p0 > 0 && parent[p0] > scale[croot]; p0--)
            ;
    for (i = 0; i < n; i++) {
        const int d = p0 + degs[i], q = pb_floordiv7(d);
        semis[i] = parent[d - 7 * q] + 12 * q;
    }
    for (i = 0; i < n; i++) {
        const int s = semis[i];
        int way = -1, prev = PB_GONE, j, k, w, pick = PB_GONE;
        if (pb_inscale(s, scale, ns)) {
            out[i] = (int16_t)s;
            continue;
        }
        if (i && degs[i] == degs[i - 1] && out[i - 1] != PB_GONE) {   /* (a note repeated: where the one before went) */
            out[i] = out[i - 1];
            continue;
        }
        for (k = i + 1; k < n && semis[k] == s; k++)                 /* (the way: to the next different note) */
            ;
        if (k < n)
            way = semis[k] > s ? 1 : -1;
        else if (i > 0 && semis[i - 1] != s)
            way = s > semis[i - 1] ? 1 : -1;
        for (k = i - 1; k >= 0 && prev == PB_GONE; k--)
            prev = out[k];
        for (j = i + 1; j < n && degs[j] == degs[i]; j++)            /* (the next note not this one again) */
            ;
        for (w = way, k = 0; k < 2 && pick == PB_GONE; k++, w = -w) {
            int c = s + w;
            while (!pb_inscale(c, scale, ns))
                c += w;
            if ((prev == PB_GONE || pb_sign(c - prev) == pb_sign(degs[i] - degs[i - 1])) &&
                (j >= n || pb_sign(semis[j] - c) == pb_sign(degs[j] - degs[i])))
                pick = c;
        }
        if (pick == PB_GONE && i == 0) {                             /* (a first note always maps) */
            pick = s + way;
            while (!pb_inscale(pick, scale, ns))
                pick += way;
        }
        out[i] = (int16_t)pick;
        gone += pick == PB_GONE;
    }
    return gone;
}
