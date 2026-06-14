#pragma once
// -----------------------------------------------------------------------------
// Compile-time configuration for the sound monitoring node.
// Tune these to your hardware and environment. Decisions behind the defaults
// are recorded in docs/adr/.
// -----------------------------------------------------------------------------

// ---- Node identity ----------------------------------------------------------
// Used later as the MQTT client id / topic prefix. Keep it short + unique.
#define NODE_ID "node-01"

// ---- Serial ----------------------------------------------------------------
#define SERIAL_BAUD 115200

// ---- Payload schema version (ADR 0007) -------------------------------------
// v2 (ADR 0011): two-phase spike events (onset/completion) carrying an envelope.
#define SCHEMA_VERSION 2

// NOTE: From Phase 2, the calibration, background, and spike values below are the
// compile-time *defaults*. At boot they seed a runtime NodeConfig which can be
// overridden from flash and changed remotely over MQTT (ADR 0006). Sampling rate,
// ADC scale constants, node id and serial baud remain compile-time only.

// ---- ADC -> dBA conversion (see docs/adr/0002-dba-conversion.md) ------------
// Wemos D1 mini A0: 10-bit ADC (0..1023). The board's onboard 220k/100k divider
// scales an external 0..3.2V range into the ESP8266's 0..1.0V ADC.
#define ADC_MAX 1023.0f
// Full-scale voltage at the A0 pin. Nominally 3.2V; varies per board, so this
// is the primary knob for calibration of the voltage reading.
#define ADC_FULLSCALE_VOLTS 3.2f
// DFRobot SEN0232 transfer function: dBA = Vout * 50  (0.6V->30dBA, 2.6V->130dBA)
#define SEN0232_DB_PER_VOLT 50.0f
// Additive calibration offset in dB, applied after conversion. Set by comparing
// against a reference SPL meter / phone app. See docs/adr/0002.
// 2026-06-14: phone reference avg 36.2 / min 32.0 vs raw node mean 47.0 / min 42.7
// => consistent ~-10.8 dB offset (min & avg agree). Max ignored (node catches
// 50ms transients the phone smooths). First-pass calibration.
#define DBA_CALIBRATION_OFFSET -10.8f

// ---- Sampling --------------------------------------------------------------
// The SEN0232 already integrates/weights internally; we poll its analog output.
#define SAMPLE_INTERVAL_MS 50u   // 20 Hz

// ---- Background level reporting (see docs/adr/0003-background-level.md) -----
#define BACKGROUND_REPORT_INTERVAL_MS 60000u  // emit a background summary every 60s
// EMA smoothing factor for the rolling baseline used by the spike detector.
// Smaller = slower/steadier baseline. alpha at 20Hz: ~0.01 => ~5s time constant.
#define BASELINE_EMA_ALPHA 0.01f

// ---- Spike detection (see docs/adr/0004-spike-detection.md) -----------------
// A spike must exceed the baseline by this much...
#define SPIKE_RELATIVE_THRESHOLD_DB 10.0f
// ...AND clear this absolute floor (avoids triggering in very quiet rooms).
#define SPIKE_ABSOLUTE_FLOOR_DB 70.0f
// Hysteresis: how far below the enter-threshold the level must fall to end a spike.
#define SPIKE_HYSTERESIS_DB 3.0f
// Spikes shorter than this are treated as noise and discarded.
#define SPIKE_MIN_DURATION_MS 300u

// ---- High-resolution event capture (see docs/adr/0011) ---------------------
// The onset notification arms once the spike has been active this long, so a
// brief blip doesn't buzz the phone (the event is still ongoing at this point).
#define SPIKE_ARMING_MS 1000u
// A dip below the exit threshold shorter than this doesn't end the event — it
// coalesces an oscillating pass-by into a single event (merge/linger).
#define SPIKE_LINGER_MS 2500u
// After an event ends, keep recording this much "tail" before snapshotting the
// envelope and publishing the completion message.
#define EVENT_POST_ROLL_MS 10000u
