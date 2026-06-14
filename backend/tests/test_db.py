import json
import os
import tempfile

import pytest

from app.db import Db


@pytest.fixture
def db():
    fd, path = tempfile.mkstemp(suffix=".db")
    os.close(fd)
    d = Db(path)
    yield d
    d.close()
    os.unlink(path)


def test_insert_spike_and_get(db):
    sid = db.insert_spike(node_id="node-01", peak_db=92.4, baseline_db=37.0,
                          duration_ms=2600, device_t_ms=83120, v=1)
    assert sid == 1
    row = db.get_spike(sid)
    assert row["peak_db"] == 92.4
    assert row["classification"] is None
    assert row["ts_utc"]  # server-stamped


def test_insert_open_spike_sets_status_open(db):
    sid = db.insert_open_spike(node_id="node-01", eid="a1b2-7", baseline_db=37.0,
                               device_t_ms=83120, v=2)
    assert sid == 1
    row = db.get_spike_by_eid("node-01", "a1b2-7")
    assert row["status"] == "open"
    assert row["eid"] == "a1b2-7"
    assert row["baseline_db"] == 37.0
    assert row["duration_ms"] is None
    assert row["envelope"] is None


def test_complete_spike_fills_by_eid(db):
    db.insert_open_spike(node_id="node-01", eid="a1b2-7", baseline_db=37.0,
                         device_t_ms=83120, v=2)
    sid = db.complete_spike(node_id="node-01", eid="a1b2-7", peak_db=92.4,
                            baseline_db=37.0, duration_ms=2600,
                            envelope=[30.0, 80.0, 157.5], env_hz=4,
                            env_t0_ms=-10000, device_t_ms=86000, v=2)
    assert sid == 1
    row = db.get_spike_by_eid("node-01", "a1b2-7")
    assert row["status"] == "complete"
    assert row["peak_db"] == 92.4
    assert row["duration_ms"] == 2600
    assert json.loads(row["envelope"]) == [30.0, 80.0, 157.5]
    assert row["env_hz"] == 4


def test_completion_before_onset_upserts(db):
    # Completion arrives first (onset was lost): it must create a complete row.
    sid = db.complete_spike(node_id="node-01", eid="z9-1", peak_db=88.0,
                            baseline_db=40.0, duration_ms=1500,
                            envelope=[60.0, 70.0], env_hz=4, env_t0_ms=-10000,
                            device_t_ms=5000, v=2)
    assert sid == 1
    assert db.get_spike_by_eid("node-01", "z9-1")["status"] == "complete"
    # A late onset for the same eid must not duplicate or revert the row.
    db.insert_open_spike(node_id="node-01", eid="z9-1", baseline_db=40.0,
                         device_t_ms=4000, v=2)
    assert db.count_spikes() == 1
    assert db.get_spike_by_eid("node-01", "z9-1")["status"] == "complete"


def test_classification_roundtrip(db):
    sid = db.insert_spike(node_id="node-01", peak_db=90.0, baseline_db=40.0,
                          duration_ms=1000, device_t_ms=1, v=1)
    assert db.set_classification(sid, "motorbike") is True
    row = db.get_spike(sid)
    assert row["classification"] == "motorbike"
    assert row["class_source"] == "telegram"
    assert row["classified_at"]


def test_sweep_closes_stale_open(db):
    db.insert_open_spike(node_id="node-01", eid="old-1", baseline_db=40.0,
                         device_t_ms=1, v=2, ts_utc="2020-01-01T00:00:00+00:00")
    db.insert_open_spike(node_id="node-01", eid="new-1", baseline_db=40.0,
                         device_t_ms=2, v=2)  # ts_utc = now
    n = db.sweep_stale_open(max_age_seconds=600)
    assert n == 1
    assert db.get_spike_by_eid("node-01", "old-1")["status"] == "incomplete"
    assert db.get_spike_by_eid("node-01", "new-1")["status"] == "open"


def test_classify_missing_spike_returns_false(db):
    assert db.set_classification(999, "car") is False


def test_insert_background(db):
    bid = db.insert_background(node_id="node-01", mean_db=37.1, min_db=32.7,
                              max_db=54.9, samples=1201, window_ms=60000,
                              device_t_ms=60050, v=1)
    assert bid == 1


def test_writes_drain_wal_for_readonly_readers():
    # The dashboard reads over a read-only mount, which can't use the WAL's -shm.
    # Each write must checkpoint the WAL into the main file (truncating -wal) so a
    # read-only reader can always read the DB. (ADR 0011 follow-up.)
    fd, path = tempfile.mkstemp(suffix=".db")
    os.close(fd)
    d = Db(path)
    try:
        d.insert_open_spike(node_id="n", eid="e1", baseline_db=37.0,
                            device_t_ms=1, v=2)
        wal = path + "-wal"
        assert (not os.path.exists(wal)) or os.path.getsize(wal) == 0
    finally:
        d.close()
        for ext in ("", "-wal", "-shm"):
            if os.path.exists(path + ext):
                os.unlink(path + ext)
