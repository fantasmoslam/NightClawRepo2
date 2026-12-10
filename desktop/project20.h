/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: the project as saved before the ten desktop scenes (save versions 1 to 6): app.h's project_t with 20
 * pieces. pc_load reads it into today's project (the scenes added since at their recipes); test_models writes it. */
#pragma once
#include <stddef.h>
#include "../firmware/src/app/app.h"
#define PROJECT20_N 20
typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, screen, rsv0;
    slot_t slot[PROJECT20_N];
    uint8_t envelope[PROJECT20_N][EN_ENV_LAYERS][4];
    uint8_t rsv[16];
} project20_t;
_Static_assert(offsetof(project20_t, slot) == offsetof(project_t, slot), "project20_t: the head as project_t's");
_Static_assert(offsetof(project_t, rsv) - offsetof(project20_t, rsv) ==
               (NPIECES - PROJECT20_N) * (sizeof(slot_t) + EN_ENV_LAYERS * 4),
               "project20_t: project_t with 20 pieces (and without beat[])");
