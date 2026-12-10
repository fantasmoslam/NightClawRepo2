/* SPDX-License-Identifier: GPL-3.0-only */
/* The SAURUS throat as a designer's source (sd.h sd_throat): a legacy creature's call rendered by the throat module
 * (throat_module.c: the synth built as a module of its own), loaded for this render and let go after it, so each render
 * starts from a fresh synth and the scenes' synth is never touched. sd_throat_module names the module's file (the
 * engine's folder's nightclaw-throat.dll on Windows; the tests' build). One render at a time (the caller's lock). */
#include <stdlib.h>
#include <string.h>
#include "sd.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

typedef int (*throat_fn)(int creature, int note, int hold_ms, float *out, int cap);
static char module_path[1024];
void sd_throat_module(const char *path)
{
    strncpy(module_path, path ? path : "", sizeof module_path - 1);
    module_path[sizeof module_path - 1] = 0;
}
int sd_throat(int creature, int note, int hold_ms, int len_ms, sd_audio *out)
{
    const int32_t cap = (int32_t)((int64_t)(len_ms < 1 ? 1 : len_ms) * SD_SR / 1000);
    int n = -1;
    throat_fn fn;
    out->x = 0, out->n = 0;
    if (!module_path[0] || len_ms < 1 || cap > SD_MAX || hold_ms < 1)
        return -1;
    if (!(out->x = (float *)malloc(sizeof(float) * (size_t)cap)))
        return -1;
#ifdef _WIN32
    {
        wchar_t wide[1024];
        HMODULE m;
        if (!MultiByteToWideChar(CP_UTF8, 0, module_path, -1, wide, 1024) || !(m = LoadLibraryW(wide))) {
            free(out->x), out->x = 0;
            return -2;
        }
        fn = (throat_fn)(void (*)(void))GetProcAddress(m, "throat_render");
        if (fn) n = fn(creature, note, hold_ms, out->x, cap);
        FreeLibrary(m);
    }
#else
    {
        void *m = dlopen(module_path, RTLD_NOW | RTLD_LOCAL);
        if (!m) {
            free(out->x), out->x = 0;
            return -2;
        }
        *(void **)&fn = dlsym(m, "throat_render");
        if (fn) n = fn(creature, note, hold_ms, out->x, cap);
        dlclose(m);
    }
#endif
    if (n <= 0) {
        free(out->x), out->x = 0;
        return -1;
    }
    out->n = n;
    return 0;
}
