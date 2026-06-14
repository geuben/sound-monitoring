import os
import sqlite3
import tempfile

import pytest

from app import queries
from app.db import Db
from app.web import create_app


@pytest.fixture
def app_and_path():
    fd, path = tempfile.mkstemp(suffix=".db")
    os.close(fd)
    Db(path).close()  # create the schema
    yield create_app(path), path
    for ext in ("", "-wal", "-shm"):
        if os.path.exists(path + ext):
            os.unlink(path + ext)


def test_api_degrades_on_db_error(app_and_path, monkeypatch):
    # A transient unreadable DB (e.g. WAL mid-checkpoint) must serve empty, not 500.
    app, _ = app_and_path

    def boom(conn, *a):
        raise sqlite3.DatabaseError("database disk image is malformed")

    monkeypatch.setattr(queries, "summary", boom)
    r = app.test_client().get("/api/summary")
    assert r.status_code == 200
    assert r.get_json() == {}


def test_api_serves_normally(app_and_path):
    app, _ = app_and_path
    r = app.test_client().get("/api/spikes")
    assert r.status_code == 200
    assert r.get_json() == []  # empty DB, but a clean read
