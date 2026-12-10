/* SPDX-License-Identifier: GPL-3.0-only */
/* The bass's, the accompaniment's and the drums' banks, and the answers between parts (desktop: amb.c's xp_*;
 * desktop/phrases/RULES.md), every factory scene with each part up, the Conductor on, a sixteenth at a time:
 *   Bank 0 (every part's) plays none of it and offers no call;
 *   a part's bank playing leaves everything else as it was: the other parts' notes, the Lead's, and its own loop's
 *   or beat's notes outside its phrases (its dice as ever beneath them), note for note against Bank 0;
 *   a family drawn is the part's, at the scene's tempo, its scale's, none of the part's last 8, its own phrases not
 *   the answer job's and mostly the job the arc's moment wants, its answers the answer job's;
 *   a part's own phrase begins on a window's first bar (a drum fill so that it ends the window), a sequence's only in
 *   a window the Conductor gives it or the ensemble, never in closing space, one sequence's at a time;
 *   its form a step at a time (never restrained to intense, never intense twice running);
 *   every note as written: its rhythm whole, in a seven-note scene each degree over the chord root as it is then
 *   (an octave apart at most), in any other the checker's five-note reading; a drum's hits as written;
 *   an answer on a beat, three sixteenths or more after a call ended, never in closing space, never itself answered;
 *   the Lead answers a sequence's call with its own answer family, the others the Lead's unanswered calls and each
 *   other's; the same seed plays the same.
 * With "pools" (test_parts pools): the same with the scenes' own families loaded (pb_data.c, as the app has them):
 *   a part's family is the hand-written bank's or its scene's own, never another scene's, and its own about three
 *   phrases in four (55 to 92% a part over every scene).
 *   gcc -std=c99 -Wall -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -o test_parts desktop/phrases/tests/test_parts.c \
 *       desktop/pb_data.c firmware/src/dsp/amb.c pt.o -lm   (build/phrases.bin packed first: phrasec.py pack) */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <string.h>
#include <stdlib.h>
#include "amb.h"
#include "phrase_bank.h"
#include "../../pb_data.h"
static int tick_on[3] = {-1, -1, -1};            /* (this sixteenth's note-ons: the Sequence's, the Lead's, Sequence 2's) */
static uint32_t tick_h[3];
static int tick_vel[3];
void en_midi_out(uint32_t a, uint32_t b, uint32_t c)
{
    const int ch = (int)(a & 0xF0u) == 0x90 ? (int)(a & 15u) - 1 : -1;
    if (ch >= 0 && ch < 3 && c) {
        tick_on[ch] = (int)b;
        tick_vel[ch] = (int)c;
        tick_h[ch] = (tick_h[ch] ^ (b * 131u + c)) * 16777619u;
    }
}
void en_desktop_direction(int, int, int, int, int);
void en_desktop_direction_reset(void);
void en_desktop_bank(int, int);
int en_desktop_bank_stat(int);
int en_desktop_part_motif(int f, int form, int8_t *off, uint8_t *dur);
const char *en_desktop_bank_id(int f);
const pb_family_t *en_desktop_bank_family(int f);
void en_desktop_bank_own(int scene, int *lo, int *hi);
static int pools;
extern volatile unsigned en_xp_phr[4], en_xp_ans[4], en_xp_calls, en_xp_unans;
extern volatile int32_t en_xp_fam[4];
extern volatile int16_t en_xp_note[4];
extern volatile uint8_t en_xp_form[4], en_xp_lvl[4], en_xp_isans[4], en_xp_dir[4];
extern volatile uint32_t en_xp_start[4];
extern volatile unsigned en_lead_unanswered;
extern uint8_t en_lead_plan_dur[16], en_lead_plan_n, en_lead_plan_pb;
extern int32_t en_lead_plan_fam;
int en_desktop_direction_stat(int);
static int *shared_counts;                       /* (fails and checks, shared with each run's process) */
#define fails shared_counts[0]
#define checks shared_counts[1]
#define CHECK(c, ...) do { checks++; if (!(c)) { if (fails < 60) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } fails++; } } while (0)
static int32_t buf[512];
#define SECS 200
#define MAXT 20000                               /* (sixteenths a run at most: 200 s at 136 BPM is 1813) */
static const char *PART[4] = {"Lead", "bass", "accompaniment", "drums"};

static int tempo_of;
static uint16_t pool_of;
static void start(int piece, uint32_t seed, const int *share)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p;
    en_init();
    en_seed(seed);
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++)
        en_set(p, pp[p]);
    if (!pp[P_LEAD])                             /* (every part up, as Dylan plays the scenes) */
        en_set(P_LEAD, 30);
    if (!pp[P_SEQ])
        en_set(P_SEQ, 30);
    if (!pp[P_SEQ2])
        en_set(P_SEQ2, 30);
    if (!pp[P_SKLEVEL])
        en_set(P_SKLEVEL, 50);
    tempo_of = pp[P_TEMPO];
    pool_of = pl;
    en_pool(pl);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_desktop_direction(1, 70, 85, 7391, 70);
    en_desktop_direction_reset();
    for (p = 0; p < 4; p++)
        en_desktop_bank(p, share[p]);
    en_play(1);
}
static int nscale(void) { int i, n = 0; for (i = 0; i < 12; i++) n += pool_of >> i & 1; return n; }
static int scale_deg(int note, int root)        /* (a note's degree over the scale's root, -999 not in the scale) */
{
    int st[12], ns = 0, i, pc, o;
    for (i = 0; i < 12; i++)
        if (pool_of >> i & 1)
            st[ns++] = i;
    o = (note - root + 1200) / 12 - 100;
    pc = (note - root + 1200) % 12;
    for (i = 0; i < ns; i++)
        if (st[i] == pc)
            return o * ns + i;
    return -999;
}
static int chord_deg(int croot, int root)       /* (the chord root's degree: the step at or just below it) */
{
    int i, k = 0, ns = 0, pc = (croot - root + 12) % 12;
    for (i = 0; i < 12; i++)
        if (pool_of >> i & 1) {
            if (i <= pc)
                k = ns;
            ns++;
        }
    return k;
}
static int job_fits(int job, int sec)
{
    return sec == EN_SEC_EMERGE ? job == PB_J_OPENING
         : sec == EN_SEC_FLOW ? job == PB_J_STATEMENT || job == PB_J_CONTINUATION || job == PB_J_SUSPENSION
         : sec == EN_SEC_SOLO ? job == PB_J_STATEMENT || job == PB_J_CONTINUATION || job == PB_J_TRANSITION ||
                                job == PB_J_ARRIVAL
         : sec == EN_SEC_BRIDGE ? job == PB_J_SUSPENSION || job == PB_J_TRANSITION || job == PB_J_WITHDRAWAL : 0;
}

/* one run's record, a sixteenth at a time */
typedef struct {
    int16_t on[3][MAXT];                         /* (note-ons: Sequence, Lead, Sequence 2; -1 none) */
    uint8_t skin[MAXT];                          /* (a skin hit) */
    uint8_t dir[MAXT];                           /* (the Conductor's foreground then) */
    uint8_t in[4][MAXT];                         /* (a part's bank phrase sounding: 1 its own, 2 an answer) */
    int n;
    uint32_t h;
} rec_t;
static rec_t *A_, *B_;
#define A (*A_)
#define B (*B_)
typedef struct {
    int phr[4], ans[4], fit[4], own[4], notes[4], calls, unans, lead_unans, fills, mine[4], hand[4];
} tot_t;
typedef struct {                                 /* (a phrase being followed) */
    int live, f, form, ans, e, n, left, lvl, played, want, k0, oct;
    int8_t off[32];
    uint8_t dur[32];
    long end;
    int32_t recent[8];
    int ri;
} trk_t;

static void run(int piece, uint32_t seed, const int *share, rec_t *R, tot_t *T)
{
    int band;
    trk_t tr[4];
    long b, blocks = (long)SECS * 44100 / 128, call_end = -999;
    uint32_t t0, sk0;
    unsigned phr[4], calls0;
    int p, k, root, seven, lead_n = en_lead_phr;
    long lead_end = -999;
    start(piece, seed, share);
    band = tempo_of < 80 ? PB_T_SLOW : tempo_of <= 112 ? PB_T_MID : PB_T_FAST;
    (void)lead_n;
    {
        int16_t pp[P_NPARAMS];
        uint16_t pl;
        en_piece(piece, pp, &pl);
        root = pp[P_ROOT] % 12;
    }
    seven = nscale() == 7;
    memset(tr, 0, sizeof tr);
    for (p = 0; p < 4; p++) {
        phr[p] = en_xp_phr[p];
        for (k = 0; k < 8; k++)
            tr[p].recent[k] = -1;
    }
    calls0 = en_xp_calls;
    t0 = en_bars;
    sk0 = en_skin_hits;
    R->n = 0;
    R->h = 2166136261u;
    for (b = 0; b < blocks && R->n < MAXT; b++) {
        uint8_t lphr = en_lead_phr;
        uint32_t was = en_bars;
        tick_on[0] = tick_on[1] = tick_on[2] = -1;
        en_render(buf, 128, 2048);
        if (en_bars == was)
            continue;
        {
            const long t = (long)(en_bars - 1 - t0), at = (long)(en_bars - 1);
            const int croot = en_chord_root, cdeg = chord_deg(croot, root), dir = en_desktop_direction_stat(0);
            int c;
            for (c = 0; c < 3; c++) {
                R->on[c][R->n] = (int16_t)tick_on[c];
                R->h = (R->h ^ (uint32_t)(tick_on[c] + 1) * 7919u) * 16777619u;
            }
            R->skin[R->n] = (uint8_t)(en_skin_hits != sk0);
            R->dir[R->n] = (uint8_t)dir;
            sk0 = en_skin_hits;
            if (en_lead_phr != lphr && en_lead_plan_pb != 3) {   /* (the Lead's own phrase: its end, a call's) */
                int len = 0;
                for (k = 0; k < en_lead_plan_n; k++)
                    len += en_lead_plan_dur[k];
                lead_end = at + len;
            }
            for (p = 1; p < 4; p++) {            /* (a phrase begun: drawn and timed as the rules say) */
                trk_t *X = &tr[p];
                if (en_xp_phr[p] != phr[p]) {
                    const int f = en_xp_fam[p], form = en_xp_form[p], ans = en_xp_isans[p];
                    const pb_family_t *F0 = en_desktop_bank_family(f);
                    const pb_family_t *F = F0 ? F0 : en_desktop_bank_family(0);
                    int len = 0, lo, hi;
                    en_desktop_bank_own(piece, &lo, &hi);
                    phr[p] = en_xp_phr[p];
                    CHECK(en_xp_start[p] == (uint32_t)at, "scene %d %s: began at %u, seen at %ld", piece, PART[p],
                          en_xp_start[p], at);
                    CHECK(!X->live, "scene %d %s: %s began before %s ended", piece, PART[p], en_desktop_bank_id(f),
                          en_desktop_bank_id(X->f));
                    CHECK(F0 && (f < PB_NFAM || (f >= lo && f < hi)) && F->part == p, "scene %d %s: %s (%d) is not its "
                          "own", piece, PART[p], en_desktop_bank_id(f), f);
                    T->mine[p] += f >= PB_NFAM;
                    T->hand[p] += f < PB_NFAM;
                    CHECK(F->tempos & band, "scene %d %s: %s not for %d BPM", piece, PART[p], en_desktop_bank_id(f),
                          tempo_of);
                    CHECK(seven || !(F->flags & PB_ONLY7), "scene %d %s: %s is seven notes only", piece, PART[p],
                          en_desktop_bank_id(f));
                    for (k = 0; k < 8; k++)
                        CHECK(X->recent[k] != f, "scene %d %s: %s again within 8", piece, PART[p], en_desktop_bank_id(f));
                    X->recent[X->ri] = f;
                    X->ri = (X->ri + 1) & 7;
                    CHECK(!(en_xp_lvl[p] > X->lvl + 1 || (X->lvl == 2 && en_xp_lvl[p] == 2)),
                          "scene %d %s: its form jumped (%d after %d)", piece, PART[p], en_xp_lvl[p], X->lvl);
                    X->lvl = en_xp_lvl[p];
                    CHECK(dir != 4, "scene %d %s: a phrase in closing space", piece, PART[p]);
                    X->n = en_desktop_part_motif(f, form, X->off, X->dur);
                    for (k = 0; k < X->n; k++)
                        len += X->dur[k];
                    if (ans) {
                        T->ans[p]++;
                        CHECK(F->job == PB_J_ANSWER, "scene %d %s: answered with %s", piece, PART[p], en_desktop_bank_id(f));
                        CHECK(!(at & 3), "scene %d %s: an answer off the beat (%ld)", piece, PART[p], at);
                        CHECK((at - call_end >= 3 && at - call_end <= 48) || (at - lead_end >= 3 && at - lead_end <= 80),
                              "scene %d %s: an answer to no call (%ld after a part's, %ld after the Lead's)", piece,
                              PART[p], at - call_end, at - lead_end);
                    } else {
                        T->own[p]++;
                        if (p == PB_DRUMS && F->job == PB_J_TRANSITION)
                            T->fills++;          /* (a fill: placed by the window, not the arc) */
                        else
                            T->fit[p] += job_fits(F->job, en_section);
                        CHECK(F->job != PB_J_ANSWER, "scene %d %s: its own phrase the answer job's", piece, PART[p]);
                        if (p == PB_DRUMS && F->job == PB_J_TRANSITION)
                            CHECK((at & 63) + len == 64, "scene %d drums: a fill not ending the window (%ld, %d)", piece,
                                  at & 63, len);
                        else
                            CHECK(!(at & 63), "scene %d %s: a phrase off the window's first bar (%ld)", piece, PART[p],
                                  at & 63);
                        if (p != PB_DRUMS) {
                            const int other = p == PB_BASS ? PB_ACCOMP : PB_BASS;
                            CHECK(dir == 3 || dir == (p == PB_ACCOMP ? 1 : 2), "scene %d %s: a phrase in another part's "
                                  "window (%d)", piece, PART[p], dir);
                            CHECK(!(tr[other].live && !tr[other].ans), "scene %d: both sequences' own phrases at once",
                                  piece);
                        }
                    }
                    T->phr[p]++;
                    X->live = 1;
                    X->f = f;
                    X->form = form;
                    X->ans = ans;
                    X->e = 0;
                    X->left = 0;
                    X->played = X->want = 0;
                    X->k0 = -999;
                    X->end = at + len;
                }
                if (X->live) {                   /* (its notes as written) */
                    const int heard = en_xp_note[p];
                    if (!X->left && X->e < X->n) {
                        const int o = X->off[X->e];
                        X->left = X->dur[X->e++];
                        if (o == -128)
                            CHECK(heard < 0, "scene %d %s %s: a note in a rest", piece, PART[p], en_desktop_bank_id(X->f));
                        else {
                            X->want++;
                            if (p == PB_DRUMS)
                                CHECK(heard == o, "scene %d drums %s: hit %d, written %d", piece, en_desktop_bank_id(X->f),
                                      heard, o);
                            else if (heard < 0)
                                CHECK(0, "scene %d %s %s: a note not played", piece, PART[p], en_desktop_bank_id(X->f));
                            else {
                                const int d = scale_deg(heard, root), c = p == PB_ACCOMP ? 0 : 2,
                                          rel = d - o - cdeg, ns = nscale();
                                CHECK(d != -999 && (rel % ns + ns) % ns == 0, "scene %d %s %s: note %d is not degree %d "
                                      "over the chord root", piece, PART[p], en_desktop_bank_id(X->f), heard, o);
                                if (X->k0 == -999)
                                    X->k0 = rel;
                                CHECK(abs(rel - X->k0) <= ns, "scene %d %s %s: its register jumped", piece, PART[p],
                                      en_desktop_bank_id(X->f));
                                CHECK(tick_on[c] == heard, "scene %d %s: note %d not sounded (%d)", piece, PART[p], heard,
                                      tick_on[c]);
                                if (tick_on[c] == heard) {
                                    const int acc = 120 - 86 * en_heard(P_SACCENT) / 100;
                                    CHECK(tick_vel[c] == 120 || tick_vel[c] == acc, "scene %d %s: velocity %d", piece,
                                          PART[p], tick_vel[c]);
                                }
                            }
                            X->played += heard >= 0;
                        }
                    } else
                        CHECK(heard < 0, "scene %d %s %s: a note between its notes", piece, PART[p],
                              en_desktop_bank_id(X->f));
                    R->in[p][R->n] = (uint8_t)(X->ans ? 2 : 1);
                    if (X->left)
                        X->left--;
                    if (!X->left && X->e >= X->n) {
                        CHECK(X->played == X->want, "scene %d %s %s: %d of %d notes", piece, PART[p],
                              en_desktop_bank_id(X->f), X->played, X->want);
                        T->notes[p] += X->played;
                        X->live = 0;
                        if (!X->ans && p != PB_DRUMS)
                            call_end = at + 1;
                    }
                } else
                    R->in[p][R->n] = 0;
            }
            if (en_lead_phr != lphr && en_lead_plan_pb == 3) {   /* (the Lead's answer to a sequence) */
                const int f = en_lead_plan_fam;
                T->ans[0]++;
                const pb_family_t *F = en_desktop_bank_family(f);
                CHECK(F && F->part == PB_LEAD && F->job == PB_J_ANSWER, "scene %d: the Lead answered with %s",
                      piece, en_desktop_bank_id(f));
                CHECK(!(at & 3) && at - call_end >= 3 && at - call_end <= 48, "scene %d: the Lead's answer %ld after a "
                      "call, at %ld", piece, at - call_end, at & 3);
                CHECK(dir != 4, "scene %d: the Lead's answer in closing space", piece);
                CHECK(en_section != EN_SEC_EMERGE, "scene %d: the Lead's answer in Emerge", piece);
            }
            (void)t;
        }
        R->n++;
    }
    T->calls += (int)(en_xp_calls - calls0);
}
/* the part's bank on against Bank 0, same seed: every note outside its phrases (the Sequence's repeats a bar after
 * them aside) the same, wherever the Conductor's foreground is the same; the Lead's (it remembers) until the first
 * sixteenth the foreground differs (the Conductor follows which parts are playing: a phrase where the loop was
 * silent, or the other way, can move it) */
static int conducted;                            /* (sixteenths the foreground differed) */
static void same_else(int piece, int p, int *diff, int *cmp)
{
    int t, c, k;
    for (t = 0; t < A.n && t < B.n; t++) {
        int near = 0;
        if (A.dir[t] != B.dir[t]) {            /* (the Conductor's foreground moved with the phrase: from here the
                                                  * shared dice part ways, as 0.4's Conductor draws a sequence's dice
                                                  * only for the notes it admits, so the rest isn't compared) */
            conducted += (A.n < B.n ? A.n : B.n) - t;
            break;
        }
        for (k = 0; k <= 16 && k <= t; k++)
            near |= B.in[p][t - k] != 0 || B.in[PB_BASS][t - k] || B.in[PB_ACCOMP][t - k];
        for (c = 0; c < 3; c++) {
            const int mine = (p == PB_ACCOMP && c == 0) || (p == PB_BASS && c == 2);
            if (c != 1 && (mine ? B.in[p][t] || (c == 0 && near) : (c == 0 && near)))
                continue;
            (*cmp)++;
            if (A.on[c][t] != B.on[c][t]) {
                if (*diff < 5)
                    printf("  scene %d %s bank: tick %d channel %d: %d against %d\n", piece, PART[p], t, c, B.on[c][t],
                           A.on[c][t]);
                (*diff)++;
            }
        }
        if (p != PB_DRUMS || !B.in[PB_DRUMS][t]) {
            (*cmp)++;
            if (A.skin[t] != B.skin[t]) {
                if (*diff < 5)
                    printf("  scene %d %s bank: tick %d: skin %d against %d\n", piece, PART[p], t, B.skin[t], A.skin[t]);
                (*diff)++;
            }
        }
    }
}

/* each run from a fresh engine, in a process of its own (a run leaves state en_init keeps: test_bank's finding) */
static void run1(int piece, uint32_t seed, const int *share, rec_t *R, tot_t *T)
{
    tot_t *t = mmap(NULL, sizeof *t, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    *t = *T;
    fflush(stdout);
    if (!fork()) {
        run(piece, seed, share, R, t);
        fflush(stdout);
        _exit(0);
    }
    wait(NULL);
    *T = *t;
    munmap(t, sizeof *t);
}
int main(int argc, char **argv)
{
    static const int ZERO[4] = {0, 0, 0, 0}, ALL[4] = {100, 100, 100, 100};
    tot_t T0, T1, T2, Tx, P1, P2;
    int s, p, diff[4] = {0}, cmp[4] = {0}, same = 1;
    shared_counts = mmap(NULL, 2 * sizeof(int), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    A_ = mmap(NULL, sizeof(rec_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    B_ = mmap(NULL, sizeof(rec_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    memset(&T0, 0, sizeof T0);
    memset(&T1, 0, sizeof T1);
    memset(&T2, 0, sizeof T2);
    pools = argc > 1 && !strcmp(argv[1], "pools");
    if (pools) {
        const int n = pb_data_load();
        CHECK(n > 0, "the scenes' own families: %d loaded", n);
        printf("Pools: %d families of the scenes' own loaded\n", n);
    }
    for (s = 0; s < EN_NPIECES; s++) {
        P1 = T1;
        P2 = T2;
        run1(s, 7391, ZERO, &A, &T0);
        for (p = PB_BASS; p <= PB_DRUMS; p++) {  /* (each part alone, against Bank 0) */
            int sh[4] = {0, 0, 0, 0};
            sh[p] = 100;
            run1(s, 7391, sh, &B, &T1);
            same_else(s, p, &diff[p], &cmp[p]);
        }
        run1(s, 7391, ALL, &B, &T2);             /* (every part's bank, and the Lead's: the answers between them) */
        {
            const uint32_t h = B.h;
            memset(&Tx, 0, sizeof Tx);
            run1(s, 7391, ALL, &B, &Tx);
            same &= h == B.h;
        }
        printf("scene %2d %-15s own phrases: bass %d, accompaniment %d, drums %d; answers: Lead %d, bass %d, "
               "accompaniment %d, drums %d\n", s, en_piece_name(s), T1.own[1] - P1.own[1], T1.own[2] - P1.own[2], T1.own[3] - P1.own[3],
               T2.ans[0] - P2.ans[0], T2.ans[1] - P2.ans[1], T2.ans[2] - P2.ans[2], T2.ans[3] - P2.ans[3]);
        fflush(stdout);
    }
    for (p = 0; p < 4; p++)
        CHECK(!T0.phr[p] && !T0.ans[p], "Bank 0: the %s played a bank phrase", PART[p]);
    CHECK(!T0.calls, "Bank 0: %d calls offered", T0.calls);
    for (p = PB_BASS; p <= PB_DRUMS; p++) {
        CHECK(T1.own[p] > 0, "the %s took no phrases", PART[p]);
        CHECK(!diff[p], "the %s's bank changed %d of %d other notes", PART[p], diff[p], cmp[p]);
        CHECK(T1.fit[p] * 10 >= (T1.own[p] - (p == PB_DRUMS ? T1.fills : 0)) * 7, "the %s: %d of %d phrases for the "
              "arc's moment", PART[p], T1.fit[p], T1.own[p] - (p == PB_DRUMS ? T1.fills : 0));
    }
    CHECK(T2.ans[0] > 0, "the Lead never answered a sequence");
    CHECK(T2.ans[1] + T2.ans[2] > 0, "the sequences never answered");
    CHECK(T2.ans[3] > 0, "the drums never answered");
    CHECK(same, "the same seed played differently");
    CHECK(T1.fills > 0, "no drum fills");
    for (p = PB_BASS; p <= PB_DRUMS; p++) {      /* (the scenes' own: about three phrases in four; none unloaded) */
        const int d = T1.mine[p] + T1.hand[p];
        if (pools)
            CHECK(d && 100 * T1.mine[p] >= 55 * d && 100 * T1.mine[p] <= 92 * d, "the %s: %d of %d phrases the scenes' "
                  "own", PART[p], T1.mine[p], d);
        else
            CHECK(!T1.mine[p], "the %s: %d phrases of the scenes' own with none loaded", PART[p], T1.mine[p]);
    }
    if (pools)
        printf("The scenes' own: bass %d of %d, accompaniment %d of %d, drums %d of %d phrases\n", T1.mine[1],
               T1.mine[1] + T1.hand[1], T1.mine[2], T1.mine[2] + T1.hand[2], T1.mine[3], T1.mine[3] + T1.hand[3]);
    printf("Each part alone (%d scenes, %d s each): own phrases bass %d, accompaniment %d, drums %d (%d, %d, %d for the "
           "arc's moment); notes %d, %d, %d as written; other notes the same as Bank 0: %d, %d, %d compared (%d sixteenths not compared, from where the "
           "Conductor's foreground first moved); drum fills %d\n", EN_NPIECES, SECS,
           T1.own[1], T1.own[2], T1.own[3], T1.fit[1], T1.fit[2], T1.fit[3], T1.notes[1], T1.notes[2], T1.notes[3],
           cmp[1], cmp[2], cmp[3], conducted, T1.fills);
    printf("Every bank on: phrases bass %d, accompaniment %d, drums %d; answers: the Lead %d, bass %d, accompaniment "
           "%d, drums %d, of %d calls offered\n", T2.phr[1], T2.phr[2], T2.phr[3], T2.ans[0], T2.ans[1], T2.ans[2],
           T2.ans[3], T2.calls);
    printf("%d checks, %s\n", checks, fails ? "FAILED" : "all passed");
    if (fails)
        printf("%d failed\n", fails);
    return fails != 0;
}
