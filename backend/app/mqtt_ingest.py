"""MQTT subscriber: persists node messages and fires a callback on new spikes."""
from __future__ import annotations

import logging
from typing import Callable, Optional

import paho.mqtt.client as mqtt

from .config import Config
from .db import Db
from .parse import KIND_BACKGROUND, KIND_SPIKE, parse_payload

log = logging.getLogger(__name__)

# Called after a spike is stored: (spike_id, parsed_dict).
SpikeCallback = Callable[[int, dict], None]


class Ingester:
    def __init__(self, cfg: Config, db: Db,
                 on_spike: Optional[SpikeCallback] = None):
        self._cfg = cfg
        self._db = db
        self._on_spike = on_spike

        # Persistent session + QoS 1 so the broker queues messages while the
        # ingester restarts (broker→ingester durability; device→broker is covered
        # by the firmware's offline buffer).
        self._client = mqtt.Client(
            mqtt.CallbackAPIVersion.VERSION2,
            client_id=cfg.mqtt_client_id,
            clean_session=False,
        )
        if cfg.mqtt_user:
            self._client.username_pw_set(cfg.mqtt_user, cfg.mqtt_pass)
        self._client.on_connect = self._on_connect
        self._client.on_message = self._on_message

    def _on_connect(self, client, userdata, flags, reason_code, properties):
        topic = f"{self._cfg.topic_prefix}/#"
        log.info("MQTT connected (%s), subscribing %s", reason_code, topic)
        client.subscribe(topic, qos=1)

    def _on_message(self, client, userdata, msg):
        parsed = parse_payload(msg.topic, msg.payload.decode(errors="replace"))
        if parsed is None:
            return
        try:
            if parsed["kind"] == KIND_SPIKE:
                self._handle_spike(parsed)
            elif parsed["kind"] == KIND_BACKGROUND:
                self._db.insert_background(
                    node_id=parsed["node"], mean_db=parsed["mean_db"],
                    min_db=parsed["min_db"], max_db=parsed["max_db"],
                    samples=parsed["samples"], window_ms=parsed["window_ms"],
                    device_t_ms=parsed["device_t_ms"], v=parsed["v"])
                log.debug("stored background mean=%.1f", parsed["mean_db"])
        except Exception:  # never let a bad message kill the loop
            log.exception("failed to store message on %s", msg.topic)

    def _handle_spike(self, parsed: dict) -> None:
        """Two-phase events (ADR 0011): the onset opens a row and notifies (the
        event is still ongoing); the completion fills in peak/duration/envelope."""
        phase = parsed.get("phase")
        node, eid = parsed["node"], parsed["eid"]
        if phase == "start":
            self._db.insert_open_spike(
                node_id=node, eid=eid, baseline_db=parsed["baseline_db"],
                device_t_ms=parsed["device_t_ms"], v=parsed["v"])
            row = self._db.get_spike_by_eid(node, eid)
            spike_id = row["id"] if row else None
            log.info("spike onset #%s eid=%s", spike_id, eid)
            if self._on_spike and spike_id is not None:
                self._on_spike(spike_id, parsed)
        elif phase == "end":
            spike_id = self._db.complete_spike(
                node_id=node, eid=eid, peak_db=parsed["peak_db"],
                baseline_db=parsed["baseline_db"],
                duration_ms=parsed["duration_ms"], envelope=parsed["envelope"],
                env_hz=parsed["env_hz"], env_t0_ms=parsed["env_t0_ms"],
                device_t_ms=parsed["device_t_ms"], v=parsed["v"])
            log.info("spike complete #%s peak=%.1f dur=%dms", spike_id,
                     parsed["peak_db"], parsed["duration_ms"])

    def run_forever(self) -> None:
        self._client.connect(self._cfg.mqtt_host, self._cfg.mqtt_port, keepalive=60)
        self._client.loop_forever()

    def stop(self) -> None:
        self._client.disconnect()
