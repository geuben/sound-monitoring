# TDD Plan — ADR 0011 High-Resolution Event Capture

> Implementation plan for [ADR 0011](../adr/0011-high-resolution-event-capture.md).
> Strict RED → COMMIT → GREEN → COMMIT (→ REFACTOR) order, one test per cycle.
> This is the artifact — execute it one cycle at a time with `/tdd-step`.

Scope spans two test targets: **firmware DSP** (Unity, `test/test_dsp/test_main.cpp`,
units in `lib/SoundDSP/`) and **backend** (pytest, `backend/tests/`). Pure helpers
first, then the stateful detector/recorder, then backend parse → storage → metrics
→ query.

---

## Part A — Firmware DSP (native target: `pio test -e native`)

### Cycle 1: Envelope sample encodes to a byte
```
RED      1.1 — Write test `test_env_encode_scales_and_clamps`: envEncode(30.0)==0, envEncode(80.0)==100, and out-of-range (20, 200) clamp to 0/255.
COMMIT   1.2 — "test: env codec encodes dBA to uint8"
GREEN    1.3 — Add lib/SoundDSP/EnvelopeCodec.h: envEncode(float)->uint8_t = clamp(round((dBA-30)*2), 0, 255).
COMMIT   1.4 — "feat: uint8 envelope encode"
```

### Cycle 2: Encoded byte decodes back within a half-step
```
RED      2.1 — Write test `test_env_decode_inverts_encode`: envDecode(envEncode(67.9)) is within 0.25 dB of 67.9.
COMMIT   2.2 — "test: env codec round-trips"
GREEN    2.3 — Add envDecode(uint8_t)->float = 30 + b/2.0f.
COMMIT   2.4 — "feat: uint8 envelope decode"
```

### Cycle 3: Byte array base64-encodes for inline transport
```
RED      3.1 — Write test `test_base64_encodes_bytes`: base64Encode({0x00,0x64,0xFF}) == "AGT/".
COMMIT   3.2 — "test: base64 encode helper"
GREEN    3.3 — Add lib/SoundDSP/Base64.{h,cpp}: minimal base64 encoder (host-friendly std::string).
COMMIT   3.4 — "feat: base64 encoder for envelope payload"
```

### Cycle 4: Recorder max-holds 20 Hz samples into 4 Hz bins
```
RED      4.1 — Write test `test_recorder_maxhold_keeps_loudest_in_bin`: feeding several samples within one 250 ms bin stores only the bin's peak.
COMMIT   4.2 — "test: envelope recorder max-hold decimation"
GREEN    4.3 — Add lib/SoundDSP/EnvelopeRecorder.{h,cpp}: addSample(dBA,nowMs) accumulates per-bin max, flushing one uint8 per 250 ms into a ring buffer.
COMMIT   4.4 — "feat: max-hold 4 Hz envelope recorder"
```

### Cycle 5: Snapshot returns the window around an event with its t0 offset
```
RED      5.1 — Write test `test_recorder_snapshot_returns_window_with_t0`: after feeding a ramp, snapshot(startMs, nowMs) returns samples covering [startMs−10s, nowMs] and env_t0_ms == −10000.
COMMIT   5.2 — "test: recorder snapshot window + t0 offset"
GREEN    5.3 — Implement snapshot(startMs, nowMs, out&): copies ring-buffer bins in range, sets env_hz=4 and env_t0_ms relative to startMs.
COMMIT   5.4 — "feat: envelope window snapshot"
```

### Cycle 6: Snapshot caps an over-long window
```
RED      6.1 — Write test `test_recorder_snapshot_caps_window`: an event longer than the ~120 s cap yields a sample count bounded by the cap.
COMMIT   6.2 — "test: recorder caps window length"
GREEN    6.3 — Clamp the snapshot start so total window ≤ maxWindowMs.
COMMIT   6.4 — "feat: cap envelope window length"
```

### Cycle 7: Detector emits Started once after the arming delay
```
RED      7.1 — Write test `test_detector_emits_started_after_arming`: a sustained over-threshold signal returns SpikeSignal::Started exactly once at ~armingMs, not before.
COMMIT   7.2 — "test: spike onset after arming delay"
GREEN    7.3 — Add armingMs to SpikeConfig and a SpikeSignal enum; update() returns Started once when active duration crosses armingMs.
COMMIT   7.4 — "feat: armed onset signal in SpikeDetector"
```

### Cycle 8: Event ending before arming emits no Started
```
RED      8.1 — Write test `test_detector_no_started_before_arming`: a spike that ends between minDuration and armingMs never returns Started (only Ended).
COMMIT   8.2 — "test: no onset for sub-arming events"
GREEN    8.3 — Gate the Started transition on the armed flag; ensure Ended path is independent of whether Started fired.
COMMIT   8.4 — "feat: decouple onset from completion"
```

### Cycle 9: A dip shorter than the linger gap does not end the event
```
RED      9.1 — Write test `test_detector_dip_within_linger_stays_one_event`: dropping below exit threshold briefly then re-crossing within lingerMs returns no Ended and keeps accumulating peak.
COMMIT   9.2 — "test: merge/linger absorbs brief dip"
GREEN    9.3 — Add lingerMs to SpikeConfig; on sub-exit, enter a lingering state that re-arms to active on re-cross instead of finalizing.
COMMIT   9.4 — "feat: linger state to coalesce a pass-by"
```

### Cycle 10: A dip longer than the linger gap ends the event
```
RED      10.1 — Write test `test_detector_dip_beyond_linger_ends_event`: staying below exit for > lingerMs returns Ended with duration spanning start→exit.
COMMIT   10.2 — "test: linger expiry finalizes event"
GREEN    10.3 — Finalize and return Ended when lingering exceeds lingerMs; fill SpikeEvent (peak, startMs, durationMs, baseline).
COMMIT   10.4 — "feat: finalize event after linger timeout"
```

### Cycle 11: Event ids increment per event
```
RED      11.1 — Write test `test_event_id_increments_sequence`: an EventId helper seeded with a fixed boot nonce yields "<nonce>-1", "<nonce>-2" on successive next() calls.
COMMIT   11.2 — "test: event id sequence"
GREEN    11.3 — Add lib/SoundDSP/EventId.h: holds a nonce, returns nonce + monotonically increasing seq.
COMMIT   11.4 — "feat: per-boot event id generator"
```

---

## Part B — Backend (`pytest backend/tests`)

### Cycle 12: Base64 envelope decodes to a dB list
```
RED      12.1 — Write test `test_decode_envelope_to_db_list`: decode_envelope("AGT/") == [30.0, 80.0, 157.5] (uint8 → dB).
COMMIT   12.2 — "test: backend envelope decode"
GREEN    12.3 — Add decode_envelope(b64) in parse.py: base64-decode then 30 + b/2 per byte.
COMMIT   12.4 — "feat: backend envelope decoder"
```

### Cycle 13: Parser handles the onset message
```
RED      13.1 — Write test `test_parse_spike_onset`: a phase="start" payload parses to dict with kind=spike, phase="start", eid, baseline_db, trigger_db.
COMMIT   13.2 — "test: parse spike onset"
GREEN    13.3 — Branch parse_payload on obj["phase"]; extract onset fields.
COMMIT   13.4 — "feat: parse onset payload"
```

### Cycle 14: Parser handles the completion message
```
RED      14.1 — Write test `test_parse_spike_completion`: a phase="end" payload parses to eid, peak_db, duration_ms, envelope (decoded list), env_hz, env_t0_ms.
COMMIT   14.2 — "test: parse spike completion"
GREEN    14.3 — Add the completion branch, calling decode_envelope.
COMMIT   14.4 — "feat: parse completion payload"
```

### Cycle 15: Onset inserts an open spike row
```
RED      15.1 — Write test `test_insert_open_spike_sets_status_open`: insert_open_spike(eid,…) creates a row with status="open", NULL duration/envelope, queryable by eid.
COMMIT   15.2 — "test: insert open spike"
GREEN    15.3 — Redefine spike table (add eid, status, envelope columns); add insert_open_spike in db.py.
COMMIT   15.4 — "feat: open-spike row on onset"
```

### Cycle 16: Completion fills the matching row by eid
```
RED      16.1 — Write test `test_complete_spike_fills_by_eid`: after an open row, complete_spike(eid, peak, duration, envelope) sets status="complete" and the fields on that row.
COMMIT   16.2 — "test: complete spike by eid"
GREEN    16.3 — Add complete_spike() updating by (node_id, eid).
COMMIT   16.4 — "feat: complete spike on completion message"
```

### Cycle 17: Completion arriving first upserts a row
```
RED      17.1 — Write test `test_completion_before_onset_upserts`: complete_spike for an unknown eid creates a complete row; a later onset for the same eid does not duplicate it.
COMMIT   17.2 — "test: idempotent upsert on eid"
GREEN    17.3 — Make complete_spike INSERT-or-UPDATE on eid, and insert_open_spike a no-op if the eid already exists.
COMMIT   17.4 — "feat: order-independent eid upsert"
```

### Cycle 18: Stale open rows get swept closed
```
RED      18.1 — Write test `test_sweep_closes_stale_open`: an open row older than the cutoff becomes status="incomplete"; a recent open row is untouched.
COMMIT   18.2 — "test: sweep stale-open spikes"
GREEN    18.3 — Add sweep_stale_open(max_age) in db.py setting status="incomplete" for old open rows.
COMMIT   18.4 — "feat: stale-open sweep"
```

### Cycle 19: Compute sound exposure (SEL) from an envelope
```
RED      19.1 — Write test `test_compute_sel`: a known flat envelope yields the expected SEL (10·log10(Σ10^(L/10)·Δt / 1s)).
COMMIT   19.2 — "test: SEL from envelope"
GREEN    19.3 — Add metrics.py compute_sel(envelope, env_hz).
COMMIT   19.4 — "feat: SEL metric"
```

### Cycle 20: Compute rise time
```
RED      20.1 — Write test `test_rise_time`: rise_time = interval from window start (or 10%-of-peak) to peak for a synthetic ramp.
COMMIT   20.2 — "test: rise time"
GREEN    20.3 — Add rise_time(envelope, env_hz, env_t0_ms).
COMMIT   20.4 — "feat: rise-time metric"
```

### Cycle 21: Compute decay time
```
RED      21.1 — Write test `test_decay_time`: decay_time = interval from peak to return-to-baseline for the same synthetic envelope.
COMMIT   21.2 — "test: decay time"
GREEN    21.3 — Add decay_time(...).
COMMIT   21.4 — "feat: decay-time metric"
```

### Cycle 22: Compute full-width at baseline
```
RED      22.1 — Write test `test_fullwidth_at_baseline`: span where the envelope exceeds baseline+threshold matches the synthetic event's true width.
COMMIT   22.2 — "test: full-width at baseline"
GREEN    22.3 — Add fullwidth_at_baseline(envelope, baseline_db, ...).
COMMIT   22.4 — "feat: full-width metric"
```

### Cycle 23: Recent-spikes query exposes envelope + status
```
RED      23.1 — Write test `test_recent_spikes_includes_envelope_and_status`: the dashboard query returns each spike's status and envelope (None for open rows, list for complete).
COMMIT   23.2 — "test: query returns envelope + status"
GREEN    23.3 — Extend the recent-spikes query/row mapping in queries.py to select the new columns.
COMMIT   23.4 — "feat: surface envelope + status to dashboard"
```

---

## Summary

**Files created**
- `lib/SoundDSP/EnvelopeCodec.h`, `lib/SoundDSP/Base64.{h,cpp}`, `lib/SoundDSP/EnvelopeRecorder.{h,cpp}`, `lib/SoundDSP/EventId.h`
- `backend/app/metrics.py`

**Files modified**
- `lib/SoundDSP/SpikeDetector.{h,cpp}` — SpikeSignal enum, `armingMs`/`lingerMs` config, onset/linger state
- `src/config.h` — arming/linger/envelope defaults; `src/main.cpp`, `src/comms.cpp` — wire recorder + two-phase publish, buffer 512→1024 (glue, not unit-tested)
- `lib/NodeConfig/*` — new tunables in the runtime config + clamps
- `backend/app/parse.py`, `backend/app/db.py`, `backend/app/queries.py`, `backend/app/mqtt_ingest.py`, `backend/app/telegram_bot.py` (onset-triggered notify)
- `backend/app/templates/index.html` — Chart.js sparkline (template, not unit-tested)
- `test/test_dsp/test_main.cpp`, `backend/tests/test_parse.py`, `backend/tests/test_db.py`, `backend/tests/test_queries.py`, new `backend/tests/test_metrics.py`

**Preconditions before Cycle 1**
- Existing `test_dsp` SpikeDetector tests must migrate to the new `SpikeSignal` return type — do this migration alongside Cycle 7 (the API change), keeping their assertions intact.
- Backend DB tests already use a temp-file SQLite fixture; the redefined `spike` schema (Cycle 15) applies to fresh test DBs — no migration code needed (dev data disposable).

**Sequencing notes**
- Cycles 1–11 (firmware) and 12–23 (backend) are independent — runnable as two parallel tracks, or do Part B first to validate the data model before touching the device.
- Cycle 7 is the breaking API change (`bool` → `SpikeSignal`); that one cycle migrates the existing detector tests and touches more than just the new test.

**Non-TDD glue** (verified by `/verify` / live round-trip, per ADR 0008 practice, not unit tests): eid boot-nonce randomness, publishing the two messages, the ~10 s post-roll timing in `main.cpp`, MQTT buffer bump, onset-triggered Telegram send, and the dashboard sparkline rendering.
