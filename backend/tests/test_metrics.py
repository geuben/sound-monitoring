from app.metrics import compute_sel


def test_compute_sel():
    # Flat 80 dB for exactly 1 s (4 samples at 4 Hz) -> SEL == 80 dB.
    sel = compute_sel([80.0, 80.0, 80.0, 80.0], env_hz=4)
    assert abs(sel - 80.0) < 0.01
