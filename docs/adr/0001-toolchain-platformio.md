# ADR 0001 — Use PlatformIO + Arduino framework

- Status: Accepted
- Date: 2026-06-14

## Context
We need a reproducible, version-controllable build for an ESP8266 (Wemos D1 mini)
that also lets us unit-test logic off-device. Options: Arduino IDE, raw
esp8266 SDK / ESP-IDF-style, or PlatformIO.

## Decision
Use **PlatformIO** with the **Arduino** framework for ESP8266.

## Rationale
- Declarative, committed build config (`platformio.ini`) — no IDE state to share.
- First-class **native test environment**: the DSP can run as plain C++ on the
  host with Unity, so the noise-analysis logic is tested without hardware.
- Easy dependency pinning (e.g. ArduinoJson) via `lib_deps`.
- Arduino framework keeps the sensor/ADC code simple and portable to other
  Arduino-compatible boards if the hardware changes.

## Consequences
- Contributors install PlatformIO (`pip install platformio`) — not yet present on
  the dev machine (tracked in TASKS.md).
- Logic worth testing must stay framework-agnostic; hence `lib/SoundDSP/` has no
  Arduino includes and time is injected rather than read from `millis()`.
