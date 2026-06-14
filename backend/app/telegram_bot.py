"""Minimal Telegram bot over the HTTP Bot API.

Uses long-polling (getUpdates) so the container needs no inbound port, TLS, or
public exposure — it works behind the Pi's NAT and reaches your phone anywhere.
Kept dependency-light (just `requests`); our needs are: send a notification with
an inline keyboard, poll for button taps, answer + edit the message.
"""
from __future__ import annotations

import logging
import threading
import time
from typing import Callable, List, Optional

import requests

from .parse import build_callback_data, parse_callback_data

log = logging.getLogger(__name__)

# Handler signature: (spike_id, category) -> bool (True if the spike existed).
ClassifyHandler = Callable[[int, str], bool]


class TelegramBot:
    def __init__(self, token: str, chat_id: str, categories: List[str],
                 buttons_per_row: int = 3):
        self._base = f"https://api.telegram.org/bot{token}"
        self._chat_id = chat_id
        self._categories = categories
        self._per_row = max(1, buttons_per_row)
        self._handler: Optional[ClassifyHandler] = None
        self._offset = 0
        self._poll_timeout = 25  # server-side long-poll wait
        self._stop = threading.Event()
        self._thread: Optional[threading.Thread] = None

    def set_classify_handler(self, handler: ClassifyHandler) -> None:
        self._handler = handler

    # ---- outbound -----------------------------------------------------------

    def _keyboard(self, spike_id: int) -> dict:
        buttons = [
            {"text": cat, "callback_data": build_callback_data(spike_id, cat)}
            for cat in self._categories
        ]
        rows = [buttons[i:i + self._per_row]
                for i in range(0, len(buttons), self._per_row)]
        return {"inline_keyboard": rows}

    def notify_onset(self, spike_id: int, *, baseline_db: float,
                     trigger_db: float, ts_local: str) -> None:
        """Fired at event onset (ADR 0011): the source is still passing, so this is
        the best moment to ask for a classification."""
        text = (f"\U0001F50A Spike #{spike_id} — ongoing\n"
                f"~{trigger_db:.1f} dB now  (baseline {baseline_db:.1f} dB)\n"
                f"{ts_local}\n\nClassify:")
        try:
            self._post("sendMessage", {
                "chat_id": self._chat_id,
                "text": text,
                "reply_markup": self._keyboard(spike_id),
            })
        except requests.RequestException as e:
            log.warning("telegram sendMessage failed: %s", e)

    def _post(self, method: str, payload: dict, timeout: float = 15) -> dict:
        r = requests.post(f"{self._base}/{method}", json=payload, timeout=timeout)
        r.raise_for_status()
        return r.json()

    # ---- inbound (long-poll) ------------------------------------------------

    def start_polling(self) -> None:
        self._thread = threading.Thread(target=self._poll_loop, daemon=True,
                                        name="telegram-poll")
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()

    def _poll_loop(self) -> None:
        log.info("telegram polling started")
        while not self._stop.is_set():
            try:
                resp = self._post("getUpdates", {
                    "offset": self._offset,
                    "timeout": self._poll_timeout,
                    "allowed_updates": ["callback_query"],
                }, timeout=self._poll_timeout + 10)
                for upd in resp.get("result", []):
                    self._offset = upd["update_id"] + 1
                    self._handle_update(upd)
            except requests.RequestException as e:
                log.warning("telegram getUpdates failed: %s", e)
                time.sleep(5)

    def _handle_update(self, upd: dict) -> None:
        cq = upd.get("callback_query")
        if not cq:
            return
        parsed = parse_callback_data(cq.get("data", ""))
        if not parsed or not self._handler:
            return
        spike_id, category = parsed
        ok = self._handler(spike_id, category)

        # Acknowledge the tap (clears the spinner) and reflect the choice.
        try:
            self._post("answerCallbackQuery", {
                "callback_query_id": cq["id"],
                "text": f"#{spike_id} → {category}" if ok else "spike not found",
            })
            msg = cq.get("message", {})
            if ok and msg:
                self._post("editMessageText", {
                    "chat_id": msg["chat"]["id"],
                    "message_id": msg["message_id"],
                    "text": f"✅ Spike #{spike_id} → {category}",
                })
        except requests.RequestException as e:
            log.warning("telegram ack failed: %s", e)
