/* SPDX-License-Identifier: GPL-3.0-only */
/* The designer's importer (sd.h): WAV (16, 24, 32-bit integer, 32 and 64-bit float, and the others dr_wav reads), MP3
 * and FLAC, from the file's bytes, read a piece at a time to one channel (the two mixed, or one of them) and then to
 * 44.1 kHz (sd_resample). The decoders are David Reid's dr_wav, dr_mp3 and dr_flac (public domain or MIT-0), as
 * released (wav 0.14.6, mp3 0.7.4, flac 0.13.4), built here only. */
#include <stdlib.h>
#include <string.h>
#define DR_WAV_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#include "dr_wav.h"
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#include "dr_flac.h"
#include "sd.h"

enum { F_WAV = 1, F_MP3, F_FLAC };
typedef struct { int kind; drwav wav; drmp3 mp3; drflac *flac; } reader;

static int open_reader(reader *r, const void *data, int n)
{
    const unsigned char *b = (const unsigned char *)data;
    memset(r, 0, sizeof *r);
    if (n >= 12 && (!memcmp(b, "RIFF", 4) || !memcmp(b, "RF64", 4) || !memcmp(b, "riff", 4) || !memcmp(b, "FORM", 4))) {
        if (!drwav_init_memory(&r->wav, data, (size_t)n, NULL))
            return -1;
        r->kind = F_WAV;
        return 0;
    }
    if (n >= 4 && !memcmp(b, "fLaC", 4)) {
        if (!(r->flac = drflac_open_memory(data, (size_t)n, NULL)))
            return -1;
        r->kind = F_FLAC;
        return 0;
    }
    if (n >= 3 && !memcmp(b, "ID3", 3)) {          /* (an ID3 tag: FLAC may follow one, as MP3 does) */
        const int skip = 10 + ((b[6] & 127) << 21 | (b[7] & 127) << 14 | (b[8] & 127) << 7 | (b[9] & 127));
        if (n >= skip + 4 && !memcmp(b + skip, "fLaC", 4)) {
            if (!(r->flac = drflac_open_memory(b + skip, (size_t)(n - skip), NULL)))
                return -1;
            r->kind = F_FLAC;
            return 0;
        }
    }
    if (!drmp3_init_memory(&r->mp3, data, (size_t)n, NULL))
        return -1;
    r->kind = F_MP3;
    return 0;
}
static void close_reader(reader *r)
{
    if (r->kind == F_WAV) drwav_uninit(&r->wav);
    else if (r->kind == F_MP3) drmp3_uninit(&r->mp3);
    else if (r->kind == F_FLAC) drflac_close(r->flac);
    r->kind = 0;
}
static int reader_channels(reader *r)
{
    return r->kind == F_WAV ? r->wav.channels : r->kind == F_MP3 ? (int)r->mp3.channels : r->flac->channels;
}
static int reader_rate(reader *r)
{
    return (int)(r->kind == F_WAV ? r->wav.sampleRate : r->kind == F_MP3 ? r->mp3.sampleRate : r->flac->sampleRate);
}
static int64_t reader_frames(reader *r)
{
    return (int64_t)(r->kind == F_WAV ? r->wav.totalPCMFrameCount :
                     r->kind == F_MP3 ? drmp3_get_pcm_frame_count(&r->mp3) : r->flac->totalPCMFrameCount);
}
static int64_t reader_read(reader *r, int64_t frames, float *out)
{
    return (int64_t)(r->kind == F_WAV ? drwav_read_pcm_frames_f32(&r->wav, (drwav_uint64)frames, out) :
                     r->kind == F_MP3 ? drmp3_read_pcm_frames_f32(&r->mp3, (drmp3_uint64)frames, out) :
                     drflac_read_pcm_frames_f32(r->flac, (drflac_uint64)frames, out));
}

int sd_decode(const void *data, int n, int channel, int max_seconds, sd_audio *out, sd_info *info)
{
    reader r;
    int ch, rate, rc = 0;
    int64_t frames, got = 0, len;
    float *mono = 0, *chunk = 0;
    out->x = 0, out->n = 0;
    if (!data || n <= 0 || channel < 0 || channel > 2 || open_reader(&r, data, n))
        return -1;
    ch = reader_channels(&r), rate = reader_rate(&r);
    if (r.kind == F_MP3) {                        /* (counting an MP3's frames reads it through: back to its start) */
        frames = reader_frames(&r);
        if (!drmp3_seek_to_pcm_frame(&r.mp3, 0)) {
            close_reader(&r);
            return -1;
        }
    } else
        frames = reader_frames(&r);
    if (info)
        info->rate = rate, info->channels = ch, info->frames = frames, info->format = r.kind;
    if (ch < 1 || ch > 32 || rate < 4000 || rate > 768000 || frames <= 0) {
        close_reader(&r);
        return -1;
    }
    if (frames > (int64_t)max_seconds * rate + rate) {   /* (a second's grace: a header's rounding) */
        close_reader(&r);
        return -2;
    }
    mono = (float *)malloc((size_t)frames * sizeof(float));
    chunk = (float *)malloc((size_t)4096 * (size_t)ch * sizeof(float));
    if (!mono || !chunk) {
        rc = -1;
        goto done;
    }
    while (got < frames) {
        int64_t want = frames - got < 4096 ? frames - got : 4096, k = reader_read(&r, want, chunk);
        if (k <= 0)
            break;
        sd_to_mono(chunk, k, ch, ch == 1 ? 0 : channel, mono + got);
        got += k;
    }
    if (got <= 0) {
        rc = -1;
        goto done;
    }
    len = sd_resampled_length(got, rate);
    if (rate == SD_SR) {
        out->x = mono, out->n = (int32_t)got;
        mono = 0;
    } else {
        if (!(out->x = (float *)malloc((size_t)len * sizeof(float)))) {
            rc = -1;
            goto done;
        }
        sd_resample(mono, got, rate, out->x, len);
        out->n = (int32_t)len;
    }
done:
    free(mono);
    free(chunk);
    close_reader(&r);
    return rc;
}
