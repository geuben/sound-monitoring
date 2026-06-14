# Progress log

Reverse-chronological record of what has been done. Newest first.

## 2026-06-14 — Outdoor enclosure (parametric 3D model)

- Added `hardware/housing/enclosure.scad` (ADR 0010): parametric OpenSCAD model
  for a pole-mounted, rain-exposed housing — base + lid (rain hood) + clip-on
  rain cap. Boards side-by-side, SEN0232 mic-down over a downward acoustic port
  with foam recess, drain holes, and a side-slotted rain cap.
- Pole mount: concave groove in a protruding back spine + side ears with strap
  slots (kept clear of the cavity).
- Caught + fixed a geometry bug while reviewing: the pole groove was deeper than
  the wall and would have breached the interior — reworked to carve into the
  spine. Also fixed cradle variable scoping (let()) and bumped board_standoff for
  the mic-down assembly.
- Could NOT render here: OpenSCAD's macOS build needs a GUI/WindowServer session,
  which the sandbox lacks (even `cube(10)` hangs; only the cocoa Qt plugin ships).
  To be rendered/printed on the user's machine. Wrote a measurement checklist +
  print/assembly guide in `hardware/housing/README.md`.

## 2026-06-14 — Phase 3b dashboard implemented

- Added a read-only web dashboard (ADR 0009): Flask + waitress, Chart.js (CDN),
  served as a second Docker container from the same image (`python -m app.web`),
  data volume mounted read-only, port 8080.
- Pure query layer `backend/app/queries.py` (summary, background series,
  class breakdown, spikes-by-day, recent spikes) + 6 unit tests.
- Page: summary cards, 24h background line, classification doughnut,
  spikes-per-day stacked bar, recent-spikes table; 30s auto-refresh.
- Fixed time-window queries to wrap `datetime(ts_utc)` so ISO `+00:00` timestamps
  compare correctly against SQLite `datetime('now')`.
- Verified: 16/16 backend tests; all routes + HTML via Flask test client; full
  Docker path (rebuilt image, ran dashboard container against a read-only seeded
  volume, curled `/api/summary` and `/`).
- **Pending**: deploy on the Pi (comes up with the same `docker compose up`).

## 2026-06-14 — Phase 3 backend (ingestion + storage + classify) implemented

- New `backend/` service (ADR 0008): single Python process, Dockerized for the Pi.
- MQTT `sound/#` subscriber (persistent session, QoS 1) → SQLite `spike` /
  `background` tables (WAL, server-side UTC timestamps). `spike.id` links a
  notification to its row; `classification` nullable.
- Telegram bot (long-poll, `requests` only): on each spike sends an inline-keyboard
  notification; one tap writes the category back and edits the message. Categories
  + notify threshold env-configurable; notify-every-spike for now.
- Config via env (`backend/.env`, gitignored; `.env.example` committed).
- Verified: 10/10 unit tests (parse + db); live storage path against the broker
  (synthetic spike + real background message both stored, on_spike fired); Docker
  image builds (arm64) and the container connects to the broker.
- **Verified live**: full notify+classify round-trip — injected spike stored,
  Telegram notification delivered to phone, tapped a category, classification
  ('horn', source telegram + timestamp) written back to the spike row.
- Fixed a Telegram long-poll bug: HTTP read timeout (15s) was shorter than the
  getUpdates long-poll wait (25s), causing a spurious timeout every idle poll.
  Read timeout now = poll timeout + 10s.
- **Pending**: deploy the container on the Pi; DB backup; mosquitto persistence.

## 2026-06-14 — Phase 2 (MQTT + remote config) implemented, awaiting creds

- Added MQTT delivery and remote runtime configuration (ADR 0006, ADR 0007).
- `lib/NodeConfig/`: framework-agnostic runtime config struct with bounds +
  `validateConfig`/`clampConfig`. 4 native unit tests (all pass).
- `lib/SoundDSP/`: added `setConfig()` to `SpikeDetector` and `BackgroundLevel`
  for live reconfiguration without reboot.
- `src/comms.*`: Wi-Fi + PubSubClient transport — non-blocking reconnect with
  backoff, retained Last-Will (`status` online/offline), generic pub/sub, and a
  16-message offline ring buffer flushed on reconnect.
- `src/storage.*`: LittleFS persistence + JSON (de)serialization of NodeConfig.
- `src/main.cpp`: rewired to publish over MQTT (topics per ADR 0007, `v` schema
  field); loads config from flash over compile-time defaults; handles inbound
  `config/set` (overlay → clamp → apply → persist → echo retained `config`).
- `src/secrets.h(.example)`: Wi-Fi/broker credentials, gitignored. A placeholder
  `secrets.h` exists locally so the firmware compiles.
- `config.h`: calibration/background/spike values are now runtime *defaults*;
  added `SCHEMA_VERSION`.
- Verified: `pio test -e native` → **12/12 pass** (8 DSP + 4 config);
  `pio run -e d1_mini` builds clean (RAM 36.7%, Flash 31.4%).
- **Flashed and verified live** against the broker (192.168.88.215:1883):
  retained `status=online` and `config` on connect, `background` at 60 s
  (mean ~34–37 dBA), and a `config/set` round-trip (spike_floor 70→75, offset
  -10.8→-9.9) applied live + persisted + echoed on retained `config`. Restored
  node to documented indoor calibration (-10.8 / floor 70) afterwards.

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
