"""Read-only analytics queries over the SQLite store.

Each function takes a sqlite3.Connection and returns plain dicts/lists, so they're
straightforward to unit-test against a temp DB and to serialize as JSON.
"""
from __future__ import annotations

import json
import sqlite3
from typing import List


def open_readonly(path: str) -> sqlite3.Connection:
    """Open the DB read-only so the dashboard can never modify it."""
    conn = sqlite3.connect(f"file:{path}?mode=ro", uri=True)
    conn.row_factory = sqlite3.Row
    return conn


def summary(conn: sqlite3.Connection) -> dict:
    def scalar(sql: str, *args):
        return conn.execute(sql, args).fetchone()[0]

    total_spikes = scalar("SELECT COUNT(*) FROM spike")
    spikes_24h = scalar(
        "SELECT COUNT(*) FROM spike WHERE datetime(ts_utc) >= datetime('now','-1 day')")
    classified = scalar(
        "SELECT COUNT(*) FROM spike WHERE classification IS NOT NULL")
    last_bg = conn.execute(
        "SELECT ts_utc, mean_db FROM background ORDER BY ts_utc DESC LIMIT 1"
    ).fetchone()
    last_spike = conn.execute(
        "SELECT ts_utc, peak_db FROM spike ORDER BY ts_utc DESC LIMIT 1"
    ).fetchone()
    return {
        "total_spikes": total_spikes,
        "spikes_24h": spikes_24h,
        "classified": classified,
        "unclassified": total_spikes - classified,
        "last_background": dict(last_bg) if last_bg else None,
        "last_spike": dict(last_spike) if last_spike else None,
    }


def background_series(conn: sqlite3.Connection, hours: int = 24) -> List[dict]:
    rows = conn.execute(
        "SELECT ts_utc, mean_db, min_db, max_db FROM background "
        "WHERE datetime(ts_utc) >= datetime('now', ?) ORDER BY ts_utc",
        (f"-{int(hours)} hours",),
    ).fetchall()
    return [dict(r) for r in rows]


def class_breakdown(conn: sqlite3.Connection) -> List[dict]:
    rows = conn.execute(
        "SELECT COALESCE(classification, 'unclassified') AS label, "
        "COUNT(*) AS count FROM spike GROUP BY label ORDER BY count DESC"
    ).fetchall()
    return [dict(r) for r in rows]


def spikes_by_day(conn: sqlite3.Connection, days: int = 14) -> List[dict]:
    rows = conn.execute(
        "SELECT date(ts_utc) AS day, "
        "COALESCE(classification, 'unclassified') AS label, COUNT(*) AS count "
        "FROM spike WHERE datetime(ts_utc) >= datetime('now', ?) "
        "GROUP BY day, label ORDER BY day",
        (f"-{int(days)} days",),
    ).fetchall()
    return [dict(r) for r in rows]


def recent_spikes(conn: sqlite3.Connection, limit: int = 50) -> List[dict]:
    rows = conn.execute(
        "SELECT id, ts_utc, status, peak_db, baseline_db, duration_ms, "
        "envelope, env_hz, env_t0_ms, classification "
        "FROM spike ORDER BY ts_utc DESC LIMIT ?",
        (int(limit),),
    ).fetchall()
    out = []
    for r in rows:
        d = dict(r)
        d["envelope"] = json.loads(d["envelope"]) if d["envelope"] else None
        out.append(d)
    return out
