"""Envelope-derived event metrics (ADR 0011).

Pure functions over a decimated dBA envelope (one value per 1/env_hz seconds),
so they're trivially unit-testable. These describe the *shape* of an event — far
more informative than peak alone for ranking noise nuisance.
"""
from __future__ import annotations

import math
from typing import List


def compute_sel(envelope: List[float], env_hz: int) -> float:
    """Sound Exposure Level: the constant 1-second level with the same energy as
    the whole event. SEL = 10*log10( Σ 10^(L/10) * dt ), with dt = 1/env_hz and a
    1 s reference."""
    dt = 1.0 / env_hz
    energy = sum(10.0 ** (lvl / 10.0) * dt for lvl in envelope)
    return 10.0 * math.log10(energy)


def _peak_index(envelope: List[float]) -> int:
    return max(range(len(envelope)), key=lambda i: envelope[i])


def rise_time(envelope: List[float], env_hz: int) -> float:
    """Seconds from event onset (first sample at 10% of the dynamic range) up to
    the peak — how abruptly the source approaches."""
    dt = 1.0 / env_hz
    peak_idx = _peak_index(envelope)
    lo, hi = min(envelope), envelope[peak_idx]
    threshold = lo + 0.1 * (hi - lo)
    onset_idx = next(i for i, v in enumerate(envelope) if v >= threshold)
    return (peak_idx - onset_idx) * dt


def decay_time(envelope: List[float], env_hz: int) -> float:
    """Seconds from the peak down to the event offset (last sample at 10% of the
    dynamic range) — how slowly the source departs."""
    dt = 1.0 / env_hz
    peak_idx = _peak_index(envelope)
    lo, hi = min(envelope), envelope[peak_idx]
    threshold = lo + 0.1 * (hi - lo)
    offset_idx = max(i for i, v in enumerate(envelope) if v >= threshold)
    return (offset_idx - peak_idx) * dt


def fullwidth_at_baseline(envelope: List[float], baseline_db: float,
                          env_hz: int, threshold_db: float = 10.0) -> float:
    """Seconds the event stays above baseline + threshold_db — the perceived
    duration, unlike the narrow above-detector-threshold figure."""
    dt = 1.0 / env_hz
    level = baseline_db + threshold_db
    idxs = [i for i, v in enumerate(envelope) if v >= level]
    if not idxs:
        return 0.0
    return (idxs[-1] - idxs[0] + 1) * dt
