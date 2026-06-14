# ADR 0005 — Phase 1 output: JSON lines over Serial, MQTT-shaped

- Status: Accepted
- Date: 2026-06-14

## Context
Phase 1 has no network. We still want output that (a) is easy to read/debug now
and (b) makes the Phase 2 MQTT migration trivial.

## Decision
Emit one record per line as `<topic> <json>` on Serial:

- Topics mirror the planned MQTT layout: `sound/<node>/background`,
  `sound/<node>/spike`.
- Payloads are JSON objects (built with ArduinoJson), each carrying `node`,
  `type`, a `t_ms` device timestamp, and the metric fields.
- A single `publish(topic, payload)` function is the only output path. Phase 2
  replaces its body with `mqttClient.publish(topic, payload)` — nothing else in
  the firmware changes.

## Rationale
- JSON is self-describing and trivial to parse for quick host-side tooling now.
- Putting the topic on the line means a dumb serial-to-MQTT bridge could be
  written in a few lines if we ever want it before native MQTT.
- Centralising on `publish()` keeps the MQTT seam to a single function.

## Consequences
- JSON on an ESP8266 costs some RAM/CPU; fine at our ≤1 msg/sec rate.
- Device timestamps are `millis()` since boot (no wall clock yet). Wall-clock
  time / NTP is an open question for Phase 2 (TASKS.md).
- Payload schema is currently unversioned; adding a `v` field is noted for Phase 2.
