# sound-monitoring

Roadside noise-pollution monitor. A D1 mini (ESP8266) + SEN0232 microphone measures
ambient dBA continuously, detects loud spikes (motorcycles, sirens, horns), and
publishes over MQTT. A Raspberry Pi backend ingests the stream into SQLite, sends
**Telegram** notifications for each spike so you can tap to classify it, and serves
a **web dashboard** with 24 h trends and classification breakdowns.

## Architecture

```mermaid
flowchart LR
    mic["SEN0232\nmicrophone"] --> node["D1 mini\nESP8266"]
    node -->|"MQTT sound/#\nWi-Fi · QoS 1"| broker["Mosquitto\nRaspberry Pi"]
    broker --> ingester["ingester\nPython · Docker"]
    ingester --> db[("SQLite\nsound.db")]
    db --> dashboard["dashboard\nFlask · :8080"]
    ingester -->|spike notify| tg["Telegram bot"]
    tg -->|classify tap| ingester
    dashboard --> browser["browser"]
    tg --> phone["phone"]
```

## Hardware

| Part | Notes |
|------|-------|
| Wemos D1 mini (ESP8266) | `/dev/tty.usbserial-2120` on the dev machine |
| DFRobot Gravity Sound Level Meter (SEN0232) | analog output, 30–130 dBA → 0.6–2.6 V |

### Wiring

| SEN0232 | Wemos D1 mini |
|---------|---------------|
| VCC     | 3V3 (or 5V — the board tolerates both) |
| GND     | GND           |
| AOUT    | A0            |

The D1 mini's onboard 220k/100k divider scales the 0–3.2 V input into the
ESP8266's 0–1.0 V ADC. The SEN0232's max output (2.6 V) sits comfortably in range.

## Configure & build

This is a [PlatformIO](https://platformio.org/) project. First set credentials:

```bash
cp src/secrets.h.example src/secrets.h   # then edit src/secrets.h (gitignored)
```
Fill in your Wi-Fi SSID/password and MQTT broker host/port (and username/password
if the broker needs them). TLS is not yet supported — use a plain-TCP listener
(port 1883) for now.

```bash
pip3 install platformio        # if not already installed
pio test -e native             # run host-side unit tests (DSP + config)
pio run                        # build firmware
pio run -t upload              # flash the D1 mini
pio device monitor             # watch boot/diagnostic output (115200 baud)
```

## MQTT topics (ADR 0007)

All under `sound/<node>` (node id = `NODE_ID`). Payloads are JSON with a schema
version `v`.

| Topic | Retained | Description |
|-------|----------|-------------|
| `sound/<node>/background` | no  | every 60 s: mean/min/max noise floor (spikes excluded) |
| `sound/<node>/spike`      | no  | one per spike: peak level, baseline, duration |
| `sound/<node>/status`     | yes | `online` / `offline` (Last-Will) |
| `sound/<node>/config`     | yes | current effective config |
| `sound/<node>/config/set` | —   | publish here to change config remotely |

```
sound/node-01/background {"v":1,"node":"node-01","type":"background","mean_db":37.1,"min_db":32.7,"max_db":54.9,"samples":1201,"window_ms":60000}
sound/node-01/spike {"v":1,"node":"node-01","type":"spike","peak_db":92.4,"baseline_db":37.0,"duration_ms":2600}
```

## Remote configuration (ADR 0006)

Publish a partial JSON object to `sound/<node>/config/set`; recognised fields are
clamped to safe bounds, applied live (no reboot), persisted to flash, and echoed
on the retained `config` topic. Example — recalibrate and raise the spike floor:

```bash
mosquitto_pub -h <broker> -t sound/node-01/config/set \
  -m '{"cal_offset_db":-9.5,"spike_floor_db":80}'
```

Configurable fields: `cal_offset_db`, `adc_fullscale_v`, `ema_alpha`, `report_ms`,
`spike_rel_db`, `spike_floor_db`, `spike_hyst_db`, `spike_min_ms`. Compile-time
defaults are in [src/config.h](src/config.h).

## Project layout

```
platformio.ini          build config (d1_mini + native test env)
src/
  config.h              compile-time defaults + non-tunable constants
  secrets.h(.example)   Wi-Fi / MQTT credentials (secrets.h is gitignored)
  main.cpp              sensing pipeline + MQTT wiring + config handling
  comms.*               Wi-Fi + MQTT transport (reconnect, LWT, offline buffer)
  storage.*             LittleFS persistence + config JSON (de)serialization
lib/SoundDSP/           framework-agnostic DSP (unit-tested on host)
  BackgroundLevel.*     rolling baseline + windowed background summary
  SpikeDetector.*       transient loud-event detection
lib/NodeConfig/         runtime config struct + bounds/validation (unit-tested)
test/                   Unity unit tests (test_dsp, test_config)
backend/                Python ingester + dashboard (Docker, runs on the Pi)
hardware/housing/       parametric OpenSCAD enclosure (pole-mounted, rain-exposed)
docs/                   ADRs and progress log
```

## Calibration

Compare `mean_db` against a reference SPL meter (or phone app) in a steady
environment and set `cal_offset_db` — either via `config/set` over MQTT (no
re-flash) or as the `DBA_CALIBRATION_OFFSET` default in
[src/config.h](src/config.h). See [ADR 0002](docs/adr/0002-dba-conversion.md).
Note the current offset (−10.8) was set indoors and must be redone outdoors.
