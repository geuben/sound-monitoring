# sound-monitoring

Remote sensing node for measuring **noise pollution from motorcycles**. It reports
a rolling **background sound level** and detects **loud spikes** (level + duration).

This repo currently contains **Phase 1: the standalone sensing node**. MQTT
delivery is Phase 2 (see [docs/TASKS.md](docs/TASKS.md)).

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

## Build & flash

This is a [PlatformIO](https://platformio.org/) project.

```bash
pip3 install platformio        # if not already installed
pio run                        # build firmware
pio run -t upload              # flash the D1 mini
pio device monitor             # watch output (115200 baud)
pio test -e native             # run host-side DSP unit tests
```

## Output format (Phase 1)

One line per message: `<topic> <json>`. The topics mirror the future MQTT topics,
so the Phase 2 bridge is a drop-in. Examples:

```
sound/node-01/background {"node":"node-01","type":"background","t_ms":60050,"mean_db":48.3,"min_db":44.1,"max_db":58.0,"samples":1180,"window_ms":60000}
sound/node-01/spike {"node":"node-01","type":"spike","t_ms":83120,"peak_db":92.4,"baseline_db":48.5,"duration_ms":2600}
```

- **background** — emitted every 60 s; mean/min/max of the quiet noise floor
  (spike samples excluded).
- **spike** — emitted when a transient loud event ends; carries its peak level,
  the baseline it stood out from, and how long it lasted.

## Project layout

```
platformio.ini          build config (d1_mini + native test env)
src/
  config.h              all tunable constants (calibration, thresholds)
  main.cpp              Arduino glue: ADC read, JSON output, publish() seam
lib/SoundDSP/           framework-agnostic DSP (unit-tested on host)
  BackgroundLevel.*     rolling baseline + windowed background summary
  SpikeDetector.*       transient loud-event detection
test/test_dsp/          Unity unit tests for the DSP
docs/                   PROGRESS, TASKS, and ADRs
```

## Calibration

Defaults are nominal. To calibrate, compare `mean_db` against a reference SPL
meter (or a phone app) in a steady environment and adjust `DBA_CALIBRATION_OFFSET`
(and, if needed, `ADC_FULLSCALE_VOLTS`) in [src/config.h](src/config.h). See
[ADR 0002](docs/adr/0002-dba-conversion.md).
