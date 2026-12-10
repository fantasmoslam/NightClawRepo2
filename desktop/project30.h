/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: the project as saved with thirty scenes (save versions 7 to 9, 17 to 19 November 2026): app.h's
 * project_t with 30 pieces and each scene's beat in a nibble of rsv. pc_load reads it into today's project (the
 * scenes added since at their recipes); test_models writes it. */
#pragma once
#include <stddef.h>
#include "../firmware/src/app/app.h"
#define PROJECT30_N 30
typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, screen, rsv0;
    slot_t slot[PROJECT30_N];
    uint8_t envelope[PROJECT30_N][EN_ENV_LAYERS][4];
    uint8_t rsv[16];
} project30_t;
_Static_assert(offsetof(project30_t, slot) == offsetof(project_t, slot), "project30_t: the head as project_t's");
_Static_assert(offsetof(project_t, rsv) - offsetof(project30_t, rsv) ==
               (NPIECES - PROJECT30_N) * (sizeof(slot_t) + EN_ENV_LAYERS * 4),
               "project30_t: project_t with 30 pieces (and without beat[])");
