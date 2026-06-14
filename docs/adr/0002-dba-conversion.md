# ADR 0002 — Converting the SEN0232 analog output to dBA

- Status: Accepted
- Date: 2026-06-14

## Context
The DFRobot Gravity Sound Level Meter (SEN0232) outputs an analog voltage that
already represents an A-weighted, time-integrated sound level. Per its datasheet
the transfer function is linear: **30–130 dBA maps to 0.6–2.6 V**, i.e.
`dBA = Vout × 50`.

The Wemos D1 mini reads A0 with a 10-bit ADC (0–1023). An onboard 220k/100k
divider scales a 0–3.2 V pin input into the ESP8266's native 0–1.0 V ADC range.
So `Vout = (raw / 1023) × 3.2`.

## Decision
Convert in `src/main.cpp::adcToDba()`:
```
volts = (raw / ADC_MAX) * ADC_FULLSCALE_VOLTS      // ADC_MAX=1023, FULLSCALE=3.2
dBA   = volts * SEN0232_DB_PER_VOLT + DBA_CALIBRATION_OFFSET   // 50 dB/V
```
Average 4 ADC reads per sample to reduce jitter.

## Rationale / caveats
- The ESP8266 ADC full-scale is not exactly 1.0 V and varies per board, and the
  divider tolerance adds error — so the *absolute* reading needs calibration.
  `ADC_FULLSCALE_VOLTS` and `DBA_CALIBRATION_OFFSET` are the two calibration
  knobs, kept in `config.h`.
- Because the SEN0232 already does the acoustic weighting/integration, we do **not**
  attempt RMS/FFT on the MCU — we just sample its slow-moving output.

## Consequences
- Out of the box, *relative* behaviour (spikes vs background) is trustworthy but
  absolute dBA values are approximate until calibrated against a reference meter.
