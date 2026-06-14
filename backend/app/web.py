"""Flask dashboard: read-only analytics over the SQLite store.

Served as a separate container from the same image (command override), mounting
the data volume read-only. JSON endpoints feed a single Chart.js page.
"""
from __future__ import annotations

import logging
import os
import sqlite3
import time

from flask import Flask, jsonify, render_template

from . import queries
from .config import Config

log = logging.getLogger("sound-dashboard")


def create_app(db_path: str) -> Flask:
    app = Flask(__name__)

    def query(fn, *args):
        """Run a read-only query, tolerating a not-yet-created DB or a transiently
        unreadable one (e.g. an in-flight WAL checkpoint by the ingester). Retries
        once, then serves empty rather than 500-ing."""
        if not os.path.exists(db_path):
            return None
        for attempt in range(2):
            try:
                conn = queries.open_readonly(db_path)
                try:
                    return fn(conn, *args)
                finally:
                    conn.close()
            except sqlite3.DatabaseError:
                if attempt == 0:
                    time.sleep(0.1)
                    continue
                log.warning("read-only query failed (db busy/checkpointing); serving empty")
                return None

    @app.route("/")
    def index():
        return render_template("index.html")

    @app.route("/api/summary")
    def api_summary():
        return jsonify(query(queries.summary) or {})

    @app.route("/api/background")
    def api_background():
        return jsonify(query(queries.background_series, 24) or [])

    @app.route("/api/classes")
    def api_classes():
        return jsonify(query(queries.class_breakdown) or [])

    @app.route("/api/spikes_by_day")
    def api_spikes_by_day():
        return jsonify(query(queries.spikes_by_day, 14) or [])

    @app.route("/api/spikes")
    def api_spikes():
        return jsonify(query(queries.recent_spikes, 50) or [])

    return app


def main() -> None:
    logging.basicConfig(level=logging.INFO,
                        format="%(asctime)s %(levelname)s %(name)s: %(message)s")
    cfg = Config()
    app = create_app(cfg.db_path)
    log.info("dashboard on %s:%d (db=%s)", cfg.web_host, cfg.web_port, cfg.db_path)
    from waitress import serve
    serve(app, host=cfg.web_host, port=cfg.web_port)


if __name__ == "__main__":
    main()
