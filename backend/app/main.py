"""Entrypoint: wires MQTT ingestion, SQLite storage, and the Telegram classifier."""
from __future__ import annotations

import logging
from datetime import datetime, timezone

from .config import Config
from .db import Db
from .mqtt_ingest import Ingester
from .telegram_bot import TelegramBot

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s %(levelname)s %(name)s: %(message)s",
)
log = logging.getLogger("sound-ingester")


def main() -> None:
    cfg = Config()
    db = Db(cfg.db_path)
    log.info("storing to %s", cfg.db_path)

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
        if bot and cfg.should_notify(parsed["peak_db"]):
            ts_local = datetime.now(timezone.utc).astimezone().strftime("%H:%M:%S")
            bot.notify_spike(spike_id, peak_db=parsed["peak_db"],
                             duration_ms=parsed["duration_ms"],
                             baseline_db=parsed["baseline_db"], ts_local=ts_local)

    ingester = Ingester(cfg, db, on_spike=on_spike)
    try:
        ingester.run_forever()
    except KeyboardInterrupt:
        log.info("shutting down")
    finally:
        if bot:
            bot.stop()
        ingester.stop()
        db.close()


if __name__ == "__main__":
    main()
