/* SPDX-License-Identifier: GPL-3.0-only */
/* The scenes' own phrase families, built into the desktop engine: the bank phrasec.py packs from desktop/phrases/gen
 * (corpus/compose.py's), as bytes (PB_DATA, the packed file's path at build time; build/phrases.bin by default).
 * pc_engine.c hands them to the engine (en_pb_bank); a test links this file to do the same. */
#ifndef PB_DATA
#define PB_DATA "build/phrases.bin"
#endif
__asm__(".section .rodata\n"
        ".balign 16\n"
        ".globl pb_data\n"
        "pb_data:\n"
        ".incbin \"" PB_DATA "\"\n"
        ".globl pb_data_end\n"
        "pb_data_end:\n"
        ".byte 0\n"
        ".text\n");
