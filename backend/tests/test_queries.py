import os
import sqlite3
import tempfile

import pytest

from app.db import Db
from app import queries


@pytest.fixture
def conn():
    fd, path = tempfile.mkstemp(suffix=".db")
    os.close(fd)
    db = Db(path)
    # 3 background readings, 4 spikes (2 classified).
    for mean in (35.0, 36.0, 37.0):
        db.insert_background(node_id="node-01", mean_db=mean, min_db=mean - 3,
                             max_db=mean + 10, samples=1200, window_ms=60000,
                             device_t_ms=1, v=1)
    ids = [db.insert_spike(node_id="node-01", peak_db=p, baseline_db=37.0,
                           duration_ms=1500, device_t_ms=1, v=1)
           for p in (88.0, 91.0, 80.0, 95.0)]
    db.set_classification(ids[0], "motorbike")
    db.set_classification(ids[1], "car")
    db.close()

    c = sqlite3.connect(path)
    c.row_factory = sqlite3.Row
    yield c
    c.close()
    os.unlink(path)


def test_summary(conn):
    s = queries.summary(conn)
    assert s["total_spikes"] == 4
    assert s["classified"] == 2
    assert s["unclassified"] == 2
    assert s["spikes_24h"] == 4  # all inserted just now
    assert s["last_background"]["mean_db"] == 37.0
    assert s["last_spike"] is not None


def test_background_series(conn):
    series = queries.background_series(conn, hours=24)
    assert len(series) == 3
    assert series[0]["mean_db"] == 35.0  # ordered ascending by ts


def test_class_breakdown(conn):
    cb = {r["label"]: r["count"] for r in queries.class_breakdown(conn)}
    assert cb["motorbike"] == 1
    assert cb["car"] == 1
    assert cb["unclassified"] == 2


def test_spikes_by_day(conn):
    rows = queries.spikes_by_day(conn, days=14)
    total = sum(r["count"] for r in rows)
    assert total == 4
    assert all("day" in r and "label" in r for r in rows)


def test_recent_spikes(conn):
    rows = queries.recent_spikes(conn, limit=50)
    assert len(rows) == 4
    # most recent first; ids ascending by insert so last id should lead
    assert rows[0]["id"] >= rows[-1]["id"]


def test_recent_spikes_includes_envelope_and_status():
    fd, path = tempfile.mkstemp(suffix=".db")
    os.close(fd)
    db = Db(path)
    db.insert_open_spike(node_id="node-01", eid="o-1", baseline_db=37.0,
                         device_t_ms=1, v=2)
    db.complete_spike(node_id="node-01", eid="c-1", peak_db=90.0, baseline_db=37.0,
                      duration_ms=1500, envelope=[60.0, 70.0, 65.0], env_hz=4,
                      env_t0_ms=-10000, device_t_ms=2, v=2)
    db.close()
    c = sqlite3.connect(path)
    c.row_factory = sqlite3.Row
    try:
        rows = {r["status"]: r for r in queries.recent_spikes(c)}
        assert rows["open"]["envelope"] is None
        assert rows["complete"]["envelope"] == [60.0, 70.0, 65.0]
    finally:
        c.close()
        os.unlink(path)


def test_empty_db():
    fd, path = tempfile.mkstemp(suffix=".db")
    os.close(fd)
    Db(path).close()
    c = sqlite3.connect(path)
    c.row_factory = sqlite3.Row
    try:
        s = queries.summary(c)
        assert s["total_spikes"] == 0
        assert s["last_background"] is None
        assert queries.background_series(c) == []
    finally:
        c.close()
        os.unlink(path)
