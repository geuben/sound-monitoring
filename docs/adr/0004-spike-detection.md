# ADR 0004 — Spike detection algorithm

- Status: Accepted
- Date: 2026-06-14

## Context
A "spike" is a transient loud event we care about — primarily a motorcycle
passing. We want to report its **peak level** and **duration**. The detector must
work across quiet and busy environments and not fire on small fluctuations.

## Decision
`SpikeDetector` is a simple state machine with thresholding + hysteresis:

- **Enter** a spike when `dBA ≥ max(absoluteFloorDb, baseline + relativeThresholdDb)`.
  - `relativeThresholdDb = 10` — must stand 10 dB above ambient.
  - `absoluteFloorDb = 70` — and be genuinely loud, so a quiet room's small
    bumps don't count.
- While spiking, track the **peak** dBA.
- **Exit** when `dBA < enterThreshold(startBaseline) − hysteresisDb`
  (`hysteresisDb = 3`), anchoring the exit threshold to the baseline captured at
  spike *start* so a drifting baseline can't strand us in a permanent spike.
- On exit, emit the event only if `duration ≥ minDurationMs` (300 ms), discarding
  brief blips.

Time is passed in (`nowMs`) rather than read from `millis()`, keeping the class
pure and unit-testable.

## Rationale
- Relative-AND-absolute gating adapts to both quiet residential streets and noisy
  arterials while avoiding false positives.
- Hysteresis prevents rapid on/off chatter at the threshold edge.
- Min-duration filters electrical/acoustic transients shorter than a real pass-by.

## Consequences / to revisit
- All four parameters are first-guess defaults in `config.h`; they need
  field-tuning against recorded motorcycle pass-bys (TASKS.md).
- Currently reports peak + duration only. Integrated energy per event was
  considered for better "overall loudness" ranking — deferred (TASKS.md).
- Very long continuous loud periods produce one long spike; if that's undesirable
  we may later add a max-duration split.
