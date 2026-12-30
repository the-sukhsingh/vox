#ifndef WIN_BRIDGE_H
#define WIN_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* TinyASR & TinyLID wrappers */
uint32_t wt_tinyasr_version(void);
uint64_t wt_engine_load(const char *asr_path, const char *vad_path, const char *para_path,
                        uint32_t threads, char *err_buf, size_t err_cap);
void wt_engine_free(uint64_t engine);
uint32_t wt_engine_lang_count(uint64_t engine);
int32_t wt_engine_lang(uint64_t engine, uint32_t idx, char *out_buf, size_t out_cap);

uint64_t wt_lid_load(const char *lid_path, const char *vad_path, uint32_t threads);
void wt_lid_free(uint64_t lid);
int32_t wt_lid_detect(uint64_t lid, const float *pcm, size_t n, const char *candidates,
                      char *lang_out, size_t lang_cap, float *p_out);

uint64_t wt_session_start(uint64_t engine, const char *lang, uint32_t beam, int32_t low_cpu,
                          const char *hotwords, char *err_buf, size_t err_cap);
int32_t wt_session_push(uint64_t sess, const float *pcm, size_t n, char *out_json, size_t out_cap);
int32_t wt_session_finish(uint64_t sess, char *out_json, size_t out_cap);
void wt_session_free(uint64_t sess);

int32_t wt_transcribe_file_pcm(uint64_t engine, const char *lang, uint32_t beam,
                               const char *hotwords, const float *pcm, size_t n,
                               char *out_json, size_t out_cap, char *err_buf, size_t err_cap);

/* Windows Audio Capture, Playback & Mute */
int32_t wt_audio_input_count(void);
int32_t wt_audio_input_name(int32_t idx, char *out_buf, size_t out_cap);
int32_t wt_audio_output_count(void);
int32_t wt_audio_output_name(int32_t idx, char *out_buf, size_t out_cap);

int32_t wt_mic_start(int32_t device_index, int32_t channel_mode, int32_t always_on);
int32_t wt_mic_poll(float *out_pcm, size_t pcm_cap, float *out_bars16, size_t bars_cap);
float wt_mic_stop(int32_t keep_open);
void wt_mic_close(void);

int32_t wt_play_wav(const char *path, float volume);
void wt_play_stop(void);

void wt_system_mute_push(int32_t enable);
void wt_system_mute_pop(void);

/* Decode any WAV/MP3/M4A/AAC/FLAC audio file to 16kHz mono float via Media Foundation */
int32_t wt_decode_audio_file(const char *path, float *out_pcm, size_t pcm_cap);

/* Windows Global Keyboard Hook, Paste & Clipboard */
int32_t wt_kbd_init(void);
void wt_kbd_set_bindings(const char *transcribe, const char *post_process, const char *cancel,
                         int32_t activation_mode, uint32_t hold_threshold_ms, int32_t enabled);
int32_t wt_kbd_poll_action(void);
int32_t wt_kbd_poll_diag(char *out_buf, size_t out_cap);
void wt_kbd_start_capture(void);
void wt_kbd_cancel_capture(void);
int32_t wt_kbd_poll_capture(char *out_buf, size_t out_cap);

int32_t wt_clipboard_get(char *out_buf, size_t out_cap);
int32_t wt_clipboard_set(const char *text);
int32_t wt_paste_text(const char *text, int32_t method, int32_t keep_clipboard,
                      uint32_t delay_before_ms, uint32_t delay_after_ms, int32_t reliable_paste,
                      int32_t auto_submit, int32_t submit_key);

/* Windows System Tray, Autostart, AppData & Single Instance */
int32_t wt_tray_init(int32_t visible);
void wt_tray_set_state(int32_t state, int32_t visible);
int32_t wt_tray_poll_event(void);
void wt_tray_shutdown(void);

int32_t wt_set_autostart(int32_t enable, const char *exe_path, int32_t start_hidden);
int32_t wt_app_data_dir(char *out_buf, size_t out_cap);
int32_t wt_open_folder(const char *path);
int32_t wt_run_shell_cmd(const char *script_path, const char *stdin_text);
int32_t wt_pick_file(const char *title, const char *filter_pattern, char *out_buf, size_t out_cap);

int32_t wt_instance_acquire_or_signal(int32_t signal_show);
int32_t wt_instance_poll_show(void);
void wt_focus_main_window(void);
void wt_instance_release(void);
void wt_screen_work_area_pt(float *out_x, float *out_y, float *out_w, float *out_h);

/* Streaming HTTPS downloader with live progress via WinHTTP */
int32_t wt_dl_to_file(const char *url, const char *dest_path);
void wt_dl_progress(uint64_t *out_done, uint64_t *out_total);
void wt_dl_cancel_all(void);

#ifdef __cplusplus
}
#endif
#endif
