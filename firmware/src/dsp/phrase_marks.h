/* SPDX-License-Identifier: GPL-3.0-only */
/* A phrase note's marks (desktop/phrases/FORMAT.md), shared by the phrase bank (phrase_bank.h) and the instrument
 * profiles (phrase_profiles.h: the marks a voice can sound). */
#pragma once
enum { PB_SHORT = 1, PB_ACCENT = 2, PB_SLUR = 4, PB_SCOOP = 8, PB_BREATH = 16 };
