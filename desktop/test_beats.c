/* SPDX-License-Identifier: GPL-3.0-only */
/* The Skins' PC beats (taiko_rhythm.h, amb.c, desktop/pc_beats.c): the hardware's fourteen, then the PC's 24 (TRAIN ..
 * STOMP; the trip-hop DRIFT .. ASH, swung; the sparse EMBER .. MOSS; the laid-back AMBLE .. LOPE), on the taiko:
 *   each by name, each plays, none as another; the swung ones' off sixteenths late by their swing, every other hit on
 *     its sixteenth (the straight beats straight); a stop dropping a swung hit not yet played;
 *   each scene keeps its own beat, a hardware beat in a PC one's place; the project keeps them (v17, as v16; v12 to v15 in a part of their own); a v11 project
 *     opens on its own beats; a project saved with a Surge kit (step 4's) opens, its beats kept; damaged parts refused;
 *     Reset scene its own beat back.
 *   gcc -O2 -ffp-contract=off -std=c99 -w -DEN_HOST -DEN_DESKTOP -c firmware/src/pt/pt.c -o ptd.o
 *   gcc -O2 -std=gnu99 -Wall -Wextra -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -Idesktop -o test_beats \
 *       desktop/test_beats.c desktop/pc_engine.c desktop/vst_host.c firmware/src/dsp/amb.c ptd.o -ldl -lm */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "amb.h"
#include "../firmware/src/dsp/taiko_rhythm.h"
#include "test_files.h"

void pc_init(void); void pc_set(int, int); int pc_get(int); int pc_save(uint8_t *, int); int pc_load(const uint8_t *, int);
void pc_panic(void); void pc_scene(int); void pc_play(int); void pc_render(float *, int); void pc_tool_action(int);
int pc_beat(void); int pc_beat_count(void); const char *pc_beat_name(int); void pc_beat_set(int);

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define SR 44100
static const char *const PC_BEATS[24] = {"TRAIN", "SHUFFLE", "BACKBEAT", "TWOSTEP", "MARCH", "STOMP",
                                         "DRIFT", "SMOKE", "HAZE", "MURK", "SLUMP", "ASH",
                                         "EMBER", "STILL", "SIGH", "CAVERN", "DRIP", "MOSS",
                                         "AMBLE", "ROAM", "GRAZE", "TIDE", "NOMAD", "LOPE"};
static float buf[SR * 2];

static void skins_only(void)                     /* (the Skins alone, no ghosts: the beat as written) */
{
    pc_set(P_CRACKLE, 0), pc_set(P_CLLEVEL, 0), pc_set(P_LEAD, 0), pc_set(P_SEQ2, 0);
    pc_set(P_SKLEVEL, 70), pc_set(P_SKVERB, 0), pc_set(P_SKDENS, 0);
    en_mute(EN_M_CHORD | EN_M_PINGS | EN_M_BASS | EN_M_KICK | EN_M_HATS | EN_M_NOISE);
}
/* the beat b played for secs: each hit's sixteenth (from the start) and how late in it (samples), into st and late;
 * the sixteenth's length into *step; the RMS */
#define MAXH 512
static int hits(int b, double secs, int *st, int *late, int *nh, double *step)
{
    const int n = (int)(secs * SR);
    uint32_t h0, s;
    long t = 0, s_at = 0, first = -1, last = -1;
    int k = 0, nst = 0;
    double sum = 0.0;
    pc_init();
    skins_only();
    pc_beat_set(b);
    pc_play(1);
    h0 = en_skin_hits, s = en_bars;
    for (t = 0; t < n; t += 8) {
        int i;
        pc_render(buf, 8);
        for (i = 0; i < 16; i++)
            sum += (double)buf[i] * buf[i];
        if (en_bars != s) {                       /* (a sixteenth began in these 8 samples) */
            s = en_bars, s_at = t, nst++;
            if (first < 0)
                first = t;
            last = t;
        }
        while (en_skin_hits != h0 && k < MAXH) {
            h0++;
            st[k] = (int)s - 1, late[k] = (int)(t - s_at), k++;
        }
        h0 = en_skin_hits;
    }
    pc_play(0);
    pc_panic();
    en_mute(0);
    *nh = k;
    *step = nst > 1 ? (double)(last - first) / (nst - 1) : 0.0;
    return (int)(1e6 * sqrt(sum / (2.0 * n)));
}
static void names_and_play(void)
{
    static int st[38][MAXH], late[MAXH], nh[38];
    double step;
    int i, j;
    CHECK(pc_beat_count() == 38, "%d beats, not 38", pc_beat_count());
    for (i = 0; i < 24; i++)
        CHECK(!strcmp(pc_beat_name(14 + i), PC_BEATS[i]), "beat %d is %s, not %s", 14 + i, pc_beat_name(14 + i), PC_BEATS[i]);
    for (i = 0; i < pc_beat_count(); i++)
        for (j = i + 1; j < pc_beat_count(); j++)
            CHECK(strcmp(pc_beat_name(i), pc_beat_name(j)), "beats %d and %d are both %s", i, j, pc_beat_name(i));
    for (i = 14; i < 38; i++) {
        const int r = hits(i, 8.0, st[i], late, &nh[i], &step);
        CHECK(nh[i] >= 4 && r > 0, "%s: %d hits, RMS %d", pc_beat_name(i), nh[i], r);
    }
    for (i = 14; i < 38; i++)
        for (j = i + 1; j < 38; j++)
            CHECK(nh[i] != nh[j] || memcmp(st[i], st[j], sizeof(int) * (size_t)nh[i]), "%s and %s play the same hits",
                  pc_beat_name(i), pc_beat_name(j));
    printf("ok: the PC's 24 beats by name after the hardware's 14, every name its own; each plays on the taiko, none as "
           "another\n");
}
static void swing(void)
{
    int st[MAXH], late[MAXH], nh, b, k;
    double step;
    printf("   the swung beats (each off sixteenth's hits late by, samples):");
    for (b = 14; b < 38; b++) {
        int odd = 0, bad = 0;
        double want;
        hits(b, 8.0, st, late, &nh, &step);
        want = TAIKO_SWING[b] * 0.01 * step;
        for (k = 0; k < nh; k++) {
            const double exp = (st[k] & 1) ? want : 0.0;
            odd += st[k] & 1;
            if (fabs(late[k] - exp) > 9.0)
                bad++;
        }
        CHECK(!bad, "%s: %d of %d hits off their place (swing %d%% of %.0f samples)", pc_beat_name(b), bad, nh,
              TAIKO_SWING[b], step);
        if (TAIKO_SWING[b]) {
            CHECK(odd > 0, "%s: no off-sixteenth hits to swing", pc_beat_name(b));
            printf(" %s %.0f", pc_beat_name(b), want);
        }
    }
    printf("\n");
    for (k = 0, b = 0; b < 38; b++)
        k += TAIKO_SWING[b] != 0;
    CHECK(k == 6, "%d beats swung, not the trip-hop six", k);
    {   /* a stop while a swung hit waits: dropped */
        uint32_t s, h;
        int t, dropped = 0, tries = 0;
        pc_init();
        skins_only();
        pc_beat_set(14 + 6);                      /* (DRIFT) */
        pc_play(1);
        for (t = 0; t < 8 * SR && !dropped; t += 8) {
            s = en_bars;
            pc_render(buf, 8);
            if (en_bars != s && (en_bars & 1u) == 0u) {   /* (an off sixteenth just ticked: en_bars counts past it) */
                const int pos = (int)((en_bars - 1u) % TAIKO_RHY[20].len);
                if (TAIKO_RHY[20].v[pos]) {
                    tries++;
                    h = en_skin_hits;
                    pc_play(0);
                    pc_render(buf, SR / 4);
                    dropped = en_skin_hits == h;
                    break;
                }
            }
        }
        CHECK(tries && dropped, "a stop: a swung hit waiting still played (%d)", tries);
        pc_panic();
        en_mute(0);
    }
    printf("ok: the trip-hop six swung on their off sixteenths, every other hit on its sixteenth, every other beat "
           "straight; a stop drops a swung hit waiting\n");
}

static uint8_t file[1 << 22], file2[1 << 22], old[1 << 22];
static int part_at(const uint8_t *d, int n)      /* (the beats' part's offset in a v12 to v15 file) */
{
    int i;
    for (i = n - 8; i > 16 && memcmp(d + i, "NCKT", 4); i--)
        ;
    return i;
}
static void project(void)
{
    int n, n2, no, off, cut, i, ver;
    pc_init();
    pc_scene(0);
    pc_beat_set(17);
    pc_scene(1);
    CHECK(pc_beat() < 14, "scene 1 took scene 0's PC beat (%d)", pc_beat());
    pc_beat_set(37);
    pc_scene(0);
    CHECK(pc_beat() == 17, "scene 0's PC beat not kept (%d)", pc_beat());
    pc_scene(2);
    pc_beat_set(3);
    CHECK(pc_beat() == 3, "a hardware beat in scene 2 (%d)", pc_beat());
    pc_scene(3);
    pc_beat_set(26);
    pc_beat_set(5);
    CHECK(pc_beat() == 5, "a hardware beat after a PC one (%d)", pc_beat());
    pc_scene(0), pc_scene(3);
    CHECK(pc_beat() == 5, "the hardware beat not kept over the PC one (%d)", pc_beat());
    pc_beat_set(38), pc_beat_set(-1);
    CHECK(pc_beat() == 5, "a beat past the list taken (%d)", pc_beat());
    pc_scene(40);                                 /* (a western scene: a PC beat of its own) */
    pc_beat_set(30);
    pc_scene(0);
    n = pc_save(file, sizeof file);
    CHECK(file[4] == 17, "saved as version %d", file[4]);
    pc_init();
    CHECK(pc_load(file, n) == 0 && pc_beat() == 17, "v17: scene 0's beat %d, not 17", pc_beat());
    pc_scene(1);
    CHECK(pc_beat() == 37, "v17: scene 1's beat %d, not 37", pc_beat());
    pc_scene(2);
    CHECK(pc_beat() == 3, "v17: scene 2's beat %d, not 3", pc_beat());
    pc_scene(3);
    CHECK(pc_beat() == 5, "v17: scene 3's beat %d, not 5", pc_beat());
    pc_scene(40);
    CHECK(pc_beat() == 30, "v17: scene 40's beat %d, not 30", pc_beat());
    pc_scene(1);
    pc_tool_action(4);                            /* (Reset scene) */
    CHECK(pc_beat() < 14, "Reset scene kept the PC beat (%d)", pc_beat());
    for (ver = 12; ver <= 15; ver++) {            /* (v12 to v15: the PC beats in their own part, thirty scenes) */
        no = as_old(file, n, ver, old);
        pc_init();
        CHECK(pc_load(old, no) == 0 && pc_beat() == 17, "v%d: scene 0's beat %d, not 17", ver, pc_beat());
        pc_scene(1);
        CHECK(pc_beat() == 37, "v%d: scene 1's beat %d, not 37", ver, pc_beat());
        pc_scene(3);
        CHECK(pc_beat() == 5, "v%d: scene 3's beat %d, not 5", ver, pc_beat());
        pc_scene(40);
        CHECK(pc_beat() == en_piece_beat(40), "v%d: scene 40 (not in the file) beat %d, not its own", ver, pc_beat());
    }
    {   /* v11: no beats' part, every scene its own beat */
        pc_init();
        pc_beat_set(16);
        n2 = pc_save(file2, sizeof file2);
        no = as_old(file2, n2, 11, old);
        pc_init();
        pc_beat_set(3);
        CHECK(pc_load(old, no) == 0 && pc_beat() < 14, "a v11 project: beat %d", pc_beat());
    }
    {   /* a project saved with a Surge kit (step 4, v12): scene 0 "Saloon", its Low drum's sound 10 bytes, beat 17 */
        static const char NAME[] = "Saloon";
        const int nl = (int)strlen(NAME);
        no = as_old(file, n, 12, old);            /* (v12: the beats' part last) */
        off = part_at(old, no);
        memcpy(file2, old, (size_t)off);
        memcpy(file2 + off, old + off, 8);
        i = off + 8;
        put32(file2 + i, (uint32_t)nl), memcpy(file2 + i + 4, NAME, (size_t)nl), i += 4 + nl;
        memcpy(file2 + i, old + off + 8 + 4, (size_t)(no - off - 12)), i += no - off - 12;   /* (scene 0's beat on) */
        {   /* scene 0's first drum: 10 bytes */
            const int at = off + 8 + 4 + nl + 4;
            memmove(file2 + at + 14, file2 + at + 4, (size_t)(i - at - 4));
            put32(file2 + at, 10u), memset(file2 + at + 4, 7, 10), i += 10;
        }
        seal(file2, 12u, i);
        pc_init();
        CHECK(pc_load(file2, i) == 0 && pc_beat() == 17, "a project with a Surge kit: %d, beat %d", pc_load(file2, i), pc_beat());
        pc_scene(1);
        CHECK(pc_beat() == 37, "a project with a Surge kit: scene 1's beat %d", pc_beat());
    }
    {   /* damaged parts refused */
        for (cut = 1; cut < 60; cut += 7) {
            memcpy(file2, file, (size_t)n);
            seal(file2, 17u, n - cut);
            CHECK(pc_load(file2, n - cut) != 0, "a v17 project %d bytes short opens", cut);
        }
        no = as_old(file, n, 15, old);
        for (cut = 1; cut < 60; cut += 7) {
            memcpy(file2, old, (size_t)no);
            seal(file2, 15u, no - cut);
            CHECK(pc_load(file2, no - cut) != 0, "a v15 project %d bytes short opens", cut);
        }
        off = part_at(old, no);
        memcpy(file2, old, (size_t)no);
        file2[off + 4] = 9;                       /* (9 scenes) */
        seal(file2, 15u, no);
        CHECK(pc_load(file2, no) != 0, "a beats' part of the wrong scene count opens");
        memcpy(file2, old, (size_t)no);
        put32(file2 + off + 12, 3u);              /* (scene 0's PC beat: 3, a hardware one) */
        seal(file2, 15u, no);
        CHECK(pc_load(file2, no) != 0, "a PC beat of 3 opens");
        memcpy(file2, old, (size_t)no);
        put32(file2 + off + 12, 38u);             /* (past the list) */
        seal(file2, 15u, no);
        CHECK(pc_load(file2, no) != 0, "a PC beat of 38 opens");
        memcpy(file2, old, (size_t)no);
        put32(file2 + off + 16, 5u);              /* (a drum's sound with no kit) */
        seal(file2, 15u, no);
        CHECK(pc_load(file2, no) != 0, "a drum's sound with no kit opens");
    }
    printf("ok: each scene its own beat, a hardware beat in a PC one's place; v17 keeps them in every scene, the western "
           "ones too; v12 to v15 open with theirs; Reset scene; a v11 project on its own beats; one saved with a Surge kit "
           "opens with its beats; damaged parts refused\n");
}

int main(void)
{
    names_and_play();
    swing();
    project();
    printf("%d checks, %s\n", checks, fails ? "FAILED" : "all passed");
    return fails != 0;
}
