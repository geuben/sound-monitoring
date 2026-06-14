import json

from app.parse import (
    KIND_BACKGROUND,
    KIND_SPIKE,
    build_callback_data,
    decode_envelope,
    kind_for_topic,
    parse_callback_data,
    parse_payload,
)


def test_kind_for_topic():
    assert kind_for_topic("sound/node-01/spike") == KIND_SPIKE
    assert kind_for_topic("sound/node-01/background") == KIND_BACKGROUND
    assert kind_for_topic("sound/node-01/status") is None
    assert kind_for_topic("sound/node-01/config/set") is None


def test_parse_spike_completion():
    payload = json.dumps({"v": 2, "node": "node-01", "type": "spike",
                          "phase": "end", "t_ms": 86000, "eid": "a1b2-7",
                          "peak_db": 92.4, "baseline_db": 37.0, "duration_ms": 2600,
                          "env": "AGT/", "env_hz": 4, "env_t0_ms": -10000})
    p = parse_payload("sound/node-01/spike", payload)
    assert p["kind"] == KIND_SPIKE
    assert p["phase"] == "end"
    assert p["eid"] == "a1b2-7"
    assert p["peak_db"] == 92.4
    assert p["duration_ms"] == 2600
    assert p["envelope"] == [30.0, 80.0, 157.5]
    assert p["env_hz"] == 4
    assert p["env_t0_ms"] == -10000


def test_parse_spike_onset():
    payload = json.dumps({"v": 2, "node": "node-01", "type": "spike",
                          "phase": "start", "t_ms": 83120, "eid": "a1b2-7",
                          "baseline_db": 37.0, "trigger_db": 71.5})
    p = parse_payload("sound/node-01/spike", payload)
    assert p["kind"] == KIND_SPIKE
    assert p["phase"] == "start"
    assert p["eid"] == "a1b2-7"
    assert p["baseline_db"] == 37.0
    assert p["trigger_db"] == 71.5
    assert p["device_t_ms"] == 83120


def test_parse_background_payload():
    payload = json.dumps({"v": 1, "node": "node-01", "type": "background",
                          "t_ms": 60050, "mean_db": 37.1, "min_db": 32.7,
                          "max_db": 54.9, "samples": 1201, "window_ms": 60000})
    p = parse_payload("sound/node-01/background", payload)
    assert p["kind"] == KIND_BACKGROUND
    assert p["mean_db"] == 37.1
    assert p["samples"] == 1201


def test_parse_rejects_bad_input():
    assert parse_payload("sound/node-01/status", "online") is None
    assert parse_payload("sound/node-01/spike", "not json") is None
    assert parse_payload("sound/node-01/spike", json.dumps({"node": "n"})) is None  # missing fields
    assert parse_payload("sound/node-01/spike", json.dumps({"peak_db": 90})) is None  # no node


def test_decode_envelope_to_db_list():
    # base64 of bytes [0x00, 0x64, 0xFF] -> 30, 80, 157.5 dB (30 + b/2)
    assert decode_envelope("AGT/") == [30.0, 80.0, 157.5]


def test_callback_data_roundtrip():
    data = build_callback_data(123, "motorbike")
    assert parse_callback_data(data) == (123, "motorbike")


def test_parse_callback_data_invalid():
    assert parse_callback_data("garbage") is None
    assert parse_callback_data("cls:abc:car") is None
    assert parse_callback_data("other:1:car") is None
    assert parse_callback_data("cls:1:") is None
