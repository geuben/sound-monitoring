# ADR 0009 — Dashboard (Phase 3b)

- Status: Accepted
- Date: 2026-06-14

## Context
We want a basic web dashboard to see background levels over time, spike counts,
and the classification breakdown — reading the data the ingester stores.

## Decision
A small **Flask** app (`backend/app/web.py`) served by **waitress**, reading the
same SQLite file **read-only**. Shipped as a **second container from the same
image** (command override `python -m app.web`) in `docker-compose.yml`, with the
data volume mounted `:ro` and port `8080` published.

- Pure query layer in `backend/app/queries.py` (takes a connection, returns
  dicts) → unit-testable; thin JSON routes in `web.py` wrap it.
- Single server-rendered page + **Chart.js (CDN)**: summary cards, 24h background
  line, classification doughnut, spikes-per-day stacked bar, recent-spikes table.
  Auto-refreshes every 30 s.
- Time-window queries wrap the column in `datetime(ts_utc)` so the stored ISO
  timestamps (with `+00:00`) compare correctly against SQLite's `datetime('now')`.

## Rationale
- Reuses the existing image/volume — no new build, no schema duplication.
- Read-only access means the dashboard can never corrupt the dataset.
- Flask + Chart.js is the minimal stack for a personal LAN dashboard; waitress
  avoids the Flask dev-server-in-prod smell.

## Consequences
- Chart.js loads from a CDN, so the *viewing browser* needs internet (fine for a
  phone/laptop; vendor it locally later if offline viewing is wanted).
- Dashboard is unauthenticated and LAN-only (bound on the Pi). Add auth/TLS before
  ever exposing it beyond the LAN.

## Alternatives considered
- **Grafana + a SQLite datasource / exporter**: far more powerful, but heavy to
  run and configure on a Pi for what is currently a handful of charts. Revisit if
  analytics grow (or if we move to a time-series DB per ADR 0008).
- **Serve from the ingester process**: avoids a second container but couples the
  network-facing web server to the data writer; separate read-only service is
  cleaner and safer.
