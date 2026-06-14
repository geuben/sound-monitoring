# sound-monitoring backend (Phase 3)

Ingestion + storage + tap-to-classify for the sound-monitoring node. A single
Python service (Dockerized, runs on the Raspberry Pi alongside the MQTT broker):

- subscribes to `sound/#` on MQTT
- stores `spike` and `background` messages in SQLite
- on each spike, sends a **Telegram** notification with category buttons; one tap
  writes the classification back to the spike's row

See [../docs/adr/0008-backend-ingestion.md](../docs/adr/0008-backend-ingestion.md).

## Setup

1. **Telegram bot**: message [@BotFather](https://t.me/BotFather) → `/newbot` →
   copy the token. Get your chat id from [@userinfobot](https://t.me/userinfobot).
2. **Config**:
   ```bash
   cp .env.example .env   # then edit .env (gitignored)
   ```
   Fill `MQTT_*`, `TELEGRAM_TOKEN`, `TELEGRAM_CHAT_ID`. Without the Telegram values
   the service still ingests and stores — it just won't notify.

## Run (Docker, on the Pi)

```bash
docker compose up -d --build
docker compose logs -f
```
This starts two containers from one image: **ingester** (MQTT → SQLite +
Telegram) and **dashboard** (read-only web UI on **http://<pi-ip>:8080**).
The SQLite DB is written to `./data/sound.db` on the host — back up that directory.

## Dashboard

A read-only Flask + Chart.js page (ADR 0009) showing summary cards, the 24h
background level, the spike classification breakdown, spikes-per-day, and a recent
spikes table (auto-refreshes every 30 s). Run standalone for development:

```bash
DB_PATH=./data/sound.db WEB_PORT=8080 python -m app.web   # http://localhost:8080
```
It's unauthenticated and intended for the LAN — add auth/TLS before exposing it.

## Run (locally, for development)

```bash
pip install -r requirements.txt
MQTT_HOST=192.168.88.215 MQTT_USER=mqtt MQTT_PASS=... \
  DB_PATH=./data/sound.db python -m app.main
pytest -q     # unit tests (parsing + db)
```

## Configuration (env)

| Var | Default | Notes |
|-----|---------|-------|
| `MQTT_HOST` / `MQTT_PORT` | `192.168.88.215` / `1883` | broker |
| `MQTT_USER` / `MQTT_PASS` | — | broker auth (optional) |
| `TOPIC_PREFIX` | `sound` | subscribes to `<prefix>/#` |
| `DB_PATH` | `/data/sound.db` | SQLite file (mounted volume) |
| `TELEGRAM_TOKEN` / `TELEGRAM_CHAT_ID` | — | enables classify feature |
| `CATEGORIES` | `motorbike,car,truck_bus,siren,horn,other` | button labels |
| `BUTTONS_PER_ROW` | `3` | keyboard layout |
| `NOTIFY_MIN_PEAK_DB` | `0` | only notify above this peak (0 = every spike) |

## Schema

`spike(id, node_id, ts_utc, device_t_ms, peak_db, baseline_db, duration_ms, v,
classification, classified_at, class_source)` — `classification` is NULL until
labelled via Telegram.

`background(id, node_id, ts_utc, device_t_ms, mean_db, min_db, max_db, samples,
window_ms, v)`.

Timestamps (`ts_utc`) are **server receive time** — the node has no wall clock.

## Example queries

```sql
-- spikes per day
SELECT date(ts_utc) d, COUNT(*) FROM spike GROUP BY d ORDER BY d;
-- classified breakdown
SELECT classification, COUNT(*) FROM spike GROUP BY classification;
-- loudest unclassified events to chase up
SELECT id, ts_utc, peak_db FROM spike WHERE classification IS NULL
  ORDER BY peak_db DESC LIMIT 20;
```
