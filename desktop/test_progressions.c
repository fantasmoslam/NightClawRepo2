/* SPDX-License-Identifier: GPL-3.0-only */
/* The progression bank in the engine (11 December 2026; desktop/phrases/PROGRESSIONS.md): with the Chord bank up, the
 * chords the slots take, as they are written, are whole progressions from the bank (each chord, a held chord's gaps,
 * home held to the phrase line) or the walk's steps between them; each progression begins on a phrase line (Drift's
 * bars a chord) and lands home on one; it is one the bank keeps for the mode, the tempo and the scene (no western
 * progression outside the western scenes; most of the western scenes' are western), never a diminished or augmented
 * chord, in every seven-note mode; none in a pentatonic scene; at 0 none at all; turning it on writes the chords not yet
 * heard at once; a pedal keeps Sequence 2 on the home note. (Off, the walk is today's, its dice untouched: the desktop
 * golden renders.) Each run in a process of its own (en_init keeps some state). Build on the host:
 *   gcc -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wno-unused-function -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp \
 *       -o test_progressions desktop/test_progressions.c firmware/src/dsp/amb.c ptd.o -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "amb.h"
#include "phrase_bank.h"
#include "prog_bank.h"

int en_par_get(int p);
void en_desktop_prog(int share);
int en_desktop_prog_stat(int field);

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

typedef struct {
    int fails, checks, drawn, walked, by[PG_N], west, notwest, pedal_home, pedal_root, refill;
} res_t;
static res_t *R;
static int capture, home_pc, root_pc;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (capture && st == 0x93u && d2 && home_pc != root_pc) {   /* (Sequence 2's notes under a pedal) */
        if ((int)(d1 % 12u) == home_pc)
            R->pedal_home++;
        else if ((int)(d1 % 12u) == root_pc)
            R->pedal_root++;
    }
}
static int32_t buf[512];

static void start(int piece, int m, int tempo)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p;
    en_init();
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++)
        en_set(p, pp[p]);
    en_set(P_MODE, m);
    en_set(P_ROOT, 9);
    en_set(P_MIDI, 1);
    en_set(P_PMODE, EN_WALK_WANDER);             /* (Endless) */
    en_set(P_DRIFT, 0);                          /* (two bars a chord: the phrase lines matter) */
    en_set(P_TEMPO, tempo);
    en_pool(EN_MODE_POOL[m]);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_play(1);
}
static int odd(int m, int d)
{
    int r, q, x;
    en_walk_chord(EN_MODE_POOL[m], 9, d, &r, &q, &x);
    return q == EN_CQ_DIM || q == EN_CQ_AUG;
}
/* the chords written over `changes` chord changes: each slot as it was written (slot 8, after each change), checked */
static void run(int piece, int m, int tempo, int share, int changes, int western)
{
    typedef struct { int cr, f, drawn; unsigned at; } w_t;
    static w_t W[4096];
    int n = 0, i, b, last = -1, guard = 0;
    start(piece, m, tempo);
    en_desktop_prog(share);
    while (n < changes && guard++ < changes * 2000) {
        en_render(buf, 256, 2048);
        if (en_desktop_prog_stat(4) != last) {
            last = en_desktop_prog_stat(4);
            W[n].cr = en_par_get(P_CR0 + EN_NPROG - 1);
            CHECK(!en_par_get(P_CQ0 + EN_NPROG - 1), "a written chord in the walk's slot");
            W[n].f = en_desktop_prog_stat(1);
            W[n].drawn = en_desktop_prog_stat(2);
            W[n].at = (unsigned)last + EN_NPROG - 1;
            n++;
        }
        if (en_desktop_prog_stat(3)) {
            home_pc = 9;
            root_pc = en_chord_root % 12;
            capture = 1;
        } else
            capture = 0;
    }
    capture = 0;
    CHECK(n == changes, "only %d chord changes in time", n);
    for (i = 0; i < n; i++) {
        if (W[i].cr > 0)
            CHECK(!odd(m, W[i].cr - 1), "%s: a diminished or augmented chord written (degree %d)", EN_MODE_NAME[m],
                  W[i].cr - 1);
        if (i && W[i].drawn != W[i - 1].drawn) {  /* a progression drawn: check it whole */
            const int f = W[i].f;
            const pg_prog_t *P = &PG_BANK[f];
            int k = i, c, h, band = tempo < 80 ? PB_T_SLOW : tempo <= 112 ? PB_T_MID : PB_T_FAST;
            CHECK(f >= 0 && f < PG_N, "drawn, but no progression");
            if (f < 0 || f >= PG_N)
                continue;
            R->drawn++;
            R->by[f]++;
            if (P->moods & PB_M_WESTERN)
                R->west++;
            else
                R->notwest++;
            CHECK(P->modes >> m & 1u, "%s drawn in %s", P->id, EN_MODE_NAME[m]);
            CHECK(P->tempos & band, "%s drawn at %d BPM", P->id, tempo);
            CHECK(western || !(P->moods & PB_M_WESTERN), "%s drawn outside the western scenes", P->id);
            CHECK(W[i].at * 2u % 8u == 0u, "%s begins off the phrase line (chord %u)", P->id, W[i].at);
            for (c = 0; c < P->n && k < n; c++) {
                CHECK((W[k].cr == P->deg[c] + 1 || (!c && !W[k].cr)) && W[k].f == f, "%s: chord %d written as %d", P->id, c,
                      W[k].cr - 1);              /* (its first, the chord sounding: held) */
                k++;
                for (h = 1; h < P->len[c] && k < n; h++, k++)
                    CHECK(W[k].cr == 0 && W[k].f == f, "%s: chord %d not held", P->id, c);
            }
            while (k < n && W[k].at * 2u % 8u != 0u) {   /* (home held to the phrase line) */
                CHECK(W[k].cr == 0 && W[k].f == f, "%s: home not held to the phrase line", P->id);
                k++;
            }
            if (k < n)
                CHECK(W[k].f != f || W[k].drawn != W[i].drawn, "%s goes on past the phrase line", P->id);
        } else if (W[i].f < 0 && W[i].cr > 0)
            R->walked++;
    }
    (void)b;
}
static void child(int piece, int m, int tempo, int share, int changes, int western)
{
    fails = checks = 0;                          /* (the parent's counts aren't this run's) */
    run(piece, m, tempo, share, changes, western);
    fflush(stdout);
    R->fails += fails;
    R->checks += checks;
    _exit(0);
}
static res_t go(int piece, int m, int tempo, int share, int changes, int western)
{
    res_t r;
    memset(R, 0, sizeof *R);
    if (!fork())
        child(piece, m, tempo, share, changes, western);
    wait(0);
    r = *R;
    fails += r.fails;
    checks += r.checks;
    return r;
}
int main(void)
{
    static const int SEVEN[8] = {MODE_IONIAN, MODE_DORIAN, MODE_PHRYGIAN, MODE_LYDIAN, MODE_MIXOLYDIAN, MODE_AEOLIAN,
                                 MODE_HARM_MIN, MODE_PHRYG_DOM};
    res_t r;
    int i, total = 0, kinds = 0, f;
    static int seen[PG_N];
    R = mmap(0, sizeof *R, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    /* Off: nothing drawn */
    r = go(21, MODE_AEOLIAN, 120, 0, 60, 0);
    CHECK(r.drawn == 0 && r.walked > 0, "Off: %d progressions drawn", r.drawn);
    /* every seven-note mode, the bank in full: progressions whole, on the phrase lines, kept for the mode */
    for (i = 0; i < 8; i++) {
        r = go(21, SEVEN[i], 120, 100, 160, 0);
        CHECK(r.drawn >= 8, "%s at 100%%: only %d progressions", EN_MODE_NAME[SEVEN[i]], r.drawn);
        total += r.drawn;
        for (f = 0; f < PG_N; f++)
            seen[f] += r.by[f];
    }
    for (f = 0; f < PG_N; f++)
        kinds += seen[f] > 0;
    CHECK(kinds >= PG_N / 3, "only %d of %d progressions drawn in all", kinds, PG_N);
    /* half: the walk between them */
    r = go(21, MODE_DORIAN, 100, 50, 160, 0);
    CHECK(r.drawn > 0 && r.walked > 4, "at 50%%: %d drawn, %d walked chords", r.drawn, r.walked);
    /* slow and fast */
    r = go(21, MODE_AEOLIAN, 70, 100, 120, 0);
    CHECK(r.drawn > 0, "slow: none drawn");
    r = go(21, MODE_IONIAN, 140, 100, 120, 0);
    CHECK(r.drawn > 0, "fast: none drawn");
    /* pentatonic: the walk alone */
    r = go(21, MODE_PENT_MIN, 120, 100, 60, 0);
    CHECK(r.drawn == 0, "minor pentatonic: %d drawn", r.drawn);
    r = go(21, MODE_PENT_MAJ, 120, 100, 60, 0);
    CHECK(r.drawn == 0, "major pentatonic: %d drawn", r.drawn);
    /* a western scene: mostly western progressions; a scene that isn't, none */
    r = go(31, MODE_AEOLIAN, 100, 100, 200, 1);
    CHECK(r.west > r.notwest && r.west >= 6, "THREE GRAVES: %d western, %d other", r.west, r.notwest);
    /* the pedal: Sequence 2 on the home note under it, not on the chord's root */
    r = go(21, MODE_AEOLIAN, 70, 100, 200, 0);
    CHECK(r.pedal_home + r.pedal_root > 0, "no Sequence 2 notes under a pedal heard");
    CHECK(r.pedal_home > 2 * r.pedal_root, "under a pedal, Sequence 2 on home %d times, on the chord's root %d",
          r.pedal_home, r.pedal_root);
    printf("%s: %d checks, %d failed (%d progressions drawn in the eight modes, %d different)\n",
           fails ? "FAIL" : "PASS", checks, fails, total, kinds);
    return fails != 0;
}
