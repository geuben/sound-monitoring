# Backlog

`[ ]` todo · `[x]` done

## Deployment

- [ ] Deploy on the Pi: `docker compose up -d --build` (ingester + dashboard)
- [ ] Confirm ingestion and dashboard reachable at `http://<pi-ip>:8080`
- [ ] Set up DB backup (cron copy or Litestream)
- [ ] Confirm mosquitto has `persistence true` (survive full broker restart)
- [ ] **Re-calibrate** `DBA_CALIBRATION_OFFSET` at the outdoor mounting spot —
      current value (−10.8) was set on an indoor desk
- [ ] **Re-tune spike thresholds** (`SPIKE_ABSOLUTE_FLOOR_DB`,
      `SPIKE_RELATIVE_THRESHOLD_DB`, `SPIKE_MIN_DURATION_MS`) against real
      outdoor ambient and actual motorcycle pass-bys
- [ ] Assess wind noise / mic wind protection at the deployment spot

## Housing

- [ ] Render STLs in OpenSCAD GUI and slice for PETG/ASA
- [ ] Test-print the mic-port area to check mic fit before committing to the full base
- [ ] Source non-printed BOM: 4 × M3 self-tapping screws, foam windscreen disc,
      UV-rated zip-ties or hose clamp
- [ ] Measure `pole_dia` and `cable_dia` and update `enclosure.scad`

## Firmware

- [ ] Confirm offline-buffer flush against the live broker (force a network drop)
- [ ] OTA firmware updates (ArduinoOTA) — separate from remote config
- [ ] TLS support (port 8883) — deferred until the broker requires it

## Future

- [ ] Auto-classify spikes from the labelled Telegram dataset (ML)
- [ ] Dashboard auth / TLS before exposing beyond the LAN
- [ ] Multi-node support and node provisioning
