# ADR 0007 — MQTT transport: topics, QoS, LWT, schema

- Status: Accepted
- Date: 2026-06-14

## Context
Phase 2 delivers data over MQTT and accepts remote configuration (ADR 0006). We
need a topic layout, delivery guarantees, offline/online visibility, and a payload
contract that the future backend can rely on.

## Decision

### Library
**knolleary/PubSubClient** on `ESP8266WiFi` (plain `WiFiClient`). Simple,
synchronous, ubiquitous, low RAM. Buffer raised to 512 bytes for the retained
config payload.

### Topics (prefix `sound/<node>`, node id from `NODE_ID`)
| Topic | Dir | Retained | Purpose |
|-------|-----|----------|---------|
| `sound/<node>/background` | pub | no  | periodic background summary |
| `sound/<node>/spike`      | pub | no  | one message per detected spike |
| `sound/<node>/status`     | pub | yes | `online` / `offline` (LWT) |
| `sound/<node>/config`     | pub | yes | current effective config |
| `sound/<node>/config/set` | sub | —   | inbound partial config updates |

### Delivery / QoS
PubSubClient publishes **QoS 0 only**. Rather than depend on broker QoS we add a
**bounded in-RAM offline buffer** (16 messages, drop-oldest) in `Comms`:
background and spike messages are queued while disconnected and flushed on
reconnect. Status/config are *not* queued — they are state, re-asserted fresh on
every connect.

### Liveness
A **retained Last-Will** publishes `offline` to `status` if the broker loses the
node; on each successful connect the node publishes `online` (retained). So the
broker always reflects current node liveness.

### Config over MQTT (ADR 0006)
- On connect: subscribe to `config/set`, publish current config (retained) to
  `config`.
- `config/set` accepts a **partial** JSON object; recognised fields overlay the
  current config, the result is **clamped to safe bounds** (NodeConfig), applied
  live to the DSP, persisted to flash, and echoed back on `config`.

### Payload schema
Every payload is a JSON object carrying `v` (schema version, currently 1) and
`node`. Reconnect/backoff is non-blocking (1s→30s exponential).

## Consequences
- No at-least-once guarantee for events; the offline buffer covers brief drops but
  a long outage past 16 messages loses the oldest. Acceptable for a pollution
  *trend* metric; revisit if exact event counts become critical.
- **TLS is not implemented** (port 1883 plain TCP). Deferred — see TASKS.md.
- Wi-Fi credentials and broker details live in `src/secrets.h` (gitignored;
  template in `src/secrets.h.example`).
