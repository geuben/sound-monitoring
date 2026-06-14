# ADR 0008 — Phase 3 backend: ingestion, storage, and tap-to-classify

- Status: Accepted
- Date: 2026-06-14

## Context
Phase 3 turns the MQTT stream into (1) stored data for analytics and (2) a way to
label spikes by type (motorbike / car / siren / …) from a phone, so we can build a
classified dataset of noise events.

## Decision

### Topology
A single always-on **Python service** running as a **Docker container on the
Raspberry Pi** that hosts the mosquitto broker. It does three jobs in one process:
subscribe to MQTT, write to SQLite, and run a Telegram classifier. Lives in this
repo under `backend/` (monorepo — firmware + backend evolve together).

### Storage — SQLite
Two tables, `spike` and `background` (schema in `backend/app/db.py`). Chosen for
zero-ops and trivial file backups (WAL mode; copy the file or use Litestream).
- **Timestamps are server receive time (UTC)**: the node only has `millis()` since
  boot, no wall clock. The ingester stamps `ts_utc` on arrival — fine on a LAN.
  (Adding NTP to the firmware later would give absolute device time; not needed now.)
- `spike.classification` is **nullable** — most spikes are never labelled; labels
  are a best-effort training set. The autoincrement `spike.id` links a notification
  back to its row.

### Push + classification — Telegram bot
- **Telegram** chosen over ntfy/Pushover: inline keyboard supports many category
  buttons (vs ntfy's 3-action cap), one tap labels the spike, and it reaches the
  phone anywhere without exposing the LAN.
- **Long-polling** (`getUpdates`), not webhooks: no inbound port / TLS / public
  endpoint needed — works behind the Pi's NAT. Dependency-light (`requests`).
- Flow: spike stored (id=N) → notification with category buttons (callback_data
  `cls:N:<cat>`) → tap → `UPDATE spike SET classification` → message edited to show
  the label. Idempotent, so a service restart mid-classification is safe.

### Reliability
Ingester subscribes with a **persistent session + QoS 1** (`clean_session=false`,
stable client id) so the broker queues messages while the container restarts.
(Surviving a full *broker* restart additionally needs mosquitto `persistence true`.)
The firmware's offline buffer already covers device→broker drops.

### Notification volume
Start by notifying on **every** spike (`NOTIFY_MIN_PEAK_DB=0`); watch the
real-world rate and raise the threshold if it's noisy. All spikes are stored
regardless of whether they notify.

## Consequences
- Config via env vars (`backend/.env`, gitignored; `.env.example` committed).
  Telegram token/chat id required for the classify feature; without them the
  service still ingests and stores.
- Categories are env-configurable (`CATEGORIES=`), default
  `motorbike,car,truck_bus,siren,horn,other`.
- No at-least-once end-to-end guarantee for events (device publishes QoS 0); the
  firmware buffer + QoS 1 subscription cover common cases, acceptable for a trend
  dataset.
- A future analytics/dashboard layer (Phase 3b) reads the same SQLite file.

## Alternatives considered
- **Time-series DB** (InfluxDB/Timescale): better for high-rate metrics + Grafana,
  but heavier to run/back up on a Pi. SQLite is enough at ≤1 msg/s; revisit if the
  data outgrows it.
- **ntfy / Pushover**: simpler push, but weaker multi-category one-tap UX.
- **Separate ingester + notifier services**: cleaner isolation, but the
  store↔classify write-back is simplest in one process.
