/* SPDX-License-Identifier: GPL-3.0-only */
/* The two desktop scales (19 November 2026, for the western scenes): harmonic minor and its fifth mode, Phrygian
 * dominant. Their pools, names and place on the Mode control (the hardware keeps its eight); the chords they stack
 * (harmonic minor's major V with its dominant seventh, Phrygian dominant's major I and bII); the chord walk in all three
 * characters never stepping onto a diminished or augmented chord, in every mode, and reaching the chords that make
 * these scales what they are; every part's notes inside the scale on MIDI out (the sequences by scale steps), the
 * raised seventh among them; the sound finite and audible (a project saved with either and loaded back: test_models). Each run in a process of its
 * own (en_init keeps some state). Build on the host:
 *   gcc -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wno-unused-function -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp \
 *       -o test_scales desktop/test_scales.c firmware/src/dsp/amb.c ptd.o -lm */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "amb.h"

int en_par_get(int p);                            /* (amb.c's, for tests) */

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

/* MIDI out, shared with the parent: note-ons by channel and pitch class */
typedef struct { unsigned ons[16][12]; } tally_t;
static tally_t *T;
static int capture;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (capture && (st & 0xF0u) == 0x90u && d2)
        T->ons[st & 15u][d1 % 12u]++;
}

static int32_t buf[512];
static const int HM[7] = {0, 2, 3, 5, 7, 8, 11}, PD[7] = {0, 1, 4, 5, 7, 8, 10};

static void pools_and_names(void)
{
    char t[32];
    int m, i;
    CHECK(EN_NMODES == 10, "the desktop has %d modes, not 10", EN_NMODES);
    CHECK(MODE_HARM_MIN == 8 && MODE_PHRYG_DOM == 9, "the new modes after the eight (%d, %d): a saved mode moved",
          MODE_HARM_MIN, MODE_PHRYG_DOM);
    for (m = 0, i = 0; i < 7; i++)
        m |= 1 << HM[i];
    CHECK(EN_MODE_POOL[MODE_HARM_MIN] == m, "harmonic minor's pool %03x, not %03x", EN_MODE_POOL[MODE_HARM_MIN], m);
    for (m = 0, i = 0; i < 7; i++)
        m |= 1 << PD[i];
    CHECK(EN_MODE_POOL[MODE_PHRYG_DOM] == m, "Phrygian dominant's pool %03x, not %03x", EN_MODE_POOL[MODE_PHRYG_DOM], m);
    /* Phrygian dominant is harmonic minor from its fifth: the same seven notes, a fifth up */
    for (m = 0, i = 0; i < 7; i++)
        m |= 1 << ((HM[i] + 12 - 7) % 12);
    CHECK(EN_MODE_POOL[MODE_PHRYG_DOM] == m, "Phrygian dominant isn't harmonic minor's fifth mode");
    CHECK(en_param_info(P_MODE)->lo == 0 && en_param_info(P_MODE)->hi == 9, "Mode's range %d..%d, not 0..9",
          en_param_info(P_MODE)->lo, en_param_info(P_MODE)->hi);
    en_param_text(P_MODE, MODE_HARM_MIN, t);
    CHECK(!strcmp(t, "Harm min"), "mode 8 reads \"%s\"", t);
    en_param_text(P_MODE, MODE_PHRYG_DOM, t);
    CHECK(!strcmp(t, "Phryg dom"), "mode 9 reads \"%s\"", t);
    en_param_text(P_MODE, MODE_PENT_MIN, t);
    CHECK(!strcmp(t, "Pent min"), "mode 7 reads \"%s\" (the eight unchanged)", t);
}

static int has(const int *pcs, int n, int pc)
{
    int i;
    for (i = 0; i < n; i++)
        if (pcs[i] == pc % 12)
            return 1;
    return 0;
}

static void chords(void)
{
    int p[4], n, r, q, x;
    /* harmonic minor on A (root 9): i minor, iv minor, V major with its dominant seventh (E G# B D) */
    n = en_chord_tones(EN_MODE_POOL[MODE_HARM_MIN], 9, 0, p);
    CHECK(n == 4 && p[0] == 9 && has(p, n, 0) && has(p, n, 4) && has(p, n, 8), "A harmonic minor's i: Am(maj7)");
    n = en_chord_tones(EN_MODE_POOL[MODE_HARM_MIN], 9, 4, p);
    CHECK(n == 4 && p[0] == 4 && has(p, n, 8) && has(p, n, 11) && has(p, n, 2), "A harmonic minor's V: E7 (E G# B D)");
    en_walk_chord(EN_MODE_POOL[MODE_HARM_MIN], 9, 4, &r, &q, &x);
    CHECK(r == 4 && q == EN_CQ_MAJOR && x == EN_CX_7, "A harmonic minor's V labelled E7 (root %d, kind %d, type %d)", r, q, x);
    en_walk_chord(EN_MODE_POOL[MODE_HARM_MIN], 9, 3, &r, &q, &x);
    CHECK(r == 2 && q == EN_CQ_MINOR, "A harmonic minor's iv: Dm");
    en_walk_chord(EN_MODE_POOL[MODE_HARM_MIN], 9, 2, &r, &q, &x);
    CHECK(r == 0 && q == EN_CQ_AUG, "A harmonic minor's III: C augmented (the walk leaves it out)");
    /* Phrygian dominant on E (root 4): I major (E G# B D), bII major (F A C), iv minor (Am) */
    n = en_chord_tones(EN_MODE_POOL[MODE_PHRYG_DOM], 4, 0, p);
    CHECK(n == 4 && p[0] == 4 && has(p, n, 8) && has(p, n, 11) && has(p, n, 2), "E Phrygian dominant's I: E7");
    en_walk_chord(EN_MODE_POOL[MODE_PHRYG_DOM], 4, 1, &r, &q, &x);
    CHECK(r == 5 && q == EN_CQ_MAJOR, "E Phrygian dominant's bII: F major (root %d, kind %d)", r, q);
    en_walk_chord(EN_MODE_POOL[MODE_PHRYG_DOM], 4, 3, &r, &q, &x);
    CHECK(r == 9 && q == EN_CQ_MINOR, "E Phrygian dominant's iv: Am");
    en_walk_chord(EN_MODE_POOL[MODE_PHRYG_DOM], 4, 5, &r, &q, &x);
    CHECK(r == 0 && q == EN_CQ_AUG, "E Phrygian dominant's bVI: C augmented (the walk leaves it out)");
}

/* a scene put to mode m and root `root`, playing; Play's walk `walk` */
static void start(int piece, int m, int root, int walk)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p;
    en_init();
    en_piece(piece, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++)
        en_set(p, pp[p]);
    en_set(P_MODE, m);
    en_set(P_ROOT, root);
    en_set(P_MIDI, 1);
    if (walk >= 0)
        en_set(P_PMODE, walk);
    en_pool(EN_MODE_POOL[m]);
    en_piece_theme(piece);
    en_drum_pattern(en_piece_beat(piece));
    en_regrow();
    en_play(1);
}

/* the walk in mode m, character w: the slots' degrees as it writes them over `bars` bars of Endless. Returns a bitmask
 * of the degrees reached; *bad counts a diminished or augmented chord written */
static unsigned walk(int m, int w, int bars, int *bad)
{
    const int root = 9, tempo = 120;
    const int blocks = (int)(bars * 4 * 60.0 / tempo * 44100.0 / 256.0);
    unsigned seen = 0;
    int b, k, last[EN_NPROG];
    start(21, m, root, w);
    en_set(P_TEMPO, tempo);
    for (k = 0; k < EN_NPROG; k++)
        last[k] = -1;
    *bad = 0;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        if (b % 64)
            continue;
        for (k = 0; k < EN_NPROG; k++) {
            const int cr = en_par_get(P_CR0 + k), cq = en_par_get(P_CQ0 + k);
            int r, q, x, d;
            if (cq || cr <= 0 || cr == last[k])
                continue;
            last[k] = cr;
            d = cr - 1;
            seen |= 1u << d;
            en_walk_chord(EN_MODE_POOL[m], root, d, &r, &q, &x);
            if (q == EN_CQ_DIM || q == EN_CQ_AUG)
                (*bad)++;
        }
    }
    return seen;
}

static void walks(void)
{
    static const char *const W[3] = {"Home", "Wander", "Free"};
    int m, w;
    for (m = 0; m < EN_NMODES; m++)
        for (w = 0; w < 3; w++) {
            int fd[2];
            unsigned r[2] = {0, 0};
            if (pipe(fd))
                return;
            if (!fork()) {
                int bad;
                unsigned seen = walk(m, w, 160, &bad);
                r[0] = seen, r[1] = (unsigned)bad;
                if (write(fd[1], r, sizeof r) != (ssize_t)sizeof r)
                    _exit(1);
                _exit(0);
            }
            if (read(fd[0], r, sizeof r) != (ssize_t)sizeof r)
                r[1] = 999;
            wait(NULL);
            close(fd[0]);
            close(fd[1]);
            CHECK(r[1] == 0, "%s, walk %s: %u diminished or augmented chords written", EN_MODE_NAME[m], W[w], r[1]);
            if (m == MODE_HARM_MIN) {
                CHECK(r[0] & 1u << 4, "harmonic minor, walk %s: never the V (degrees reached %03x)", W[w], r[0]);
                CHECK(r[0] & 1u << 3, "harmonic minor, walk %s: never the iv (degrees reached %03x)", W[w], r[0]);
                CHECK(!(r[0] & (1u << 1 | 1u << 2 | 1u << 6)), "harmonic minor, walk %s: ii, III+ or vii reached (%03x)",
                      W[w], r[0]);
            }
            if (m == MODE_PHRYG_DOM) {
                CHECK(r[0] & 1u << 1, "Phrygian dominant, walk %s: never the bII (degrees reached %03x)", W[w], r[0]);
                CHECK(!(r[0] & (1u << 2 | 1u << 4 | 1u << 5)), "Phrygian dominant, walk %s: iii, v or bVI+ reached (%03x)",
                      W[w], r[0]);
            }
        }
}

/* every part's notes on MIDI out over three minutes of a scene in mode m, the sequences following the chord by scale
 * steps: inside the scale; the raised seventh (or Phrygian dominant's major third) sounding, the note it replaces
 * never; the sound finite and heard. (Not a heavy-profile scene: its Sequence 2 riff is written in semitones) */
static void notes(int piece, int m, int root)
{
    const int *sc = m == MODE_HARM_MIN ? HM : PD, mark = m == MODE_HARM_MIN ? 11 : 4,
              wrong = m == MODE_HARM_MIN ? 10 : 3;   /* (the note the scale replaces: minor's b7, Phrygian's b3) */
    int fd[2], ch, pc, k;
    double r[3] = {0, 0, 0};
    memset(T, 0, sizeof *T);
    if (pipe(fd))
        return;
    if (!fork()) {
        double e = 0.0, finite = 1.0;
        int b;
        start(piece, m, root, -1);
        en_set(P_LEAD, 40);                      /* (every melodic part up, as Dylan plays them) */
        en_set(P_TRANS, 1);                      /* (the sequences follow the chord by scale steps: Transpose 0 moves
                                                  * them in semitones, out of any scale, in every mode alike) */
        en_set(P_SEQ, en_par_get(P_SEQ) ? en_par_get(P_SEQ) : 30);
        en_set(P_SEQ2, en_par_get(P_SEQ2) ? en_par_get(P_SEQ2) : 30);
        capture = 1;
        for (b = 0; b < (int)(180.0 * 44100.0 / 256.0); b++) {
            en_render(buf, 256, 2048);
            for (k = 0; k < 512; k++) {
                const double v = buf[k] / 8388608.0;
                if (!isfinite(v))
                    finite = 0.0;
                e += v * v;
            }
        }
        r[0] = finite, r[1] = 10.0 * log10(e / (180.0 * 44100.0 * 2.0) + 1e-30);
        if (write(fd[1], r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    if (read(fd[0], r, sizeof r) != (ssize_t)sizeof r)
        r[0] = 0.0;
    wait(NULL);
    close(fd[0]);
    close(fd[1]);
    CHECK(r[0] == 1.0, "%s in scene %d: the sound not finite", EN_MODE_NAME[m], piece);
    CHECK(r[1] > -50.0 && r[1] < -10.0, "%s in scene %d: %.1f dB RMS (silent or too loud)", EN_MODE_NAME[m], piece, r[1]);
    {
        unsigned in = 0, out = 0, mk = 0, wr = 0;
        for (ch = 0; ch < 16; ch++) {
            if (ch == 9)                         /* (the drums' channel: their notes are hits, not pitches) */
                continue;
            for (pc = 0; pc < 12; pc++) {
                const int rel = (pc - root + 12) % 12;
                int inside = 0;
                for (k = 0; k < 7; k++)
                    inside |= sc[k] == rel;
                if (inside)
                    in += T->ons[ch][pc];
                else
                    out += T->ons[ch][pc];
                mk += rel == mark ? T->ons[ch][pc] : 0;
                wr += rel == wrong ? T->ons[ch][pc] : 0;
            }
        }
        CHECK(in > 200, "%s in scene %d: only %u notes out", EN_MODE_NAME[m], piece, in);
        CHECK(out == 0, "%s in scene %d: %u of %u notes outside the scale", EN_MODE_NAME[m], piece, out, in + out);
        CHECK(mk > 0, "%s in scene %d: its mark (%d semitones up) never sounds", EN_MODE_NAME[m], piece, mark);
        CHECK(wr == 0, "%s in scene %d: %u notes on the replaced degree", EN_MODE_NAME[m], piece, wr);
        printf("%s in scene %d: %u notes, all in the scale, %u on its mark; %.1f dB RMS\n", EN_MODE_NAME[m], piece, in, mk,
               r[1]);
    }
}

int main(void)
{
    T = mmap(NULL, sizeof *T, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (T == MAP_FAILED)
        return 1;
    pools_and_names();
    chords();
    walks();
    notes(23, MODE_HARM_MIN, 9);                 /* (THUNDER VALLEY: fast, every part, modelled instruments) */
    notes(23, MODE_PHRYG_DOM, 4);
    notes(2, MODE_HARM_MIN, 2);                  /* (RAPTOR NIGHT: slow, the Theremin Lead) */
    notes(2, MODE_PHRYG_DOM, 9);
    printf("test_scales: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
