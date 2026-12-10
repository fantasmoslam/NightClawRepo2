/* SPDX-License-Identifier: GPL-3.0-only */
/* The scenes' own phrase families built into the engine (pb_data.c), and handing them to it */
#pragma once
#include <stdint.h>
extern const unsigned char pb_data[], pb_data_end[];
int en_pb_bank(const void *data, uint32_t size);
static int pb_data_load(void) { return en_pb_bank(pb_data, (uint32_t)(pb_data_end - pb_data)); }
