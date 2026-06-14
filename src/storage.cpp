#include "storage.h"
#include <LittleFS.h>

static const char* kConfigPath = "/config.json";

void configToJson(const NodeConfig& c, JsonObject obj) {
    obj["cal_offset_db"] = c.calOffsetDb;
    obj["adc_fullscale_v"] = c.adcFullscaleV;
    obj["ema_alpha"] = c.emaAlpha;
    obj["report_ms"] = c.reportMs;
    obj["spike_rel_db"] = c.spikeRelDb;
    obj["spike_floor_db"] = c.spikeFloorDb;
    obj["spike_hyst_db"] = c.spikeHystDb;
    obj["spike_min_ms"] = c.spikeMinMs;
}

int configFromJson(JsonObjectConst obj, NodeConfig& c) {
    int applied = 0;
    if (obj["cal_offset_db"].is<float>())   { c.calOffsetDb  = obj["cal_offset_db"];   applied++; }
    if (obj["adc_fullscale_v"].is<float>()) { c.adcFullscaleV = obj["adc_fullscale_v"]; applied++; }
    if (obj["ema_alpha"].is<float>())       { c.emaAlpha     = obj["ema_alpha"];       applied++; }
    if (obj["report_ms"].is<uint32_t>())    { c.reportMs     = obj["report_ms"];       applied++; }
    if (obj["spike_rel_db"].is<float>())    { c.spikeRelDb   = obj["spike_rel_db"];    applied++; }
    if (obj["spike_floor_db"].is<float>())  { c.spikeFloorDb = obj["spike_floor_db"];  applied++; }
    if (obj["spike_hyst_db"].is<float>())   { c.spikeHystDb  = obj["spike_hyst_db"];   applied++; }
    if (obj["spike_min_ms"].is<uint32_t>()) { c.spikeMinMs   = obj["spike_min_ms"];    applied++; }
    return applied;
}

namespace storage {

bool begin() {
    return LittleFS.begin();
}

bool save(const NodeConfig& c) {
    File f = LittleFS.open(kConfigPath, "w");
    if (!f) return false;
    JsonDocument doc;
    configToJson(c, doc.to<JsonObject>());
    bool ok = serializeJson(doc, f) > 0;
    f.close();
    return ok;
}

bool load(NodeConfig& out) {
    File f = LittleFS.open(kConfigPath, "r");
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;
    // Overlay onto the caller-provided value (which should hold defaults), so a
    // partial/old config file still yields a complete, valid NodeConfig.
    configFromJson(doc.as<JsonObjectConst>(), out);
    return true;
}

}  // namespace storage
