"""SQLite storage for spikes and background readings.

Single connection guarded by a lock so the MQTT thread and the Telegram-poll
thread can share it safely. WAL mode keeps the file readable for live backups.
"""
from __future__ import annotations

import json
import sqlite3
import threading
from datetime import datetime, timezone
from typing import List, Optional

SCHEMA = """
CREATE TABLE IF NOT EXISTS spike (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    node_id      TEXT    NOT NULL,
    eid          TEXT,               -- per-event id, correlates onset<->completion (ADR 0011)
    status       TEXT    NOT NULL DEFAULT 'open',  -- open | complete | incomplete
    ts_utc       TEXT    NOT NULL,   -- server receive time, ISO-8601 UTC
    device_t_ms  INTEGER,            -- node millis() since boot (relative)
    peak_db      REAL,               -- NULL until the completion message arrives
    baseline_db  REAL,
    duration_ms  INTEGER,
    envelope     TEXT,               -- JSON list of dBA samples (ADR 0011)
    env_hz       INTEGER,
    env_t0_ms    INTEGER,
    v            INTEGER,
    classification TEXT,             -- NULL until labelled
    classified_at  TEXT,
    class_source   TEXT
);
CREATE INDEX IF NOT EXISTS idx_spike_ts ON spike(ts_utc);
CREATE INDEX IF NOT EXISTS idx_spike_unclassified ON spike(classification) WHERE classification IS NULL;
CREATE UNIQUE INDEX IF NOT EXISTS idx_spike_eid ON spike(node_id, eid);

CREATE TABLE IF NOT EXISTS background (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    node_id      TEXT    NOT NULL,
    ts_utc       TEXT    NOT NULL,
    device_t_ms  INTEGER,
    mean_db      REAL,
    min_db       REAL,
    max_db       REAL,
    samples      INTEGER,
    window_ms    INTEGER,
    v            INTEGER
);
CREATE INDEX IF NOT EXISTS idx_background_ts ON background(ts_utc);
"""


def _now_iso() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


class Db:
    def __init__(self, path: str):
        # check_same_thread=False because we share one connection across threads;
        # all access is serialized through self._lock.
        self._conn = sqlite3.connect(path, check_same_thread=False)
        self._conn.row_factory = sqlite3.Row
        self._lock = threading.Lock()
        with self._lock:
            self._conn.execute("PRAGMA journal_mode=WAL")
            self._conn.executescript(SCHEMA)
            self._commit()

    def _commit(self) -> None:
        """Commit, then drain the WAL into the main database file.

        The dashboard mounts the data volume read-only. In WAL mode a reader needs
        to write the -shm index to locate committed frames in the -wal; a
        read-only mount can't, so it can only read the DB once the WAL has been
        checkpointed into the main file. Draining after every write keeps the file
        continuously readable by the dashboard (and clean for live backups).
        TRUNCATE may report 'busy' if a read is in flight — harmless; the next
        write drains it, and the dashboard read path retries.
        """
        sqlite3.Connection.commit(self._conn)
        try:
            self._conn.execute("PRAGMA wal_checkpoint(TRUNCATE)")
        except sqlite3.OperationalError:
            pass

    def insert_spike(self, *, node_id: str, peak_db: float,
                     baseline_db: Optional[float], duration_ms: Optional[int],
                     device_t_ms: Optional[int], v: Optional[int],
                     ts_utc: Optional[str] = None) -> int:
        ts = ts_utc or _now_iso()
        with self._lock:
            cur = self._conn.execute(
                "INSERT INTO spike (node_id, ts_utc, device_t_ms, peak_db, "
                "baseline_db, duration_ms, v) VALUES (?,?,?,?,?,?,?)",
                (node_id, ts, device_t_ms, peak_db, baseline_db, duration_ms, v),
            )
            self._commit()
            return cur.lastrowid

    def insert_background(self, *, node_id: str, mean_db: float, min_db: float,
                          max_db: float, samples: int, window_ms: int,
                          device_t_ms: Optional[int], v: Optional[int],
                          ts_utc: Optional[str] = None) -> int:
        ts = ts_utc or _now_iso()
        with self._lock:
            cur = self._conn.execute(
                "INSERT INTO background (node_id, ts_utc, device_t_ms, mean_db, "
                "min_db, max_db, samples, window_ms, v) VALUES (?,?,?,?,?,?,?,?,?)",
                (node_id, ts, device_t_ms, mean_db, min_db, max_db, samples,
                 window_ms, v),
            )
            self._commit()
            return cur.lastrowid

    def insert_open_spike(self, *, node_id: str, eid: str,
                          baseline_db: Optional[float], device_t_ms: Optional[int],
                          v: Optional[int], ts_utc: Optional[str] = None) -> int:
        """Record the onset of an event (ADR 0011): an open row to be completed
        later by the matching completion message."""
        ts = ts_utc or _now_iso()
        with self._lock:
            # OR IGNORE: if the completion already created the row, keep it as-is.
            cur = self._conn.execute(
                "INSERT OR IGNORE INTO spike (node_id, eid, status, ts_utc, "
                "device_t_ms, baseline_db, v) VALUES (?,?,'open',?,?,?,?)",
                (node_id, eid, ts, device_t_ms, baseline_db, v),
            )
            self._commit()
            return cur.lastrowid

    def complete_spike(self, *, node_id: str, eid: str, peak_db: float,
                       baseline_db: Optional[float], duration_ms: Optional[int],
                       envelope: Optional[List[float]], env_hz: Optional[int],
                       env_t0_ms: Optional[int], device_t_ms: Optional[int],
                       v: Optional[int]) -> Optional[int]:
        """Fill in the open row for `eid` from its completion message (ADR 0011)
        and mark it complete. Returns the spike id, or None if no row matched."""
        env_json = json.dumps(envelope) if envelope is not None else None
        with self._lock:
            cur = self._conn.execute(
                "UPDATE spike SET status='complete', peak_db=?, baseline_db=?, "
                "duration_ms=?, envelope=?, env_hz=?, env_t0_ms=? "
                "WHERE node_id=? AND eid=?",
                (peak_db, baseline_db, duration_ms, env_json, env_hz, env_t0_ms,
                 node_id, eid),
            )
            if cur.rowcount == 0:
                # Onset was lost or hasn't arrived: create the row complete.
                self._conn.execute(
                    "INSERT INTO spike (node_id, eid, status, ts_utc, device_t_ms, "
                    "peak_db, baseline_db, duration_ms, envelope, env_hz, env_t0_ms, v) "
                    "VALUES (?,?,'complete',?,?,?,?,?,?,?,?,?)",
                    (node_id, eid, _now_iso(), device_t_ms, peak_db, baseline_db,
                     duration_ms, env_json, env_hz, env_t0_ms, v),
                )
            self._commit()
            row = self._conn.execute(
                "SELECT id FROM spike WHERE node_id=? AND eid=?", (node_id, eid)
            ).fetchone()
            return row["id"] if row else None

    def sweep_stale_open(self, max_age_seconds: int) -> int:
        """Mark open rows older than max_age_seconds as 'incomplete' — their
        completion message never arrived (ADR 0011). Returns how many were swept."""
        with self._lock:
            cur = self._conn.execute(
                "UPDATE spike SET status='incomplete' WHERE status='open' "
                "AND datetime(ts_utc) <= datetime('now', ?)",
                (f"-{int(max_age_seconds)} seconds",),
            )
            self._commit()
            return cur.rowcount

    def count_spikes(self) -> int:
        with self._lock:
            return self._conn.execute("SELECT COUNT(*) FROM spike").fetchone()[0]

    def get_spike_by_eid(self, node_id: str, eid: str) -> Optional[sqlite3.Row]:
        with self._lock:
            cur = self._conn.execute(
                "SELECT * FROM spike WHERE node_id=? AND eid=?", (node_id, eid))
            return cur.fetchone()

    def set_classification(self, spike_id: int, category: str,
                           source: str = "telegram") -> bool:
        """Label a spike. Returns True if the spike exists (row updated)."""
        with self._lock:
            cur = self._conn.execute(
                "UPDATE spike SET classification=?, classified_at=?, class_source=? "
                "WHERE id=?",
                (category, _now_iso(), source, spike_id),
            )
            self._commit()
            return cur.rowcount > 0

    def get_spike(self, spike_id: int) -> Optional[sqlite3.Row]:
        with self._lock:
            cur = self._conn.execute("SELECT * FROM spike WHERE id=?", (spike_id,))
            return cur.fetchone()

    def close(self) -> None:
        with self._lock:
            self._conn.close()
