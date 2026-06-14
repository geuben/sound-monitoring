# Tasks

Working task tracker. `[ ]` todo, `[~]` in progress, `[x]` done.

## Phase 1 — standalone sensing node
- [x] PlatformIO project scaffold (d1_mini + native test env)
- [x] dBA conversion from SEN0232 analog output
- [x] Rolling background level (EMA baseline + windowed summary)
- [x] Spike detection (level + duration, with hysteresis & min-duration)
- [x] JSON-lines Serial output with MQTT-ready topics
- [x] Host-side unit tests for DSP
- [x] Install PlatformIO on dev machine and run `pio test -e native` (8/8 pass)
- [x] Install Rosetta 2 (ESP8266 xtensa toolchain is x86_64-only on this arm64 Mac)
- [x] Build + flash to the D1 mini (upload at 460800 baud — 921600 timed out)
- [x] Confirm sane dBA readings on real hardware: first background window read
      ~47 dBA mean (42.7–67.7), 1198 samples/60s. Quiet-residential ambient ✓
- [x] **Calibration (first pass, INDOOR DESK)**: set `DBA_CALIBRATION_OFFSET = -10.8`
      from a phone-app reference. Post-cal node mean 37.1 / min 32.7 vs phone 36.2 /
      32.0 (<1 dB). NOTE: done on a quiet indoor desk — provisional only.

## Deployment (outdoor) — MUST redo before trusting field data
The current calibration and spike thresholds were set on an indoor desk. Once the
node is mounted in its real outdoor roadside position, re-do these in situ:
- [ ] **Re-calibrate** `DBA_CALIBRATION_OFFSET` against a phone/SPL reference at the
      deployment spot (different mic exposure, wind, surfaces can shift the offset)
- [ ] **Re-tune spike thresholds** (`SPIKE_ABSOLUTE_FLOOR_DB`,
      `SPIKE_RELATIVE_THRESHOLD_DB`, `SPIKE_MIN_DURATION_MS`) against the real
      outdoor noise floor and actual motorcycle pass-bys — indoor ambient is far
      quieter than a street, so the 70 dB floor will likely need raising
- [ ] Consider wind noise / mic wind protection affecting both baseline and spikes
- [ ] **Field-tune spike thresholds** against real motorcycle pass-bys

## Phase 2 — MQTT delivery (ADR 0007)
- [x] Wi-Fi connection management (auto-reconnect) — `src/comms.*`
- [x] MQTT client (PubSubClient); `publish()` now goes over MQTT
- [x] Topic/QoS/retain scheme + retained Last-Will (`status` online/offline)
- [x] Buffer/queue spikes & reports across brief network drops (16-msg ring)
- [x] Payload schema versioning (`v` field)
- [x] Fill `src/secrets.h`, flash, verify publish against live broker (status/config
      retained, background @60s, sane dBA) — done 2026-06-14
- [ ] Confirm offline-buffer flush behaviour against the live broker (force a drop)
- [ ] TLS support (port 8883 + cert/fingerprint) — deferred; needed if broker requires it

### Remote runtime config (ADR 0006) — so outdoor recalibration needs no laptop
- [x] Runtime `NodeConfig` struct (defaults seeded from `config.h`) — `lib/NodeConfig`
- [x] Persist to flash (LittleFS), load on boot, fall back to defaults — `src/storage.*`
- [x] Subscribe to `config/set`; clamp to safe bounds before apply+save
- [x] Publish current config to retained `config` topic
- [x] DSP `setConfig()` for live apply without reboot
- [x] Native unit tests for config validate/clamp (4 tests)
- [x] Verify a remote `config/set` round-trip against the live broker — clamp,
      live-apply, persist, retained echo all confirmed 2026-06-14
- [ ] OTA firmware updates (ArduinoOTA) for code changes — separate from config

## Phase 3 — backend: ingestion, storage, classify (ADR 0008)
- [x] Python ingester service: MQTT `sound/#` → SQLite (`backend/`)
- [x] SQLite schema (spike + background), server-side UTC timestamps, WAL
- [x] Telegram tap-to-classify (inline buttons → write classification back)
- [x] Dockerized (compose) for the Pi; persistent QoS-1 MQTT session
- [x] Unit tests (parse + db, 10) and live storage path verified against broker
- [x] Telegram bot created; token/chat id in `backend/.env`; notification +
      one-tap classify round-trip verified live (spike→notify→tap→DB) 2026-06-14
- [ ] Deploy on the Pi (`docker compose up -d --build`) and confirm ingestion
- [ ] Set up DB backup (cron copy or Litestream)
- [ ] Check mosquitto has `persistence true` (survive full broker restart)

## Housing — 3D-printed outdoor enclosure (ADR 0010)
- [x] Parametric OpenSCAD model: base + lid + rain cap (`hardware/housing/`)
- [x] Pole mount (spine + groove + strap ears), downward acoustic port, rain hood
- [ ] **Measure parts** and update `[VERIFY]` vars (esp. SEN0232 board + mic)
- [ ] Render STL on a machine with a GUI OpenSCAD session (sandbox can't render)
- [ ] Test-print the mic-port area to check fit, then full print in PETG/ASA
- [ ] Source non-printed BOM (M3 screws, foam windscreen, UV zip-ties)

## Phase 3b — analysis / future
- [x] Dashboard: Flask + Chart.js, read-only SQLite, Docker service on :8080
      (ADR 0009) — verified locally + in-container
- [ ] Deploy dashboard on the Pi (comes up with `docker compose up -d --build`);
      open `http://<pi-ip>:8080`
- [ ] Auto-classify spikes from the labelled dataset (ML) — uses Telegram labels
- [ ] Dashboard auth/TLS if it's ever exposed beyond the LAN
- [ ] Multi-node deployment & node provisioning

## Open questions / decisions to revisit
- Power source for a deployed node (USB vs battery vs solar)?
- Weatherproof enclosure with acoustic transparency for the mic?
- Time sync — do we need RTC/NTP timestamps before MQTT, or is broker
  receive-time good enough?
- Should spikes also carry a rough integrated energy (not just peak) to better
  rank "how loud overall"?
