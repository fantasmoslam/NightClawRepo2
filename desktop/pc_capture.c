/* SPDX-License-Identifier: GPL-3.0-only */
/* NightClaw PC: the mic, for the SAURUS designer's takes (5 December 2026). WASAPI capture in shared mode beside the
 * output (pc_audio.c), asked for 44.1 kHz float (Windows converts the device's own format); the two channels it gives
 * mixed to one. Open starts the meter; Record keeps what comes in (from nothing, up to ten minutes) until it is turned
 * off; the app copies the take out and saves it as a WAV in the library's Takes folder. Nothing is played back while
 * recording (no monitoring). */
#define COBJMACROS
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MIC_MAX (44100 * 60 * 10)                 /* (a take: ten minutes at most) */
static HANDLE mic_thread, mic_ready;
static LONG mic_stopping, mic_recording;
static HRESULT mic_result;
static int mic_index = -1;
static CRITICAL_SECTION mic_guard;
static int mic_guard_ready;
static float *mic_buf, mic_peak;
static int mic_len, mic_cap, mic_full;

static void guard(void) { if (!mic_guard_ready) InitializeCriticalSection(&mic_guard), mic_guard_ready = 1; }
static IMMDevice *mic_device(IMMDeviceEnumerator *e, int index)
{
    IMMDevice *d = 0;
    IMMDeviceCollection *c = 0;
    if (index < 0) IMMDeviceEnumerator_GetDefaultAudioEndpoint(e, eCapture, eConsole, &d);
    else if (SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(e, eCapture, DEVICE_STATE_ACTIVE, &c))) {
        IMMDeviceCollection_Item(c, (UINT)index, &d);
        IMMDeviceCollection_Release(c);
    }
    return d;
}
__declspec(dllexport) int pc_mic_devices(void)
{
    IMMDeviceEnumerator *e = 0;
    IMMDeviceCollection *c = 0;
    UINT n = 0;
    HRESULT hr = CoInitializeEx(0, COINIT_MULTITHREADED);
    if (SUCCEEDED(CoCreateInstance(&CLSID_MMDeviceEnumerator, 0, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&e))) {
        if (SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(e, eCapture, DEVICE_STATE_ACTIVE, &c))) {
            IMMDeviceCollection_GetCount(c, &n);
            IMMDeviceCollection_Release(c);
        }
        IMMDeviceEnumerator_Release(e);
    }
    if (SUCCEEDED(hr)) CoUninitialize();
    return (int)n;
}
__declspec(dllexport) void pc_mic_name(int i, wchar_t *out, int cap)
{
    IMMDeviceEnumerator *e = 0;
    IMMDevice *d = 0;
    IPropertyStore *p = 0;
    PROPVARIANT v;
    HRESULT hr = CoInitializeEx(0, COINIT_MULTITHREADED);
    if (cap < 1) return;
    out[0] = 0;
    memset(&v, 0, sizeof v);
    if (SUCCEEDED(CoCreateInstance(&CLSID_MMDeviceEnumerator, 0, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&e))) {
        d = mic_device(e, i);
        if (d && SUCCEEDED(IMMDevice_OpenPropertyStore(d, STGM_READ, &p))) {
            if (SUCCEEDED(IPropertyStore_GetValue(p, &PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR) {
                wcsncpy(out, v.pwszVal, (size_t)cap - 1);
                out[cap - 1] = 0;
            }
            PropVariantClear(&v);
            IPropertyStore_Release(p);
        }
        if (d) IMMDevice_Release(d);
        IMMDeviceEnumerator_Release(e);
    }
    if (SUCCEEDED(hr)) CoUninitialize();
}
static void mic_take(const float *x, UINT32 frames, int silent)   /* (two channels in: mixed, metered, kept if recording) */
{
    UINT32 i;
    float pk = 0.0f;
    EnterCriticalSection(&mic_guard);
    for (i = 0; i < frames; i++) {
        const float v = silent ? 0.0f : 0.5f * (x[2 * i] + x[2 * i + 1]);
        if (fabsf(v) > pk) pk = fabsf(v);
        if (mic_recording) {
            if (mic_len >= MIC_MAX) {
                mic_full = 1;
                continue;
            }
            if (mic_len >= mic_cap) {
                const int cap = mic_cap ? (mic_cap * 2 < MIC_MAX ? mic_cap * 2 : MIC_MAX) : 44100 * 10;
                float *b = (float *)realloc(mic_buf, sizeof(float) * (size_t)cap);
                if (!b) {
                    mic_full = 1;
                    continue;
                }
                mic_buf = b, mic_cap = cap;
            }
            mic_buf[mic_len++] = v;
        }
    }
    mic_peak = pk > mic_peak * 0.9f ? pk : mic_peak * 0.9f;   /* (the meter: up at once, down a little each packet) */
    LeaveCriticalSection(&mic_guard);
}
static DWORD WINAPI capture_thread(void *unused)
{
    IMMDeviceEnumerator *e = 0;
    IMMDevice *d = 0;
    IAudioClient *a = 0;
    IAudioCaptureClient *c = 0;
    WAVEFORMATEX format = {WAVE_FORMAT_IEEE_FLOAT, 2, 44100, 44100 * 8, 8, 32, 0};
    HRESULT hr;
    (void)unused;
    CoInitializeEx(0, COINIT_MULTITHREADED);
    hr = CoCreateInstance(&CLSID_MMDeviceEnumerator, 0, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&e);
    if (FAILED(hr)) goto done;
    d = mic_device(e, mic_index);
    if (!d) { hr = E_FAIL; goto done; }
    hr = IMMDevice_Activate(d, &IID_IAudioClient, CLSCTX_ALL, 0, (void **)&a);
    if (FAILED(hr)) goto done;
    hr = IAudioClient_Initialize(a, AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 2000000, 0, &format, 0);
    if (FAILED(hr)) goto done;
    hr = IAudioClient_GetService(a, &IID_IAudioCaptureClient, (void **)&c);
    if (FAILED(hr)) goto done;
    hr = IAudioClient_Start(a);
    if (FAILED(hr)) goto done;
    mic_result = S_OK;
    SetEvent(mic_ready);
    while (!InterlockedCompareExchange(&mic_stopping, 0, 0)) {
        UINT32 packet = 0;
        hr = IAudioCaptureClient_GetNextPacketSize(c, &packet);
        if (FAILED(hr)) break;
        while (packet) {
            BYTE *data;
            UINT32 frames;
            DWORD flags;
            hr = IAudioCaptureClient_GetBuffer(c, &data, &frames, &flags, 0, 0);
            if (FAILED(hr)) break;
            mic_take((const float *)data, frames, (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0);
            IAudioCaptureClient_ReleaseBuffer(c, frames);
            hr = IAudioCaptureClient_GetNextPacketSize(c, &packet);
            if (FAILED(hr)) break;
        }
        if (FAILED(hr)) break;
        Sleep(5);
    }
    IAudioClient_Stop(a);
done:
    mic_result = hr;
    SetEvent(mic_ready);
    if (c) IAudioCaptureClient_Release(c);
    if (a) IAudioClient_Release(a);
    if (d) IMMDevice_Release(d);
    if (e) IMMDeviceEnumerator_Release(e);
    CoUninitialize();
    return 0;
}
__declspec(dllexport) int pc_mic_close(void)
{
    guard();
    InterlockedExchange(&mic_recording, 0);
    if (mic_thread) {
        InterlockedExchange(&mic_stopping, 1);
        if (WaitForSingleObject(mic_thread, 5000) != WAIT_OBJECT_0) return -1;
        CloseHandle(mic_thread);
        mic_thread = 0;
    }
    if (mic_ready) CloseHandle(mic_ready), mic_ready = 0;
    mic_peak = 0.0f;
    return 0;
}
/* the meter on (index: the device in pc_mic_name's list, -1 Windows' default); 0 open, else why not (an HRESULT) */
__declspec(dllexport) int pc_mic_open(int index)
{
    guard();
    if (pc_mic_close()) return -1;
    mic_index = index;
    InterlockedExchange(&mic_stopping, 0);
    mic_result = E_PENDING;
    if (!(mic_ready = CreateEventW(0, TRUE, FALSE, 0))) return -1;
    if (!(mic_thread = CreateThread(0, 0, capture_thread, 0, 0, 0))) {
        CloseHandle(mic_ready), mic_ready = 0;
        return -1;
    }
    if (WaitForSingleObject(mic_ready, 5000) != WAIT_OBJECT_0) return -1;
    if (FAILED(mic_result)) {
        int r = (int)mic_result;
        pc_mic_close();
        return r ? r : -1;
    }
    return 0;
}
__declspec(dllexport) void pc_mic_record(int on)  /* (on: a new take, from nothing) */
{
    guard();
    EnterCriticalSection(&mic_guard);
    if (on) mic_len = 0, mic_full = 0;
    InterlockedExchange(&mic_recording, on ? 1 : 0);
    LeaveCriticalSection(&mic_guard);
}
__declspec(dllexport) int pc_mic_open_now(void) { return mic_thread != 0; }
__declspec(dllexport) float pc_mic_level(void) { return mic_peak; }
__declspec(dllexport) int pc_mic_length(void) { return mic_len; }
__declspec(dllexport) int pc_mic_full(void) { return mic_full; }
__declspec(dllexport) int pc_mic_error(void) { return (int)mic_result; }
__declspec(dllexport) int pc_mic_copy(float *out, int from, int n)
{
    guard();
    EnterCriticalSection(&mic_guard);
    if (from < 0 || from > mic_len) n = 0;
    else if (n > mic_len - from) n = mic_len - from;
    if (n > 0) memcpy(out, mic_buf + from, sizeof(float) * (size_t)n);
    LeaveCriticalSection(&mic_guard);
    return n > 0 ? n : 0;
}
