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

## Phase 2 — MQTT delivery
- [ ] Wi-Fi connection management (credentials, reconnect)
- [ ] MQTT client; replace the `publish()` body in `src/main.cpp`
- [ ] Topic/QoS/retain scheme + Last Will & Testament for offline detection
- [ ] Buffer/queue spikes & reports across brief network drops
- [ ] Decide payload schema versioning (add `v` field?)

### Remote runtime config (ADR 0006) — so outdoor recalibration needs no laptop
- [ ] Refactor `config.h` `#define`s into a runtime `Config` struct (defaults = current values)
- [ ] Persist `Config` to flash (LittleFS); load on boot, fall back to defaults
- [ ] Subscribe to `sound/<node>/config/set`; validate (range-check) before apply+save
- [ ] Publish current config to retained topic `sound/<node>/config`
- [ ] Add DSP `setConfig()` (or rebuild) for live apply without reboot
- [ ] OTA firmware updates (ArduinoOTA) for code changes — separate from config

## Phase 3+ — backend / analysis (future)
- [ ] MQTT broker + ingestion (store time series)
- [ ] Dashboard / visualisation of background levels & spikes
- [ ] Per-event classification (is this spike actually a motorcycle?)
- [ ] Multi-node deployment & node provisioning

## Open questions / decisions to revisit
- Power source for a deployed node (USB vs battery vs solar)?
- Weatherproof enclosure with acoustic transparency for the mic?
- Time sync — do we need RTC/NTP timestamps before MQTT, or is broker
  receive-time good enough?
- Should spikes also carry a rough integrated energy (not just peak) to better
  rank "how loud overall"?
