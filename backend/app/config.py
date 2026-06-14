"""Environment-driven configuration (12-factor; suits Docker)."""
from __future__ import annotations

import os
from dataclasses import dataclass, field
from typing import List, Optional


def _split(csv: str) -> List[str]:
    return [s.strip() for s in csv.split(",") if s.strip()]


@dataclass
class Config:
    # MQTT
    mqtt_host: str = os.getenv("MQTT_HOST", "192.168.88.215")
    mqtt_port: int = int(os.getenv("MQTT_PORT", "1883"))
    mqtt_user: Optional[str] = os.getenv("MQTT_USER") or None
    mqtt_pass: Optional[str] = os.getenv("MQTT_PASS") or None
    mqtt_client_id: str = os.getenv("MQTT_CLIENT_ID", "sound-ingester")
    topic_prefix: str = os.getenv("TOPIC_PREFIX", "sound")  # subscribes to <prefix>/#

    # Storage
    db_path: str = os.getenv("DB_PATH", "/data/sound.db")

    # Dashboard web server
    web_host: str = os.getenv("WEB_HOST", "0.0.0.0")
    web_port: int = int(os.getenv("WEB_PORT", "8080"))

    # Timezone for human-facing timestamps (Telegram). Storage stays UTC.
    display_tz: str = os.getenv("DISPLAY_TZ", "Europe/London")

    # Telegram
    telegram_token: Optional[str] = os.getenv("TELEGRAM_TOKEN") or None
    telegram_chat_id: Optional[str] = os.getenv("TELEGRAM_CHAT_ID") or None
    categories: List[str] = field(
        default_factory=lambda: _split(
            os.getenv("CATEGORIES", "motorbike,car,truck_bus,siren,horn,other")
        )
    )
    buttons_per_row: int = int(os.getenv("BUTTONS_PER_ROW", "3"))

    # Notification gating. min_peak_db=0 => notify on every spike (current default,
    # raise later once we see the real-world spike rate).
    notify_min_peak_db: float = float(os.getenv("NOTIFY_MIN_PEAK_DB", "0"))

    @property
    def telegram_enabled(self) -> bool:
        return bool(self.telegram_token and self.telegram_chat_id)

    def should_notify(self, peak_db: float) -> bool:
        return self.telegram_enabled and peak_db >= self.notify_min_peak_db
