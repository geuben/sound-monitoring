# Progress log

Reverse-chronological record of what has been done. Newest first.

## 2026-06-14 — Phase 1 sensing node implemented

- Scaffolded PlatformIO project for Wemos D1 mini (`espressif8266` / `d1_mini`)
  plus a `native` env for host-side unit tests.
- `src/config.h`: centralised all tunables (ADC conversion, calibration,
  sampling rate, background reporting, spike thresholds).
- `lib/SoundDSP/`: framework-agnostic DSP
  - `BackgroundLevel` — EMA baseline (frozen during spikes) + windowed
    background summary (mean/min/max, spike samples excluded).
  - `SpikeDetector` — relative+absolute threshold, hysteresis, min-duration
    filter; reports peak level and duration. Time is injected for testability.
- `src/main.cpp`: ADC oversampling → dBA → DSP → JSON-lines on Serial, with a
  `publish()` seam that Phase 2 MQTT will replace unchanged. Topics already
  mirror the planned MQTT topic layout.
- `test/test_dsp/`: Unity unit tests covering spike detection and background
  accumulation.
- Verified the DSP compiles and behaves correctly via a standalone host build
  (`g++ -std=gnu++17`). Full `pio test` not yet run — PlatformIO not installed
  on the dev machine (see TASKS.md).
- Wrote ADRs 0001–0005 and this progress log.

- Installed PlatformIO 6.1.19 (`pip3 install --user platformio`).
- Ran `pio test -e native` — **8/8 DSP tests pass**.
- Attempted `pio run -e d1_mini` — **blocked**: the host is Apple Silicon (arm64)
  but PlatformIO's `toolchain-xtensa` for ESP8266 is an x86_64-only binary and
  Rosetta 2 is not installed (`Bad CPU type in executable`). Fix is a one-time
  `softwareupdate --install-rosetta --agree-to-license` (needs admin). The
  firmware source itself compiled cleanly up to the link step / is otherwise sound
  (DSP verified natively).

- Rosetta 2 installed; `pio run -e d1_mini` builds clean (RAM 34.8%, Flash 26.2%).
- Flashed to the D1 mini. Upload at 921600 baud timed out on this USB-serial
  adapter; dropped `upload_speed` to 460800 in platformio.ini → reliable.
- **On-device verification**: first 60 s background window read mean 47.0 dBA
  (min 42.7 / max 67.7), 1198 samples — sane quiet-residential ambient, ~20 Hz
  sampling confirmed, no false spikes. Node works end to end.

- **Calibration (first pass)**: phone-app reference (avg 36.2 / min 32.0 / max 44.2)
  vs raw node (mean 47.0 / min 42.7) showed a consistent ~-10.8 dB offset on both
  min and avg. Set `DBA_CALIBRATION_OFFSET = -10.8`, re-flashed. Post-cal window:
  mean 37.1 / min 32.7 / max 54.9 — matches phone within <1 dB. Max intentionally
  not matched (node catches 50 ms transients the phone smooths). The 70 dB spike
  floor is now anchored to true dBA.

### Not yet done / needs hardware
- Calibration is phone-app grade (~±3-5 dB); revisit with a real SPL meter only if
  metrology-grade accuracy is needed.
- Calibration offset is nominal (0 dB) — needs a reference meter on real hardware.
- Spike thresholds are first-guess values; expect tuning once we see real
  motorcycle pass-by data.
