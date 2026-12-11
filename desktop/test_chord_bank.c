/* SPDX-License-Identifier: GPL-3.0-only */
/* The Chord bank in the project (11 December 2026): Off, a project saves as v17, byte for byte the layout before it (an
 * older build opens it); on, as v18, v17's and "NCPG" with its share; v18 opens with the share as saved, and it reaches
 * the engine; a v17 project opens with it Off; a damaged v18 (its part missing, misnamed, out of range, cut short) is
 * refused and the project playing kept. Build on the host as test_beats. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "amb.h"
#include "test_files.h"

void pc_init(void); int pc_save(uint8_t *, int); int pc_save_size(void); int pc_load(const uint8_t *, int);
int pc_prog_get(void); void pc_prog_set(int); int pc_prog_stat(int);

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static uint8_t a[1 << 24], b[1 << 24];

int main(void)
{
    int n17, n18, n;
    pc_init();
    CHECK(pc_prog_get() == 0 && pc_prog_stat(0) == 0, "a new project's Chord bank isn't Off");
    n17 = pc_save(a, sizeof a);
    CHECK(n17 == pc_save_size() && a[4] == 17, "Off: saved %d bytes as v%d, not v17", n17, a[4]);
    pc_prog_set(60);
    CHECK(pc_prog_get() == 60 && pc_prog_stat(0) == 60, "the share not set (%d, engine %d)", pc_prog_get(), pc_prog_stat(0));
    pc_prog_set(250);
    CHECK(pc_prog_get() == 100, "a share past 100 kept as %d", pc_prog_get());
    pc_prog_set(60);
    n18 = pc_save(b, sizeof b);
    CHECK(n18 == pc_save_size() && n18 == n17 + 8 && b[4] == 18, "on: saved %d bytes as v%d (v17 was %d)", n18, b[4], n17);
    CHECK(!memcmp(b + n18 - 8, "NCPG", 4) && get32(b + n18 - 4) == 60, "v18's last eight bytes aren't the Chord bank");
    CHECK(!memcmp(a + 16, b + 16, (size_t)n17 - 16), "v18 isn't v17's bytes then the Chord bank");
    pc_init();
    CHECK(pc_load(b, n18) == 0 && pc_prog_get() == 60 && pc_prog_stat(0) == 60, "v18 opens with %d (engine %d)", pc_prog_get(),
          pc_prog_stat(0));
    CHECK(pc_load(a, n17) == 0 && pc_prog_get() == 0 && pc_prog_stat(0) == 0, "v17 opens with the Chord bank at %d",
          pc_prog_get());
    pc_prog_set(35);
    /* damaged: each refused, the share playing kept */
    memcpy(a, b, (size_t)n18);
    memcpy(a + n18 - 8, "NCPX", 4), seal(a, 18u, n18);
    CHECK(pc_load(a, n18) != 0 && pc_prog_get() == 35, "a misnamed Chord bank part opens");
    memcpy(a, b, (size_t)n18);
    put32(a + n18 - 4, 101), seal(a, 18u, n18);
    CHECK(pc_load(a, n18) != 0 && pc_prog_get() == 35, "a share of 101 opens");
    put32(a + n18 - 4, 0xFFFFFFFFu), seal(a, 18u, n18);
    CHECK(pc_load(a, n18) != 0 && pc_prog_get() == 35, "a share of -1 opens");
    memcpy(a, b, (size_t)n18);
    seal(a, 18u, n18 - 8);
    CHECK(pc_load(a, n18 - 8) != 0 && pc_prog_get() == 35, "a v18 without its Chord bank opens");
    for (n = 1; n < 8; n++) {
        memcpy(a, b, (size_t)n18);
        seal(a, 18u, n18 - n);
        CHECK(pc_load(a, n18 - n) != 0, "a v18 %d bytes short opens", n);
    }
    memcpy(a, b, (size_t)n18);
    seal(a, 17u, n18);
    CHECK(pc_load(a, n18) != 0, "a v17 with a Chord bank on its end opens");
    printf("%s: %d checks, %d failed (Off saves v17; on, v18, kept; damaged v18 refused)\n", fails ? "FAIL" : "PASS", checks,
           fails);
    return fails != 0;
}
