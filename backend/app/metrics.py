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
