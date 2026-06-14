# ADR 0006 — Remote runtime configuration over Wi-Fi/MQTT

- Status: Accepted (planned for Phase 2)
- Date: 2026-06-14

## Context
Calibration (`DBA_CALIBRATION_OFFSET`) and spike thresholds
(`SPIKE_ABSOLUTE_FLOOR_DB`, `SPIKE_RELATIVE_THRESHOLD_DB`, `SPIKE_HYSTERESIS_DB`,
`SPIKE_MIN_DURATION_MS`), plus `BASELINE_EMA_ALPHA` and
`BACKGROUND_REPORT_INTERVAL_MS`, are currently compile-time `#define`s in
`src/config.h`. Changing any of them requires a USB re-flash.

These values are inherently **per-location and per-deployment**: calibration must
be redone wherever the node is mounted (mic exposure, wind, surfaces) and the
spike thresholds depend on the local noise floor (see ADR 0003/0004 and the
outdoor redo checklist in TASKS.md). A deployed roadside node won't be physically
accessible, so tuning must be possible remotely.

The DSP is already written to accept these values at runtime: `SpikeDetector`
takes a `SpikeConfig` struct, `BackgroundLevel` takes its parameters as
constructor args, and `adcToDba()` reads the offset from a variable. Only
`src/main.cpp` currently hard-wires them from the `#define`s at startup.

## Decision
In Phase 2, move the tunables from compile-time constants to a **runtime `Config`
struct**, managed over MQTT and persisted on the device:

1. **Defaults**: the `config.h` values become the seed defaults, used on first
   boot or when stored config is missing/corrupt.
2. **Persistence**: store the live `Config` in flash (LittleFS) so it survives
   reboots and power cycles.
3. **Set over MQTT**: subscribe to `sound/<node>/config/set`. Incoming JSON is
   validated (range-checked) before being applied and saved; invalid values are
   rejected and reported, never silently clamped into nonsense.
4. **Observe over MQTT**: publish the current effective config to a **retained**
   topic `sound/<node>/config`, so the running configuration of every node is
   always readable from the broker.
5. **Live apply**: add a `setConfig()` path (or reconstruct the DSP objects) so
   new values take effect without a reboot.
6. **OTA firmware updates** (e.g. ArduinoOTA) as a *separate* capability, for
   shipping code changes — config-over-MQTT handles tuning, OTA handles logic.

## Rationale
- Re-calibrating outdoors becomes "publish a new offset", not "drive out with a
  laptop" — the single biggest operational win given calibration is per-location.
- Reuses the Phase 2 MQTT connection; no extra protocol or web server to maintain.
- Retained config topic gives an authoritative, queryable view of fleet state.
- Validation on ingest protects against bricking behaviour (e.g. a 0 ms report
  interval or an absurd threshold) from a fat-fingered publish.

## Consequences
- `src/main.cpp` refactor: `#define`s → defaults; introduce a `Config` struct,
  LittleFS load/save, MQTT subscribe/validate/apply, retained publish.
- Small DSP addition: `setConfig()` setters (or rebuild) for live reconfiguration.
- Need a documented config JSON schema and sensible min/max bounds per field.
- Flash wear is negligible at human-driven config-change rates, but avoid writing
  on every message — only persist on actual change.

## Alternatives considered
- **OTA-only** (re-flash whole firmware to change a threshold): heavyweight for a
  one-number tweak; kept as a complementary capability for code changes, not the
  primary config path.
- **HTTP config page / captive portal on the device**: useful for first-time
  Wi-Fi provisioning, but a second interface to maintain for runtime tuning when
  MQTT is already present. May still adopt it later for Wi-Fi credential setup.
