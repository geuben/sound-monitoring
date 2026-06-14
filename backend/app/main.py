"""Entrypoint: wires MQTT ingestion, SQLite storage, and the Telegram classifier."""
from __future__ import annotations

import logging
import threading
from datetime import datetime, timezone
from zoneinfo import ZoneInfo

from .config import Config
from .db import Db
from .mqtt_ingest import Ingester
from .telegram_bot import TelegramBot

# Close open rows whose completion never arrived (ADR 0011): sweep every 5 min,
# flagging rows still open after 5 min as 'incomplete'.
SWEEP_INTERVAL_S = 300
STALE_OPEN_AGE_S = 300

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s %(levelname)s %(name)s: %(message)s",
)
log = logging.getLogger("sound-ingester")


def main() -> None:
    cfg = Config()
    db = Db(cfg.db_path)
    log.info("storing to %s", cfg.db_path)

    try:
        display_tz = ZoneInfo(cfg.display_tz)
    except Exception:
        log.warning("unknown DISPLAY_TZ %r, falling back to UTC", cfg.display_tz)
        display_tz = timezone.utc

    bot = None
    if cfg.telegram_enabled:
        bot = TelegramBot(cfg.telegram_token, cfg.telegram_chat_id,
                          cfg.categories, cfg.buttons_per_row)
        bot.set_classify_handler(db.set_classification)
        bot.start_polling()
        log.info("telegram classifier enabled (%d categories)", len(cfg.categories))
    else:
        log.warning("telegram disabled (no token/chat id) — storing only")

    def on_spike(spike_id: int, parsed: dict) -> None:
        # Fired at onset (parsed["phase"] == "start"): notify while ongoing.
        if bot and cfg.should_notify(parsed.get("trigger_db", 0.0)):
            ts_local = datetime.now(display_tz).strftime("%H:%M:%S %Z")
            bot.notify_onset(spike_id, baseline_db=parsed["baseline_db"],
                             trigger_db=parsed["trigger_db"], ts_local=ts_local)

    stop_sweep = threading.Event()

    def sweep_loop() -> None:
        while not stop_sweep.wait(SWEEP_INTERVAL_S):
            try:
                n = db.sweep_stale_open(STALE_OPEN_AGE_S)
                if n:
                    log.info("swept %d stale-open spike(s) -> incomplete", n)
            except Exception:
                log.exception("stale-open sweep failed")

    threading.Thread(target=sweep_loop, daemon=True, name="stale-sweep").start()

    ingester = Ingester(cfg, db, on_spike=on_spike)
    try:
        ingester.run_forever()
    except KeyboardInterrupt:
        log.info("shutting down")
    finally:
        stop_sweep.set()
        if bot:
            bot.stop()
        ingester.stop()
        db.close()


if __name__ == "__main__":
    main()
