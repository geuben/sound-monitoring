from app.metrics import (
    compute_sel,
    decay_time,
    fullwidth_at_baseline,
    rise_time,
)


def test_compute_sel():
    # Flat 80 dB for exactly 1 s (4 samples at 4 Hz) -> SEL == 80 dB.
    sel = compute_sel([80.0, 80.0, 80.0, 80.0], env_hz=4)
    assert abs(sel - 80.0) < 0.01


def test_rise_time():
    # Ramp up to a peak at index 3, onset (10% of range) at index 1, at 4 Hz.
    rt = rise_time([50.0, 60.0, 70.0, 80.0, 70.0, 60.0], env_hz=4)
    assert abs(rt - 0.5) < 0.01


def test_decay_time():
    # Peak at index 3, falls back to onset level by index 5, at 4 Hz.
    dec = decay_time([50.0, 60.0, 70.0, 80.0, 70.0, 60.0], env_hz=4)
    assert abs(dec - 0.5) < 0.01


def test_fullwidth_at_baseline():
    # baseline 55 + 10 dB = 65 dB threshold -> indices 2..4 exceed it, at 4 Hz.
    w = fullwidth_at_baseline([50.0, 60.0, 70.0, 80.0, 70.0, 60.0],
                              baseline_db=55.0, env_hz=4)
    assert abs(w - 0.75) < 0.01
