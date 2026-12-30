# Vox — TinyASR Studio (Written in Blood)

An offline, privacy-first speech-to-text desktop application and CLI written in **Blood** (`anomalyco/blood`), featuring a redesigned **Studio Command-Center** UI powered by [`dkaraush/tinyasr`](https://github.com/dkaraush/tinyasr).

## Architecture

- **100% Blood Application (`src/` + `package.blood`)**:
  - Native Direct3D 12 / DirectWrite desktop UI + floating non-activating `OverlayHud` (`pkg/ui`, `pkg/ui/app`, `pkg/ui/kit`)
  - SQLite history store (`pkg/sql` + `pkg/sql/sqlite` / `bsqlite`)
  - Pure-Blood WAV chime synthesizer (`pkg/audio`)
  - HTTP model downloader + gzip decompression + OpenAI/Anthropic/Ollama/LM Studio LLM post-processing (`pkg/http`, `std.compress.gzip`, `std.json`)
  - Headless CLI (`@derive(cli.Command)`)
- **Native Engine & Windows Bridge (`native/`)**:
  - `native/tinyasr/` (`tinyasr.lib`, `tinyasr.h`, `tinylid.h`): Quantized INT4 Zipformer2 streaming + full-context second pass, Silero VAD, TinyLID (78 languages), TinyPar paragraphing, and ContextGraph hotword biasing.
  - `native/win_bridge.c`: Windows `waveIn`/`PlaySoundW` audio capture & playback, WASAPI system mute, Media Foundation multi-format audio file decoder, `WH_KEYBOARD_LL` global push-to-talk/hold-or-toggle/toggle hook, `SendInput` paste & clipboard restore, `GetOpenFileNameW` native file picker, and `Shell_NotifyIconW` system tray.

## Build & Run (Windows x86-64)

1. Install Blood (`v0.0.28+`) and Visual Studio 2022 LLVM (`clang.exe` + `lld-link.exe`).
2. Verify and run tests:

```powershell
blood pkg lock
blood test
blood check
blood build vox.main.main -o vox.exe
.\vox.exe
```

## CLI Usage

```powershell
.\vox.exe --list-models --json
.\vox.exe -f sample.mp3 --model en-es-it-pt --json
.\vox.exe --start-hidden --toggle-transcription
```
