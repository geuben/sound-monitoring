#include <Arduino.h>
#include <ArduinoJson.h>

#include <string>

#include "config.h"
#include "secrets.h"
#include "NodeConfig.h"
#include "BackgroundLevel.h"
#include "SpikeDetector.h"
#include "EnvelopeRecorder.h"
#include "EnvelopeCodec.h"
#include "Base64.h"
#include "EventId.h"
#include "comms.h"
#include "storage.h"

// -----------------------------------------------------------------------------
// Phase 2: networked sensing node.
//
// Same sensing pipeline as Phase 1 (ADC -> dBA -> background/spike DSP), now
// publishing over MQTT and accepting remote configuration. Runtime-tunable
// parameters live in a NodeConfig (ADR 0006): seeded from config.h defaults,
// loaded from flash, and updatable via the sound/<node>/config/set topic.
// -----------------------------------------------------------------------------

// ---- Topics (ADR 0007) ----
#define TOPIC_BASE        "sound/" NODE_ID
#define TOPIC_BACKGROUND  TOPIC_BASE "/background"
#define TOPIC_SPIKE       TOPIC_BASE "/spike"
#define TOPIC_STATUS      TOPIC_BASE "/status"      // retained: online/offline (LWT)
#define TOPIC_CONFIG      TOPIC_BASE "/config"      // retained: current effective config
#define TOPIC_CONFIG_SET  TOPIC_BASE "/config/set"  // inbound: partial config updates

static NodeConfig g_cfg = {
    DBA_CALIBRATION_OFFSET,
    ADC_FULLSCALE_VOLTS,
    BASELINE_EMA_ALPHA,
    BACKGROUND_REPORT_INTERVAL_MS,
    SPIKE_RELATIVE_THRESHOLD_DB,
    SPIKE_ABSOLUTE_FLOOR_DB,
    SPIKE_HYSTERESIS_DB,
    SPIKE_MIN_DURATION_MS,
    SPIKE_ARMING_MS,
    SPIKE_LINGER_MS,
};

static SpikeConfig spikeConfigFrom(const NodeConfig& c) {
    return SpikeConfig{c.spikeRelDb, c.spikeFloorDb, c.spikeHystDb, c.spikeMinMs,
                       c.spikeArmingMs, c.spikeLingerMs};
}

static BackgroundLevel g_background(g_cfg.emaAlpha, g_cfg.reportMs);
static SpikeDetector g_spikes(spikeConfigFrom(g_cfg));
static EnvelopeRecorder g_recorder;
static EventId g_eidGen;
static Comms g_comms;
static uint32_t g_lastSampleMs = 0;

// Tracks a finished event awaiting its post-roll before the completion message
// (with the envelope) is published (ADR 0011).
static struct PendingEvent {
    bool active = false;
    std::string eid;
    uint32_t startMs = 0;
    uint32_t endMs = 0;
    float peakDb = 0.0f;
    float baselineDb = 0.0f;
    uint32_t durationMs = 0;
} g_pending;

static std::string g_currentEid;   // id of the in-progress event
static bool g_wasSpiking = false;

// Push the current g_cfg into the live DSP objects.
static void applyConfigToDsp() {
    g_spikes.setConfig(spikeConfigFrom(g_cfg));
    g_background.setConfig(g_cfg.emaAlpha, g_cfg.reportMs);
    // calOffsetDb / adcFullscaleV are read live in adcToDba().
}

static float adcToDba(int raw) {
    float volts = (raw / ADC_MAX) * g_cfg.adcFullscaleV;
    return volts * SEN0232_DB_PER_VOLT + g_cfg.calOffsetDb;
}

static float readDba() {
    const int kOversample = 4;
    long acc = 0;
    for (int i = 0; i < kOversample; i++) acc += analogRead(A0);
    return adcToDba(static_cast<int>(acc / kOversample));
}

// Publish the current effective config to the retained config topic.
static void publishConfig() {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["v"] = SCHEMA_VERSION;
    root["node"] = NODE_ID;
    configToJson(g_cfg, root["cfg"].to<JsonObject>());
    String out;
    serializeJson(doc, out);
    g_comms.publish(TOPIC_CONFIG, out.c_str(), /*retained=*/true, /*queue=*/false);
}

static void publishBackground(const BackgroundReport& r) {
    JsonDocument doc;
    doc["v"] = SCHEMA_VERSION;
    doc["node"] = NODE_ID;
    doc["type"] = "background";
    doc["t_ms"] = millis();
    doc["mean_db"] = serialized(String(r.meanDb, 1));
    doc["min_db"] = serialized(String(r.minDb, 1));
    doc["max_db"] = serialized(String(r.maxDb, 1));
    doc["samples"] = r.count;
    doc["window_ms"] = r.windowMs;
    String out;
    serializeJson(doc, out);
    g_comms.publish(TOPIC_BACKGROUND, out.c_str(), false, /*queue=*/true);
}

// Onset: published once the spike has armed, so the phone buzzes while the event
// is still ongoing (ADR 0011). Carries the event id that correlates to the later
// completion message.
static void publishSpikeOnset(const SpikeEvent& e, const std::string& eid) {
    JsonDocument doc;
    doc["v"] = SCHEMA_VERSION;
    doc["node"] = NODE_ID;
    doc["type"] = "spike";
    doc["phase"] = "start";
    doc["t_ms"] = millis();
    doc["eid"] = eid.c_str();
    doc["baseline_db"] = serialized(String(e.startBaselineDb, 1));
    doc["trigger_db"] = serialized(String(e.peakDb, 1));
    String out;
    serializeJson(doc, out);
    g_comms.publish(TOPIC_SPIKE, out.c_str(), false, /*queue=*/true);
}

// Completion: published after the post-roll, carrying the final peak/duration and
// the base64 event envelope.
static void publishSpikeCompletion(const PendingEvent& p, const EnvelopeWindow& w) {
    JsonDocument doc;
    doc["v"] = SCHEMA_VERSION;
    doc["node"] = NODE_ID;
    doc["type"] = "spike";
    doc["phase"] = "end";
    doc["t_ms"] = millis();
    doc["eid"] = p.eid.c_str();
    doc["peak_db"] = serialized(String(p.peakDb, 1));
    doc["baseline_db"] = serialized(String(p.baselineDb, 1));
    doc["duration_ms"] = p.durationMs;
    std::string env = base64Encode(w.bytes, w.count);
    doc["env"] = env.c_str();
    doc["env_hz"] = w.hz;
    doc["env_t0_ms"] = w.t0Ms;
    String out;
    serializeJson(doc, out);
    g_comms.publish(TOPIC_SPIKE, out.c_str(), false, /*queue=*/true);
}

// Snapshot the envelope for the pending event (capped to its post-roll) and emit
// the completion message.
static void flushCompletion(uint32_t now) {
    static EnvelopeWindow w;  // ~0.5 KB — keep it off the stack
    uint32_t end = g_pending.endMs + EVENT_POST_ROLL_MS;
    if (now < end) end = now;
    g_recorder.snapshot(g_pending.startMs, end, w);
    publishSpikeCompletion(g_pending, w);
    g_pending.active = false;
}

// Handle an inbound config/set message: overlay, clamp to safe bounds, apply,
// persist, and echo the new effective config.
static void handleConfigSet(const char* payload) {
    JsonDocument doc;
    if (deserializeJson(doc, payload)) {
        Serial.println(F("# config/set: bad JSON, ignored"));
        return;
    }
    int applied = configFromJson(doc.as<JsonObjectConst>(), g_cfg);
    if (applied == 0) {
        Serial.println(F("# config/set: no recognised fields"));
        return;
    }
    clampConfig(g_cfg);
    applyConfigToDsp();
    storage::save(g_cfg);
    publishConfig();
    Serial.print(F("# config updated, fields="));
    Serial.println(applied);
}

static void onMqttMessage(const char* topic, const char* payload) {
    if (strcmp(topic, TOPIC_CONFIG_SET) == 0) {
        handleConfigSet(payload);
    }
}

static void onMqttConnect() {
    g_comms.publish(TOPIC_STATUS, "online", /*retained=*/true, /*queue=*/false);
    g_comms.subscribe(TOPIC_CONFIG_SET);
    publishConfig();
    Serial.println(F("# MQTT connected"));
}

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(100);
    Serial.println();
    Serial.println(F("# sound-monitoring node booting (phase 2)"));

    // Load persisted config over the compile-time defaults, then sanity-clamp.
    if (storage::begin() && storage::load(g_cfg)) {
        Serial.println(F("# loaded config from flash"));
    } else {
        Serial.println(F("# no stored config, using defaults"));
    }
    clampConfig(g_cfg);
    applyConfigToDsp();

    // Seed a per-boot nonce so event ids can't collide across reboots (millis()
    // resets). Mixes the chip id with timer + ADC noise.
    uint32_t seed = ESP.getChipId() ^ micros() ^
                    (static_cast<uint32_t>(analogRead(A0)) << 16);
    char nonce[9];
    snprintf(nonce, sizeof(nonce), "%08x", seed);
    g_eidGen.seed(std::string(nonce));

    g_comms.setOnMessage(onMqttMessage);
    g_comms.setOnConnect(onMqttConnect);
    g_comms.begin(WIFI_SSID, WIFI_PASS, MQTT_HOST, MQTT_PORT, MQTT_USER, MQTT_PASS,
                  NODE_ID, TOPIC_STATUS, "offline");
}

void loop() {
    g_comms.loop();

    uint32_t now = millis();
    if (now - g_lastSampleMs < SAMPLE_INTERVAL_MS) return;
    g_lastSampleMs = now;

    float dBA = readDba();
    g_recorder.addSample(dBA, now);

    SpikeEvent ev;
    SpikeSignal sig = g_spikes.update(dBA, g_background.baseline(), now, ev);

    // Assign the event id on the rising edge (real spike start), so it's available
    // whether or not the event later arms an onset notification.
    bool spikingNow = g_spikes.isSpiking();
    if (spikingNow && !g_wasSpiking) {
        g_currentEid = g_eidGen.next();
    }
    g_wasSpiking = spikingNow;

    if (sig == SpikeSignal::Started) {
        publishSpikeOnset(ev, g_currentEid);
    } else if (sig == SpikeSignal::Ended) {
        if (g_pending.active) flushCompletion(now);  // make room for this one
        g_pending = PendingEvent{true, g_currentEid, ev.startMs, now,
                                 ev.peakDb, ev.startBaselineDb, ev.durationMs};
    }

    g_background.addSample(dBA, spikingNow, now);

    // Publish the completion once the post-roll has elapsed.
    if (g_pending.active && (now - g_pending.endMs) >= EVENT_POST_ROLL_MS) {
        flushCompletion(now);
    }

    if (g_background.reportReady(now)) {
        publishBackground(g_background.takeReport(now));
    }
}
