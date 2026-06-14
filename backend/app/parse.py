"""Pure parsing/formatting helpers — no I/O, so they're trivially unit-testable.

Covers the two directions of the system:
  - inbound MQTT payloads from the node  -> parsed dicts
  - Telegram inline-button callback data  <-> (spike_id, category)
"""
from __future__ import annotations

import base64
import json
from typing import List, Optional, Tuple

# Inbound message kinds we persist. Other topics (status, config, config/set) are ignored.
KIND_SPIKE = "spike"
KIND_BACKGROUND = "background"

_CALLBACK_PREFIX = "cls"


def kind_for_topic(topic: str) -> Optional[str]:
    """Map an MQTT topic to a storable kind, or None if we don't store it.

    Topics look like ``sound/<node>/<leaf>``.
    """
    leaf = topic.rsplit("/", 1)[-1]
    if leaf == KIND_SPIKE:
        return KIND_SPIKE
    if leaf == KIND_BACKGROUND:
        return KIND_BACKGROUND
    return None


def parse_payload(topic: str, payload: str) -> Optional[dict]:
    """Parse a node JSON payload into a normalized dict, or None if invalid.

    The returned dict always has a ``kind`` key plus the metric fields.
    """
    kind = kind_for_topic(topic)
    if kind is None:
        return None
    try:
        obj = json.loads(payload)
    except (json.JSONDecodeError, TypeError):
        return None
    if not isinstance(obj, dict):
        return None

    node = obj.get("node")
    if not node:
        return None

    common = {"kind": kind, "node": node, "v": obj.get("v"),
              "device_t_ms": obj.get("t_ms")}
    try:
        if kind == KIND_SPIKE and obj.get("phase") == "start":
            common.update(
                phase="start",
                eid=obj["eid"],
                baseline_db=float(obj["baseline_db"]),
                trigger_db=float(obj["trigger_db"]),
            )
        elif kind == KIND_SPIKE:  # phase == "end" (completion)
            common.update(
                phase="end",
                eid=obj["eid"],
                peak_db=float(obj["peak_db"]),
                baseline_db=float(obj["baseline_db"]),
                duration_ms=int(obj["duration_ms"]),
                envelope=decode_envelope(obj["env"]),
                env_hz=int(obj["env_hz"]),
                env_t0_ms=int(obj["env_t0_ms"]),
            )
        else:  # background
            common.update(
                mean_db=float(obj["mean_db"]),
                min_db=float(obj["min_db"]),
                max_db=float(obj["max_db"]),
                samples=int(obj["samples"]),
                window_ms=int(obj["window_ms"]),
            )
    except (KeyError, TypeError, ValueError):
        return None
    return common


def decode_envelope(b64: str) -> List[float]:
    """Decode a base64 uint8 envelope (ADR 0011) into a list of dBA values.

    Each byte is a 0.5 dB step over a 30 dB floor: dBA = 30 + byte/2.
    """
    return [30.0 + b / 2.0 for b in base64.b64decode(b64)]


def build_callback_data(spike_id: int, category: str) -> str:
    """Encode a classification choice for a Telegram inline button.

    Telegram limits callback_data to 64 bytes; spike id + short category fit easily.
    """
    return f"{_CALLBACK_PREFIX}:{spike_id}:{category}"


def parse_callback_data(data: str) -> Optional[Tuple[int, str]]:
    """Decode classification callback data into (spike_id, category), or None."""
    parts = data.split(":", 2)
    if len(parts) != 3 or parts[0] != _CALLBACK_PREFIX:
        return None
    try:
        spike_id = int(parts[1])
    except ValueError:
        return None
    category = parts[2]
    if not category:
        return None
    return spike_id, category
