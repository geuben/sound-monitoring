"""Pure parsing/formatting helpers — no I/O, so they're trivially unit-testable.

Covers the two directions of the system:
  - inbound MQTT payloads from the node  -> parsed dicts
  - Telegram inline-button callback data  <-> (spike_id, category)
"""
from __future__ import annotations

import json
from typing import Optional, Tuple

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
        if kind == KIND_SPIKE:
            common.update(
                peak_db=float(obj["peak_db"]),
                baseline_db=float(obj["baseline_db"]),
                duration_ms=int(obj["duration_ms"]),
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
