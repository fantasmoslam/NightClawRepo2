/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument profiles (phrase_profiles.h) against the engine: one for every voice on the Lead, Sequence and
 * Sequence 2 lists, in the lists' order and by their names; every modelled voice has its recorded range; every blown
 * or bowed model its longest note, breath or bow gap and the breath mark; nothing plucked or short slurs, and a
 * short voice has its fall; the octaves hold the middle one.
 *   gcc -std=c99 -Wall -DEN_HOST -DEN_DESKTOP -Ifirmware/src/dsp -o test_profiles desktop/phrases/tests/test_profiles.c \
 *       firmware/src/dsp/amb.c ptd.o -lm */
#include <stdio.h>
#include <string.h>
#include "amb.h"
#include "phrase_profiles.h"
#include "../pt/pt.h"                   /* (PT_NMD_*: each list's modelled voices) */
void en_midi_out(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; }
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static int blown_or_bowed(const char *s)
{
    static const char *const B[] = {"Trumpet", "Tpt Vib", "Tpt Mute", "Harmon", "Harmonica", "Special20", "Spec Vib",
                                    "Super 64", "Super Vib", "Cellos", "Tremolo", "SoloCello", "Whistler"};
    unsigned i;
    for (i = 0; i < sizeof B / sizeof B[0]; i++)
        if (!strcmp(s, B[i]))
            return 1;
    return 0;
}

static void list(const char *what, int p, const pb_profile_t *t, const char *const *names, int n, int first_model,
                 int n_models)
{
    const en_param_t *pi = en_param_info(p);
    int v, models = 0;
    char b[64];
    CHECK(n == pi->hi - pi->lo + 1 && pi->lo == 0, "%s: %d profiles for %d voices", what, n, pi->hi - pi->lo + 1);
    for (v = 0; v < n && v <= pi->hi; v++) {
        const pb_profile_t *r = &t[v];
        en_param_text(p, v, b);
        CHECK(!strcmp(b, names[v]), "%s %d: the profile is %s's, the list has %s", what, v, names[v], b);
        CHECK(r->cls <= PB_SHORTS, "%s %s: class %d", what, b, r->cls);
        CHECK(r->olo <= 0 && r->ohi >= 0, "%s %s: its octaves %d..%d leave out the middle", what, b, r->olo, r->ohi);
        CHECK(r->marks & PB_SHORT && r->marks & PB_ACCENT, "%s %s: every voice can play short and accented", what, b);
        if (r->cls == PB_SHORTS)
            CHECK(r->fall_ms > 0 && !(r->marks & PB_SLUR), "%s %s: a voice that dies away has its fall and no slur", what, b);
        if (v >= first_model && v < first_model + n_models) {   /* (the dinosaur voices after them: synth voices) */
            models++;
            CHECK(r->lo > 0 && r->hi >= r->lo + 6, "%s %s: a model's recorded range (%d..%d)", what, b, r->lo, r->hi);
            if (blown_or_bowed(b))
                CHECK(r->longest_ms >= 4000 && r->gap_ms >= 50 && (r->marks & PB_BREATH),
                      "%s %s: blown or bowed: its longest note, gap and breath", what, b);
            else
                CHECK(!r->longest_ms && !r->gap_ms && !(r->marks & PB_SLUR), "%s %s: plucked or struck: no breath, no slur", what, b);
        } else
            CHECK(!r->lo && !r->hi && !r->longest_ms && !r->gap_ms, "%s %s: a synth voice has no recorded range or breath", what, b);
        if (v > pi->hi - PT_NPL)                    /* (the track's Surge: a sound that holds, set by hand; the Lead's slurs) */
            CHECK(!strcmp(b, "Surge") && r->cls == PB_HOLDS && (p != P_LVOICE || (r->marks & PB_SLUR)) && !r->olo && !r->ohi,
                  "%s %s: its Surge holds, slurs on the Lead and stays in its register", what, b);
    }
    CHECK(models == n_models, "%s: %d modelled voices, the list has %d", what, models, n_models);
    CHECK(p == P_LVOICE || !(t[0].marks & PB_SLUR), "%s: only the Lead slurs", what);
}

/* the model engine's breath and bow (eng_model.c md_art) are profile.py's longest and gap, for every Lead voice that
 * has them (and none for one that hasn't) */
void md_art_of(int model, float *longest, float *gap);
int md_model_of(const char *name);
static void art(void)
{
    int v, found = 0;
    for (v = 0; v < PB_PROF_LEAD_N; v++) {
        const int m = md_model_of(PB_PROF_LEAD_NAME[v]);
        const pb_profile_t *r = &PB_PROF_LEAD[v];
        float longest, gap;
        if (m < 0)
            continue;
        md_art_of(m, &longest, &gap);
        CHECK((int)(longest * 1000.0f + 0.5f) == r->longest_ms && (int)(gap * 1000.0f + 0.5f) == r->gap_ms,
              "%s: the engine's breath or bow %.0f/%.0f ms, the profile's %d/%d", PB_PROF_LEAD_NAME[v], longest * 1000.0f,
              gap * 1000.0f, r->longest_ms, r->gap_ms);
        found++;
    }
    CHECK(found >= 15, "the engine's breath and bow: %d models on the Lead list", found);
}
int main(void)
{
    en_init();
    art();
    list("Lead", P_LVOICE, PB_PROF_LEAD, PB_PROF_LEAD_NAME, PB_PROF_LEAD_N, 10 + 22, PT_NMD_LEAD);
    list("Sequence", P_SVOICE, PB_PROF_SEQ, PB_PROF_SEQ_NAME, PB_PROF_SEQ_N, 17 + 26, PT_NMD_SEQ);
    list("Sequence 2", P_S2VOICE, PB_PROF_SEQ2, PB_PROF_SEQ2_NAME, PB_PROF_SEQ2_N, 18 + 38, PT_NMD_SEQ);
    printf("%d checks, %s\n", checks, fails ? "FAILED" : "all passed");
    return fails != 0;
}
