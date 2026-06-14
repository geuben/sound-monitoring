#pragma once
#include <ArduinoJson.h>
#include "NodeConfig.h"

// Persistence + JSON (de)serialization for the runtime NodeConfig (ADR 0006).
// Config is stored as JSON at /config.json on the on-board LittleFS.

namespace storage {

// Mount LittleFS. Returns false if the filesystem can't be mounted.
bool begin();

// Write the current config to flash. Returns false on I/O error.
bool save(const NodeConfig& c);

// Load config from flash into `out`. Returns false if the file is missing or
// unparseable (caller should then fall back to compile-time defaults).
bool load(NodeConfig& out);

}  // namespace storage

// JSON helpers (also used by the MQTT layer). Field names are the wire schema.
// Fills `obj` with every config field.
void configToJson(const NodeConfig& c, JsonObject obj);

// Overlays any recognised fields present in `obj` onto `c` (partial updates are
// allowed — omitted fields keep their current value). Returns the number of
// fields applied.
int configFromJson(JsonObjectConst obj, NodeConfig& c);
