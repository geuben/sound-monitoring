# ADR 0003 — Background level: EMA baseline + windowed summary

- Status: Accepted
- Date: 2026-06-14

## Context
We need a "background sound level" that represents the ambient noise floor, used
both as a reported metric and as the reference the spike detector stands events
out from. Motorcycle pass-bys must not inflate it.

## Decision
`BackgroundLevel` maintains two distinct things:

1. **EMA baseline** — an exponential moving average of dBA, updated every sample
   *except while a spike is active* (frozen during spikes). This is the fast-ish
   reference the spike detector compares against. `BASELINE_EMA_ALPHA = 0.01` at
   20 Hz ≈ a ~5 s time constant.
2. **Windowed summary** — mean/min/max of the *non-spike* samples over each
   `BACKGROUND_REPORT_INTERVAL_MS` (60 s) window, emitted once per window. This
   is the headline "background level" we publish.

## Rationale
- Excluding spike samples from both keeps the noise floor honest — the whole
  point is to separate ambient noise from the motorcycle events.
- Reporting mean+min+max (not just mean) cheaply captures how stable the floor is.
- EMA + windowed-mean are O(1) memory — important on the ESP8266.

## Alternatives considered
- True Leq (energy-averaged) background: more correct acoustically, but the
  SEN0232 output is already a level, and arithmetic-mean-of-levels is good enough
  for a relative pollution metric. Revisit if absolute Leq is needed.
- Percentile (e.g. L90) noise floor: more robust but needs a sample buffer.
  Deferred — see TASKS.md open questions.
