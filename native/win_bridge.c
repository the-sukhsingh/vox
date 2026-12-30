#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define COBJMACROS
#include <windows.h>
#include <mmsystem.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <winhttp.h>

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tinyasr/include/tinyasr.h"
#include "tinyasr/include/tinylid.h"
#include "win_bridge.h"

/* ---------------- UTF-8 / UTF-16 helpers ---------------- */

static int utf8_to_wide(const char *utf8, wchar_t *out, int cap) {
    if (!utf8 || !out || cap <= 0) return 0;
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out, cap);
    if (n <= 0) out[0] = L'\0';
    return n;
}

static int wide_to_utf8(const wchar_t *wide, char *out, int cap) {
    if (!wide || !out || cap <= 0) return 0;
    int n = WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, cap, NULL, NULL);
    if (n <= 0) {
        out[0] = '\0';
        return 0;
    }
    return n - 1; /* byte len excluding NUL */
}

static int copy_str(const char *src, char *dst, size_t cap) {
    if (!dst || cap == 0) return 0;
    if (!src) {
        dst[0] = '\0';
        return 0;
    }
    size_t len = strlen(src);
    if (len >= cap) len = cap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
    return (int)len;
}

/* ---------------- TinyASR & TinyLID wrappers ---------------- */

uint32_t wt_tinyasr_version(void) {
    return tinyasr_version();
}

uint64_t wt_engine_load(const char *asr_path, const char *vad_path, const char *para_path,
                        uint32_t threads, char *err_buf, size_t err_cap) {
    if (err_buf && err_cap > 0) err_buf[0] = '\0';
    tinyasr_models *m = tinyasr_load_file(asr_path, vad_path, err_buf, err_cap);
    if (!m) return 0;
    if (threads > 1) {
        tinyasr_set_threads(m, threads);
    }
    if (para_path && para_path[0] != '\0') {
        char p_err[256] = {0};
        tinyasr_set_para_file(m, para_path, p_err, sizeof(p_err));
    }
    return (uint64_t)(uintptr_t)m;
}

void wt_engine_free(uint64_t engine) {
    if (engine) tinyasr_free((tinyasr_models *)(uintptr_t)engine);
}

uint32_t wt_engine_lang_count(uint64_t engine) {
    if (!engine) return 0;
    return tinyasr_lang_count((const tinyasr_models *)(uintptr_t)engine);
}

int32_t wt_engine_lang(uint64_t engine, uint32_t idx, char *out_buf, size_t out_cap) {
    if (!engine) return 0;
    const char *s = tinyasr_lang((const tinyasr_models *)(uintptr_t)engine, idx);
    return copy_str(s, out_buf, out_cap);
}

uint64_t wt_lid_load(const char *lid_path, const char *vad_path, uint32_t threads) {
    if (!lid_path || !lid_path[0]) return 0;
    FILE *f = fopen(lid_path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(f);
        return 0;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        fclose(f);
        return 0;
    }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    TinylidModel *lid = tinylid_load(buf, rd);
    free(buf);
    if (!lid) return 0;
    if (threads > 1) tinylid_set_threads(lid, threads);

    if (vad_path && vad_path[0]) {
        FILE *vf = fopen(vad_path, "rb");
        if (vf) {
            fseek(vf, 0, SEEK_END);
            long vsz = ftell(vf);
            fseek(vf, 0, SEEK_SET);
            if (vsz > 0) {
                uint8_t *vbuf = (uint8_t *)malloc((size_t)vsz);
                if (vbuf) {
                    size_t vrd = fread(vbuf, 1, (size_t)vsz, vf);
                    tinylid_set_vad(lid, vbuf, vrd);
                    free(vbuf);
                }
            }
            fclose(vf);
        }
    }
    return (uint64_t)(uintptr_t)lid;
}

void wt_lid_free(uint64_t lid) {
    if (lid) tinylid_free((TinylidModel *)(uintptr_t)lid);
}

int32_t wt_lid_detect(uint64_t lid, const float *pcm, size_t n, const char *candidates,
                      char *lang_out, size_t lang_cap, float *p_out) {
    if (!lid || !pcm || n == 0 || !lang_out || lang_cap == 0) return -1;
    return tinylid_detect((const TinylidModel *)(uintptr_t)lid, pcm, n, candidates, lang_out, lang_cap, p_out);
}

uint64_t wt_session_start(uint64_t engine, const char *lang, uint32_t beam, int32_t low_cpu,
                          const char *hotwords, char *err_buf, size_t err_cap) {
    if (!engine) return 0;
    tinyasr_session *s = tinyasr_session_new((const tinyasr_models *)(uintptr_t)engine, lang, NULL,
                                             beam, low_cpu, err_buf, err_cap);
    if (!s) return 0;
    if (hotwords && hotwords[0] != '\0') {
        tinyasr_session_set_context(s, hotwords, NULL, NULL, 0.0f);
    }
    return (uint64_t)(uintptr_t)s;
}

int32_t wt_session_push(uint64_t sess, const float *pcm, size_t n, char *out_json, size_t out_cap) {
    if (!sess || !pcm || n == 0) return 0;
    const char *json = tinyasr_session_push((tinyasr_session *)(uintptr_t)sess, pcm, n);
    return copy_str(json, out_json, out_cap);
}

int32_t wt_session_finish(uint64_t sess, char *out_json, size_t out_cap) {
    if (!sess) return 0;
    const char *json = tinyasr_session_finish((tinyasr_session *)(uintptr_t)sess);
    return copy_str(json, out_json, out_cap);
}

void wt_session_free(uint64_t sess) {
    if (sess) tinyasr_session_free((tinyasr_session *)(uintptr_t)sess);
}

int32_t wt_transcribe_file_pcm(uint64_t engine, const char *lang, uint32_t beam,
                               const char *hotwords, const float *pcm, size_t n,
                               char *out_json, size_t out_cap, char *err_buf, size_t err_cap) {
    if (!engine || !pcm || n == 0 || !out_json || out_cap < 4) return -1;
    tinyasr_file *f = tinyasr_file_new((const tinyasr_models *)(uintptr_t)engine, lang, beam, err_buf, err_cap);
    if (!f) return -1;
    if (hotwords && hotwords[0] != '\0') {
        tinyasr_file_set_context(f, hotwords, NULL, NULL, 0.0f);
    }

    size_t offset = 0;
    const size_t chunk = 16000;
    while (offset < n) {
        size_t take = (n - offset > chunk) ? chunk : (n - offset);
        tinyasr_file_push(f, pcm + offset, take);
        offset += take;
    }
    tinyasr_file_finish(f);

    /* Accumulate piece JSON arrays into a single JSON array of pieces: [piece1, piece2, ...] */
    size_t pos = 0;
    out_json[pos++] = '[';
    int first = 1;
    for (;;) {
        const char *piece = tinyasr_file_next(f);
        if (!piece) break;
        size_t plen = strlen(piece);
        if (pos + plen + 4 >= out_cap) break;
        if (!first) out_json[pos++] = ',';
        first = 0;
        memcpy(out_json + pos, piece, plen);
        pos += plen;
    }
    out_json[pos++] = ']';
    out_json[pos] = '\0';
    tinyasr_file_free(f);
    return (int32_t)pos;
}

/* ---------------- Windows Audio Capture & Playback ---------------- */

#define MIC_RING_CAP (16000 * 10)
#define MIC_NUM_BUFS 6
#define MIC_FRAME_SAMPLES 640 /* 40ms @ 16kHz */

static CRITICAL_SECTION g_mic_cs;
static int g_mic_cs_init = 0;
static HWAVEIN g_wave_in = NULL;
static WAVEHDR g_wave_hdrs[MIC_NUM_BUFS];
static int16_t g_wave_bufs[MIC_NUM_BUFS][MIC_FRAME_SAMPLES * 2];
static float g_mic_ring[MIC_RING_CAP];
static size_t g_ring_r = 0;
static size_t g_ring_w = 0;
static size_t g_ring_count = 0;
static int g_mic_capturing = 0;
static int g_mic_channels = 1;
static int g_mic_channel_mode = -1;
static float g_mic_peak = 0.0f;
static float g_latest_bars[16] = {0};

static void ensure_mic_cs(void) {
    if (!g_mic_cs_init) {
        InitializeCriticalSection(&g_mic_cs);
        g_mic_cs_init = 1;
    }
}

static void CALLBACK wave_in_proc(HWAVEIN hwi, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR p2) {
    (void)inst; (void)p2;
    if (msg != WIM_DATA) return;
    WAVEHDR *hdr = (WAVEHDR *)p1;
    if (!hdr || hdr->dwBytesRecorded == 0) return;

    ensure_mic_cs();
    EnterCriticalSection(&g_mic_cs);
    if (g_mic_capturing) {
        const int16_t *samples = (const int16_t *)hdr->lpData;
        size_t total_i16 = hdr->dwBytesRecorded / sizeof(int16_t);
        size_t ch = (size_t)(g_mic_channels > 0 ? g_mic_channels : 1);
        size_t frames = total_i16 / ch;

        float bin_energy[16] = {0};
        for (size_t i = 0; i < frames; i++) {
            float v = 0.0f;
            if (ch == 1) {
                v = (float)samples[i] / 32768.0f;
            } else if (g_mic_channel_mode >= 0 && (size_t)g_mic_channel_mode < ch) {
                v = (float)samples[i * ch + (size_t)g_mic_channel_mode] / 32768.0f;
            } else {
                float sum = 0.0f;
                for (size_t c = 0; c < ch; c++) sum += (float)samples[i * ch + c] / 32768.0f;
                v = sum / (float)ch;
            }
            float av = fabsf(v);
            if (av > g_mic_peak) g_mic_peak = av;

            if (g_ring_count < MIC_RING_CAP) {
                g_mic_ring[g_ring_w] = v;
                g_ring_w = (g_ring_w + 1) % MIC_RING_CAP;
                g_ring_count++;
            }
            size_t b = (i * 16) / (frames > 0 ? frames : 1);
            if (b > 15) b = 15;
            if (av > bin_energy[b]) bin_energy[b] = av;
        }
        for (int b = 0; b < 16; b++) {
            float scaled = sqrtf(bin_energy[b]) * 1.9f;
            if (scaled > 1.0f) scaled = 1.0f;
            if (scaled < 0.06f) scaled = 0.06f;
            g_latest_bars[b] = g_latest_bars[b] * 0.45f + scaled * 0.55f;
        }
    }
    LeaveCriticalSection(&g_mic_cs);

    if (g_wave_in && (hdr->dwFlags & WHDR_PREPARED)) {
        waveInAddBuffer(hwi, hdr, sizeof(WAVEHDR));
    }
}

int32_t wt_audio_input_count(void) {
    return (int32_t)waveInGetNumDevs();
}

int32_t wt_audio_input_name(int32_t idx, char *out_buf, size_t out_cap) {
    WAVEINCAPSW caps;
    if (waveInGetDevCapsW((UINT_PTR)idx, &caps, sizeof(caps)) != MMSYSERR_NOERROR) return 0;
    return wide_to_utf8(caps.szPname, out_buf, (int)out_cap);
}

int32_t wt_audio_output_count(void) {
    return (int32_t)waveOutGetNumDevs();
}

int32_t wt_audio_output_name(int32_t idx, char *out_buf, size_t out_cap) {
    WAVEOUTCAPSW caps;
    if (waveOutGetDevCapsW((UINT_PTR)idx, &caps, sizeof(caps)) != MMSYSERR_NOERROR) return 0;
    return wide_to_utf8(caps.szPname, out_buf, (int)out_cap);
}

int32_t wt_mic_start(int32_t device_index, int32_t channel_mode, int32_t always_on) {
    (void)always_on;
    ensure_mic_cs();
    EnterCriticalSection(&g_mic_cs);
    g_ring_r = 0;
    g_ring_w = 0;
    g_ring_count = 0;
    g_mic_peak = 0.0f;
    g_mic_channel_mode = channel_mode;
    memset(g_latest_bars, 0, sizeof(g_latest_bars));
    g_mic_capturing = 1;
    LeaveCriticalSection(&g_mic_cs);

    if (g_wave_in) return 0;

    UINT dev_id = (device_index < 0) ? WAVE_MAPPER : (UINT)device_index;
    int channels = (channel_mode >= 0) ? 2 : 1;
    g_mic_channels = channels;

    WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = (WORD)channels;
    wfx.nSamplesPerSec = 16000;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (WORD)(channels * 2);
    wfx.nAvgBytesPerSec = 16000 * wfx.nBlockAlign;

    MMRESULT res = waveInOpen(&g_wave_in, dev_id, &wfx, (DWORD_PTR)wave_in_proc, 0, CALLBACK_FUNCTION);
    if (res != MMSYSERR_NOERROR && channels > 1) {
        g_mic_channels = 1;
        wfx.nChannels = 1;
        wfx.nBlockAlign = 2;
        wfx.nAvgBytesPerSec = 32000;
        res = waveInOpen(&g_wave_in, dev_id, &wfx, (DWORD_PTR)wave_in_proc, 0, CALLBACK_FUNCTION);
    }
    if (res != MMSYSERR_NOERROR) {
        g_wave_in = NULL;
        g_mic_capturing = 0;
        return -1;
    }

    DWORD buf_bytes = (DWORD)(MIC_FRAME_SAMPLES * g_mic_channels * sizeof(int16_t));
    for (int i = 0; i < MIC_NUM_BUFS; i++) {
        memset(&g_wave_hdrs[i], 0, sizeof(WAVEHDR));
        g_wave_hdrs[i].lpData = (LPSTR)g_wave_bufs[i];
        g_wave_hdrs[i].dwBufferLength = buf_bytes;
        waveInPrepareHeader(g_wave_in, &g_wave_hdrs[i], sizeof(WAVEHDR));
        waveInAddBuffer(g_wave_in, &g_wave_hdrs[i], sizeof(WAVEHDR));
    }
    waveInStart(g_wave_in);
    return 0;
}

int32_t wt_mic_poll(float *out_pcm, size_t pcm_cap, float *out_bars16, size_t bars_cap) {
    ensure_mic_cs();
    EnterCriticalSection(&g_mic_cs);
    size_t n = (g_ring_count < pcm_cap) ? g_ring_count : pcm_cap;
    for (size_t i = 0; i < n; i++) {
        out_pcm[i] = g_mic_ring[g_ring_r];
        g_ring_r = (g_ring_r + 1) % MIC_RING_CAP;
    }
    g_ring_count -= n;
    if (out_bars16 && bars_cap > 0) {
        size_t copy_n = (bars_cap < 16) ? bars_cap : 16;
        memcpy(out_bars16, g_latest_bars, sizeof(float) * copy_n);
    }
    LeaveCriticalSection(&g_mic_cs);
    return (int32_t)n;
}

float wt_mic_stop(int32_t keep_open) {
    ensure_mic_cs();
    EnterCriticalSection(&g_mic_cs);
    g_mic_capturing = 0;
    float peak = g_mic_peak;
    LeaveCriticalSection(&g_mic_cs);
    if (!keep_open) wt_mic_close();
    return peak;
}

void wt_mic_close(void) {
    if (!g_wave_in) return;
    HWAVEIN h = g_wave_in;
    g_wave_in = NULL;
    waveInStop(h);
    waveInReset(h);
    for (int i = 0; i < MIC_NUM_BUFS; i++) {
        if (g_wave_hdrs[i].dwFlags & WHDR_PREPARED) {
            waveInUnprepareHeader(h, &g_wave_hdrs[i], sizeof(WAVEHDR));
        }
    }
    waveInClose(h);
}

int32_t wt_play_wav(const char *path, float volume) {
    (void)volume;
    if (!path || !path[0]) return -1;
    wchar_t wpath[MAX_PATH];
    utf8_to_wide(path, wpath, MAX_PATH);
    return PlaySoundW(wpath, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT) ? 0 : -1;
}

void wt_play_stop(void) {
    PlaySoundW(NULL, NULL, 0);
}

/* ---------------- System Audio Mute (WASAPI) ---------------- */

static const GUID WT_CLSID_MMDeviceEnumerator = {
    0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E }
};
static const GUID WT_IID_IMMDeviceEnumerator = {
    0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 }
};
static const GUID WT_IID_IAudioEndpointVolume = {
    0x5CDF2C82, 0x841E, 0x4546, { 0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A }
};

static int g_mute_applied = 0;
static BOOL g_was_muted = FALSE;

void wt_system_mute_push(int32_t enable) {
    if (!enable || g_mute_applied) return;
    HRESULT hr_co = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *en = NULL;
    IMMDevice *dev = NULL;
    IAudioEndpointVolume *vol = NULL;
    if (SUCCEEDED(CoCreateInstance(&WT_CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &WT_IID_IMMDeviceEnumerator, (void **)&en))) {
        if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev))) {
            if (SUCCEEDED(IMMDevice_Activate(dev, &WT_IID_IAudioEndpointVolume, CLSCTX_ALL, NULL, (void **)&vol))) {
                BOOL muted = FALSE;
                if (SUCCEEDED(IAudioEndpointVolume_GetMute(vol, &muted))) {
                    g_was_muted = muted;
                    if (!muted && SUCCEEDED(IAudioEndpointVolume_SetMute(vol, TRUE, NULL))) {
                        g_mute_applied = 1;
                    }
                }
                IAudioEndpointVolume_Release(vol);
            }
            IMMDevice_Release(dev);
        }
        IMMDeviceEnumerator_Release(en);
    }
    if (SUCCEEDED(hr_co)) CoUninitialize();
}

void wt_system_mute_pop(void) {
    if (!g_mute_applied) return;
    g_mute_applied = 0;
    if (g_was_muted) return;
    HRESULT hr_co = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *en = NULL;
    IMMDevice *dev = NULL;
    IAudioEndpointVolume *vol = NULL;
    if (SUCCEEDED(CoCreateInstance(&WT_CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &WT_IID_IMMDeviceEnumerator, (void **)&en))) {
        if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev))) {
            if (SUCCEEDED(IMMDevice_Activate(dev, &WT_IID_IAudioEndpointVolume, CLSCTX_ALL, NULL, (void **)&vol))) {
                IAudioEndpointVolume_SetMute(vol, FALSE, NULL);
                IAudioEndpointVolume_Release(vol);
            }
            IMMDevice_Release(dev);
        }
        IMMDeviceEnumerator_Release(en);
    }
    if (SUCCEEDED(hr_co)) CoUninitialize();
}

/* ---------------- Audio File Decoding (Media Foundation) ---------------- */

int32_t wt_decode_audio_file(const char *path, float *out_pcm, size_t pcm_cap) {
    if (!path || !out_pcm || pcm_cap == 0) return -1;
    wchar_t wpath[MAX_PATH];
    utf8_to_wide(path, wpath, MAX_PATH);

    HRESULT hr_co = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    HRESULT hr_mf = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    IMFSourceReader *reader = NULL;
    IMFMediaType *out_type = NULL;
    size_t total_written = 0;

    if (FAILED(MFCreateSourceReaderFromURL(wpath, NULL, &reader))) goto done;
    if (FAILED(MFCreateMediaType(&out_type))) goto done;
    IMFMediaType_SetGUID(out_type, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    IMFMediaType_SetGUID(out_type, &MF_MT_SUBTYPE, &MFAudioFormat_Float);
    IMFMediaType_SetUINT32(out_type, &MF_MT_AUDIO_NUM_CHANNELS, 1);
    IMFMediaType_SetUINT32(out_type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, 16000);
    IMFMediaType_SetUINT32(out_type, &MF_MT_AUDIO_BITS_PER_SAMPLE, 32);

    if (FAILED(IMFSourceReader_SetCurrentMediaType(reader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, out_type))) {
        goto done;
    }

    for (;;) {
        DWORD flags = 0;
        IMFSample *sample = NULL;
        HRESULT hr = IMFSourceReader_ReadSample(reader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, NULL, &flags, NULL, &sample);
        if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) {
            if (sample) IMFSample_Release(sample);
            break;
        }
        if (sample) {
            IMFMediaBuffer *buf = NULL;
            if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(sample, &buf))) {
                BYTE *raw = NULL;
                DWORD raw_len = 0;
                if (SUCCEEDED(IMFMediaBuffer_Lock(buf, &raw, NULL, &raw_len))) {
                    size_t nfloats = raw_len / sizeof(float);
                    size_t can_copy = (total_written + nfloats <= pcm_cap) ? nfloats : (pcm_cap - total_written);
                    if (can_copy > 0) {
                        memcpy(out_pcm + total_written, raw, can_copy * sizeof(float));
                        total_written += can_copy;
                    }
                    IMFMediaBuffer_Unlock(buf);
                }
                IMFMediaBuffer_Release(buf);
            }
            IMFSample_Release(sample);
        }
        if (total_written >= pcm_cap) break;
    }

done:
    if (out_type) IMFMediaType_Release(out_type);
    if (reader) IMFSourceReader_Release(reader);
    if (SUCCEEDED(hr_mf)) MFShutdown();
    if (SUCCEEDED(hr_co)) CoUninitialize();
    return (int32_t)total_written;
}

/* ---------------- Global Keyboard Hook, Hotkeys & Paste ---------------- */

static CRITICAL_SECTION g_kbd_cs;
static int g_kbd_cs_init = 0;
static HANDLE g_kbd_thread = NULL;
static HHOOK g_kbd_hook = NULL;

static char g_bind_transcribe[128] = "Ctrl+Space";
static char g_bind_pp[128] = "Ctrl+Shift+Space";
static char g_bind_cancel[128] = "Escape";
static int32_t g_activation_mode = 2; /* 0=Toggle, 1=PTT, 2=HoldOrToggle */
static uint32_t g_hold_threshold_ms = 300;
static int32_t g_kbd_enabled = 1;

static int32_t g_pending_action = 0;
static char g_diag_buf[128] = {0};

static int g_vk_down[256] = {0};
static int g_active_slot = 0; /* 0=none, 1=transcribe, 2=pp */
static ULONGLONG g_press_tick = 0;

static void ensure_kbd_cs(void) {
    if (!g_kbd_cs_init) {
        InitializeCriticalSection(&g_kbd_cs);
        g_kbd_cs_init = 1;
    }
}

static int parse_vk_token(const char *tok) {
    if (_stricmp(tok, "Space") == 0) return VK_SPACE;
    if (_stricmp(tok, "Escape") == 0 || _stricmp(tok, "Esc") == 0) return VK_ESCAPE;
    if (_stricmp(tok, "Enter") == 0 || _stricmp(tok, "Return") == 0) return VK_RETURN;
    if (_stricmp(tok, "Tab") == 0) return VK_TAB;
    if (_stricmp(tok, "CapsLock") == 0) return VK_CAPITAL;
    if (_stricmp(tok, "Insert") == 0) return VK_INSERT;
    if (tok[0] == 'F' && isdigit((unsigned char)tok[1])) {
        int f = atoi(tok + 1);
        if (f >= 1 && f <= 12) return VK_F1 + (f - 1);
    }
    if (strlen(tok) == 1 && isalnum((unsigned char)tok[0])) {
        return toupper((unsigned char)tok[0]);
    }
    return 0;
}

static int binding_matches(const char *spec) {
    if (!spec || !spec[0]) return 0;
    int need_ctrl = 0, need_alt = 0, need_shift = 0, need_win = 0, main_vk = 0;
    char copy[128];
    copy_str(spec, copy, sizeof(copy));
    char *p = copy;
    while (p && *p) {
        char *plus = strchr(p, '+');
        if (plus) *plus = '\0';
        while (*p == ' ') p++;
        if (_stricmp(p, "Ctrl") == 0 || _stricmp(p, "Control") == 0) need_ctrl = 1;
        else if (_stricmp(p, "Alt") == 0 || _stricmp(p, "Option") == 0) need_alt = 1;
        else if (_stricmp(p, "Shift") == 0) need_shift = 1;
        else if (_stricmp(p, "Super") == 0 || _stricmp(p, "Win") == 0 || _stricmp(p, "Cmd") == 0) need_win = 1;
        else main_vk = parse_vk_token(p);
        p = plus ? (plus + 1) : NULL;
    }
    int ctrl_down = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    int alt_down = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    int shift_down = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    int win_down = ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) != 0;

    if (ctrl_down != need_ctrl || alt_down != need_alt || shift_down != need_shift || win_down != need_win) {
        return 0;
    }
    return main_vk > 0 && g_vk_down[main_vk & 0xFF];
}

static const char *vk_to_name(DWORD vk) {
    switch (vk) {
        case VK_LCONTROL: case VK_RCONTROL: case VK_CONTROL: return "Ctrl";
        case VK_LMENU: case VK_RMENU: case VK_MENU: return "Alt";
        case VK_LSHIFT: case VK_RSHIFT: case VK_SHIFT: return "Shift";
        case VK_LWIN: case VK_RWIN: return "Super";
        case VK_SPACE: return "Space";
        case VK_ESCAPE: return "Escape";
        case VK_RETURN: return "Enter";
        case VK_TAB: return "Tab";
        case VK_CAPITAL: return "CapsLock";
        case VK_INSERT: return "Insert";
        default: {
            static char ch[8];
            if (vk >= '0' && vk <= 'Z') { ch[0] = (char)vk; ch[1] = '\0'; return ch; }
            if (vk >= VK_F1 && vk <= VK_F12) { snprintf(ch, sizeof(ch), "F%lu", (unsigned long)(vk - VK_F1 + 1)); return ch; }
            snprintf(ch, sizeof(ch), "VK%lu", (unsigned long)vk);
            return ch;
        }
    }
}

static int is_modifier_vk(DWORD vk) {
    return vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_CONTROL ||
           vk == VK_LMENU || vk == VK_RMENU || vk == VK_MENU ||
           vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_SHIFT ||
           vk == VK_LWIN || vk == VK_RWIN;
}

static int g_capture_active = 0;
static char g_captured_chord[128] = "";

static LRESULT CALLBACK low_level_kbd_proc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && lParam) {
        const KBDLLHOOKSTRUCT *kb = (const KBDLLHOOKSTRUCT *)lParam;
        DWORD vk = kb->vkCode & 0xFF;
        int is_down = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        int is_up = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);

        ensure_kbd_cs();
        EnterCriticalSection(&g_kbd_cs);
        if (is_down && g_capture_active && !is_modifier_vk(kb->vkCode)) {
            int ctrl_d = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 || g_vk_down[VK_LCONTROL] || g_vk_down[VK_RCONTROL];
            int alt_d = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0 || g_vk_down[VK_LMENU] || g_vk_down[VK_RMENU];
            int shift_d = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0 || g_vk_down[VK_LSHIFT] || g_vk_down[VK_RSHIFT];
            int win_d = ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) != 0 || g_vk_down[VK_LWIN] || g_vk_down[VK_RWIN];
            const char *kname = vk_to_name(kb->vkCode);
            if (strncmp(kname, "VK", 2) != 0) {
                g_captured_chord[0] = '\0';
                if (ctrl_d) strncat(g_captured_chord, "Ctrl+", sizeof(g_captured_chord) - strlen(g_captured_chord) - 1);
                if (alt_d) strncat(g_captured_chord, "Alt+", sizeof(g_captured_chord) - strlen(g_captured_chord) - 1);
                if (shift_d) strncat(g_captured_chord, "Shift+", sizeof(g_captured_chord) - strlen(g_captured_chord) - 1);
                if (win_d) strncat(g_captured_chord, "Super+", sizeof(g_captured_chord) - strlen(g_captured_chord) - 1);
                strncat(g_captured_chord, kname, sizeof(g_captured_chord) - strlen(g_captured_chord) - 1);
                g_capture_active = 0;
                LeaveCriticalSection(&g_kbd_cs);
                return 1;
            }
        }
        if (is_down) {
            int fresh = !g_vk_down[vk];
            g_vk_down[vk] = 1;
            if (fresh) {
                snprintf(g_diag_buf, sizeof(g_diag_buf), "press:%s", vk_to_name(kb->vkCode));
                if (g_kbd_enabled) {
                    if (binding_matches(g_bind_cancel)) {
                        g_pending_action = 4;
                        g_active_slot = 0;
                    } else if (g_active_slot == 0) {
                        if (binding_matches(g_bind_pp)) {
                            g_active_slot = 2;
                            g_press_tick = GetTickCount64();
                            g_pending_action = (g_activation_mode == 0) ? 6 : 3;
                        } else if (binding_matches(g_bind_transcribe)) {
                            g_active_slot = 1;
                            g_press_tick = GetTickCount64();
                            g_pending_action = (g_activation_mode == 0) ? 5 : 1;
                        }
                    }
                }
            }
        } else if (is_up) {
            g_vk_down[vk] = 0;
            snprintf(g_diag_buf, sizeof(g_diag_buf), "release:%s", vk_to_name(kb->vkCode));
            if (g_kbd_enabled && g_active_slot != 0) {
                const char *spec = (g_active_slot == 2) ? g_bind_pp : g_bind_transcribe;
                if (!binding_matches(spec)) {
                    ULONGLONG held = GetTickCount64() - g_press_tick;
                    int slot = g_active_slot;
                    g_active_slot = 0;
                    (void)slot;
                    if (g_activation_mode == 1) {
                        g_pending_action = 2; /* stop PTT */
                    } else if (g_activation_mode == 2 && held >= g_hold_threshold_ms) {
                        g_pending_action = 2; /* stop HoldOrToggle */
                    }
                }
            }
        }
        LeaveCriticalSection(&g_kbd_cs);
    }
    return CallNextHookEx(g_kbd_hook, nCode, wParam, lParam);
}

static DWORD WINAPI kbd_thread_fn(LPVOID arg) {
    (void)arg;
    g_kbd_hook = SetWindowsHookExW(WH_KEYBOARD_LL, low_level_kbd_proc, GetModuleHandleW(NULL), 0);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_kbd_hook) UnhookWindowsHookEx(g_kbd_hook);
    return 0;
}

int32_t wt_kbd_init(void) {
    ensure_kbd_cs();
    if (!g_kbd_thread) {
        g_kbd_thread = CreateThread(NULL, 0, kbd_thread_fn, NULL, 0, NULL);
    }
    return g_kbd_thread ? 0 : -1;
}

void wt_kbd_set_bindings(const char *transcribe, const char *post_process, const char *cancel,
                         int32_t activation_mode, uint32_t hold_threshold_ms, int32_t enabled) {
    ensure_kbd_cs();
    EnterCriticalSection(&g_kbd_cs);
    if (transcribe) copy_str(transcribe, g_bind_transcribe, sizeof(g_bind_transcribe));
    if (post_process) copy_str(post_process, g_bind_pp, sizeof(g_bind_pp));
    if (cancel) copy_str(cancel, g_bind_cancel, sizeof(g_bind_cancel));
    g_activation_mode = activation_mode;
    g_hold_threshold_ms = hold_threshold_ms;
    g_kbd_enabled = enabled;
    LeaveCriticalSection(&g_kbd_cs);
}

int32_t wt_kbd_poll_action(void) {
    ensure_kbd_cs();
    EnterCriticalSection(&g_kbd_cs);
    int32_t a = g_pending_action;
    g_pending_action = 0;
    LeaveCriticalSection(&g_kbd_cs);
    return a;
}

int32_t wt_kbd_poll_diag(char *out_buf, size_t out_cap) {
    ensure_kbd_cs();
    EnterCriticalSection(&g_kbd_cs);
    int n = copy_str(g_diag_buf, out_buf, out_cap);
    g_diag_buf[0] = '\0';
    LeaveCriticalSection(&g_kbd_cs);
    return n;
}

void wt_kbd_start_capture(void) {
    ensure_kbd_cs();
    EnterCriticalSection(&g_kbd_cs);
    g_captured_chord[0] = '\0';
    g_capture_active = 1;
    LeaveCriticalSection(&g_kbd_cs);
}

void wt_kbd_cancel_capture(void) {
    ensure_kbd_cs();
    EnterCriticalSection(&g_kbd_cs);
    g_capture_active = 0;
    g_captured_chord[0] = '\0';
    LeaveCriticalSection(&g_kbd_cs);
}

int32_t wt_kbd_poll_capture(char *out_buf, size_t out_cap) {
    ensure_kbd_cs();
    EnterCriticalSection(&g_kbd_cs);
    int n = 0;
    if (g_captured_chord[0] != '\0') {
        n = copy_str(g_captured_chord, out_buf, out_cap);
        g_captured_chord[0] = '\0';
    }
    LeaveCriticalSection(&g_kbd_cs);
    return n;
}

int32_t wt_clipboard_get(char *out_buf, size_t out_cap) {
    if (!out_buf || out_cap == 0) return 0;
    out_buf[0] = '\0';
    if (!OpenClipboard(NULL)) return -1;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    int len = 0;
    if (h) {
        const wchar_t *w = (const wchar_t *)GlobalLock(h);
        if (w) {
            len = wide_to_utf8(w, out_buf, (int)out_cap);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return len;
}

int32_t wt_clipboard_set(const char *text) {
    if (!text) return -1;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    if (wlen <= 0) return -1;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (size_t)wlen * sizeof(wchar_t));
    if (!hg) return -1;
    wchar_t *dst = (wchar_t *)GlobalLock(hg);
    MultiByteToWideChar(CP_UTF8, 0, text, -1, dst, wlen);
    GlobalUnlock(hg);

    if (!OpenClipboard(NULL)) {
        GlobalFree(hg);
        return -1;
    }
    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, hg)) {
        CloseClipboard();
        GlobalFree(hg);
        return -1;
    }
    CloseClipboard();
    return 0;
}

static void send_key_combo_vks(WORD mod1, WORD mod2, WORD vk) {
    INPUT in[6];
    int n = 0;
    memset(in, 0, sizeof(in));
    if (mod1) { in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = mod1; n++; }
    if (mod2) { in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = mod2; n++; }
    in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = vk; n++;
    in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = vk; in[n].ki.dwFlags = KEYEVENTF_KEYUP; n++;
    if (mod2) { in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = mod2; in[n].ki.dwFlags = KEYEVENTF_KEYUP; n++; }
    if (mod1) { in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = mod1; in[n].ki.dwFlags = KEYEVENTF_KEYUP; n++; }
    SendInput((UINT)n, in, sizeof(INPUT));
}

static void send_unicode_text(const char *utf8) {
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (wlen <= 1) return;
    wchar_t *w = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
    if (!w) return;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, wlen);
    for (int i = 0; i < wlen - 1; i++) {
        INPUT in[2];
        memset(in, 0, sizeof(in));
        in[0].type = INPUT_KEYBOARD;
        in[0].ki.wScan = w[i];
        in[0].ki.dwFlags = KEYEVENTF_UNICODE;
        in[1].type = INPUT_KEYBOARD;
        in[1].ki.wScan = w[i];
        in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT));
    }
    free(w);
}

int32_t wt_paste_text(const char *text, int32_t method, int32_t keep_clipboard,
                      uint32_t delay_before_ms, uint32_t delay_after_ms, int32_t reliable_paste,
                      int32_t auto_submit, int32_t submit_key) {
    if (!text) return -1;
    char *prev_clip = NULL;
    if (!keep_clipboard && (method == 0 || method == 3 || method == 4)) {
        prev_clip = (char *)malloc(65536);
        if (prev_clip && wt_clipboard_get(prev_clip, 65536) < 0) {
            free(prev_clip);
            prev_clip = NULL;
        }
    }

    if (method == 0 || method == 3 || method == 4 || (method == 2 && keep_clipboard)) {
        wt_clipboard_set(text);
    }

    if (delay_before_ms > 0) Sleep(delay_before_ms);

    if (method == 0) {
        send_key_combo_vks(VK_CONTROL, 0, 'V');
    } else if (method == 1) {
        if (keep_clipboard) wt_clipboard_set(text);
        send_unicode_text(text);
    } else if (method == 3) {
        send_key_combo_vks(VK_SHIFT, 0, VK_INSERT);
    } else if (method == 4) {
        send_key_combo_vks(VK_CONTROL, VK_SHIFT, 'V');
    }

    if (!keep_clipboard && prev_clip) {
        DWORD wait_ms = reliable_paste ? (delay_after_ms < 240 ? 240 : delay_after_ms) : delay_after_ms;
        if (wait_ms > 0) Sleep(wait_ms);
        wt_clipboard_set(prev_clip);
        free(prev_clip);
    } else if (prev_clip) {
        free(prev_clip);
    }

    if (auto_submit && method != 2) {
        Sleep(30);
        if (submit_key == 1 || submit_key == 2) {
            send_key_combo_vks(VK_CONTROL, 0, VK_RETURN);
        } else {
            send_key_combo_vks(0, 0, VK_RETURN);
        }
    }
    return 0;
}

/* ---------------- App identity & icon ---------------- */

#define VOX_ICON_RES_ID 1
static HICON g_icon_big = NULL;
static HICON g_icon_small = NULL;
static int g_icon_applied = 0;

static void vox_load_icons(void) {
    if (g_icon_big) return;
    HINSTANCE hi = GetModuleHandleW(NULL);
    g_icon_big = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(VOX_ICON_RES_ID), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    g_icon_small = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(VOX_ICON_RES_ID), IMAGE_ICON,
                                     GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
}

/* Groups the taskbar button under the Vox identity; must run before the first window is created. */
static void vox_set_app_id(void) {
    typedef HRESULT (WINAPI *SetAppIdFn)(PCWSTR);
    HMODULE sh = LoadLibraryW(L"shell32.dll");
    if (!sh) return;
    SetAppIdFn fn = (SetAppIdFn)GetProcAddress(sh, "SetCurrentProcessExplicitAppUserModelID");
    if (fn) fn(L"Vox.TinyASRStudio");
}

/* Applies the embedded icon to the main window once it exists (taskbar + title bar + Alt-Tab). */
static void vox_apply_window_icon(void) {
    if (g_icon_applied) return;
    HWND hw = FindWindowW(NULL, L"Vox - TinyASR Studio");
    if (!hw) return;
    vox_load_icons();
    if (g_icon_big) SendMessageW(hw, WM_SETICON, ICON_BIG, (LPARAM)g_icon_big);
    if (g_icon_small) SendMessageW(hw, WM_SETICON, ICON_SMALL, (LPARAM)g_icon_small);
    if (g_icon_big || g_icon_small) g_icon_applied = 1;
}
/* ---------------- System Tray, Autostart & App Paths ---------------- */

#define WM_TRAY_CB (WM_APP + 42)
static HWND g_tray_hwnd = NULL;
static NOTIFYICONDATAW g_nid;
static int g_tray_added = 0;
static int32_t g_tray_event = 0;

static LRESULT CALLBACK tray_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TRAY_CB) {
        if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
            g_tray_event = 2; /* show window */
        } else if (lp == WM_RBUTTONUP) {
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 2, L"Open Vox \x2014 TinyASR Studio");
            AppendMenuW(menu, MF_STRING, 1, L"Start / Stop Dictation");
            AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(menu, MF_STRING, 3, L"Quit Vox");
            POINT pt;
            GetCursorPos(&pt);
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);
            DestroyMenu(menu);
            if (cmd > 0) g_tray_event = cmd;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int32_t wt_tray_init(int32_t visible) {
    if (!g_tray_hwnd) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = tray_wnd_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.lpszClassName = L"VoxTinyASRTrayCls";
        RegisterClassW(&wc);
        g_tray_hwnd = CreateWindowExW(0, wc.lpszClassName, L"VoxTray", 0, 0, 0, 0, 0,
                                      HWND_MESSAGE, NULL, wc.hInstance, NULL);
    }
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_tray_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY_CB;
    vox_load_icons();
    g_nid.hIcon = g_icon_small ? g_icon_small : LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    wcscpy_s(g_nid.szTip, 128, L"Vox \x2014 TinyASR Studio (Ready)");
    if (visible && !g_tray_added) {
        Shell_NotifyIconW(NIM_ADD, &g_nid);
        g_tray_added = 1;
    }
    return 0;
}

void wt_tray_set_state(int32_t state, int32_t visible) {
    if (!g_tray_hwnd) return;
    if (!visible) {
        if (g_tray_added) {
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            g_tray_added = 0;
        }
        return;
    }
    if (state == 1) wcscpy_s(g_nid.szTip, 128, L"Vox \x2014 TinyASR Studio (Recording...)");
    else if (state == 2) wcscpy_s(g_nid.szTip, 128, L"Vox \x2014 TinyASR Studio (Transcribing...)");
    else wcscpy_s(g_nid.szTip, 128, L"Vox \x2014 TinyASR Studio (Ready)");

    if (!g_tray_added) {
        Shell_NotifyIconW(NIM_ADD, &g_nid);
        g_tray_added = 1;
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    }
}

int32_t wt_tray_poll_event(void) {
    vox_apply_window_icon();
    MSG msg;
    while (PeekMessageW(&msg, g_tray_hwnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    int32_t ev = g_tray_event;
    g_tray_event = 0;
    return ev;
}

void wt_tray_shutdown(void) {
    if (g_tray_added) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_tray_added = 0;
    }
    if (g_tray_hwnd) {
        DestroyWindow(g_tray_hwnd);
        g_tray_hwnd = NULL;
    }
}

int32_t wt_set_autostart(int32_t enable, const char *exe_path, int32_t start_hidden) {
    HKEY key = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) {
        return -1;
    }
    LONG rc;
    if (enable && exe_path && exe_path[0]) {
        wchar_t wcmd[MAX_PATH + 32];
        wchar_t wexe[MAX_PATH];
        utf8_to_wide(exe_path, wexe, MAX_PATH);
        if (start_hidden) {
            swprintf(wcmd, MAX_PATH + 32, L"\"%ls\" --start-hidden", wexe);
        } else {
            swprintf(wcmd, MAX_PATH + 32, L"\"%ls\"", wexe);
        }
        rc = RegSetValueExW(key, L"HandyTinyASR", 0, REG_SZ, (const BYTE *)wcmd,
                            (DWORD)((wcslen(wcmd) + 1) * sizeof(wchar_t)));
    } else {
        rc = RegDeleteValueW(key, L"HandyTinyASR");
        if (rc == ERROR_FILE_NOT_FOUND) rc = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return (rc == ERROR_SUCCESS) ? 0 : -1;
}

static HANDLE g_instance_mutex = NULL;
static HANDLE g_show_event = NULL;

void wt_focus_main_window(void) {
    HWND hw = FindWindowW(NULL, L"Vox - TinyASR Studio");
    if (hw) {
        if (IsIconic(hw)) {
            ShowWindow(hw, SW_RESTORE);
        } else {
            ShowWindow(hw, SW_SHOW);
        }
        SetForegroundWindow(hw);
    }
}

int32_t wt_instance_acquire_or_signal(int32_t signal_show) {
    vox_set_app_id();
    HANDLE ev = CreateEventW(NULL, FALSE, FALSE, L"Local\\VoxTinyASR_ShowWindowEvent");
    HANDLE mtx = CreateMutexW(NULL, FALSE, L"Local\\VoxTinyASR_SingleInstanceMutex");
    DWORD err = GetLastError();
    if (mtx && err == ERROR_ALREADY_EXISTS) {
        if (signal_show && ev) {
            SetEvent(ev);
            wt_focus_main_window();
        }
        if (ev) CloseHandle(ev);
        CloseHandle(mtx);
        return 0;
    }
    g_show_event = ev;
    g_instance_mutex = mtx;
    return 1;
}

int32_t wt_instance_poll_show(void) {
    if (!g_show_event) return 0;
    return (WaitForSingleObject(g_show_event, 0) == WAIT_OBJECT_0) ? 1 : 0;
}

void wt_instance_release(void) {
    if (g_show_event) {
        CloseHandle(g_show_event);
        g_show_event = NULL;
    }
    if (g_instance_mutex) {
        CloseHandle(g_instance_mutex);
        g_instance_mutex = NULL;
    }
}

typedef HRESULT(WINAPI *PFN_GetDpiForMonitor)(HMONITOR, int, UINT *, UINT *);

void wt_screen_work_area_pt(float *out_x, float *out_y, float *out_w, float *out_h) {
    if (!out_x || !out_y || !out_w || !out_h) return;
    POINT pt = { 0, 0 };
    GetCursorPos(&pt);
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!mon || !GetMonitorInfoW(mon, &mi)) {
        *out_x = 0.0f;
        *out_y = 0.0f;
        *out_w = 1536.0f;
        *out_h = 824.0f;
        return;
    }
    float scale = 1.0f;
    static HMODULE s_shcore = NULL;
    static PFN_GetDpiForMonitor s_get_dpi = NULL;
    static int s_tried = 0;
    if (!s_tried) {
        s_tried = 1;
        s_shcore = LoadLibraryW(L"shcore.dll");
        if (s_shcore) {
            s_get_dpi = (PFN_GetDpiForMonitor)(void *)GetProcAddress(s_shcore, "GetDpiForMonitor");
        }
    }
    if (s_get_dpi) {
        UINT dx = 96u, dy = 96u;
        if (SUCCEEDED(s_get_dpi(mon, 0, &dx, &dy)) && dx >= 48u) {
            scale = (float)dx / 96.0f;
        }
    } else {
        HDC hdc = GetDC(NULL);
        if (hdc) {
            int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
            if (dpi >= 48) scale = (float)dpi / 96.0f;
            ReleaseDC(NULL, hdc);
        }
    }
    if (!(scale > 0.0f)) scale = 1.0f;
    float fx = (float)mi.rcMonitor.left;
    float fy = (float)mi.rcMonitor.top;
    *out_x = fx + (float)(mi.rcWork.left - mi.rcMonitor.left) / scale;
    *out_y = fy + (float)(mi.rcWork.top - mi.rcMonitor.top) / scale;
    *out_w = (float)(mi.rcWork.right - mi.rcWork.left) / scale;
    *out_h = (float)(mi.rcWork.bottom - mi.rcWork.top) / scale;
}

int32_t wt_app_data_dir(char *out_buf, size_t out_cap) {
    wchar_t *wdir = NULL;
    if (FAILED(SHGetKnownFolderPath(&FOLDERID_RoamingAppData, 0, NULL, &wdir))) return 0;
    wchar_t full[MAX_PATH];
    swprintf(full, MAX_PATH, L"%ls\\HandyTinyASR", wdir);
    CoTaskMemFree(wdir);
    CreateDirectoryW(full, NULL);
    return wide_to_utf8(full, out_buf, (int)out_cap);
}

int32_t wt_open_folder(const char *path) {
    if (!path || !path[0]) return -1;
    wchar_t wpath[MAX_PATH];
    utf8_to_wide(path, wpath, MAX_PATH);
    HINSTANCE res = ShellExecuteW(NULL, L"open", wpath, NULL, NULL, SW_SHOWNORMAL);
    return ((INT_PTR)res > 32) ? 0 : -1;
}

int32_t wt_run_shell_cmd(const char *script_path, const char *stdin_text) {
    if (!script_path || !script_path[0]) return -1;
    SECURITY_ATTRIBUTES sa = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
    HANDLE r_pipe = NULL, w_pipe = NULL;
    if (!CreatePipe(&r_pipe, &w_pipe, &sa, 0)) return -1;
    SetHandleInformation(w_pipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = r_pipe;
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);

    wchar_t wcmd[MAX_PATH];
    utf8_to_wide(script_path, wcmd, MAX_PATH);
    BOOL ok = CreateProcessW(NULL, wcmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    CloseHandle(r_pipe);
    if (!ok) {
        CloseHandle(w_pipe);
        return -1;
    }
    if (stdin_text) {
        DWORD written = 0;
        WriteFile(w_pipe, stdin_text, (DWORD)strlen(stdin_text), &written, NULL);
    }
    CloseHandle(w_pipe);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return 0;
}

int32_t wt_pick_file(const char *title, const char *filter_pattern, char *out_buf, size_t out_cap) {
    if (!out_buf || out_cap == 0) return -1;
    wchar_t wtitle[128] = L"Select File";
    if (title && title[0]) utf8_to_wide(title, wtitle, 128);

    wchar_t wext[128] = L"*.*";
    if (filter_pattern && filter_pattern[0]) utf8_to_wide(filter_pattern, wext, 128);

    wchar_t wfilter[300];
    size_t pos = 0;
    size_t n1 = wcslen(L"Supported Files");
    memcpy(wfilter + pos, L"Supported Files", n1 * sizeof(wchar_t));
    pos += n1;
    wfilter[pos++] = L'\0';
    size_t n2 = wcslen(wext);
    if (pos + n2 + 2 < 300) {
        memcpy(wfilter + pos, wext, n2 * sizeof(wchar_t));
        pos += n2;
    }
    wfilter[pos++] = L'\0';
    wfilter[pos++] = L'\0';

    wchar_t wfile[MAX_PATH];
    wfile[0] = L'\0';

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = wfilter;
    ofn.lpstrFile = wfile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = wtitle;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (!GetOpenFileNameW(&ofn)) return 0;
    return wide_to_utf8(wfile, out_buf, (int)out_cap);
}

/* ---------------- Streaming WinHTTP File Downloader ---------------- */

static volatile LONGLONG g_dl_done = 0;
static volatile LONGLONG g_dl_total = 0;
static volatile LONG g_dl_cancel = 0;

void wt_dl_progress(uint64_t *out_done, uint64_t *out_total) {
    if (out_done) {
        LONGLONG d = InterlockedCompareExchange64(&g_dl_done, 0, 0);
        *out_done = (d > 0) ? (uint64_t)d : 0ULL;
    }
    if (out_total) {
        LONGLONG t = InterlockedCompareExchange64(&g_dl_total, 0, 0);
        *out_total = (t > 0) ? (uint64_t)t : 0ULL;
    }
}

void wt_dl_cancel_all(void) {
    InterlockedExchange(&g_dl_cancel, 1);
}

int32_t wt_dl_to_file(const char *url, const char *dest_path) {
    if (!url || !dest_path || !url[0] || !dest_path[0]) return -1;
    InterlockedExchange64(&g_dl_done, 0);
    InterlockedExchange64(&g_dl_total, 0);
    if (InterlockedCompareExchange(&g_dl_cancel, 0, 0) != 0) return -2;

    wchar_t wurl[2048];
    if (utf8_to_wide(url, wurl, 2048) <= 0) return -1;

    wchar_t wdest[MAX_PATH];
    if (utf8_to_wide(dest_path, wdest, MAX_PATH) <= 0) return -1;

    URL_COMPONENTSW uc;
    wchar_t host[256];
    wchar_t path[1536];
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1536;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) return -3;

    HINTERNET hSession = WinHttpOpen(
        L"VoxTinyASR/1.0",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) return -4;

    WinHttpSetTimeouts(hSession, 15000, 15000, 30000, 60000);
    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return -5;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags
    );
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return -6;
    }
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

    int32_t rc = -7;
    HANDLE hFile = INVALID_HANDLE_VALUE;
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        rc = -7;
        goto cleanup;
    }
    if (!WinHttpReceiveResponse(hRequest, NULL)) {
        rc = -8;
        goto cleanup;
    }

    DWORD status = 0;
    DWORD status_sz = sizeof(status);
    WinHttpQueryHeaders(
        hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_sz, WINHTTP_NO_HEADER_INDEX
    );
    if (status < 200 || status >= 300) {
        rc = -(int32_t)status;
        goto cleanup;
    }

    ULONGLONG content_len = 0;
    DWORD cl_sz = sizeof(content_len);
    if (WinHttpQueryHeaders(
            hRequest, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER64,
            WINHTTP_HEADER_NAME_BY_INDEX, &content_len, &cl_sz, WINHTTP_NO_HEADER_INDEX)) {
        InterlockedExchange64(&g_dl_total, (LONGLONG)content_len);
    }

    hFile = CreateFileW(wdest, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        rc = -9;
        goto cleanup;
    }

    uint8_t buf[65536];
    LONGLONG total_done = 0;
    for (;;) {
        if (InterlockedCompareExchange(&g_dl_cancel, 0, 0) != 0) {
            rc = -2;
            goto cleanup;
        }
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &avail)) {
            rc = -10;
            goto cleanup;
        }
        if (avail == 0) break;
        DWORD to_read = (avail > sizeof(buf)) ? (DWORD)sizeof(buf) : avail;
        DWORD read_n = 0;
        if (!WinHttpReadData(hRequest, buf, to_read, &read_n)) {
            rc = -11;
            goto cleanup;
        }
        if (read_n == 0) break;
        DWORD written = 0;
        if (!WriteFile(hFile, buf, read_n, &written, NULL) || written != read_n) {
            rc = -12;
            goto cleanup;
        }
        total_done += (LONGLONG)read_n;
        InterlockedExchange64(&g_dl_done, total_done);
    }
    rc = 0;

cleanup:
    if (hFile != INVALID_HANDLE_VALUE) {
        CloseHandle(hFile);
        if (rc != 0) DeleteFileW(wdest);
    }
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return rc;
}
