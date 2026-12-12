/* SPDX-License-Identifier: GPL-3.0-only */
/* The phrase bank wired into the Lead (desktop: the Bank control, amb.c's ld_pb_*), every factory scene with its Lead
 * up, the Conductor on, four minutes a run:
 *   Bank 0 takes nothing from the bank; Bank 100 makes every fresh idea the bank's, Bank 50 about half of them (at
 *   Memory 0, a fresh idea every pair);
 *   a family drawn is a Lead family at the scene's tempo, never the answer job's, none of the last 8 again, never
 *   one marked seven notes only in a scene of another scale, and mostly the job the arc's moment wants;
 *   a form taken as a motif keeps its rhythm whole (its total length; a breath a sixteenth's rest from its note),
 *   in a seven-note scene its degrees as written (an octave apart at most), in any other its line's shape (the
 *   checker's five-note reading) with a note let go held by the one before; the same seed plays the same;
 *   a bank call answered by its family's answer form as written; its marks played as the voice can sound them;
 *   the answer and restraint rules (RULES.md) kept, and the keys first;
 *   each palette scene (20 on) draws at least half its families of its palette's moods, over its run and four more
 *   seeds (a run alone draws 7 to 10: too few to tell its share), 70% over all.
 * With "pools" (test_bank pools): the same with the scenes' own families loaded (pb_data.c, as the app has them):
 *   every scene's own families written for its tempo and scale; a family drawn is the hand-written bank's or the
 *   scene's own, never another scene's; the scene's own three draws in four (within chance in each scene, 65 to
 *   85% over all); the western share is the hand-written side's; every own family's every form taken in its scene
 *   as written.
 *   gcc -std=c99 -Wall -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -o test_bank desktop/phrases/tests/test_bank.c \
 *       desktop/pb_data.c firmware/src/dsp/amb.c pt.o -lm   (build/phrases.bin packed first: phrasec.py pack) */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <unistd.h>
#include <sys/wait.h>
#include "amb.h"
#include "phrase_bank.h"
#include "phrase_pent.h"
#include "phrase_profiles.h"
#include "../../pb_data.h"
void en_midi_out(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; }
void en_desktop_direction(int, int, int, int, int);
void en_desktop_direction_reset(void);
void en_desktop_bank(int, int);
int en_desktop_bank_stat(int);
int en_desktop_bank_motif(int f, int form, int8_t *off, uint8_t *dur, int *root);
const char *en_desktop_bank_id(int f);
int en_desktop_bank_total(void);
const pb_family_t *en_desktop_bank_family(int f);
const pb_note_t *en_desktop_bank_notes(int f, int form);
void en_desktop_bank_own(int scene, int *lo, int *hi);
static int fails, checks, pools;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static int32_t buf[512];
#define SECS 240

static int sgn(int x) { return (x > 0) - (x < 0); }
/* k of n draws, each p likely: within three standard deviations (and one) of n p. A scene's draws are a few, so a
 * share is checked this way, and the shares over all scenes to the percent */
static int near(int k, int n, double p)
{
    const double d = k - n * p;
    return d * d <= (3.0 * sqrt(n * p * (1.0 - p)) + 1.0) * (3.0 * sqrt(n * p * (1.0 - p)) + 1.0);
}
static int seven(uint16_t pool)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += pool >> i & 1;
    return n == 7;
}
static int tempo_of, dseed = 7391;          /* (the Conductor's seed: 7391 but in the palette check's extra runs) */
static uint16_t start(int piece, uint32_t seed, int bank, int mem)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p;
    en_init();
    en_seed(seed);
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++)
        en_set(p, pp[p]);
    if (!pp[P_LEAD])
        en_set(P_LEAD, 30);
    if (mem >= 0)
        en_set(P_LMEM, mem);
    tempo_of = pp[P_TEMPO];
    en_pool(pl);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_desktop_direction(1, 70, 85, dseed, 70);
    en_desktop_direction_reset();
    en_desktop_bank(0, bank);
    en_play(1);
    return pl;
}
static int job_fits(int job, int sec)            /* (the jobs the arc's moment draws for, or the theme's) */
{
    if (job == PB_J_STATEMENT || job == PB_J_OPENING)
        return 1;
    return sec == EN_SEC_FLOW ? job == PB_J_CONTINUATION || job == PB_J_SUSPENSION
         : sec == EN_SEC_SOLO ? job == PB_J_CONTINUATION || job == PB_J_TRANSITION || job == PB_J_ARRIVAL
         : sec == EN_SEC_BRIDGE ? job == PB_J_SUSPENSION || job == PB_J_TRANSITION || job == PB_J_WITHDRAWAL : 0;
}

/* the desktop scenes' palettes (amb.c SCENE_MOODS, as written there): the moods their Lead families favour, four
 * times as likely as the rest, in place of the mode's; mood_hit/mood_n: the families drawn in each, and how many of
 * them are of its palette's moods. The twelve western scenes (19 November 2026) are western too: they alone draw the
 * western families, three draws in four (west_n: how many each drew) */
#define WEST0 30
static const int PALETTE[EN_NPIECES - 20] = {
    PB_M_STILL | PB_M_SEARCHING, PB_M_SEARCHING | PB_M_STILL, PB_M_GRAND | PB_M_WILD, PB_M_TENSE | PB_M_WILD | PB_M_DARK,
    PB_M_GRAND | PB_M_SEARCHING, PB_M_GRAND, PB_M_SEARCHING | PB_M_GRAND, PB_M_STILL | PB_M_SEARCHING,
    PB_M_STILL | PB_M_GRAND, PB_M_SEARCHING | PB_M_GRAND,
    PB_M_WESTERN | PB_M_GRAND | PB_M_TENSE, PB_M_WESTERN | PB_M_DARK | PB_M_TENSE, PB_M_WESTERN | PB_M_TENSE | PB_M_GRAND,
    PB_M_WESTERN | PB_M_STILL | PB_M_GRAND, PB_M_WESTERN | PB_M_WILD | PB_M_DARK, PB_M_WESTERN | PB_M_WILD | PB_M_TENSE,
    PB_M_WESTERN | PB_M_DARK | PB_M_STILL, PB_M_WESTERN | PB_M_SEARCHING | PB_M_STILL,
    PB_M_WESTERN | PB_M_TENSE | PB_M_SEARCHING, PB_M_WESTERN | PB_M_SEARCHING | PB_M_TENSE,
    PB_M_WESTERN | PB_M_GRAND | PB_M_DARK, PB_M_WESTERN | PB_M_STILL | PB_M_SEARCHING};
static int mood_hit[EN_NPIECES], mood_n[EN_NPIECES], west_n[EN_NPIECES], hand_n[EN_NPIECES], own_n[EN_NPIECES];
/* one run: its fresh ideas heard and how many were the bank's; its families drawn checked; returns a hash */
static uint32_t run(int piece, uint32_t seed, int bank, int mem, int *ideas, int *banked, int *drawn, int *fit)
{
    const uint16_t pl = start(piece, seed, bank, mem);
    const int tempo = tempo_of, band = tempo < 80 ? PB_T_SLOW : tempo <= 112 ? PB_T_MID : PB_T_FAST;
    int32_t recent[8];
    int ri = 0, k, last = 0;
    uint8_t id = en_lead_ideas;
    uint32_t h = 2166136261u;
    long b, blocks = (long)SECS * 44100 / 256;
    for (k = 0; k < 8; k++)
        recent[k] = -1;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        for (k = 0; k < 512; k++)
            h = (h ^ (uint32_t)buf[k]) * 16777619u;
        if (en_lead_ideas != id) {
            id = en_lead_ideas;
            (*ideas)++;
            *banked += en_lead_kind == LK_BANK;
        }
        if (en_desktop_bank_stat(1) != last) {
            const int f = en_desktop_bank_stat(2);
            const pb_family_t *F = en_desktop_bank_family(f);
            int lo, hi;
            last = en_desktop_bank_stat(1);
            (*drawn)++;
            en_desktop_bank_own(piece, &lo, &hi);
            CHECK(F && (f < PB_NFAM || (f >= lo && f < hi)), "scene %d: family %d, not the hand-written bank's or its "
                  "own (%d to %d)", piece, f, lo, hi);
            if (!F)
                continue;
            own_n[piece] += f >= PB_NFAM;
            hand_n[piece] += f < PB_NFAM;
            CHECK(F->part == PB_LEAD && F->job != PB_J_ANSWER, "scene %d: %s is not a Lead's own idea", piece,
                  en_desktop_bank_id(f));
            CHECK(F->tempos & band, "scene %d (%d BPM): %s is not for its tempo", piece, tempo, en_desktop_bank_id(f));
            CHECK(seven(pl) || !(F->flags & PB_ONLY7), "scene %d: %s is seven notes only", piece, en_desktop_bank_id(f));
            for (k = 0; k < 8; k++)
                CHECK(recent[k] != f, "scene %d: %s again within 8 draws", piece, en_desktop_bank_id(f));
            recent[ri] = f;
            ri = (ri + 1) & 7;
            *fit += job_fits(F->job, en_section);
            CHECK(!(F->moods & PB_M_WESTERN) || piece >= WEST0, "scene %d: %s, a western family, outside the western "
                  "scenes", piece, en_desktop_bank_id(f));
            west_n[piece] += f < PB_NFAM && (F->moods & PB_M_WESTERN) != 0;   /* (the hand-written side's) */
            if (piece >= 20) {                   /* (a fast Solo and the Bridge add their moods: amb.c ld_pb_moods) */
                const int m = PALETTE[piece - 20] | (en_section == EN_SEC_SOLO && tempo > 112 ? PB_M_WILD | PB_M_GRAND : 0) |
                              (en_section == EN_SEC_BRIDGE ? PB_M_STILL : 0);
                mood_n[piece]++;
                mood_hit[piece] += (F->moods & m) != 0;
            }
        }
    }
    return h;
}

/* every family's every form as the Lead takes it, in scene `piece` after a few seconds (a chord playing) */
static void forms(int piece, int mode)           /* (mode: the scene's, -1, or another and its pool) */
{
    const uint16_t pl0 = start(piece, 1, 0, -1), pl = mode < 0 ? pl0 : EN_MODE_POOL[mode];
    const int sev = seven(pl);
    int f, form, b;
    if (mode >= 0) {
        en_set(P_MODE, mode);
        en_pool(pl);
    }
    for (b = 0; b < 4 * 44100 / 256; b++)
        en_render(buf, 256, 2048);
    int lo, hi;
    en_desktop_bank_own(piece, &lo, &hi);
    for (f = 0; f < (pools ? hi : PB_NFAM); f++)
        for (form = 0; form < PB_NFORMS; form++) {
            const pb_family_t *F = f >= PB_NFAM && f < lo ? 0 : en_desktop_bank_family(f);
            const pb_note_t *q = F ? en_desktop_bank_notes(f, form) : 0;
            int8_t off[32];
            uint8_t dur[32];
            int root, n, i, k, tw = 0, tg = 0, nw = 0, ng = 0, sh = 99, ok = 1;
            if (!F || !F->n[form] || F->part != PB_LEAD || (!sev && (F->flags & PB_ONLY7)))
                continue;
            n = en_desktop_bank_motif(f, form, off, dur, &root);
            CHECK(n > 0 && n <= 16, "scene %d %s form %d: %d entries", piece, en_desktop_bank_id(f), form, n);
            for (i = 0; i < F->n[form]; i++)
                tw += q[i].len, nw += q[i].deg != PB_REST;
            for (i = 0; i < n; i++)
                tg += dur[i], ng += off[i] != LD_REST;
            CHECK(tw == tg, "scene %d %s form %d: %d sixteenths long, written %d", piece, en_desktop_bank_id(f), form, tg, tw);
            if (sev) {                           /* (as written: every note, an octave shift the same for all) */
                CHECK(nw == ng, "scene %d %s form %d: %d notes, written %d", piece, en_desktop_bank_id(f), form, ng, nw);
                for (i = 0, k = 0; i < F->n[form] && k < n; i++) {
                    if (q[i].deg == PB_REST)
                        continue;
                    while (k < n && off[k] == LD_REST)
                        k++;
                    if (k >= n)
                        break;
                    if (sh == 99)
                        sh = off[k] - q[i].deg;
                    ok &= off[k] - q[i].deg == sh && sh % 7 == 0 && sh >= -21 && sh <= 21;
                    k++;
                }
                CHECK(ok, "scene %d %s form %d: its degrees are not as written", piece, en_desktop_bank_id(f), form);
            } else {                             /* (its shape kept, at most a quarter let go, never its last) */
                int wt[32], wdg[32], ot[32], odg[32], nwn = 0, non = 0, t = 0, j, pk = -1;
                for (i = 0; i < F->n[form]; i++) {
                    if (q[i].deg != PB_REST)
                        wt[nwn] = t, wdg[nwn++] = q[i].deg;
                    t += q[i].len;
                }
                for (i = 0, t = 0; i < n; i++) {
                    if (off[i] != LD_REST)
                        ot[non] = t, odg[non++] = off[i];
                    t += dur[i];
                }
                CHECK(4 * (nw - ng) <= nw && wt[nwn - 1] == ot[non - 1], "scene %d %s form %d: %d of %d notes let go, or "
                      "its last", piece, en_desktop_bank_id(f), form, nw - ng, nw);
                for (i = 0, j = 0; i < nwn && j < non; i++) {   /* (a kept note starts when it was written to) */
                    if (wt[i] != ot[j])
                        continue;
                    if (pk >= 0)
                        ok &= sgn(odg[j] - odg[j - 1]) == sgn(wdg[i] - wdg[pk]);
                    pk = i;
                    j++;
                }
                ok &= j == non;
                CHECK(ok, "scene %d %s form %d: its shape changed", piece, en_desktop_bank_id(f), form);
                {                                /* (and its notes the checker's reading's, an octave apart at most) */
                    static const int8_t ION[7] = {0, 2, 4, 5, 7, 9, 11}, AEO[7] = {0, 2, 3, 5, 7, 8, 10};
                    int8_t sc[12], wd8[32];
                    int16_t mp[32];
                    int ns = 0, c, minor = 0, kk = 0, sh2 = 99, same = 1;
                    for (c = 0; c < 12; c++)
                        if (pl >> c & 1)
                            minor |= c == 3, sc[ns++] = (int8_t)c;
                    for (i = 0; i < nwn; i++)
                        wd8[i] = (int8_t)wdg[i];
                    pb_pent_map(wd8, nwn, sc, ns, minor ? AEO : ION, root, mp);
                    for (i = 0; i < nwn; i++) {
                        int o, cc, d;
                        if (mp[i] == PB_GONE)
                            continue;
                        o = mp[i] >= 0 ? mp[i] / 12 : -((-mp[i] + 11) / 12), cc = mp[i] - 12 * o;
                        for (d = 0; d < ns - 1 && sc[d] != cc; d++)
                            ;
                        d += ns * o - root;
                        if (kk < non) {
                            if (sh2 == 99)
                                sh2 = odg[kk] - d;
                            same &= odg[kk] - d == sh2 && sh2 % ns == 0;
                        }
                        kk++;
                    }
                    CHECK(same && kk == non, "scene %d %s form %d: not the checker's five-note reading", piece,
                          en_desktop_bank_id(f), form);
                }
            }
        }
}


/* the bank's answers and marks: at Bank 100 a bank call is answered by its family's answer form (its rhythm as
 * written, a breath its sixteenth's rest; its steps as written in a seven-note scene, but where a held note is fitted
 * to another chord), and its marks are played as the voice can sound them; at Bank 0 none are */
extern volatile unsigned en_lead_marks[6], en_lead_bank_answers;
extern int8_t en_lead_plan_dg[16];
extern uint8_t en_lead_plan_dur[16], en_lead_plan_n, en_lead_plan_pb;
extern int32_t en_lead_plan_fam;
static int written_answer(int f, int8_t *dg, uint8_t *du)   /* (its notes and rests as the engine lays them out) */
{
    const pb_family_t *F = en_desktop_bank_family(f);
    const pb_note_t *q = en_desktop_bank_notes(f, PB_F_ANSWER);
    int i, e = 0;
    for (i = 0; i < F->n[PB_F_ANSWER]; i++) {
        if (q[i].deg == PB_REST) {
            if (e && dg[e - 1] == LD_REST)
                du[e - 1] = (uint8_t)(du[e - 1] + q[i].len);
            else
                dg[e] = LD_REST, du[e++] = q[i].len;
        } else if ((q[i].mark & PB_BREATH) && q[i].len > 1 && e + 2 <= 16) {
            dg[e] = q[i].deg, du[e++] = (uint8_t)(q[i].len - 1);
            dg[e] = LD_REST, du[e++] = 1;
        } else
            dg[e] = q[i].deg, du[e++] = q[i].len;
    }
    return e;
}
static void answers_and_marks(int piece, int voice, unsigned *marks, int *answers, int *exact, int *steps, int bank)
{
    const uint16_t pl = start(piece, 7391, bank, 0);
    uint8_t phr = en_lead_phr;
    long b, blocks = (long)SECS * 44100 / 256;
    int k;
    if (voice >= 0)
        en_set(P_LVOICE, voice);
    for (k = 0; k < 6; k++)
        en_lead_marks[k] = 0;
    en_lead_bank_answers = 0;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        if (en_lead_phr != phr) {
            phr = en_lead_phr;
            if (en_lead_plan_pb == 2 && en_lead_plan_fam >= 0) {
                int8_t wd[16];
                uint8_t wu[16];
                const int n = written_answer(en_lead_plan_fam, wd, wu);
                int i, same = n == en_lead_plan_n, st = 1, pw = -999, pg = -999, aug = 0;
                for (i = 0; same && i < n; i++)  /* (as written, or a calm block's values doubled) */
                    same = (wu[i] == en_lead_plan_dur[i] || (aug && (wu[i] < 16 ? 2 * wu[i] : 32) == en_lead_plan_dur[i])) &&
                           (wd[i] == LD_REST) == (en_lead_plan_dg[i] == LD_REST);
                if (!same && aug == 0) {
                    aug = 1;
                    for (i = 0, same = n == en_lead_plan_n; same && i < n; i++)
                        same = (wu[i] < 16 ? 2 * wu[i] : 32) == en_lead_plan_dur[i] &&
                               (wd[i] == LD_REST) == (en_lead_plan_dg[i] == LD_REST);
                }
                aug = 0;
                if (!seven(pl)) {                /* (five notes: a note let go is held by the one before; the length
                                                  * kept) */
                    int tw = 0, tp = 0;
                    for (i = 0; i < n; i++)
                        tw += wu[i];
                    for (i = 0; i < en_lead_plan_n; i++)
                        tp += en_lead_plan_dur[i];
                    same = tp == tw || (tp > tw && tp <= 2 * tw);
                }
                if (getenv("BANK_DEBUG") && !same) {
                    printf("answer %s:", en_desktop_bank_id(en_lead_plan_fam));
                    for (i = 0; i < n; i++) printf(" %d/%d", wd[i], wu[i]);
                    printf(" | played");
                    for (i = 0; i < en_lead_plan_n; i++) printf(" %d/%d", en_lead_plan_dg[i], en_lead_plan_dur[i]);
                    printf("\n");
                }
                if (same) {                      /* (every note in one transposition, the one most notes take;
                                                  * a held note, a dotted eighth or more as played, may be fitted
                                                  * to the chord sounding, at most two degrees off) */
                    int t = 0, best = 0, j;
                    for (i = 0; i < n; i++) {
                        int c = 0;
                        if (wd[i] == LD_REST)
                            continue;
                        for (j = 0; j < n; j++)
                            c += wd[j] != LD_REST && en_lead_plan_dg[j] - wd[j] == en_lead_plan_dg[i] - wd[i];
                        if (c > best)
                            best = c, t = en_lead_plan_dg[i] - wd[i];
                    }
                    for (i = 0; i < n; i++)
                        if (wd[i] != LD_REST) {
                            const int d = en_lead_plan_dg[i] - wd[i] - t;
                            st &= d == 0 || (en_lead_plan_dur[i] >= 6 && d >= -2 && d <= 2);
                        }
                }
                (void)pw, (void)pg;
                if (getenv("BANK_DEBUG") && same && !st && seven(pl)) {
                    printf("steps %s:", en_desktop_bank_id(en_lead_plan_fam));
                    for (i = 0; i < n; i++) printf(" %d/%d", wd[i], wu[i]);
                    printf(" | played");
                    for (i = 0; i < en_lead_plan_n; i++) printf(" %d/%d", en_lead_plan_dg[i], en_lead_plan_dur[i]);
                    printf("\n");
                }
                (*answers)++;
                *exact += same;
                *steps += same && st && seven(pl);
            }
        }
    }
    for (k = 0; k < 6; k++)
        marks[k] += en_lead_marks[k];
    CHECK(bank || (!en_lead_bank_answers && !en_lead_marks[0] && !en_lead_marks[1] && !en_lead_marks[3]),
          "scene %d, Bank 0: bank answers or marks played", piece);
}


/* the answer and restraint rules (desktop/phrases/RULES.md), at the Bank given, the Conductor on: a bank call's answer
 * never planned while another part has the foreground or the closing space (the theme's, after its two bars' wait,
 * excepted); some bank calls left unanswered, never two running, their answer's time a silence at least the call's
 * length; never more than three exchanges without two bars' silence between them; a bank idea's form at most a step above the last
 * one's, never intense twice running */
extern uint8_t en_lead_plan_dir;
extern uint32_t en_lead_plan_tick;
extern volatile unsigned en_lead_unanswered, en_lead_pb_draws, en_lead_capped;
extern volatile uint8_t en_lead_pb_lvl;
int en_desktop_direction_stat(int);
typedef struct { int calls, unans, twice, short_sil, early, wins, esc, draws, runmax, capped, counted; } rules_t;
static void rules(int piece, int bank, rules_t *r, int busy)
{
    uint8_t phr, prole = 255;
    long b, blocks = (long)SECS * 44100 / 256;
    int pbank = 0, pslot = 0, plen = 0, punans = 0, lvl = 0, run = 0, i;
    unsigned draws, un0, cap0;
    (void)un0;
    uint32_t ptick = 0;
    start(piece, 7391, bank, -1);
    if (busy)                                    /* (the Lead's Phrases all the way up: its rests their shortest) */
        en_set(P_LDENS, en_param_info(P_LDENS)->hi);
    phr = en_lead_phr;
    draws = en_lead_pb_draws;
    un0 = en_lead_unanswered;
    cap0 = en_lead_capped;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        if (en_lead_pb_draws != draws) {         /* (a bank idea drawn: its level against the last's) */
            const int l = en_lead_pb_lvl;
            if (en_lead_pb_draws == draws + 1) {
                r->esc += l > lvl + 1 || (lvl == 2 && l == 2);
                if (getenv("BANK_DEBUG") && (l > lvl + 1 || (lvl == 2 && l == 2)))
                    printf("escalation %d: %d after %d\n", piece, l, lvl);
                r->draws++;
            }
            lvl = l;
            draws = en_lead_pb_draws;
        }
        if (en_lead_phr != phr) {
            const int role = en_lead_role, pb = en_lead_plan_pb, slot = en_lead_slot;
            int len = 0;
            phr = en_lead_phr;
            for (i = 0; i < en_lead_plan_n; i++)
                len += en_lead_plan_dur[i];
            const int prev_un = punans;
            if (prole != 255 && (long)(en_lead_plan_tick - (ptick + (uint32_t)plen)) >= 32)
                run = 0;                         /* (two bars' silence or more before it: a new exchange) */
            if (pbank) {                         /* (the bank call before: answered, or not) */
                r->calls++;
                if (role != LR_ANSWER) {
                    r->unans++;
                    r->twice += punans;
                    r->short_sil += (long)(en_lead_plan_tick - ptick) < 2L * plen;
                    punans = 1;
                } else
                    punans = 0;
            }
            if (role == LR_ANSWER)               /* (any call answered between: not two running) */
                punans = 0;
            if (role == LR_ANSWER && pb == 2) {
                r->wins++;
                if (slot && !prev_un && (en_lead_plan_dir == 1 || en_lead_plan_dir == 2 || en_lead_plan_dir == 4)) {
                    r->early++;
                    if (getenv("BANK_DEBUG"))
                        printf("answer outside its window: scene %d, foreground %d\n", piece, en_lead_plan_dir);
                }
            }
            if (role == LR_CALL || (role == LR_SEQ && prole != LR_SEQ)) {
                if (++run > r->runmax)
                    r->runmax = run;
                r->counted++;
            }
            pbank = role == LR_CALL && pb == 1 && slot != 0;
            pslot = slot;
            plen = len;
            ptick = en_lead_plan_tick;
            prole = (uint8_t)role;
        }
    }
    (void)pslot;
    r->capped += (int)(en_lead_capped - cap0);
    if (!bank)
        CHECK(en_lead_unanswered == un0 && en_lead_capped == cap0, "scene %d, Bank 0: the rules act (%u unanswered, %u capped)",
              piece, en_lead_unanswered - un0, en_lead_capped - cap0);
}
/* the keys in front, with the bank on: a key cuts the Lead's own phrase at once, and its own phrases wait two bars
 * after the key is let go */
extern void en_lead_key(int, int);
static void keys_first(int piece)
{
    long b, n = 0, blocks = (long)SECS * 44100 / 256;
    int bar0, cut = 0, waited = 1;
    uint8_t phr;
    start(piece, 7391, 100, -1);
    for (b = 0; b < blocks && !(en_lead_plan_pb && en_lead_deg >= 0 && b > 2000); b++)
        en_render(buf, 256, 2048);
    CHECK(b < blocks, "scene %d: a bank phrase to cut", piece);
    en_lead_key(0, 1);
    for (n = 0; n < 400; n++) {                  /* (about two seconds held) */
        en_render(buf, 256, 2048);
        cut |= en_lead_deg == 0;
    }
    phr = en_lead_phr;
    for (n = 0; n < 400 && phr == en_lead_phr; n++)
        en_render(buf, 256, 2048);
    CHECK(cut && phr == en_lead_phr, "scene %d: the key cut the Lead's phrase and held it (%d)", piece, cut);
    en_lead_key(0, 0);
    en_render(buf, 256, 2048);
    bar0 = en_desktop_direction_stat(1);
    phr = en_lead_phr;
    for (n = 0; n < 20000 && en_desktop_direction_stat(1) < bar0 + 2; n++) {
        en_render(buf, 256, 2048);
        waited &= phr == en_lead_phr;
    }
    CHECK(waited, "scene %d: the Lead's own phrases waited two bars after the key", piece);
}

int main(int argc, char **argv)
{
    int s, tot[3][4] = {{0}};
    static const int share[3] = {0, 100, 50};
    pools = argc > 1 && !strcmp(argv[1], "pools");
    {                                            /* (a bank the engine can't read is refused whole, none kept) */
        const uint32_t size = (uint32_t)(pb_data_end - pb_data);
        uint32_t *w = malloc(size + 8);
        uint8_t *c = (uint8_t *)w;
        int lo, hi;
        memcpy(c, pb_data, size);
        CHECK(en_pb_bank(c, size) > 0, "the built-in bank reads");
        CHECK(en_pb_bank(c, size - 1) == -1 && en_pb_bank(c, 15) == -1, "a short bank refused");
        memcpy(c + 1, pb_data, size);
        CHECK(en_pb_bank(c + 1, size) == -1, "a misaligned bank refused");
        memcpy(c, pb_data, size);
        c[0] = 'X';
        CHECK(en_pb_bank(c, size) == -1, "a bank of another kind refused");
        memcpy(c, pb_data, size);
        c[4] = 2;
        CHECK(en_pb_bank(c, size) == -1, "a bank of another version refused");
        memcpy(c, pb_data, size);
        c[16 + 6] = EN_NPIECES;                  /* (the first family's scene past the last) */
        CHECK(en_pb_bank(c, size) == -1, "a family of no scene refused");
        memcpy(c, pb_data, size);
        {                                        /* (its idea's first note at the end, whatever the bank's size) */
            const uint32_t nn = (uint32_t)c[12] | (uint32_t)c[13] << 8 | (uint32_t)c[14] << 16 | (uint32_t)c[15] << 24;
            c[16 + 8] = (uint8_t)nn, c[16 + 9] = (uint8_t)(nn >> 8), c[16 + 10] = (uint8_t)(nn >> 16), c[16 + 11] = (uint8_t)(nn >> 24);
        }
        CHECK(en_pb_bank(c, size) == -1, "a family's notes past the end refused");
        memcpy(c, pb_data, size);
        c[16 + 8] = 0xFF, c[16 + 9] = 0xFF, c[16 + 10] = 0xFF, c[16 + 11] = 0xFF;   /* (so far on that it wraps) */
        CHECK(en_pb_bank(c, size) == -1, "a family's notes wrapping past the end refused");
        en_desktop_bank_own(5, &lo, &hi);
        CHECK(lo == hi, "a refused bank leaves no scene families of their own (%d)", hi - lo);
        CHECK(en_pb_bank(0, 0) == 0, "no bank: none");
        free(w);
    }
    if (pools) {
        const int n = pb_data_load();
        int lo, hi, empty = 0;
        CHECK(n > 0, "the scenes' own families: %d loaded", n);
        for (s = 0; s < EN_NPIECES; s++) {        /* (each scene's own written for its tempo and scale as loaded) */
            int16_t pp[P_NPARAMS];
            uint16_t pl;
            int f, unfit = 0;
            en_piece(s, pp, &pl);
            en_desktop_bank_own(s, &lo, &hi);
            empty += hi <= lo;
            for (f = lo; f < hi; f++) {
                const pb_family_t *F = en_desktop_bank_family(f);
                const int band = pp[P_TEMPO] < 80 ? PB_T_SLOW : pp[P_TEMPO] <= 112 ? PB_T_MID : PB_T_FAST;
                unfit += !(F->tempos & band) || (!seven(pl) && (F->flags & PB_ONLY7)) || F->scene != s;
            }
            CHECK(!unfit, "%s: %d of its %d own families not for its tempo (%d BPM) or scale", en_piece_name(s), unfit,
                  hi - lo, pp[P_TEMPO]);
        }
        CHECK(!empty, "%d scenes without families of their own", empty);
        printf("Pools: %d families of the scenes' own loaded\n", n);
    }
    for (s = 0; s < EN_NPIECES; s++) {
        int k;
        for (k = 0; k < 3; k++) {
            int ideas = 0, banked = 0, drawn = 0, fit = 0;
            run(s, 7391, share[k], k ? 0 : -1, &ideas, &banked, &drawn, &fit);
            if (k == 0)
                CHECK(!banked && !drawn, "scene %d, Bank 0: %d ideas from the bank", s, drawn);
            if (k == 1)
                CHECK(ideas > 0 && banked == ideas, "scene %d, Bank 100: %d of %d fresh ideas the bank's", s, banked, ideas);
            tot[k][0] += ideas, tot[k][1] += banked, tot[k][2] += drawn, tot[k][3] += fit;
        }
    }
    {                                            /* (a scene's own run draws 7 to 10 families, too few for a share:
                                                  * PAL_RUNS more seeds and Conductor seeds each at Bank 100, run four
                                                  * scenes at a time, each from a fresh engine; then at least half in
                                                  * each scene and 70% in all) */
        enum { PAL_RUNS = 4, PAL_W = 4 };
        struct { int fails, checks, hit[EN_NPIECES], n[EN_NPIECES]; } r;
        int w, fd[PAL_W][2], up = 0;
        fflush(stdout);
        for (w = 0; w < PAL_W; w++) {
            if (pipe(fd[w]))
                break;
            if (!fork()) {
                int i;
                fails = checks = 0;
                memset(mood_hit, 0, sizeof mood_hit), memset(mood_n, 0, sizeof mood_n);
                for (s = 20 + w; s < EN_NPIECES; s += PAL_W)
                    for (i = 0; i < PAL_RUNS; i++) {
                        int a = 0, b2 = 0, c = 0, d = 0;
                        dseed = 7391 + 977 * (i + 1);
                        run(s, 7391 + 131 * (i + 1), 100, 0, &a, &b2, &c, &d);
                    }
                r.fails = fails, r.checks = checks;
                memcpy(r.hit, mood_hit, sizeof r.hit), memcpy(r.n, mood_n, sizeof r.n);
                fflush(stdout);
                _exit(write(fd[w][1], &r, sizeof r) != (ssize_t)sizeof r);
            }
            close(fd[w][1]);                     /* (a run that dies: its read ends, not waits) */
            up++;
        }
        CHECK(up == PAL_W, "the palette check's %d runs started (%d of %d)", PAL_W, up, PAL_W);
        for (w = 0; w < up; w++) {
            const int ok = read(fd[w][0], &r, sizeof r) == (ssize_t)sizeof r;
            CHECK(ok, "the palette check's run %d reported", w);
            if (ok) {
                fails += r.fails, checks += r.checks;
                for (s = 20; s < EN_NPIECES; s++)
                    mood_hit[s] += r.hit[s], mood_n[s] += r.n[s];
            }
            close(fd[w][0]);
        }
        while (wait(NULL) > 0)
            ;
    }
    {                                            /* (at least half in each palette scene, 70% in all) */
        int hit = 0, n = 0;
        for (s = 20; s < EN_NPIECES; s++) {
            CHECK(mood_n[s] >= 20 && 100 * mood_hit[s] >= 50 * mood_n[s], "%s: %d of %d families of its palette's moods",
                  en_piece_name(s), mood_hit[s], mood_n[s]);
            hit += mood_hit[s], n += mood_n[s];
        }
        CHECK(n && 100 * hit >= 70 * n, "the palette scenes: %d of %d families of their palettes' moods", hit, n);
        printf("Palettes: %d of %d families drawn in the %d palette scenes of their palette's moods (", hit, n,
               EN_NPIECES - 20);
        for (s = 20; s < EN_NPIECES; s++)
            printf("%s%d/%d", s > 20 ? " " : "", mood_hit[s], mood_n[s]);
        printf(")\n");
    }
    {                                            /* (the western scenes: three draws in four the western families) */
        int w = 0, n = 0;
        for (s = WEST0; s < EN_NPIECES; s++) {    /* (with the scenes' own: of the hand-written bank's draws) */
            if (pools)                           /* (a quarter of the draws: few; three in four, within chance) */
                CHECK(hand_n[s] >= 1 && near(west_n[s], hand_n[s], 0.75), "%s: %d of %d families western",
                      en_piece_name(s), west_n[s], hand_n[s]);
            else
                CHECK(hand_n[s] >= 5 && 100 * west_n[s] >= 40 * hand_n[s], "%s: %d of %d families western",
                      en_piece_name(s), west_n[s], hand_n[s]);
            w += west_n[s], n += hand_n[s];
        }
        CHECK(n && 100 * w >= 65 * n && 100 * w <= 85 * n, "the western scenes: %d of %d families western (three in "
              "four wanted)", w, n);
        printf("Western: %d of %d families drawn in the twelve western scenes western (", w, n);
        for (s = WEST0; s < EN_NPIECES; s++)
            printf("%s%d/%d", s > WEST0 ? " " : "", west_n[s], hand_n[s]);
        printf("); none elsewhere\n");
    }
    {                                            /* (the scenes' own: three draws in four, within chance in each scene
                                                  * and 65 to 85% over all; none without them) */
        int o = 0, n = 0;
        for (s = 0; s < EN_NPIECES; s++) {
            const int d = own_n[s] + hand_n[s];
            if (pools)
                CHECK(d >= 4 && near(own_n[s], d, 0.75), "%s: %d of %d families its own", en_piece_name(s), own_n[s], d);
            else
                CHECK(!own_n[s], "%s: %d families of its own with none loaded", en_piece_name(s), own_n[s]);
            o += own_n[s], n += d;
        }
        if (pools) {
            CHECK(n && 100 * o >= 65 * n && 100 * o <= 85 * n, "the scenes' own: %d of %d families drawn (three in four "
                  "wanted)", o, n);
            printf("Own: %d of %d families drawn the scenes' own\n", o, n);
        }
    }
    CHECK(tot[2][0] && 100 * tot[2][1] >= 30 * tot[2][0] && 100 * tot[2][1] <= 70 * tot[2][0],
          "Bank 50: %d of %d fresh ideas the bank's", tot[2][1], tot[2][0]);
    CHECK(100 * tot[1][3] >= 80 * tot[1][2], "Bank 100: %d of %d families for the arc's moment", tot[1][3], tot[1][2]);
    {                                            /* (each from a fresh engine: a run leaves state en_init keeps) */
        uint32_t h[2] = {0, 1};
        int i, fd[2];
        for (i = 0; i < 2; i++) {
            if (pipe(fd))
                break;
            if (!fork()) {
                int a = 0, b2 = 0, c = 0, d = 0;
                const uint32_t x = run(4, 1, 100, -1, &a, &b2, &c, &d);
                if (write(fd[1], &x, sizeof x) != (ssize_t)sizeof x)
                    _exit(1);
                _exit(0);
            }
            if (read(fd[0], &h[i], sizeof h[i]) != (ssize_t)sizeof h[i])
                h[i] = (uint32_t)i;
            wait(NULL);
            close(fd[0]);
            close(fd[1]);
        }
        CHECK(h[0] == h[1], "the same seed plays the same with the bank (%08x, %08x)", h[0], h[1]);
    }
    for (s = 0; s < EN_NPIECES; s++)
        forms(s, -1);
    forms(0, MODE_PENT_MAJ);                     /* (no factory scene is in the major pentatonic) */
    forms(0, MODE_LYDIAN);
    forms(0, MODE_HARM_MIN);                     /* (the desktop's two scales, 19 November 2026) */
    forms(0, MODE_PHRYG_DOM);
    {
        unsigned mk[6] = {0}, mp[6] = {0}, mh[6] = {0}, m0[6] = {0};
        int an = 0, ex = 0, st = 0, sev = 0, d0 = 0, pluck = -1, harm = -1, v, k;
        const en_param_t *pi = en_param_info(P_LVOICE);
        char nm[64];
        for (s = 0; s < EN_NPIECES; s++) {
            const int before = an;
            int16_t pp[P_NPARAMS];
            uint16_t pl;
            en_piece(s, pp, &pl);
            answers_and_marks(s, -1, mk, &an, &ex, &st, 100);
            if (seven(pl))
                sev += an - before;
        }
        CHECK(an > 0 && ex == an, "Bank 100: %d of %d bank answers laid out as written", ex, an);
        CHECK(sev > 0 && st == sev, "Bank 100: %d of %d bank answers in seven-note scenes step as written (held notes fitted to the chord)", st, sev);
        CHECK(mk[0] > 0 && mk[1] > 0 && mk[3] > 0 && mk[2] > 0, "Bank 100: marks played: short %u, accent %u, slur %u, "
              "scoop %u", mk[0], mk[1], mk[2], mk[3]);
        for (v = pi->lo; v <= pi->hi; v++) {     /* (a plucked voice; a harmonica: a blown model, its breath short) */
            en_param_text(P_LVOICE, v, nm);
            if (pluck < 0 && v < PB_PROF_LEAD_N && !(PB_PROF_LEAD[v].marks & PB_SLUR) && PB_PROF_LEAD[v].lo)
                pluck = v;
            if (!strcmp(nm, "Harmonica"))
                harm = v;
        }
        CHECK(pluck >= 0 && harm >= 0, "a plucked model and the harmonica on the Lead's list (%d, %d)", pluck, harm);
        for (k = 0; k < 4 && pluck >= 0; k++)
            answers_and_marks(k == 0 ? 0 : k == 1 ? 4 : k == 2 ? 10 : 14, pluck, mp, &d0, &d0, &d0, 100);
        CHECK(!mp[2] && mp[0] + mp[1] > 0, "a plucked voice slurs nothing (%u slurs), its other marks played", mp[2]);
        for (k = 0; k < 4 && harm >= 0; k++)
            answers_and_marks(k == 0 ? 0 : k == 1 ? 7 : k == 2 ? 10 : 19, harm, mh, &d0, &d0, &d0, 100);
        CHECK(mh[5] > 0, "the harmonica's long notes let go at its longest (%u)", mh[5]);
        answers_and_marks(4, -1, m0, &d0, &d0, &d0, 0);
        printf("Bank answers: %d (%d as written); marks: short %u, accent %u, slur %u, scoop %u, breath %u; "
               "the harmonica's notes cut at its longest: %u\n", an, ex, mk[0], mk[1], mk[2], mk[3], mk[4], mh[5]);
    }
    {
        rules_t r1 = {0}, r0 = {0};
        for (s = 0; s < EN_NPIECES; s++) {
            rules(s, 100, &r1, 0);
            rules(s, 0, &r0, 0);
        }
        {
            rules_t rb = {0}, rb0 = {0};
            for (s = 0; s < EN_NPIECES; s++) {
                rules(s, 100, &rb, 1);
                rules(s, 0, &rb0, 1);
            }
            CHECK(rb.runmax <= 3, "Bank 100, Phrases up: %d exchanges without two bars' silence (at most 3; %d rests "
                  "lengthened)", rb.runmax, rb.capped);
            CHECK(!rb.early && !rb.twice && !rb.short_sil && !rb.esc, "Bank 100, Phrases up: the rules kept (%d %d %d %d)",
                  rb.early, rb.twice, rb.short_sil, rb.esc);
            printf("Phrases up: at most %d exchanges running at Bank 100 (%d at Bank 0), %d rests lengthened\n",
                   rb.runmax, rb0.runmax, rb.capped);
        }
        CHECK(r1.wins > 0 && !r1.early, "Bank 100: %d of %d bank answers planned while another part had the foreground",
              r1.early, r1.wins);
        CHECK(r1.calls > 0 && 100 * r1.unans >= 10 * r1.calls && 100 * r1.unans <= 50 * r1.calls,
              "Bank 100: %d of %d bank calls left unanswered", r1.unans, r1.calls);
        CHECK(!r1.twice, "Bank 100: %d times two bank calls running left unanswered", r1.twice);
        CHECK(!r1.short_sil, "Bank 100: %d unanswered calls without their answer's silence", r1.short_sil);
        CHECK(r1.runmax <= 3, "Bank 100: %d exchanges without two bars' silence (at most 3)", r1.runmax);
        CHECK(r1.draws > 0 && !r1.esc, "Bank 100: %d of %d bank ideas more than a step above the last", r1.esc, r1.draws);
        printf("Rules at Bank 100: %d of %d bank calls unanswered, %d answers in their window, at most %d exchanges "
               "running (Bank 0: %d), %d rests lengthened, %d bank ideas stepped\n", r1.unans, r1.calls, r1.wins,
               r1.runmax, r0.runmax, r1.capped, r1.draws);
        keys_first(4);
        keys_first(17);
    }
    printf("Bank 100: %d fresh ideas, %d families drawn; Bank 50: %d of %d the bank's\n", tot[1][0], tot[1][2], tot[2][1],
           tot[2][0]);
    printf("%d checks, %s\n", checks, fails ? "FAILED" : "all passed");
    return fails != 0;
}
