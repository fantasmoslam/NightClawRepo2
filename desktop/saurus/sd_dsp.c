/* SPDX-License-Identifier: GPL-3.0-only */
/* The designer's signal work and its file (sd.h): all of it offline, on whole buffers, at 44.1 kHz.
 *
 *   the FFT        radix 2, complex, single precision with double-precision twiddles
 *   the resampler  a Kaiser-windowed sinc (72 zero crossings a side, beta 10.06: about 100 dB down), its cutoff at
 *                  95.35% of the lower rate's Nyquist, so 0-20 kHz passes flat and nothing from 22.05 kHz up folds back
 *   onsets         log-magnitude spectral flux over 10 ms hops, picked against its local median
 *   filters        24 dB an octave Butterworth low and high cut (two biquads, in double); the brightness sweep a
 *                  12 dB an octave state-variable low-pass, its cutoff moved each sample
 *   gate           2 ms look-ahead, 20 ms hold, 1 ms open, 60 ms close
 *   limiter        3 ms look-ahead brick wall: the gain is at or under every sample's need before the sample comes
 *   pitch and size a phase vocoder (2048-point frames, 256-sample hops). Each frame's spectral envelope is its "true
 *                  envelope" (Roebel & Rodet 2005: the cepstrally smoothed log spectrum, raised to the spectrum's
 *                  peaks iteration by iteration), its cepstral order half the sample rate over the layer's pitch. The
 *                  pitch moves by the peaks: each peak and the bins around it move as one to the new frequency, their
 *                  phases carried on from the frame before at the new frequency (Laroche & Dolson 1999). The envelope
 *                  then put back over them, at its own place (pitch alone) or moved by the size (size alone). The
 *                  frame keeps its time, so the stretch keeps its length; pitch and size may change every frame.
 *   varispeed      the stretch read faster or slower through the resampler's kernel (tape): pitch, resonances and
 *                  length move together
 * Nothing here judges how anything sounds. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "sd.h"

#define PI 3.14159265358979323846
#define SD_THROATS 43                             /* (PT_NCALL on the PC; pc_designer.c checks it) */

/* ---- the FFT ---- */
typedef struct { int n; float *tw; int *rev; } fft_t;
static int fft_init(fft_t *f, int n)
{
    int i, b, bits = 0;
    f->n = n;
    while ((1 << bits) < n) bits++;
    f->tw = (float *)malloc(sizeof(float) * (size_t)n);
    f->rev = (int *)malloc(sizeof(int) * (size_t)n);
    if (!f->tw || !f->rev) {
        free(f->tw), free(f->rev);
        f->tw = 0, f->rev = 0;
        return -1;
    }
    for (i = 0; i < n / 2; i++) {
        f->tw[2 * i] = (float)cos(2.0 * PI * i / n);
        f->tw[2 * i + 1] = (float)-sin(2.0 * PI * i / n);
    }
    for (i = 0; i < n; i++) {
        int r = 0;
        for (b = 0; b < bits; b++)
            if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        f->rev[i] = r;
    }
    return 0;
}
static void fft_free(fft_t *f) { free(f->tw), free(f->rev); f->tw = 0, f->rev = 0; }
/* in place on n complex values (re, im interleaved); inverse: unscaled */
static void fft(const fft_t *f, float *z, int inverse)
{
    const int n = f->n;
    int i, len;
    for (i = 0; i < n; i++) {
        const int r = f->rev[i];
        if (r > i) {
            float t = z[2 * i]; z[2 * i] = z[2 * r]; z[2 * r] = t;
            t = z[2 * i + 1]; z[2 * i + 1] = z[2 * r + 1]; z[2 * r + 1] = t;
        }
    }
    for (len = 2; len <= n; len <<= 1) {
        const int half = len >> 1, step = n / len;
        int s, k;
        for (s = 0; s < n; s += len)
            for (k = 0; k < half; k++) {
                const float wr = f->tw[2 * k * step], wi = inverse ? -f->tw[2 * k * step + 1] : f->tw[2 * k * step + 1];
                float *a = z + 2 * (s + k), *b = z + 2 * (s + k + half);
                const float br = b[0] * wr - b[1] * wi, bi = b[0] * wi + b[1] * wr;
                b[0] = a[0] - br, b[1] = a[1] - bi;
                a[0] += br, a[1] += bi;
            }
    }
}

/* ---- the resampler's kernel ---- */
#define RS_ZC 72                                  /* zero crossings each side */
#define RS_PH 256                                 /* table points per zero crossing */
#define RS_CUT 0.9535                             /* the cutoff, of the lower rate's Nyquist: 21.025 kHz at 44.1 kHz */
static float rs_tab[RS_ZC * RS_PH + 2];
static int rs_ready;
static double bessel_i0(double x)
{
    double s = 1.0, t = 1.0;
    int k;
    for (k = 1; k < 60; k++) {
        t *= (x / (2.0 * k)) * (x / (2.0 * k));
        s += t;
        if (t < 1e-17 * s) break;
    }
    return s;
}
static void rs_init(void)
{
    const double beta = 0.1102 * (100.0 - 8.7), i0b = bessel_i0(beta);
    int i;
    if (rs_ready) return;
    for (i = 0; i <= RS_ZC * RS_PH; i++) {
        const double t = (double)i / RS_PH, r = t / RS_ZC;
        const double s = i ? sin(PI * t) / (PI * t) : 1.0;
        rs_tab[i] = (float)(s * bessel_i0(beta * sqrt(1.0 - r * r)) / i0b);
    }
    rs_tab[RS_ZC * RS_PH + 1] = 0.0f;
    rs_ready = 1;
}
static inline double rs_h(double t)                /* the kernel at t zero crossings from its middle */
{
    double a = fabs(t) * RS_PH;
    int i;
    if (a >= RS_ZC * RS_PH) return 0.0;
    i = (int)a;
    a -= i;
    return rs_tab[i] + (rs_tab[i + 1] - rs_tab[i]) * a;
}
/* x read at position p (input samples) through a low-pass at g of its Nyquist (g <= 1) */
static double rs_read(const float *x, int64_t n, double p, double g)
{
    const double half = RS_ZC / g;
    int64_t i = (int64_t)floor(p - half) + 1, e = (int64_t)floor(p + half);
    double s = 0.0;
    if (i < 0) i = 0;
    if (e > n - 1) e = n - 1;
    for (; i <= e; i++)
        s += x[i] * rs_h((p - (double)i) * g);
    return s * g;
}
int64_t sd_resampled_length(int64_t n, int from_rate)
{
    if (from_rate == SD_SR) return n;
    return (int64_t)floor((double)n * SD_SR / from_rate);
}
int sd_resample(const float *x, int64_t n, int from_rate, float *out, int64_t cap)
{
    const int64_t m = sd_resampled_length(n, from_rate);
    const double step = (double)from_rate / SD_SR;
    const double g = RS_CUT * (from_rate < SD_SR ? 1.0 : (double)SD_SR / from_rate);
    int64_t j;
    if (from_rate <= 0 || m > cap) return -1;
    if (from_rate == SD_SR) {
        memcpy(out, x, sizeof(float) * (size_t)n);
        return 0;
    }
    rs_init();
    {
        /* (a rational step, as every usual rate's is (48 kHz: 160/147): each of the L output phases' taps worked out
         * once, then plain sums; the same kernel either way) */
        int a = from_rate, b = SD_SR, t;
        while (b) t = a % b, a = b, b = t;
        {
            const int64_t L = SD_SR / a, M = from_rate / a;
            const int K = (int)ceil(RS_ZC / g) + 1, taps = 2 * K;
            float *c = L <= 1024 ? (float *)malloc(sizeof(float) * (size_t)(L * taps)) : 0;
            if (c) {
                int64_t ph;
                for (ph = 0; ph < L; ph++)
                    for (t = 0; t < taps; t++)
                        c[ph * taps + t] = (float)(g * rs_h(((double)ph / L + K - 1 - t) * g));
                for (j = 0; j < m; j++) {
                    const int64_t pos = j * M, i0 = pos / L, first = i0 - K + 1;
                    const float *cc = c + (pos % L) * taps;
                    double acc = 0.0;
                    if (first >= 0 && first + taps <= n) {
                        const float *xx = x + first;
                        for (t = 0; t < taps; t++) acc += (double)xx[t] * cc[t];
                    } else
                        for (t = 0; t < taps; t++)
                            if (first + t >= 0 && first + t < n) acc += (double)x[first + t] * cc[t];
                    out[j] = (float)acc;
                }
                free(c);
                return 0;
            }
        }
    }
    for (j = 0; j < m; j++)
        out[j] = (float)rs_read(x, n, (double)j * step, g);
    return 0;
}
int sd_to_mono(const float *in, int64_t frames, int channels, int channel, float *out)
{
    int64_t i;
    int c;
    if (channels < 1 || channel < 0 || channel > 2 || (channel && channel > channels)) return -1;
    for (i = 0; i < frames; i++) {
        if (channel) {
            out[i] = in[i * channels + channel - 1];
            continue;
        }
        {
            double s = 0.0;
            for (c = 0; c < channels; c++) s += in[i * channels + c];
            out[i] = (float)(s / channels);
        }
    }
    return 0;
}
int32_t sd_varispeed(const float *x, int32_t n, sd_shape_fn shape, void *ctx, float *out, int32_t cap)
{
    double pos = 0.0;
    int32_t j = 0;
    rs_init();
    while (j < cap && pos < (double)n) {
        double cents = 0.0, size = 1.0, r, g;
        shape(ctx, j, &cents, &size);
        r = pow(2.0, cents / 1200.0);
        g = r > 1.0 ? RS_CUT / r : 1.0;           /* (faster: the kernel's cutoff lowered, nothing folds back) */
        out[j++] = (float)(g >= 1.0 ? rs_read(x, n, pos, 1.0) : rs_read(x, n, pos, g));
        pos += r;
    }
    return j;
}

/* ---- the waveform's outline, onsets, noise ---- */
void sd_peaks(const float *x, int32_t n, int32_t from, int32_t to, int cols, float *mm)
{
    int c;
    if (from < 0) from = 0;
    if (to > n) to = n;
    for (c = 0; c < cols; c++) {
        const int64_t a = from + (int64_t)(to - from) * c / cols, b = from + (int64_t)(to - from) * (c + 1) / cols;
        float lo = 0.0f, hi = 0.0f;
        int64_t i;
        if (to > from) {
            int64_t e = b > a ? b : a + 1;
            if (e > to) e = to;
            lo = hi = a < to ? x[a] : 0.0f;
            for (i = a; i < e; i++) {
                if (x[i] < lo) lo = x[i];
                if (x[i] > hi) hi = x[i];
            }
        }
        mm[2 * c] = lo, mm[2 * c + 1] = hi;
    }
}
static int cmp_float(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}
int sd_onsets(const float *x, int32_t n, int32_t *out, int max)
{
    enum { N = 1024, HOP = 441, W = 50 };         /* (10 ms hops; the median over half a second each side) */
    fft_t f;
    float *z = 0, *last = 0, *sf = 0, win[N], tmp[2 * W + 1];
    int32_t frames, u, found = 0, prev = -1000000;
    float top = 0.0f;
    if (n < N || max <= 0) return 0;
    frames = (n - N) / HOP + 1;
    if (fft_init(&f, N)) return 0;
    z = (float *)malloc(sizeof(float) * 2 * N);
    last = (float *)calloc(N / 2 + 1, sizeof(float));
    sf = (float *)calloc((size_t)frames, sizeof(float));
    if (!z || !last || !sf) goto done;
    for (u = 0; u < N; u++) win[u] = (float)(0.5 - 0.5 * cos(2.0 * PI * u / N));
    for (u = 0; u < frames; u++) {
        int k;
        float s = 0.0f;
        for (k = 0; k < N; k++) z[2 * k] = x[u * HOP + k] * win[k], z[2 * k + 1] = 0.0f;
        fft(&f, z, 0);
        for (k = 0; k <= N / 2; k++) {
            const float m = logf(1.0f + 100.0f * sqrtf(z[2 * k] * z[2 * k] + z[2 * k + 1] * z[2 * k + 1]));
            if (u && m > last[k]) s += m - last[k];
            last[k] = m;
        }
        sf[u] = s;
        if (s > top) top = s;
    }
    for (u = 1; u + 1 < frames && found < max; u++) {
        int a = u - W < 0 ? 0 : u - W, b = u + W >= frames ? frames - 1 : u + W, k, c = 0, i;
        float med, mad = 0.0f;
        if (sf[u] < sf[u - 1] || sf[u] <= sf[u + 1]) continue;     /* (a peak of the flux) */
        for (k = u - 3; k <= u + 3; k++)
            if (k >= 0 && k < frames && sf[k] > sf[u]) break;
        if (k <= u + 3) continue;
        for (k = a; k <= b; k++) tmp[c++] = sf[k];
        qsort(tmp, (size_t)c, sizeof(float), cmp_float);
        med = tmp[c / 2];
        for (k = 0; k < c; k++) mad += fabsf(tmp[k] - med);
        mad /= (float)c;
        if (sf[u] < med + 4.0f * mad || sf[u] < 0.05f * top) continue;
        {
            /* (the frame found: the event's start, the first sample at half the loudest near the window's middle) */
            int32_t lo = u * HOP + N / 2 - 2 * HOP, hi = u * HOP + N / 2 + HOP, at = lo;
            float pk = 0.0f;
            if (lo < 0) lo = 0;
            if (hi > n) hi = n;
            for (i = lo; i < hi; i++) if (fabsf(x[i]) > pk) pk = fabsf(x[i]);
            for (i = lo; i < hi; i++) if (fabsf(x[i]) >= 0.5f * pk) { at = i; break; }
            if (at - prev < SD_SR / 4) continue;  /* (a quarter second apart at least) */
            out[found++] = prev = at;
        }
    }
done:
    free(z), free(last), free(sf);
    fft_free(&f);
    return found;
}
static uint32_t rng_next(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    return *s = x;
}
static double rng_unit(uint32_t *s) { return (rng_next(s) >> 8) * (1.0 / 16777216.0); }   /* [0, 1) */
static double rng_gauss(uint32_t *s)
{
    double a = 0.0;
    int i;
    for (i = 0; i < 12; i++) a += rng_unit(s);
    return a - 6.0;
}
int sd_noise(int color, int ms, uint32_t seed, sd_audio *out)
{
    const int32_t n = (int32_t)((int64_t)ms * SD_SR / 1000);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, br = 0, ss = 0.0;
    uint32_t s = seed * 2654435761u + 1u;
    int32_t i;
    out->x = 0, out->n = 0;
    if (color < 0 || color > 2 || ms <= 0 || n > SD_MAX) return -1;
    if (!(out->x = (float *)malloc(sizeof(float) * (size_t)n))) return -1;
    for (i = 0; i < n; i++) {
        const double w = rng_gauss(&s);
        double y = w;
        if (color == 1) {                         /* (Paul Kellet's pink filter) */
            b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
            b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
            y = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
            b6 = w * 0.115926;
        } else if (color == 2) {                  /* (integrated, leaking below 10 Hz) */
            br = br * 0.99857 + w * 0.05;
            y = br;
        }
        out->x[i] = (float)y;
        ss += y * y;
    }
    out->n = n;
    if (ss > 0.0) {                               /* (each colour at -20 dB RMS) */
        const float g = (float)(0.1 / sqrt(ss / n));
        for (i = 0; i < n; i++) out->x[i] *= g;
    }
    return 0;
}
void sd_audio_free(sd_audio *a) { free(a->x); a->x = 0, a->n = 0; }

/* ---- filters, gate, limiter ---- */
static void biquad(float *x, int32_t n, double b0, double b1, double b2, double a1, double a2)
{
    double z1 = 0.0, z2 = 0.0;
    int32_t i;
    for (i = 0; i < n; i++) {
        const double in = x[i], y = b0 * in + z1;
        z1 = b1 * in - a1 * y + z2;
        z2 = b2 * in - a2 * y;
        x[i] = (float)y;
    }
}
void sd_butter(float *x, int32_t n, float hz, int high)
{
    static const double Q[2] = {0.54119610, 1.30656296};
    const double w = 2.0 * PI * hz / SD_SR, c = cos(w), s = sin(w);
    int q;
    if (hz <= 0.0f || hz >= SD_SR / 2) return;
    for (q = 0; q < 2; q++) {
        const double al = s / (2.0 * Q[q]), a0 = 1.0 + al;
        if (high) biquad(x, n, (1.0 + c) / 2.0 / a0, -(1.0 + c) / a0, (1.0 + c) / 2.0 / a0, -2.0 * c / a0, (1.0 - al) / a0);
        else biquad(x, n, (1.0 - c) / 2.0 / a0, (1.0 - c) / a0, (1.0 - c) / 2.0 / a0, -2.0 * c / a0, (1.0 - al) / a0);
    }
}
void sd_gate(float *x, int32_t n, float threshold_db)
{
    const int32_t look = SD_SR * 2 / 1000, hold = SD_SR * 20 / 1000;
    const float thr = powf(10.0f, threshold_db / 20.0f);
    const double att = 1.0 - exp(-1.0 / (0.001 * SD_SR)), rel = 1.0 - exp(-1.0 / (0.060 * SD_SR));
    double g = 0.0;
    int32_t i, scanned = -1, last = -1000000;     /* (the latest loud sample seen, up to 2 ms ahead) */
    if (threshold_db <= -96.0f) return;
    for (i = 0; i < n; i++) {
        double target;
        while (scanned < i + look && scanned < n - 1)
            if (fabsf(x[++scanned]) >= thr) last = scanned;
        target = last >= i - hold ? 1.0 : 0.0;   /* (open from 2 ms before a loud sample to 20 ms after) */
        g += (target - g) * (target > g ? att : rel);
        x[i] = (float)(x[i] * g);
    }
}
void sd_limit(float *x, int32_t n, float ceiling_db)
{
    const int32_t L = SD_SR * 3 / 1000;           /* (the look-ahead, samples) */
    const float c = powf(10.0f, ceiling_db / 20.0f);
    const double rel = 1.0 - exp(-1.0 / (0.080 * SD_SR));
    float *need = (float *)malloc(sizeof(float) * (size_t)(n + L)), *g = (float *)malloc(sizeof(float) * (size_t)(n + L));
    int32_t i, *dq = (int32_t *)malloc(sizeof(int32_t) * (size_t)(n + L)), head = 0, tail = 0;
    double sum = 0.0, gs = 1.0;
    float *wmin = (float *)malloc(sizeof(float) * (size_t)(n + L));
    if (!need || !wmin || !g || !dq) {           /* (no memory: a plain clamp, never over) */
        for (i = 0; i < n; i++) x[i] = x[i] > c ? c : x[i] < -c ? -c : x[i];
        free(need), free(wmin), free(g), free(dq);
        return;
    }
    for (i = 0; i < n + L; i++) {
        const float a = i < n ? fabsf(x[i]) : 0.0f;
        need[i] = a > c ? c / a : 1.0f;
    }
    sum = (double)(L + 1);                        /* (before the start: L+1 samples needing nothing) */
    for (i = 0; i < n + L; i++) {
        double avg;
        while (tail > head && need[dq[tail - 1]] >= need[i]) tail--;   /* (the least need over the last L+1) */
        dq[tail++] = i;
        if (dq[head] < i - L) head++;
        wmin[i] = need[dq[head]];
        /* (averaged over the last L+1: each value averaged covers sample i-L, so the average is at or under its need) */
        sum += wmin[i] - (i > L ? wmin[i - L - 1] : 1.0);
        avg = sum / (double)(L + 1);
        gs += (1.0 - gs) * rel;                   /* (letting go: 80 ms) */
        if (gs > avg) gs = avg;
        g[i] = (float)gs;
    }
    for (i = 0; i < n; i++) {
        float y = x[i] * g[i + L];
        if (y > c) y = c;                         /* (rounding: never over) */
        if (y < -c) y = -c;
        x[i] = y;
    }
    free(need), free(wmin), free(g), free(dq);
}

/* ---- the pitch and size shift ---- */
#define SH_N 2048
#define SH_H 256
#define SH_B (SH_N / 2 + 1)
#define SH_GAIN_MAX 15.85f                        /* (the envelope's correction at most +24 dB) */
struct sd_shifter {
    const float *x;
    int32_t n;
    int u0, frames, order;                        /* (frame u's middle at (u0 + u) * SH_H) */
    float *cep;                                   /* (each frame's envelope: cepstral coefficients 0..order) */
    fft_t f;
    float win[SH_N];
};
static void frame_spectrum(const sd_shifter *s, int u, float *z)   /* windowed, its middle at time 0 (zero phase) */
{
    const int32_t c = (int32_t)(s->u0 + u) * SH_H;
    int i;
    for (i = 0; i < SH_N; i++) {
        const int32_t t = c - SH_N / 2 + i;
        const int k = (i + SH_N / 2) & (SH_N - 1);
        z[2 * k] = t >= 0 && t < s->n ? s->x[t] * s->win[i] : 0.0f;
        z[2 * k + 1] = 0.0f;
    }
    fft(&s->f, z, 0);
}
/* the layer's pitch, for the envelope's order: the median of its voiced 2048-sample frames (normalised
 * autocorrelation over 44 Hz .. 1 kHz, the shortest lag within 10% of the best, over 0.5); 0: none found */
static double layer_pitch(sd_shifter *s, float *z)
{
    fft_t f2;
    float *pz, wac[SH_N];
    double found[4096];
    int nf = 0, all = 0, i;
    int32_t c;
    if (fft_init(&f2, 2 * SH_N)) return 0.0;
    if (!(pz = (float *)malloc(sizeof(float) * 4 * SH_N))) {
        fft_free(&f2);
        return 0.0;
    }
    for (i = 0; i < 4 * SH_N; i++) pz[i] = 0.0f;
    for (i = 0; i < SH_N; i++) pz[2 * i] = s->win[i];
    fft(&f2, pz, 0);
    for (i = 0; i < 2 * SH_N; i++) pz[2 * i] = pz[2 * i] * pz[2 * i] + pz[2 * i + 1] * pz[2 * i + 1], pz[2 * i + 1] = 0.0f;
    fft(&f2, pz, 1);
    for (i = 0; i < SH_N; i++) wac[i] = pz[2 * i] / (pz[0] > 0 ? pz[0] : 1.0f);
    (void)z;
    for (c = 0; c + SH_N <= s->n && nf < 4096; c += SH_N / 2) {
        double e = 0.0, best = 0.0;
        int t;
        for (i = 0; i < 4 * SH_N; i++) pz[i] = 0.0f;
        for (i = 0; i < SH_N; i++) {
            pz[2 * i] = s->x[c + i] * s->win[i];
            e += pz[2 * i] * pz[2 * i];
        }
        all++;
        if (e < 1e-8) continue;
        fft(&f2, pz, 0);
        for (i = 0; i < 2 * SH_N; i++) pz[2 * i] = pz[2 * i] * pz[2 * i] + pz[2 * i + 1] * pz[2 * i + 1], pz[2 * i + 1] = 0.0f;
        fft(&f2, pz, 1);
        for (t = SD_SR / 1000; t <= SD_SR / 44 && t < SH_N - 1; t++) {
            const double r = pz[2 * t] / (pz[0] * wac[t]);
            if (r > best) best = r;
        }
        if (best < 0.5) continue;
        for (t = SD_SR / 1000; t <= SD_SR / 44 && t < SH_N - 1; t++) {
            const double r = pz[2 * t] / (pz[0] * wac[t]);
            const double rp = pz[2 * (t - 1)] / (pz[0] * wac[t - 1]), rn = pz[2 * (t + 1)] / (pz[0] * wac[t + 1]);
            if (r >= 0.9 * best && r >= rp && r >= rn) {
                const double d = rp - 2 * r + rn, off = d < 0 ? 0.5 * (rp - rn) / d : 0.0;
                found[nf++] = SD_SR / (t + off);
                break;
            }
        }
    }
    free(pz);
    fft_free(&f2);
    if (!all || nf * 100 < all * 15) return 0.0;  /* (voiced in under 15% of its frames: none) */
    {
        int a, b;
        for (a = 1; a < nf; a++)
            for (b = a; b > 0 && found[b - 1] > found[b]; b--) {
                const double t = found[b]; found[b] = found[b - 1]; found[b - 1] = t;
            }
    }
    return found[nf / 2];
}
/* a frame's true envelope: log magnitudes a (SH_B) to cepstral coefficients 0..order (cep) */
static void true_envelope(const fft_t *f, const float *a, int order, float *z, float *cep)
{
    float v[SH_B];
    int it, k;
    for (k = 0; k < SH_B; k++) v[k] = -1e30f;
    for (it = 0; it < 24; it++) {
        float worst = 0.0f;
        for (k = 0; k < SH_B; k++) {
            const float t = a[k] > v[k] ? a[k] : v[k];
            z[2 * k] = t, z[2 * k + 1] = 0.0f;
            if (k && k < SH_B - 1) z[2 * (SH_N - k)] = t, z[2 * (SH_N - k) + 1] = 0.0f;
        }
        fft(f, z, 1);
        for (k = 0; k < SH_N; k++) z[2 * k] /= SH_N, z[2 * k + 1] = 0.0f;
        for (k = order + 1; k < SH_N - order; k++) z[2 * k] = 0.0f;
        for (k = 0; k <= order; k++) cep[k] = z[2 * k];
        fft(f, z, 0);
        for (k = 0; k < SH_B; k++) {
            v[k] = z[2 * k];
            if (a[k] - v[k] > worst) worst = a[k] - v[k];
        }
        if (worst < 0.23f) break;                 /* (within 2 dB of every peak) */
    }
}
static void envelope_of(const sd_shifter *s, const float *cep, float *z, float *e)   /* cepstrum to log envelope */
{
    int k;
    for (k = 0; k < SH_N; k++) z[2 * k] = 0.0f, z[2 * k + 1] = 0.0f;
    z[0] = cep[0];
    for (k = 1; k <= s->order; k++) z[2 * k] = cep[k], z[2 * (SH_N - k)] = cep[k];
    fft(&s->f, z, 0);
    for (k = 0; k < SH_B; k++) e[k] = z[2 * k];
}
sd_shifter *sd_shift_new(const float *x, int32_t n)
{
    sd_shifter *s = (sd_shifter *)calloc(1, sizeof *s);
    float *z = 0, a[SH_B];
    double f0;
    int i, u;
    if (!s) return 0;
    s->x = x, s->n = n;
    for (i = 0; i < SH_N; i++) s->win[i] = (float)(0.5 - 0.5 * cos(2.0 * PI * i / SH_N));
    s->u0 = -(SH_N / 2) / SH_H + 1;
    s->frames = (int)((n + SH_N / 2) / SH_H) - s->u0 + 1;
    if (fft_init(&s->f, SH_N) || !(z = (float *)malloc(sizeof(float) * 2 * SH_N))) goto fail;
    f0 = layer_pitch(s, z);
    s->order = f0 > 0.0 ? (int)floor(0.5 * SD_SR / f0 + 0.5) : 64;
    if (s->order < 24) s->order = 24;
    if (s->order > 200) s->order = 200;
    if (!(s->cep = (float *)calloc((size_t)s->frames * (size_t)(s->order + 1), sizeof(float)))) goto fail;
    /* (the envelope of every other frame, and the last; the ones between: the mean of their neighbours') */
    for (u = 0; u < s->frames; u++) {
        float peak = 0.0f, floor_v;
        if (u & 1 && u != s->frames - 1) continue;
        frame_spectrum(s, u, z);
        for (i = 0; i < SH_B; i++) {
            a[i] = sqrtf(z[2 * i] * z[2 * i] + z[2 * i + 1] * z[2 * i + 1]);
            if (a[i] > peak) peak = a[i];
        }
        floor_v = peak * 1e-5f + 1e-12f;          /* (100 dB under the frame's peak) */
        for (i = 0; i < SH_B; i++) a[i] = logf(a[i] > floor_v ? a[i] : floor_v);
        true_envelope(&s->f, a, s->order, z, s->cep + (size_t)u * (s->order + 1));
    }
    for (u = 1; u < s->frames - 1; u += 2)
        for (i = 0; i <= s->order; i++) {
            float *c = s->cep + (size_t)u * (s->order + 1);
            c[i] = 0.5f * (c[i - (s->order + 1)] + c[i + (s->order + 1)]);
        }
    free(z);
    return s;
fail:
    free(z);
    sd_shift_free(s);
    return 0;
}
void sd_shift_free(sd_shifter *s)
{
    if (!s) return;
    free(s->cep);
    fft_free(&s->f);
    free(s);
}
int sd_shift_order(const sd_shifter *s) { return s->order; }
static double princarg(double p) { return p - 2.0 * PI * floor((p + PI) / (2.0 * PI)); }
static float env_at(const float *e, double k)      /* the log envelope at a fractional bin (the top: held) */
{
    int i;
    if (k <= 0.0) return e[0];
    if (k >= SH_B - 1) return e[SH_B - 1];
    i = (int)k;
    return e[i] + (e[i + 1] - e[i]) * (float)(k - i);
}
int sd_shift(sd_shifter *s, sd_shape_fn shape, void *ctx, float *out)
{
    float *z = (float *)malloc(sizeof(float) * 2 * SH_N), *y = (float *)malloc(sizeof(float) * 2 * SH_N);
    float *acc = (float *)calloc((size_t)s->n + SH_N * 2, sizeof(float));
    float mag[SH_B], ph[SH_B], prev_ph[SH_B], psi_prev[SH_B], psi[SH_B], env[SH_B];
    int peaks[SH_B], u, i, have_prev = 0;
    const int32_t base = SH_N;                    /* (acc's sample 0 is the stretch's -SH_N) */
    if (!z || !y || !acc) {
        free(z), free(y), free(acc);
        return -1;
    }
    for (u = 0; u < s->frames; u++) {
        const int32_t c = (int32_t)(s->u0 + u) * SH_H;
        double cents = 0.0, size = 1.0, p;
        int np = 0, r;
        float top = 0.0f;
        shape(ctx, c < 0 ? 0 : c >= s->n ? s->n - 1 : c, &cents, &size);
        p = pow(2.0, cents / 1200.0);
        frame_spectrum(s, u, z);
        envelope_of(s, s->cep + (size_t)u * (s->order + 1), y, env);
        for (i = 0; i < SH_B; i++) {
            mag[i] = sqrtf(z[2 * i] * z[2 * i] + z[2 * i + 1] * z[2 * i + 1]);
            ph[i] = atan2f(z[2 * i + 1], z[2 * i]);
            if (mag[i] > top) top = mag[i];
        }
        for (i = 0; i < 2 * SH_N; i++) y[i] = 0.0f;
        for (i = 2; i < SH_B - 2; i++)            /* (the peaks: over two bins each side, within 90 dB of the top) */
            if (mag[i] > mag[i - 1] && mag[i] >= mag[i + 1] && mag[i] > mag[i - 2] && mag[i] >= mag[i + 2] && mag[i] > top * 3e-5f)
                peaks[np++] = i;
        if (!np) {                                /* (nothing to move: as it is) */
            for (i = 0; i < SH_B; i++) {
                y[2 * i] = z[2 * i], y[2 * i + 1] = z[2 * i + 1];
                psi[i] = ph[i];
            }
        }
        for (r = 0; r < np; r++) {
            const int m0 = peaks[r];
            int lo = 0, hi = SH_B - 1, k, d;
            double w, wn, psi0, rot;
            if (r) {                              /* (the region: from the least bin between it and the peak before) */
                int best = peaks[r - 1] + 1;
                for (k = peaks[r - 1] + 1; k < m0; k++) if (mag[k] < mag[best]) best = k;
                lo = best + 1;
                if (lo > m0) lo = m0;
            }
            if (r + 1 < np) {
                int best = m0 + 1;
                for (k = m0 + 1; k < peaks[r + 1]; k++) if (mag[k] < mag[best]) best = k;
                hi = best;
            }
            w = 2.0 * PI * m0 / SH_N;             /* (its frequency, radians a sample: the phase's advance) */
            if (have_prev) w += princarg(ph[m0] - prev_ph[m0] - w * SH_H) / SH_H;
            wn = w * p;
            d = (int)floor((wn - w) * SH_N / (2.0 * PI) + 0.5);   /* (its move, whole bins: the rest is in the phase) */
            psi0 = have_prev ? psi_prev[m0] + wn * SH_H : ph[m0];
            rot = princarg(psi0 - ph[m0]);
            {
                const float cr = (float)cos(rot), sr = (float)sin(rot);
                for (k = lo; k <= hi; k++) {
                    const int o = k + d;
                    psi[k] = (float)princarg(ph[k] + rot);
                    if (o < 0 || o > SH_N / 2) continue;
                    {
                        float g = expf(env_at(env, (double)o * size) - env[k]);
                        if (g > SH_GAIN_MAX) g = SH_GAIN_MAX;
                        if (d == 0 && size == 1.0) g = 1.0f;   /* (nothing moved: exactly as it was) */
                        y[2 * o] += g * (z[2 * k] * cr - z[2 * k + 1] * sr);
                        y[2 * o + 1] += g * (z[2 * k] * sr + z[2 * k + 1] * cr);
                    }
                }
            }
        }
        for (i = 0; i < SH_B; i++) prev_ph[i] = ph[i], psi_prev[i] = psi[i];
        have_prev = 1;
        y[1] = 0.0f, y[2 * (SH_N / 2) + 1] = 0.0f;
        for (i = 1; i < SH_N / 2; i++) y[2 * (SH_N - i)] = y[2 * i], y[2 * (SH_N - i) + 1] = -y[2 * i + 1];
        fft(&s->f, y, 1);
        for (i = 0; i < SH_N; i++) {              /* (back from zero phase, windowed again, added in) */
            const int k = (i + SH_N / 2) & (SH_N - 1);
            const int64_t t = (int64_t)c - SH_N / 2 + i + base;
            if (t >= 0 && t < (int64_t)s->n + SH_N * 2) acc[t] += y[2 * k] * s->win[i] * (1.0f / (SH_N * 3.0f));
        }
    }
    for (i = 0; i < s->n; i++) out[i] = acc[i + base];
    free(z), free(y), free(acc);
    return 0;
}

/* ---- the design, and its file ---- */
typedef struct { const char *key; int lo, hi, def; } field_t;
static const field_t LF[SD_L_N] = {
    {"source", 0, SD_NSRC - 1, SD_SRC_NONE}, {"channel", 0, 2, 0}, {"throat", 0, SD_THROATS - 1, 42},
    {"note", 12, 96, 36}, {"hold", 50, 10000, 2500}, {"noise", 0, 2, 1}, {"length", 50, SD_MAX_SECONDS * 1000, 3000},
    {"in", 0, 0x7fffffff, 0}, {"out", 0, 0x7fffffff, 0}, {"reverse", 0, 1, 0}, {"level", -600, 240, 0},
    {"offset", 0, SD_MAX_SECONDS * 1000 - 1000, 0}, {"pitch", -2400, 2400, 0}, {"size", 50, 200, 100},
    {"varispeed", 0, 1, 0}, {"follow", 0, 1, 1}, {"lowcut", 20, 2000, 20}, {"highcut", 200, 20000, 20000},
    {"gate", -96, 0, -96}, {"limit", -40, 0, 0}};
static const field_t CF[SD_C_N] = {{"takes", 1, SD_TAKES, 4}, {"variation", 0, 100, 25}};
static const field_t CV[SD_CURVES] = {{"pitch", -2400, 2400, 0}, {"loudness", -600, 120, 0}, {"size", 50, 200, 100},
                                      {"brightness", 0, 100, 100}};
static const field_t *field(int layer, int f)
{
    if (layer < 0) return f >= 0 && f < SD_C_N ? &CF[f] : 0;
    return layer < SD_LAYERS && f >= 0 && f < SD_L_N ? &LF[f] : 0;
}
int sd_field_min(int layer, int f) { const field_t *q = field(layer, f); return q ? q->lo : 0; }
int sd_field_max(int layer, int f) { const field_t *q = field(layer, f); return q ? q->hi : 0; }
int sd_field_default(int layer, int f) { const field_t *q = field(layer, f); return q ? q->def : 0; }
const char *sd_field_key(int layer, int f) { const field_t *q = field(layer, f); return q ? q->key : ""; }
int sd_curve_min(int c) { return c >= 0 && c < SD_CURVES ? CV[c].lo : 0; }
int sd_curve_max(int c) { return c >= 0 && c < SD_CURVES ? CV[c].hi : 0; }
int sd_curve_neutral(int c) { return c >= 0 && c < SD_CURVES ? CV[c].def : 0; }
const char *sd_curve_key(int c) { return c >= 0 && c < SD_CURVES ? CV[c].key : ""; }
void sd_design_init(sd_design *d)
{
    int l, f;
    memset(d, 0, sizeof *d);
    for (f = 0; f < SD_C_N; f++) d->c[f] = CF[f].def;
    for (l = 0; l < SD_LAYERS; l++)
        for (f = 0; f < SD_L_N; f++) d->l[l].v[f] = LF[f].def;
    d->l[SD_CHARACTER].v[SD_L_FOLLOW] = 1;
}
int sd_set(sd_design *d, int layer, int f, int v)
{
    const field_t *q = field(layer, f);
    if (!q) return 0;
    v = v < q->lo ? q->lo : v > q->hi ? q->hi : v;
    if (layer == SD_CHARACTER && f == SD_L_FOLLOW) v = 1;   /* (its own shape: always) */
    if (layer < 0) d->c[f] = v;
    else d->l[layer].v[f] = v;
    return v;
}
int sd_get(const sd_design *d, int layer, int f)
{
    if (!field(layer, f)) return 0;
    return layer < 0 ? d->c[f] : d->l[layer].v[f];
}
int sd_curve_set(sd_design *d, int c, int n, const sd_point *p)
{
    int i;
    if (c < 0 || c >= SD_CURVES || n < 0 || n > SD_POINTS) return -1;
    for (i = 0; i < n; i++) {
        if (p[i].t < 0 || p[i].t > SD_MAX_SECONDS * 1000 || p[i].v < CV[c].lo || p[i].v > CV[c].hi || p[i].glide > 1) return -1;
        if (i && p[i].t < p[i - 1].t) return -1;
    }
    memset(&d->cv[c], 0, sizeof d->cv[c]);
    d->cv[c].n = n;
    for (i = 0; i < n; i++) d->cv[c].p[i].t = p[i].t, d->cv[c].p[i].v = p[i].v, d->cv[c].p[i].glide = p[i].glide;
    return 0;
}
double sd_curve_at(const sd_curve *cv, int c, double ms)
{
    int i;
    if (!cv->n) return sd_curve_neutral(c);
    if (ms <= cv->p[0].t) return cv->p[0].v;
    for (i = 0; i + 1 < cv->n; i++)
        if (ms < cv->p[i + 1].t) {
            const sd_point *a = &cv->p[i], *b = &cv->p[i + 1];
            if (!a->glide || b->t == a->t) return a->v;   /* (a jump: held, then the next at its time) */
            return a->v + (b->v - a->v) * (ms - a->t) / (double)(b->t - a->t);
        }
    return cv->p[cv->n - 1].v;
}
static int curve_neutral(const sd_curve *cv, int c)
{
    int i;
    for (i = 0; i < cv->n; i++) if (cv->p[i].v != CV[c].def) return 0;
    return 1;
}
static int bad_char(unsigned char ch) { return ch < 32 || ch == 127 || strchr("\\:*?\"<>|", ch) != 0; }
int sd_name_ok(const char *name)
{
    static const char *reserved[] = {"CON", "PRN", "AUX", "NUL", 0};
    size_t n = strlen(name), i;
    char up[8];
    if (n < 1 || n >= SD_NAME || name[0] == ' ' || name[0] == '.' || name[n - 1] == ' ' || name[n - 1] == '.') return 0;
    for (i = 0; i < n; i++) if (bad_char((unsigned char)name[i]) || name[i] == '/') return 0;
    for (i = 0; i < n && i < 7 && name[i] != '.'; i++) up[i] = (char)(name[i] >= 'a' && name[i] <= 'z' ? name[i] - 32 : name[i]);
    up[i] = 0;
    for (i = 0; reserved[i]; i++) if (!strcmp(up, reserved[i])) return 0;
    if ((!strncmp(up, "COM", 3) || !strncmp(up, "LPT", 3)) && up[3] >= '1' && up[3] <= '9' && !up[4]) return 0;
    return 1;
}
static int file_ok(const char *f)                 /* a source file under its folder: subfolders by '/', no '..' */
{
    size_t n = strlen(f), i;
    if (n >= SD_FILE || f[0] == '/') return 0;
    for (i = 0; i < n; i++) {
        if (bad_char((unsigned char)f[i])) return 0;
        if ((i == 0 || f[i - 1] == '/') && f[i] == '.' && (f[i + 1] == '.' || f[i + 1] == '/' || !f[i + 1])) return 0;
    }
    return 1;
}
typedef struct { char *p; int n, cap; } wbuf;
static void put(wbuf *w, const char *s)
{
    while (*s) {
        if (w->p && w->n < w->cap) w->p[w->n] = *s;
        w->n++, s++;
    }
}
static void putf(wbuf *w, const char *key, long v)
{
    char t[96];
    snprintf(t, sizeof t, "%s %ld\n", key, v);
    put(w, t);
}
int sd_write(const sd_design *d, char *out, int cap)
{
    wbuf w = {out, 0, cap};
    int l, f, c, i;
    put(&w, "NightClaw SAURUS creature 1\n");
    put(&w, "name "), put(&w, d->name), put(&w, "\n");
    for (f = 0; f < SD_C_N; f++) putf(&w, CF[f].key, d->c[f]);
    for (l = 0; l < SD_LAYERS; l++) {
        putf(&w, "layer", l + 1);
        if (d->l[l].file[0]) put(&w, "file "), put(&w, d->l[l].file), put(&w, "\n");
        if (d->l[l].sum[0]) put(&w, "sum "), put(&w, d->l[l].sum), put(&w, "\n");
        for (f = 0; f < SD_L_N; f++) putf(&w, LF[f].key, d->l[l].v[f]);
    }
    for (c = 0; c < SD_CURVES; c++) {
        put(&w, "curve "), put(&w, CV[c].key), put(&w, "\n");
        for (i = 0; i < d->cv[c].n; i++) {
            char t[96];
            snprintf(t, sizeof t, "point %ld %ld %s\n", (long)d->cv[c].p[i].t, (long)d->cv[c].p[i].v, d->cv[c].p[i].glide ? "glide" : "jump");
            put(&w, t);
        }
    }
    put(&w, "end\n");
    if (out && w.n < cap) out[w.n] = 0;
    return w.n;
}
static int number(const char *s, long *v)
{
    char *e;
    long x;
    if (!*s) return -1;
    x = strtol(s, &e, 10);
    if (*e) return -1;
    *v = x;
    return 0;
}
int sd_parse(sd_design *d, const char *text, int n)
{
    sd_design t;
    const char *p = text, *e = text + n;
    int layer = -1, curve = -1, line = 0, ended = 0;
    sd_design_init(&t);
    while (p < e && !ended) {
        char buf[600], *key, *val;
        const char *q = p;
        size_t len;
        while (q < e && *q != '\n') q++;
        len = (size_t)(q - p);
        if (len && p[len - 1] == '\r') len--;
        if (len >= sizeof buf) return -1;
        memcpy(buf, p, len);
        buf[len] = 0;
        p = q < e ? q + 1 : q;
        if (memchr(buf, 0, len)) return -1;
        if (line++ == 0) {
            if (strcmp(buf, "NightClaw SAURUS creature 1")) return -1;
            continue;
        }
        if (!buf[0]) continue;
        key = buf;
        val = strchr(buf, ' ');
        if (val) *val++ = 0;
        else val = buf + len;
        if (!strcmp(key, "end")) { ended = 1; continue; }
        if (!strcmp(key, "name")) {
            if (!sd_name_ok(val)) return -1;
            strcpy(t.name, val);
            continue;
        }
        if (!strcmp(key, "layer")) {
            long v;
            if (number(val, &v) || v < 1 || v > SD_LAYERS) return -1;
            layer = (int)v - 1, curve = -1;
            continue;
        }
        if (!strcmp(key, "curve")) {
            int c;
            for (c = 0; c < SD_CURVES && strcmp(val, CV[c].key); c++) {}
            if (c == SD_CURVES) return -1;
            curve = c, layer = -1, t.cv[c].n = 0;
            continue;
        }
        if (!strcmp(key, "point")) {
            long tm, v;
            char *a = val, *b, *g;
            sd_point *pt;
            if (curve < 0 || t.cv[curve].n >= SD_POINTS) return -1;
            if (!(b = strchr(a, ' '))) return -1;
            *b++ = 0;
            if (!(g = strchr(b, ' '))) return -1;
            *g++ = 0;
            if (number(a, &tm) || number(b, &v) || tm < 0 || tm > SD_MAX_SECONDS * 1000 || v < CV[curve].lo || v > CV[curve].hi) return -1;
            if (strcmp(g, "glide") && strcmp(g, "jump")) return -1;
            pt = &t.cv[curve].p[t.cv[curve].n];
            if (t.cv[curve].n && tm < pt[-1].t) return -1;
            pt->t = (int32_t)tm, pt->v = (int32_t)v, pt->glide = (uint8_t)!strcmp(g, "glide");
            t.cv[curve].n++;
            continue;
        }
        if (layer >= 0 && !strcmp(key, "file")) {
            if (!file_ok(val)) return -1;
            strcpy(t.l[layer].file, val);
            continue;
        }
        if (layer >= 0 && !strcmp(key, "sum")) {
            size_t i;
            if (strlen(val) != 16) return -1;
            for (i = 0; i < 16; i++) if (!strchr("0123456789abcdef", val[i])) return -1;
            strcpy(t.l[layer].sum, val);
            continue;
        }
        {
            int f, lim = layer >= 0 ? SD_L_N : SD_C_N;
            long v;
            for (f = 0; f < lim && strcmp(key, layer >= 0 ? LF[f].key : CF[f].key); f++) {}
            if (f == lim) continue;               /* (a word a later NightClaw writes: passed over) */
            if (number(val, &v)) return -1;
            {
                const field_t *q = field(layer, f);
                if (v < q->lo || v > q->hi) return -1;
            }
            if (layer >= 0) t.l[layer].v[f] = (int32_t)v;
            else t.c[f] = (int32_t)v;
        }
    }
    if (!ended || !t.name[0]) return -1;
    t.l[SD_CHARACTER].v[SD_L_FOLLOW] = 1;
    *d = t;
    return 0;
}
uint64_t sd_checksum(const void *p, int n)
{
    const unsigned char *b = (const unsigned char *)p;
    uint64_t h = 14695981039346656037ull;
    while (n-- > 0) h = (h ^ *b++) * 1099511628211ull;
    return h;
}

/* ---- the render ---- */
typedef struct {                                  /* a take's variation, and a layer's place in it */
    const sd_design *d;
    int layer, follow;
    int32_t at;                                   /* (the layer's start in the call, samples) */
    double cents, size, tscale;
} shape_ctx;
static double call_ms(const shape_ctx *c, int32_t i) { return ((double)c->at + i) * 1000.0 / SD_SR / c->tscale; }
static void shape_of(void *vc, int32_t i, double *cents, double *size)
{
    const shape_ctx *c = (const shape_ctx *)vc;
    const double ms = call_ms(c, i);
    *cents = c->cents + (c->follow ? sd_curve_at(&c->d->cv[SD_CV_PITCH], SD_CV_PITCH, ms) : 0.0);
    *size = c->size * (c->follow ? sd_curve_at(&c->d->cv[SD_CV_SIZE], SD_CV_SIZE, ms) / 100.0 : 1.0);
}
typedef struct { double cents, tscale, lcents[SD_LAYERS], loff[SD_LAYERS], ldb[SD_LAYERS]; } variation_t;
static void variation_of(const sd_design *d, uint32_t seed, int take, variation_t *v)
{
    const double f = d->c[SD_C_VARIATION] / 100.0;
    uint32_t s = seed ^ (uint32_t)(take + 1) * 0x9E3779B9u;
    int l;
    memset(v, 0, sizeof *v);
    v->tscale = 1.0;
    if (!take || f <= 0.0) return;                /* (take 1: the design exactly as set) */
    rng_next(&s), rng_next(&s);
    v->cents = f * 100.0 * (2.0 * rng_unit(&s) - 1.0);        /* (at 100%: up to a semitone either way) */
    v->tscale = 1.0 + f * 0.08 * (2.0 * rng_unit(&s) - 1.0);  /* (the call shape's timing: up to 8%) */
    for (l = 0; l < SD_LAYERS; l++) {
        v->lcents[l] = f * 25.0 * (2.0 * rng_unit(&s) - 1.0);
        v->loff[l] = f * 30.0 * (2.0 * rng_unit(&s) - 1.0);  /* (ms) */
        v->ldb[l] = f * 3.0 * (2.0 * rng_unit(&s) - 1.0);    /* (the balance: up to 3 dB) */
    }
}
static int32_t stretch_of(const sd_design *d, int l, const sd_audio *src, int32_t *a)   /* its length; a its start */
{
    int32_t in = d->l[l].v[SD_L_IN], out = d->l[l].v[SD_L_OUT];
    if (d->l[l].v[SD_L_SOURCE] == SD_SRC_NONE || !src->x || src->n <= 0) return 0;
    if (!out || out > src->n) out = src->n;
    if (in >= out) return 0;
    if (out - in > SD_MAX) out = in + SD_MAX;
    *a = in;
    return out - in;
}
static int needs_shift(const sd_design *d, int l, const variation_t *v, int follow)
{
    if (d->l[l].v[SD_L_PITCH] || v->cents != 0.0 || v->lcents[l] != 0.0) return 1;
    if (!d->l[l].v[SD_L_VARISPEED] && d->l[l].v[SD_L_SIZE] != 100) return 1;
    if (follow && !curve_neutral(&d->cv[SD_CV_PITCH], SD_CV_PITCH)) return 1;
    if (follow && !d->l[l].v[SD_L_VARISPEED] && !curve_neutral(&d->cv[SD_CV_SIZE], SD_CV_SIZE)) return 1;
    return 0;
}
static int32_t layer_length(const sd_design *d, int l, int32_t len, const variation_t *v, int32_t at)
{
    shape_ctx c;
    double pos = 0.0;
    int32_t j = 0;
    if (!d->l[l].v[SD_L_VARISPEED] || !needs_shift(d, l, v, d->l[l].v[SD_L_FOLLOW] || l == SD_CHARACTER)) return len;
    c.d = d, c.layer = l, c.follow = d->l[l].v[SD_L_FOLLOW] || l == SD_CHARACTER, c.at = at;
    c.cents = d->l[l].v[SD_L_PITCH] + v->cents + v->lcents[l], c.size = 1.0, c.tscale = v->tscale;
    while (j < SD_MAX && pos < (double)len) {
        double cents, size;
        shape_of(&c, j, &cents, &size);
        pos += pow(2.0, cents / 1200.0);
        j++;
    }
    return j;
}
static int32_t layer_start(const sd_design *d, int l, const variation_t *v)
{
    double ms = d->l[l].v[SD_L_OFFSET] + v->loff[l];
    return (int32_t)floor((ms < 0.0 ? 0.0 : ms) * SD_SR / 1000.0 + 0.5);
}
int32_t sd_call_length(const sd_design *d, const sd_audio src[SD_LAYERS])
{
    variation_t v;
    int32_t end = 0, a;
    int l;
    variation_of(d, 0, 0, &v);
    for (l = 0; l < SD_LAYERS; l++) {
        const int32_t len = stretch_of(d, l, &src[l], &a), at = layer_start(d, l, &v);
        if (len && at + layer_length(d, l, len, &v, at) > end) end = at + layer_length(d, l, len, &v, at);
    }
    return end > SD_MAX ? SD_MAX : end;
}
static void fade_ends(float *x, int32_t n)
{
    int32_t i, f = n / 2 < SD_FADE ? n / 2 : SD_FADE;
    for (i = 0; i < f; i++) {
        const float g = (float)(0.5 - 0.5 * cos(PI * (i + 0.5) / f));
        x[i] *= g, x[n - 1 - i] *= g;
    }
}
static void brightness(float *x, int32_t n, const shape_ctx *c)   /* the sweep: a 12 dB an octave low-pass */
{
    double ic1 = 0.0, ic2 = 0.0;
    int32_t i;
    for (i = 0; i < n; i++) {
        const double b = sd_curve_at(&c->d->cv[SD_CV_BRIGHT], SD_CV_BRIGHT, call_ms(c, i));
        double fc, g, k = 1.41421356, a1, a2, a3, v1, v2, v3;
        if (b >= 100.0) {                         /* (open: as it is, the filter following it) */
            ic1 = 0.0, ic2 = x[i];
            continue;
        }
        fc = 20000.0 * pow(2.0, -(100.0 - b) / 100.0 * 7.0);   /* (0: 156 Hz; each 14 points an octave) */
        g = tan(PI * fc / SD_SR);
        a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        v3 = x[i] - ic2;
        v1 = a1 * ic1 + a2 * v3;
        v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1, ic2 = 2.0 * v2 - ic2;
        x[i] = (float)v2;
    }
}
int sd_render(const sd_design *d, const sd_audio src[SD_LAYERS], sd_audio out[SD_TAKES], sd_job *job)
{
    float *pre[SD_LAYERS] = {0}, *work = 0;
    int32_t plen[SD_LAYERS] = {0};
    sd_shifter *sh[SD_LAYERS] = {0};
    char *text = 0;
    uint32_t seed;
    const int takes = d->c[SD_C_TAKES];
    int l, t, rc = 0, steps, done = 0;
    for (t = 0; t < SD_TAKES; t++) out[t].x = 0, out[t].n = 0;
    if (takes < 1 || takes > SD_TAKES) return -1;
    {                                             /* (the takes' seed: every setting, not the name) */
        sd_design nameless = *d;
        int n;
        nameless.name[0] = 0;
        n = sd_write(&nameless, 0, 0);
        if (!(text = (char *)malloc((size_t)n + 1))) return -2;
        sd_write(&nameless, text, n + 1);
        seed = (uint32_t)sd_checksum(text, n);
        free(text);
    }
    steps = SD_LAYERS + takes * SD_LAYERS;
    if (job) job->progress = 0;
    /* each layer's stretch, the same for every take: trimmed, reversed, faded at its ends, gated */
    for (l = 0; l < SD_LAYERS; l++) {
        int32_t a = 0, i;
        const int32_t len = stretch_of(d, l, &src[l], &a);
        if (len) {
            if (!(pre[l] = (float *)malloc(sizeof(float) * (size_t)len))) { rc = -2; goto done; }
            for (i = 0; i < len; i++) pre[l][i] = src[l].x[d->l[l].v[SD_L_REVERSE] ? a + len - 1 - i : a + i];
            fade_ends(pre[l], len);
            sd_gate(pre[l], len, (float)d->l[l].v[SD_L_GATE]);
            plen[l] = len;
        }
        if (job) {
            job->progress = ++done * 1000 / steps;
            if (job->cancel) { rc = -3; goto done; }
        }
    }
    if (!(work = (float *)malloc(sizeof(float) * (size_t)SD_MAX))) { rc = -2; goto done; }
    for (t = 0; t < takes; t++) {
        variation_t v;
        int32_t end = 0, i;
        float *mix = (float *)calloc((size_t)SD_MAX, sizeof(float));
        if (!mix) { rc = -2; goto done; }
        variation_of(d, seed, t, &v);
        for (l = 0; l < SD_LAYERS; l++) {
            shape_ctx c;
            int32_t len = plen[l];
            double lev;
            if (!len) {
                done++;
                continue;
            }
            c.d = d, c.layer = l, c.follow = d->l[l].v[SD_L_FOLLOW] || l == SD_CHARACTER;
            c.at = layer_start(d, l, &v), c.tscale = v.tscale;
            c.cents = d->l[l].v[SD_L_PITCH] + v.cents + v.lcents[l];
            c.size = d->l[l].v[SD_L_VARISPEED] ? 1.0 : d->l[l].v[SD_L_SIZE] / 100.0;
            if (c.at >= SD_MAX) {
                done++;
                continue;
            }
            if (!needs_shift(d, l, &v, c.follow))
                memcpy(work, pre[l], sizeof(float) * (size_t)len);
            else if (d->l[l].v[SD_L_VARISPEED])
                len = sd_varispeed(pre[l], len, shape_of, &c, work, SD_MAX);
            else {
                if (!sh[l] && !(sh[l] = sd_shift_new(pre[l], len))) { free(mix); rc = -2; goto done; }
                if (sd_shift(sh[l], shape_of, &c, work)) { free(mix); rc = -2; goto done; }
            }
            if (d->l[l].v[SD_L_LOWCUT] > 20) sd_butter(work, len, (float)d->l[l].v[SD_L_LOWCUT], 1);
            if (d->l[l].v[SD_L_HIGHCUT] < 20000) sd_butter(work, len, (float)d->l[l].v[SD_L_HIGHCUT], 0);
            if (c.follow && !curve_neutral(&d->cv[SD_CV_BRIGHT], SD_CV_BRIGHT)) brightness(work, len, &c);
            if (c.follow && !curve_neutral(&d->cv[SD_CV_LOUD], SD_CV_LOUD))
                for (i = 0; i < len; i++)
                    work[i] *= (float)pow(10.0, sd_curve_at(&d->cv[SD_CV_LOUD], SD_CV_LOUD, call_ms(&c, i)) / 200.0);
            lev = pow(10.0, (d->l[l].v[SD_L_LEVEL] / 10.0 + v.ldb[l]) / 20.0);
            if (lev != 1.0) for (i = 0; i < len; i++) work[i] = (float)(work[i] * lev);
            if (d->l[l].v[SD_L_LIMIT] < 0) sd_limit(work, len, (float)d->l[l].v[SD_L_LIMIT]);
            if (c.at + len > SD_MAX) {            /* (past 30 s: cut, faded) */
                len = SD_MAX - c.at;
                for (i = 0; i < SD_FADE && i < len; i++) work[len - 1 - i] *= (float)(0.5 - 0.5 * cos(PI * (i + 0.5) / SD_FADE));
            }
            for (i = 0; i < len; i++) mix[c.at + i] += work[i];
            if (c.at + len > end) end = c.at + len;
            if (job) {
                job->progress = ++done * 1000 / steps;
                if (job->cancel) { free(mix); rc = -3; goto done; }
            }
        }
        if (end <= 0) {                            /* (nothing to play: a take of silence, a tenth of a second) */
            end = SD_SR / 10;
        }
        sd_limit(mix, end, -1.0f);                /* (the whole: under -1 dB of full scale) */
        {
            float *shrunk = (float *)realloc(mix, sizeof(float) * (size_t)end);
            out[t].x = shrunk ? shrunk : mix;
        }
        out[t].n = end;
    }
    rc = takes;
done:
    for (l = 0; l < SD_LAYERS; l++) {
        free(pre[l]);
        sd_shift_free(sh[l]);
    }
    free(work);
    if (rc < 0)
        for (t = 0; t < SD_TAKES; t++) sd_audio_free(&out[t]);
    if (job) job->progress = rc < 0 ? job->progress : 1000;
    return rc;
}
