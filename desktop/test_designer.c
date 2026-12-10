/* SPDX-License-Identifier: GPL-3.0-only */
/* The SAURUS creature designer's offline part (desktop/saurus/sd_*.c): technical facts only, on generated signals,
 * nothing about how anything sounds, no audio kept.
 *   - the importer: WAV in each bit depth and float, FLAC 16 and 24-bit (exact), MP3 (lossy: close); stereo mixed or
 *     one side; the resampler flat over 0-20 kHz and nothing folding back; onset markers on generated clicks
 *   - pitch and size: on a tone with known resonances, pitch moves the pitch and not the resonances, size the
 *     resonances and not the pitch, varispeed both (and the length)
 *   - layers: trim, reverse and offset exact to the sample; level, low cut, high cut, gate and limiter each as said
 *   - the call shape: a jump is a jump, a glide is smooth
 *   - the render: the same settings the same takes; takes differ by the Variation, within it; nothing over -1 dBFS
 *   - the throat: a legacy creature's call, the same each time, and the scenes' copy of the synth untouched
 *   - noise: each colour's slope; the .saurus file: round trip, bad files refused
 * The MP3 and FLAC files are made by ffmpeg (CI installs it), from the test's own signal, in a scratch folder.
 * Build: see .github/workflows/nightclaw-pc.yml (host-tests: "SAURUS creature designer") */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include "saurus/sd.h"
#include "../firmware/src/pt/pt.h"

static int fails, f0;
#define OK if (fails == f0) printf
#define NEXT f0 = fails
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } } while (0)
#define PI 3.14159265358979323846
static char dir[256];

/* ---- helpers ---- */
static void put16(unsigned char *p, int v) { p[0] = (unsigned char)v, p[1] = (unsigned char)(v >> 8); }
static void put32(unsigned char *p, uint32_t v) { int i; for (i = 0; i < 4; i++) p[i] = (unsigned char)(v >> (8 * i)); }
/* a WAV of x (frames x channels, interleaved) as bits (16, 24, 32 int; -32 float, -64 double); n bytes back */
static unsigned char *wav_of(const double *x, int frames, int ch, int rate, int bits, int *n)
{
    const int bytes = abs(bits) / 8, data = frames * ch * bytes;
    unsigned char *w = (unsigned char *)calloc((size_t)(44 + data), 1), *p = w + 44;
    int i;
    memcpy(w, "RIFF", 4); put32(w + 4, (uint32_t)(36 + data)); memcpy(w + 8, "WAVEfmt ", 8); put32(w + 16, 16);
    put16(w + 20, bits < 0 ? 3 : 1); put16(w + 22, ch); put32(w + 24, (uint32_t)rate);
    put32(w + 28, (uint32_t)(rate * ch * bytes)); put16(w + 32, ch * bytes); put16(w + 34, abs(bits));
    memcpy(w + 36, "data", 4); put32(w + 40, (uint32_t)data);
    for (i = 0; i < frames * ch; i++, p += bytes) {
        const double v = x[i];
        if (bits == -32) { float f = (float)v; memcpy(p, &f, 4); }
        else if (bits == -64) memcpy(p, &v, 8);
        else {
            const double full = bits == 16 ? 32767.0 : bits == 24 ? 8388607.0 : 2147483647.0;
            long long q = llround(v * full);
            int b;
            for (b = 0; b < bytes; b++) p[b] = (unsigned char)(q >> (8 * b));
        }
    }
    *n = 44 + data;
    return w;
}
static double quant(double v, int bits)             /* what a reader gives back for v at that depth */
{
    if (bits == -32) return (float)v;
    if (bits == -64) return v;
    if (bits == 16) return llround(v * 32767.0) / 32768.0;
    if (bits == 24) return llround(v * 8388607.0) / 8388608.0;
    return llround(v * 2147483647.0) / 2147483648.0;
}
static void save(const char *name, const void *p, int n)
{
    char path[512];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    f = fopen(path, "wb");
    fwrite(p, 1, (size_t)n, f);
    fclose(f);
}
static unsigned char *load(const char *name, int *n)
{
    char path[512];
    FILE *f;
    unsigned char *p;
    long len;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (!(f = fopen(path, "rb"))) return 0;
    fseek(f, 0, SEEK_END), len = ftell(f), fseek(f, 0, SEEK_SET);
    p = (unsigned char *)malloc((size_t)len);
    *n = (int)fread(p, 1, (size_t)len, f);
    fclose(f);
    return p;
}
static double rms(const float *x, int a, int b) { double s = 0; int i; for (i = a; i < b; i++) s += (double)x[i] * x[i]; return b > a ? sqrt(s / (b - a)) : 0.0; }
static double db(double v) { return 20.0 * log10(v > 1e-30 ? v : 1e-30); }
/* a tone's amplitude at f in x[a, b) (a Hann-windowed correlation) */
static double amp_at(const float *x, int a, int b, double f)
{
    double re = 0, im = 0, ws = 0;
    int i;
    for (i = a; i < b; i++) {
        const double w = 0.5 - 0.5 * cos(2 * PI * (i - a) / (b - a));
        re += w * x[i] * cos(2 * PI * f * i / SD_SR), im += w * x[i] * sin(2 * PI * f * i / SD_SR), ws += w;
    }
    return 2.0 * sqrt(re * re + im * im) / ws;
}
/* the pitch of x[a, b): the strongest autocorrelation lag over 40-1000 Hz, refined */
static double pitch_of(const float *x, int a, int b)
{
    int lag, best = 0;
    double bv = -1e30, r[2000];
    for (lag = 40; lag < 1200; lag++) {
        double s = 0;
        int i;
        for (i = a; i + lag < b; i++) s += (double)x[i] * x[i + lag];
        r[lag] = s / (b - a - lag);
    }
    for (lag = 45; lag < 1100; lag++) if (r[lag] > bv && r[lag] >= r[lag - 1] && r[lag] >= r[lag + 1]) bv = r[lag], best = lag;
    for (lag = 45; lag < best; lag++)             /* (the shortest lag nearly as strong: not an octave under) */
        if (r[lag] >= 0.9 * bv && r[lag] >= r[lag - 1] && r[lag] >= r[lag + 1]) { best = lag; break; }
    {
        const double d = r[best - 1] - 2 * r[best] + r[best + 1];
        return SD_SR / (best + (d < 0 ? 0.5 * (r[best - 1] - r[best + 1]) / d : 0.0));
    }
}
/* the strongest resonance of a harmonic tone (pitch f0) between lo and hi Hz: its harmonics' amplitudes in dB, the
 * loudest one's place refined by a parabola */
static double resonance_of(const float *x, int a, int b, double f0, double lo, double hi)
{
    double best = -1e30, at = 0, h[400];
    int k, kb = 0, kn = (int)(hi / f0) + 2;
    if (kn > 399) kn = 399;
    for (k = 1; k <= kn; k++) h[k] = db(amp_at(x, a, b, k * f0));
    for (k = 2; k < kn; k++)
        if (k * f0 >= lo && k * f0 <= hi && h[k] > best) best = h[k], kb = k;
    if (kb < 2) return 0;
    {
        const double d = h[kb - 1] - 2 * h[kb] + h[kb + 1], off = d < 0 ? 0.5 * (h[kb - 1] - h[kb + 1]) / d : 0.0;
        at = (kb + off) * f0;
    }
    return at;
}
/* a harmonic tone at f0 through two resonances (r1, r2 Hz), seconds long, peak about 0.5 */
static float *voice(double f0, double r1, double r2, double seconds, int *n)
{
    const int len = (int)(seconds * SD_SR);
    float *x = (float *)malloc(sizeof(float) * (size_t)len);
    double z[2][2] = {{0}}, peak = 0;
    int i, k;
    for (i = 0; i < len; i++) {
        double s = 0, y;
        for (k = 1; k * f0 < 16000; k++) s += sin(2 * PI * k * f0 * i / SD_SR) / k;
        y = s;
        for (k = 0; k < 2; k++) {                 /* (each resonance a two-pole band-pass, Q 6, added to a little of the
                                                   * tone itself) */
            const double f = k ? r2 : r1, w = 2 * PI * f / SD_SR, al = sin(w) / 12.0, a0 = 1 + al;
            const double b0 = al / a0, a1 = -2 * cos(w) / a0, a2 = (1 - al) / a0;
            const double out = b0 * s + z[k][0];
            z[k][0] = -a1 * out + z[k][1];
            z[k][1] = -b0 * s - a2 * out;
            y += 6.0 * out;
        }
        x[i] = (float)y;
        if (fabs(y) > peak) peak = fabs(y);
    }
    for (i = 0; i < len; i++) x[i] = (float)(x[i] * 0.5 / peak);
    *n = len;
    return x;
}
static void flat(void *ctx, int32_t at, double *cents, double *size) { const double *v = (const double *)ctx; (void)at; *cents = v[0], *size = v[1]; }

/* ---- the importer ---- */
static void importer(void)
{
    const int frames = 22050;
    double *st = (double *)malloc(sizeof(double) * frames * 2);
    static const int depths[5] = {16, 24, 32, -32, -64};
    int i, d, ch;
    uint32_t s = 12345;
    NEXT;
    for (i = 0; i < frames; i++) {                /* (a sweep on the left, noise on the right, under full scale) */
        s = s * 1664525u + 1013904223u;
        st[2 * i] = 0.7 * sin(2 * PI * (50.0 * i + 0.2 * i * (double)i / SD_SR) / SD_SR);
        st[2 * i + 1] = ((s >> 8) / 16777216.0 - 0.5) * 1.6;
    }
    for (d = 0; d < 5; d++)
        for (ch = 1; ch <= 2; ch++) {
            int n, pick;
            double *src = (double *)malloc(sizeof(double) * frames * ch);
            unsigned char *w;
            for (i = 0; i < frames * ch; i++) src[i] = ch == 2 ? st[i] : st[2 * (i)];
            w = wav_of(src, frames, ch, SD_SR, depths[d], &n);
            for (pick = 0; pick <= (ch == 2 ? 2 : 0); pick++) {
                sd_audio a;
                sd_info info;
                double worst = 0;
                const int rc = sd_decode(w, n, pick, 60, &a, &info);
                CHECK(rc == 0 && a.n == frames && info.channels == ch && info.rate == SD_SR && info.format == 1,
                      "WAV %d-bit %s, %d channels: read (%d, %d frames)", abs(depths[d]), depths[d] < 0 ? "float" : "int", ch, rc, a.n);
                if (rc) continue;
                for (i = 0; i < frames; i++) {
                    double want;
                    if (ch == 1) want = quant(src[i], depths[d]);
                    else if (pick == 0) want = (quant(src[2 * i], depths[d]) + quant(src[2 * i + 1], depths[d])) / 2;
                    else want = quant(src[2 * i + pick - 1], depths[d]);
                    if (fabs(a.x[i] - want) > worst) worst = fabs(a.x[i] - want);
                }
                CHECK(worst < 2e-7, "WAV %d-bit %s, %d channels, %s: the reference's samples (worst off by %g)",
                      abs(depths[d]), depths[d] < 0 ? "float" : "int", ch, pick == 0 ? (ch == 2 ? "mixed" : "mono") : pick == 1 ? "left" : "right", worst);
                sd_audio_free(&a);
            }
            if (d == 0 && ch == 2) save("ref16.wav", w, n);
            if (d == 1 && ch == 2) save("ref24.wav", w, n);
            free(w), free(src);
        }
    OK("ok: WAV 16, 24, 32-bit integer and 32, 64-bit float, mono and stereo: every sample the reference's; stereo mixed (the mean), left and right exact\n");
    NEXT;
    {
        char cmd[1600];
        int bits, n;
        if (system("ffmpeg -version >/dev/null 2>&1")) {
            CHECK(0, "ffmpeg is needed to make the FLAC and MP3 files (apt-get install ffmpeg)");
            return;
        }
        for (bits = 16; bits <= 24; bits += 8) {
            unsigned char *f;
            sd_audio a;
            sd_info info;
            double worst = 0;
            snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -i %s/ref%d.wav -c:a flac %s %s/ref%d.flac", dir, bits,
                     bits == 24 ? "-sample_fmt s32 -bits_per_raw_sample 24" : "", dir, bits);
            CHECK(!system(cmd), "ffmpeg made the %d-bit FLAC", bits);
            snprintf(cmd, sizeof cmd, "ref%d.flac", bits);
            f = load(cmd, &n);
            if (!f) continue;
            CHECK(!sd_decode(f, n, 1, 60, &a, &info) && a.n == frames && info.format == 3, "FLAC %d-bit read", bits);
            for (i = 0; i < a.n && i < frames; i++)
                if (fabs(a.x[i] - quant(st[2 * i], bits)) > worst) worst = fabs(a.x[i] - quant(st[2 * i], bits));
            CHECK(worst < 2e-7, "FLAC %d-bit: the reference's samples (worst off by %g)", bits, worst);
            sd_audio_free(&a), free(f);
        }
        snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -i %s/ref16.wav -c:a libmp3lame -b:a 320k %s/ref.mp3", dir, dir);
        CHECK(!system(cmd), "ffmpeg made the MP3");
        {
            unsigned char *f = load("ref.mp3", &n);
            sd_audio a;
            sd_info info;
            if (f && !sd_decode(f, n, 1, 60, &a, &info)) {
                /* (lossy, and an encoder's delay ahead of it: the best alignment within 3000 samples, then how close) */
                int lag, best = 0;
                double bc = -1, err = 0, sig = 0;
                for (lag = 0; lag < 3000 && lag < a.n; lag++) {
                    double c = 0;
                    for (i = 2000; i < 12000; i++) c += a.x[i + lag] * st[2 * i];
                    if (c > bc) bc = c, best = lag;
                }
                for (i = 2000; i < frames - 3000 && i + best < a.n; i++) {
                    const double e = a.x[i + best] - quant(st[2 * i], 16);
                    err += e * e, sig += st[2 * i] * st[2 * i];
                }
                CHECK(info.format == 2 && info.rate == SD_SR && info.channels == 2, "MP3: its format as made");
                CHECK(10 * log10(sig / err) > 30.0, "MP3: within 30 dB of the reference (%.1f dB, %d samples in)", 10 * log10(sig / err), best);
                sd_audio_free(&a);
            } else
                CHECK(0, "MP3 read");
            free(f);
        }
        {
            static const char junk[] = "This is not a sound file at all, only words, and more of them.....";
            sd_audio a;
            CHECK(sd_decode(junk, 64, 0, 60, &a, 0) == -1 && !a.x, "a file that isn't sound: refused");
        }
    }
    OK("ok: FLAC 16 and 24-bit exact; MP3 within 30 dB of its source (lossy); a file that isn't sound refused\n");
    free(st);
}
static void resampler(void)
{
    static const int rates[4] = {22050, 48000, 88200, 96000};
    static const double pass[] = {50, 200, 1000, 5000, 10000, 15000, 18000, 20000};
    int r, k;
    NEXT;
    for (r = 0; r < 4; r++) {
        const int rate = rates[r], frames = rate;  /* (a second) */
        float *x = (float *)malloc(sizeof(float) * frames), *y;
        const int64_t m = sd_resampled_length(frames, rate);
        double worst = 0;
        y = (float *)malloc(sizeof(float) * (size_t)m);
        CHECK(llabs(m - SD_SR) <= 1, "%d Hz: a second is a second (%lld samples)", rate, (long long)m);
        for (k = 0; k < (int)(sizeof pass / sizeof pass[0]); k++) {
            int i;
            double a;
            if (pass[k] >= rate * 0.45) continue;
            for (i = 0; i < frames; i++) x[i] = (float)(0.5 * sin(2 * PI * pass[k] * i / rate));
            sd_resample(x, frames, rate, y, m);
            a = amp_at(y, 4000, (int)m - 4000, pass[k]);
            if (fabs(db(a / 0.5)) > worst) worst = fabs(db(a / 0.5));
        }
        CHECK(worst < 0.01, "%d Hz to 44.1 kHz: flat to 20 kHz (worst %.4f dB)", rate, worst);
        if (rate > SD_SR) {
            static const double stop[] = {22100, 23000, 26000, 30000, 40000};
            double leak = -400;
            for (k = 0; k < 5; k++) {
                int i;
                if (stop[k] >= rate / 2) continue;
                for (i = 0; i < frames; i++) x[i] = (float)(0.5 * sin(2 * PI * stop[k] * i / rate));
                sd_resample(x, frames, rate, y, m);
                if (db(rms(y, 4000, (int)m - 4000) / (0.5 / sqrt(2))) > leak) leak = db(rms(y, 4000, (int)m - 4000) / (0.5 / sqrt(2)));
            }
            CHECK(leak < -90, "%d Hz to 44.1 kHz: nothing from 22.1 kHz up folds back (worst %.1f dB)", rate, leak);
        }
        free(x), free(y);
    }
    OK("ok: the resampler from 22.05, 48, 88.2 and 96 kHz: 50 Hz to 20 kHz within 0.01 dB; above 22.05 kHz under -90 dB\n");
}
static void onsets(void)
{
    const int n = SD_SR * 6;
    static const int at[6] = {20000, 61000, 90000, 130000, 175000, 240000};
    float *x = (float *)malloc(sizeof(float) * n);
    int32_t got[32];
    int i, k, found, hit = 0;
    uint32_t s = 7;
    NEXT;
    for (i = 0; i < n; i++) {                     /* (a noise floor at -60 dB, clicks: 5 ms bursts at -6 dB) */
        s = s * 1664525u + 1013904223u;
        x[i] = (float)(((s >> 8) / 16777216.0 - 0.5) * 0.002);
    }
    for (k = 0; k < 6; k++)
        for (i = 0; i < 220; i++) {
            s = s * 1664525u + 1013904223u;
            x[at[k] + i] += (float)(((s >> 8) / 16777216.0 - 0.5) * 1.0 * exp(-i / 60.0));
        }
    found = sd_onsets(x, n, got, 32);
    for (k = 0; k < 6; k++)
        for (i = 0; i < found; i++) if (abs(got[i] - at[k]) <= SD_SR / 200) { hit++; break; }
    CHECK(found == 6 && hit == 6, "onset markers: each of the six clicks marked within 5 ms, nothing else (%d marked, %d on a click)", found, hit);
    for (i = 0; i < found && i < 8; i++) if (abs(got[i] - at[i < 6 ? i : 5]) > SD_SR / 200) printf("  (marker %d at %d)\n", i, got[i]);
    OK("ok: onset markers land on generated clicks (within 5 ms), none on the noise between\n");
    free(x);
}

/* ---- pitch and size ---- */
static void shift(void)
{
    int n, i;
    float *x = voice(110.0, 700.0, 2100.0, 2.0, &n), *y = (float *)malloc(sizeof(float) * n * 3);
    sd_shifter *sh;
    double v[2], p0, r0, p1, r1, r2;
    const int a = SD_SR / 2, b = SD_SR * 3 / 2;
    NEXT;
    p0 = pitch_of(x, a, b), r0 = resonance_of(x, a, b, p0, 400, 1200);
    CHECK(fabs(p0 / 110.0 - 1) < 0.005 && fabs(r0 / 700.0 - 1) < 0.08, "the test tone: 110 Hz, its resonance at 700 Hz (%.1f, %.0f)", p0, r0);
    sh = sd_shift_new(x, n);
    CHECK(sh != 0, "the shifter's analysis");
    if (!sh) return;
    printf("  (the envelope's order for a 110 Hz tone: %d)\n", sd_shift_order(sh));
    v[0] = 0, v[1] = 1;                           /* (nothing asked: back as it was, but for rounding) */
    sd_shift(sh, flat, v, y);
    {
        double e = 0;
        for (i = 4096; i < n - 4096; i++) e += (y[i] - x[i]) * (double)(y[i] - x[i]);
        CHECK(db(sqrt(e / (n - 8192))) < -80, "no shift: the same signal (difference %.1f dB)", db(sqrt(e / (n - 8192))));
    }
    v[0] = 700, v[1] = 1;                         /* (a fifth up, size as it is) */
    sd_shift(sh, flat, v, y);
    p1 = pitch_of(y, a, b), r1 = resonance_of(y, a, b, p1, 400, 1200);
    CHECK(fabs(p1 / (110.0 * pow(2, 7 / 12.0)) - 1) < 0.01, "pitch +7 semitones: the pitch up a fifth (%.1f Hz, wanted %.1f)", p1, 110.0 * pow(2, 7 / 12.0));
    CHECK(fabs(r1 / r0 - 1) < 0.10, "pitch +7 semitones: the resonance where it was (%.0f Hz, was %.0f)", r1, r0);
    v[0] = -1200, v[1] = 1;                       /* (an octave down) */
    sd_shift(sh, flat, v, y);
    p1 = pitch_of(y, a, b), r1 = resonance_of(y, a, b, p1, 400, 1200);
    CHECK(fabs(p1 / 55.0 - 1) < 0.01, "pitch -12: an octave down (%.1f Hz)", p1);
    CHECK(fabs(r1 / r0 - 1) < 0.10, "pitch -12: the resonance where it was (%.0f Hz, was %.0f)", r1, r0);
    v[0] = 0, v[1] = 1.5;                         /* (half as big again: the resonances down by 1.5) */
    sd_shift(sh, flat, v, y);
    p1 = pitch_of(y, a, b), r1 = resonance_of(y, a, b, p1, 250, 1200);
    r2 = resonance_of(y, a, b, p1, 1000, 2000);
    CHECK(fabs(p1 / p0 - 1) < 0.01, "size 1.5: the pitch where it was (%.1f Hz)", p1);
    CHECK(fabs(r1 / (r0 / 1.5) - 1) < 0.10, "size 1.5: the resonance down by 1.5 (%.0f Hz, wanted %.0f)", r1, r0 / 1.5);
    CHECK(fabs(r2 / (2100 / 1.5) - 1) < 0.10, "size 1.5: the second resonance too (%.0f Hz, wanted %.0f)", r2, 2100 / 1.5);
    v[0] = 0, v[1] = 0.6;                         /* (smaller: the resonances up) */
    sd_shift(sh, flat, v, y);
    p1 = pitch_of(y, a, b), r1 = resonance_of(y, a, b, p1, 800, 1600);
    CHECK(fabs(p1 / p0 - 1) < 0.01 && fabs(r1 / (r0 / 0.6) - 1) < 0.10, "size 0.6: the pitch kept, the resonance up (%.1f Hz, %.0f Hz wanted %.0f)", p1, r1, r0 / 0.6);
    sd_shift_free(sh);
    {
        double vs[2] = {700, 1};                  /* (varispeed a fifth up: pitch, resonance and length together) */
        const int32_t m = sd_varispeed(x, n, flat, vs, y, n * 3);
        const double k = pow(2, 7 / 12.0);
        const int c = (int)(m / 2), h = SD_SR / 3;
        p1 = pitch_of(y, c - h, c + h), r1 = resonance_of(y, c - h, c + h, p1, 600, 1600);
        CHECK(fabs(p1 / (110 * k) - 1) < 0.01 && fabs(r1 / (r0 * k) - 1) < 0.10 && abs(m - (int)(n / k)) <= 2,
              "varispeed +7: pitch, resonance and length together (%.1f Hz, %.0f Hz, %d samples; wanted %.1f, %.0f, %d)", p1, r1, m, 110 * k, r0 * k, (int)(n / k));
    }
    OK("ok: pitch moves the pitch and leaves the resonances; size moves the resonances by its factor and leaves the pitch; varispeed moves both and the length\n");
    free(x), free(y);
}

/* ---- layers, the call shape, the render ---- */
static sd_audio make(int n, double amp, double hz)
{
    sd_audio a;
    int i;
    uint32_t s = 99;
    a.n = n, a.x = (float *)malloc(sizeof(float) * n);
    for (i = 0; i < n; i++) {
        s = s * 1664525u + 1013904223u;
        a.x[i] = (float)(hz > 0 ? amp * sin(2 * PI * hz * i / SD_SR) : ((s >> 8) / 16777216.0 - 0.5) * 2 * amp);
    }
    return a;
}
static int render1(const sd_design *d, const sd_audio *src, sd_audio *take)
{
    sd_audio out[SD_TAKES];
    int t, rc = sd_render(d, src, out, 0);
    for (t = 1; t < SD_TAKES; t++) sd_audio_free(&out[t]);
    *take = out[0];
    return rc;
}
static void layers(void)
{
    sd_design d;
    sd_audio src[SD_LAYERS] = {{0}}, t;
    int i, bad = 0;
    NEXT;
    src[1] = make(SD_SR * 2, 0.5, 0);
    sd_design_init(&d);
    strcpy(d.name, "Test");
    d.c[SD_C_TAKES] = 1;
    sd_set(&d, 1, SD_L_SOURCE, SD_SRC_LIBRARY);
    sd_set(&d, 1, SD_L_IN, 10000), sd_set(&d, 1, SD_L_OUT, 30000), sd_set(&d, 1, SD_L_OFFSET, 100);
    CHECK(render1(&d, src, &t) == 1 && t.n == 4410 + 20000, "trim and offset: the call as long as the stretch after its offset (%d)", t.n);
    for (i = 0; i < 4410 && i < t.n; i++) if (t.x[i] != 0.0f) bad++;
    for (i = SD_FADE; i < 20000 - SD_FADE && 4410 + i < t.n; i++) if (t.x[4410 + i] != src[1].x[10000 + i]) bad++;
    CHECK(!bad, "trim and offset: silence before 100 ms, then the source from its in point, sample for sample (%d off)", bad);
    sd_audio_free(&t);
    sd_set(&d, 1, SD_L_REVERSE, 1), sd_set(&d, 1, SD_L_OFFSET, 0);
    render1(&d, src, &t);
    for (bad = 0, i = SD_FADE; i < 20000 - SD_FADE && i < t.n; i++) if (t.x[i] != src[1].x[29999 - i]) bad++;
    CHECK(t.n == 20000 && !bad, "reverse: the stretch backwards, sample for sample (%d off)", bad);
    sd_audio_free(&t);
    sd_set(&d, 1, SD_L_REVERSE, 0), sd_set(&d, 1, SD_L_LEVEL, -60);
    render1(&d, src, &t);
    for (bad = 0, i = SD_FADE; i < 20000 - SD_FADE; i++) if (fabs(t.x[i] / (src[1].x[10000 + i] + 1e-12) - pow(10, -0.3)) > 1e-5 && fabs(src[1].x[10000 + i]) > 1e-4) bad++;
    CHECK(!bad, "level -6 dB: every sample at 0.501 of the source (%d off)", bad);
    sd_audio_free(&t), sd_audio_free(&src[1]);
    {                                             /* (the low and high cut: 24 dB an octave, -3 dB at the cutoff) */
        static const double f[3] = {100, 500, 5000};
        double lc[3], hc[3];
        int k;
        for (k = 0; k < 3; k++) {
            sd_audio s = make(SD_SR, 0.25, f[k]);
            sd_butter(s.x, s.n, 500, 1);
            lc[k] = db(amp_at(s.x, 8000, s.n, f[k]) / 0.25);
            sd_audio_free(&s);
            s = make(SD_SR, 0.25, f[k]);
            sd_butter(s.x, s.n, 500, 0);
            hc[k] = db(amp_at(s.x, 8000, s.n, f[k]) / 0.25);
            sd_audio_free(&s);
        }
        CHECK(lc[0] < -54 && fabs(lc[1] + 3.01) < 0.05 && fabs(lc[2]) < 0.01, "low cut at 500 Hz: 100 Hz %.1f dB (a 4th-order slope: -56), 500 Hz %.2f, 5 kHz %.3f", lc[0], lc[1], lc[2]);
        CHECK(hc[2] < -78 && fabs(hc[1] + 3.01) < 0.05 && fabs(hc[0]) < 0.01, "high cut at 500 Hz: 5 kHz %.1f dB (-80), 500 Hz %.2f, 100 Hz %.3f", hc[2], hc[1], hc[0]);
    }
    {                                             /* (the gate: the loud part through, the quiet part shut) */
        sd_audio s = make(SD_SR * 2, 0.5, 300);
        float *o = (float *)malloc(sizeof(float) * s.n);
        for (i = SD_SR; i < s.n; i++) s.x[i] *= 0.003f;   /* (-50 dB under it) */
        memcpy(o, s.x, sizeof(float) * s.n);
        sd_gate(s.x, s.n, -30);
        for (bad = 0, i = SD_SR / 10; i < SD_SR - 100; i++) if (fabs(s.x[i] - o[i]) > 1e-5) bad++;
        CHECK(!bad, "gate at -30 dB: the -6 dB part passes as it was (%d off)", bad);
        CHECK(db(rms(s.x, SD_SR + SD_SR / 2, s.n) / rms(o, SD_SR + SD_SR / 2, s.n)) < -60, "gate: the -56 dB part shut (%.1f dB)", db(rms(s.x, SD_SR + SD_SR / 2, s.n) / rms(o, SD_SR + SD_SR / 2, s.n)));
        free(o), sd_audio_free(&s);
    }
    {                                             /* (the limiter: nothing over its ceiling; under it, untouched) */
        sd_audio s = make(SD_SR, 2.0, 0);
        float top = 0;
        sd_limit(s.x, s.n, -6);
        for (i = 0; i < s.n; i++) if (fabsf(s.x[i]) > top) top = fabsf(s.x[i]);
        CHECK(top <= (float)pow(10, -6 / 20.0) && top > 0.45f, "limiter at -6 dB on a +6 dB signal: its peak %.4f (ceiling %.4f)", top, pow(10, -0.3));
        sd_audio_free(&s);
        s = make(SD_SR, 0.4, 0);
        {
            sd_audio o = make(SD_SR, 0.4, 0);
            sd_limit(s.x, s.n, -6);
            CHECK(!memcmp(s.x, o.x, sizeof(float) * s.n), "limiter: a signal under its ceiling untouched");
            sd_audio_free(&o);
        }
        sd_audio_free(&s);
    }
    OK("ok: trim, reverse and offset exact to the sample; level, low cut, high cut (24 dB an octave), gate and limiter each as said\n");
}
static void shape(void)
{
    sd_curve c;
    sd_design d;
    sd_audio src[SD_LAYERS] = {{0}}, t;
    int i, bad = 0;
    double worst = 0;
    NEXT;
    memset(&c, 0, sizeof c);
    c.n = 3;
    c.p[0].t = 0, c.p[0].v = 0, c.p[0].glide = 0;
    c.p[1].t = 500, c.p[1].v = -200, c.p[1].glide = 1;
    c.p[2].t = 1500, c.p[2].v = 0, c.p[2].glide = 0;
    CHECK(sd_curve_at(&c, SD_CV_LOUD, 499.999) == 0 && sd_curve_at(&c, SD_CV_LOUD, 500) == -200, "a jump: the value held to the next point, then the next at once");
    for (i = 0; i < 44100; i++) {
        const double ms = 500 + i * 1000.0 / 44100, d1 = fabs(sd_curve_at(&c, SD_CV_LOUD, ms + 1000.0 / SD_SR) - sd_curve_at(&c, SD_CV_LOUD, ms));
        if (d1 > worst) worst = d1;
    }
    CHECK(worst <= 200.0 / 44100 * 1.0001 + 1e-9, "a glide: a sample's step no more than the slope's (%.5f)", worst);
    /* (in a render: the loudness jump from 0 to -20 dB at 500 ms, nothing between) */
    src[1] = make(SD_SR, 0.5, 0);
    for (i = 0; i < src[1].n; i++) src[1].x[i] = 0.5f;
    sd_design_init(&d);
    strcpy(d.name, "Shape");
    d.c[SD_C_TAKES] = 1;
    sd_set(&d, 1, SD_L_SOURCE, SD_SRC_LIBRARY);
    c.p[1].glide = 0;
    sd_curve_set(&d, SD_CV_LOUD, 3, c.p);
    render1(&d, src, &t);
    for (i = SD_FADE; i < t.n - SD_FADE; i++) {
        const float want = i < (int)(0.5 * SD_SR) ? 0.5f : i < (int)(1.5 * SD_SR) ? (float)(0.5 * pow(10, -1.0)) : 0.5f;
        if (fabsf(t.x[i] - want) > 1e-5f) bad++;
    }
    CHECK(!bad, "loudness: a jump in a render is a step, no sample between (%d off)", bad);
    sd_audio_free(&t), sd_audio_free(&src[1]);
    OK("ok: the call shape: a jump is a jump (held, then the next at once), a glide moves smoothly\n");
}
static void render(void)
{
    sd_design d;
    sd_audio src[SD_LAYERS] = {{0}}, a[SD_TAKES], b[SD_TAKES];
    int n, t, same = 1, differ = 0, inside = 1, i;
    float *x = voice(100.0, 700.0, 2100.0, 1.5, &n);
    NEXT;
    src[0].x = x, src[0].n = n;
    src[1] = make(n, 0.3, 0);
    sd_design_init(&d);
    strcpy(d.name, "Render");
    sd_set(&d, 0, SD_L_SOURCE, SD_SRC_LIBRARY);
    sd_set(&d, 1, SD_L_SOURCE, SD_SRC_NOISE), sd_set(&d, 1, SD_L_LEVEL, -200);
    d.c[SD_C_TAKES] = 6, d.c[SD_C_VARIATION] = 50;
    sd_render(&d, src, a, 0);
    sd_render(&d, src, b, 0);
    for (t = 0; t < 6; t++) if (a[t].n != b[t].n || memcmp(a[t].x, b[t].x, sizeof(float) * a[t].n)) same = 0;
    CHECK(same, "the same settings: the same takes, sample for sample");
    for (t = 1; t < 6; t++)
        if (a[t].n != a[0].n || memcmp(a[t].x, a[0].x, sizeof(float) * a[0].n)) differ++;
    CHECK(differ == 5, "Variation 50%%: every take differs from the first (%d of 5)", differ);
    {                                             /* (each take's pitch within the Variation's reach: a semitone at
                                                   * 100%, a quarter of one more for a layer of its own) */
        for (t = 0; t < 6; t++) {
            const int c = (int)(0.75 * SD_SR);
            const double p = pitch_of(a[t].x, c - 15000, c + 15000), cents = 1200 * log2(p / 100.0);
            if (fabs(cents) > 0.5 * (100 + 25) + 3) inside = 0;
            printf("  (take %d: %.1f cents)\n", t + 1, cents);
        }
    }
    CHECK(inside, "Variation 50%%: every take's pitch within 62.5 cents of the design");
    for (t = 0; t < 6; t++) sd_audio_free(&a[t]), sd_audio_free(&b[t]);
    d.c[SD_C_VARIATION] = 0;
    sd_render(&d, src, a, 0);
    for (differ = 0, t = 1; t < 6; t++) if (a[t].n != a[0].n || memcmp(a[t].x, a[0].x, sizeof(float) * a[0].n)) differ++;
    CHECK(!differ, "Variation 0: every take the same");
    for (t = 0; t < 6; t++) sd_audio_free(&a[t]);
    strcpy(d.name, "Another name");
    d.c[SD_C_VARIATION] = 50;
    sd_render(&d, src, a, 0);
    {
        sd_audio c[SD_TAKES];
        strcpy(d.name, "Render");
        sd_render(&d, src, c, 0);
        for (same = 1, t = 0; t < 6; t++) if (a[t].n != c[t].n || memcmp(a[t].x, c[t].x, sizeof(float) * a[t].n)) same = 0;
        CHECK(same, "a creature's name is not a setting: renamed, the same takes");
        for (t = 0; t < 6; t++) sd_audio_free(&c[t]);
    }
    for (t = 0; t < 6; t++) sd_audio_free(&a[t]);
    sd_set(&d, 0, SD_L_LEVEL, 240), sd_set(&d, 1, SD_L_LEVEL, 240);   /* (+24 dB: far over) */
    sd_set(&d, 0, SD_L_PITCH, -500), sd_set(&d, 0, SD_L_SIZE, 140);
    {
        int over = 0, nan = 0;
        sd_render(&d, src, a, 0);
        for (t = 0; t < 6; t++)
            for (i = 0; i < a[t].n; i++) {
                if (a[t].x[i] != a[t].x[i] || isinf(a[t].x[i])) nan++;
                if (fabsf(a[t].x[i]) > (float)pow(10, -1 / 20.0)) over++;
            }
        CHECK(!over && !nan, "+24 dB layers: no sample over -1 dBFS, none not a number (%d over, %d bad)", over, nan);
        for (t = 0; t < 6; t++) sd_audio_free(&a[t]);
    }
    {
        sd_job job = {0, 1};                      /* (cancelled before it starts) */
        CHECK(sd_render(&d, src, a, &job) == -3 && !a[0].x, "a cancelled render: nothing left");
    }
    sd_audio_free(&src[1]);
    free(x);
    OK("ok: the render: the same settings the same takes; Variation 50%% gives each take its own pitch within its reach; Variation 0 the same takes; nothing over -1 dBFS\n");
}

/* ---- sources ---- */
static void throat(void)
{
    sd_audio a, b;
    float live1[44100], live2[44100], blk[256];
    int i, ok;
    NEXT;
    ok = !sd_throat(42, 36, 2000, 8000, &a);
    CHECK(ok && a.n > SD_SR, "the throat: Big Rex's call rendered (%d samples)", ok ? a.n : 0);
    if (!ok) return;
    CHECK(!sd_throat(42, 36, 2000, 8000, &b) && a.n == b.n && !memcmp(a.x, b.x, sizeof(float) * a.n), "the throat: the same each time");
    {
        float top = 0;
        for (i = 0; i < a.n; i++) if (fabsf(a.x[i]) > top) top = fabsf(a.x[i]);
        CHECK(top > 0.01f && top < 4.0f, "the throat: audible and bounded (peak %.3f)", top);
    }
    sd_audio_free(&b);
    /* (the scenes' copy untouched: from the same state, its call the same with throat renders between its blocks;
     * each run in a copy of this process, so both start alike) */
    for (ok = 0; ok < 2; ok++) {
        float *live = ok ? live2 : live1;
        int fd[2];
        pid_t pid;
        if (pipe(fd)) break;
        if (!(pid = fork())) {
            close(fd[0]);
            pt_sound(PT_CALLS, 3);
            pt_note_on(PT_CALLS, 40, 100, 30000);
            for (i = 0; i < 44100; i += 256) {
                if (!pt_render(PT_CALLS, blk, 256)) memset(blk, 0, sizeof blk);
                memcpy(live + i, blk, sizeof(float) * (44100 - i < 256 ? 44100 - i : 256));
                if (ok && i % (256 * 40) == 0) {
                    sd_audio c;
                    if (!sd_throat(i / 256 % PT_NCALL, 40, 300, 600, &c)) sd_audio_free(&c);
                }
            }
            if (write(fd[1], live, sizeof live1) != (ssize_t)sizeof live1) _exit(1);
            _exit(0);
        }
        close(fd[1]);
        {
            size_t got = 0;
            ssize_t k;
            while (got < sizeof live1 && (k = read(fd[0], (char *)live + got, sizeof live1 - got)) > 0) got += (size_t)k;
        }
        close(fd[0]);
        waitpid(pid, 0, 0);
    }
    {
        float top = 0;
        for (i = 0; i < 44100; i++) if (fabsf(live1[i]) > top) top = fabsf(live1[i]);
        CHECK(top > 0.01f, "the throat: the scenes' synth's call heard in the check (peak %.3f)", top);
    }
    CHECK(!memcmp(live1, live2, sizeof live1), "the throat: the scenes' synth plays the same while it renders");
    {
        sd_audio z;
        CHECK(sd_throat(PT_NCALL, 36, 1000, 2000, &z) == -1 && sd_throat(0, 36, 1000, 31000, &z) == -1, "the throat: no such creature, or longer than 30 s, refused");
        sd_throat_module("/nonexistent/libthroat.so");
        CHECK(sd_throat(0, 36, 1000, 2000, &z) == -2 && !z.x, "the throat: its module missing, said so");
        sd_throat_module("build/host/libthroat.so");
    }
    sd_audio_free(&a);
    OK("ok: the SAURUS throat: a legacy creature's call, the same every time, the scenes' synth untouched\n");
}
static void noise(void)
{
    sd_audio a[3], b;
    double slope[3];
    int c;
    NEXT;
    for (c = 0; c < 3; c++) {
        double lo = 0, hi = 0;
        int k;
        CHECK(!sd_noise(c, 4000, 5, &a[c]) && a[c].n == 4 * SD_SR, "noise %d: 4 s of it", c);
        CHECK(fabs(db(rms(a[c].x, 0, a[c].n)) + 20) < 0.01, "noise %d: -20 dB RMS (%.2f)", c, db(rms(a[c].x, 0, a[c].n)));
        for (k = 0; k < 40; k++) {                 /* (around 200 Hz and around 3.2 kHz: four octaves apart) */
            lo += pow(amp_at(a[c].x, 0, a[c].n, 180 + k), 2);
            hi += pow(amp_at(a[c].x, 0, a[c].n, 3180 + k * 16), 2);
        }
        slope[c] = (db(sqrt(hi / 40)) - db(sqrt(lo / 40))) / 4.0;
    }
    CHECK(fabs(slope[0]) < 1.5 && fabs(slope[1] + 3) < 1.5 && fabs(slope[2] + 6) < 1.5, "noise: white flat, pink -3 dB an octave, brown -6 (%.1f, %.1f, %.1f)", slope[0], slope[1], slope[2]);
    CHECK(!sd_noise(1, 4000, 5, &b) && !memcmp(b.x, a[1].x, sizeof(float) * b.n), "noise: the same seed the same noise");
    sd_audio_free(&b);
    for (c = 0; c < 3; c++) sd_audio_free(&a[c]);
    OK("ok: noise: white, pink and brown at their slopes, -20 dB RMS, the same seed the same noise\n");
}
static void file(void)
{
    sd_design d, e;
    char text[8192];
    sd_point p[3] = {{0, -300, 1}, {800, 200, 0}, {1200, 0, 1}};
    int n;
    NEXT;
    sd_design_init(&d);
    strcpy(d.name, "Old Rex é");
    d.c[SD_C_TAKES] = 7, d.c[SD_C_VARIATION] = 61;
    strcpy(d.l[0].file, "alligators/689966 bellow.wav");
    strcpy(d.l[0].sum, "0123456789abcdef");
    sd_set(&d, 0, SD_L_SOURCE, SD_SRC_LIBRARY), sd_set(&d, 0, SD_L_PITCH, -1250), sd_set(&d, 0, SD_L_IN, 123456);
    sd_set(&d, 2, SD_L_SOURCE, SD_SRC_THROAT), sd_set(&d, 2, SD_L_THROAT, 17), sd_set(&d, 3, SD_L_LIMIT, -12);
    sd_curve_set(&d, SD_CV_PITCH, 3, p);
    n = sd_write(&d, text, sizeof text);
    CHECK(n > 0 && n < (int)sizeof text && !sd_parse(&e, text, n) && !memcmp(&d, &e, sizeof d), "a .saurus file: written and read back the same");
    CHECK(sd_write(&d, 0, 0) == n, "a .saurus file: its length asked first");
    {
        static const char *bad[] = {"NightClaw SAURUS creature 1\nname ../x\nend\n",
                                    "NightClaw SAURUS creature 1\nname A\nlayer 1\nfile ../../etc/passwd\nend\n",
                                    "NightClaw SAURUS creature 1\nname A\nlayer 5\nend\n",
                                    "NightClaw SAURUS creature 1\nname A\nlayer 1\npitch 9999\nend\n",
                                    "NightClaw SAURUS creature 1\nname A\ncurve pitch\npoint 10 0 glide\npoint 5 0 glide\nend\n",
                                    "NightClaw SAURUS creature 1\nname A\n",
                                    "NightClaw SAURUS creature 2\nname A\nend\n",
                                    "NightClaw SAURUS creature 1\nname CON\nend\n"};
        int i, refused = 0;
        for (i = 0; i < 8; i++) if (sd_parse(&e, bad[i], (int)strlen(bad[i]))) refused++;
        CHECK(refused == 8, "bad .saurus files refused (%d of 8): a path in the name, out of its folder, no such layer, out of range, points out of order, cut short, a later format, a reserved name", refused);
        CHECK(!sd_parse(&e, "NightClaw SAURUS creature 1\r\nname A\r\nfuture 3\r\nend\r\n", 52) && !strcmp(e.name, "A"), "a word a later NightClaw writes: passed over; Windows line ends read");
    }
    OK("ok: the .saurus file round trip; bad files refused\n");
}

int main(int argc, char **argv)
{
    snprintf(dir, sizeof dir, "%s", argc > 1 ? argv[1] : "/tmp/nightclaw-designer-test");
    {
        char cmd[600];
        snprintf(cmd, sizeof cmd, "mkdir -p '%s'", dir);   /* (the scratch folder, made: the files written there) */
        if (system(cmd) || access(dir, W_OK)) {
            fprintf(stderr, "FAIL: the scratch folder %s could not be made\n", dir);
            return 1;
        }
    }
    sd_throat_module(argc > 2 ? argv[2] : "build/host/libthroat.so");
    pt_init();
    importer();
    resampler();
    onsets();
    shift();
    layers();
    shape();
    render();
    throat();
    noise();
    file();
    printf(fails ? "%d FAILED\n" : "PASS: the SAURUS creature designer (offline)\n", fails);
    return fails ? 1 : 0;
}
