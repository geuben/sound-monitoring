#include <Arduino.h>
#include <ArduinoJson.h>

#include "config.h"
#include "BackgroundLevel.h"
#include "SpikeDetector.h"

// -----------------------------------------------------------------------------
// Phase 1: standalone sensing node.
//
// Reads the DFRobot SEN0232 analog output on A0, converts to dBA, maintains a
// rolling background level, and detects loud spikes (e.g. passing motorcycles).
// Results are emitted as one JSON object per line on Serial. The publish() seam
// below is where the Phase 2 MQTT client will plug in unchanged.
// -----------------------------------------------------------------------------

static BackgroundLevel g_background(BASELINE_EMA_ALPHA,
                                    BACKGROUND_REPORT_INTERVAL_MS);
static SpikeDetector g_spikes(SpikeConfig{
    SPIKE_RELATIVE_THRESHOLD_DB,
    SPIKE_ABSOLUTE_FLOOR_DB,
    SPIKE_HYSTERESIS_DB,
    SPIKE_MIN_DURATION_MS,
});

static uint32_t g_lastSampleMs = 0;

// Convert a raw 10-bit ADC reading to dBA using the SEN0232 transfer function.
static float adcToDba(int raw) {
    float volts = (raw / ADC_MAX) * ADC_FULLSCALE_VOLTS;
    return volts * SEN0232_DB_PER_VOLT + DBA_CALIBRATION_OFFSET;
}

// Read A0 a few times and average to knock down ADC jitter.
static float readDba() {
    const int kOversample = 4;
    long acc = 0;
    for (int i = 0; i < kOversample; i++) acc += analogRead(A0);
    return adcToDba(static_cast<int>(acc / kOversample));
}

// Phase 1: print to Serial. Phase 2: replace body with mqtt.publish(topic, payload).
static void publish(const char* topic, const String& payload) {
    Serial.print(topic);
    Serial.print(' ');
    Serial.println(payload);
}

static void publishBackground(const BackgroundReport& r) {
    JsonDocument doc;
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
    publish("sound/" NODE_ID "/background", out);
}

static void publishSpike(const SpikeEvent& e) {
    JsonDocument doc;
    doc["node"] = NODE_ID;
    doc["type"] = "spike";
    doc["t_ms"] = millis();
    doc["peak_db"] = serialized(String(e.peakDb, 1));
    doc["baseline_db"] = serialized(String(e.startBaselineDb, 1));
    doc["duration_ms"] = e.durationMs;
    String out;
    serializeJson(doc, out);
    publish("sound/" NODE_ID "/spike", out);
}

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(100);
    Serial.println();
    Serial.println(F("# sound-monitoring node booting"));
    Serial.println(F("# format: <topic> <json>"));
}

void loop() {
    uint32_t now = millis();
    if (now - g_lastSampleMs < SAMPLE_INTERVAL_MS) return;
    g_lastSampleMs = now;

    float dBA = readDba();

    // Spike detection uses the previous sample's baseline (one-sample lag is
    // negligible at 20 Hz). Then the background excludes any active spike.
    SpikeEvent ev;
    if (g_spikes.update(dBA, g_background.baseline(), now, ev)) {
        publishSpike(ev);
    }
    g_background.addSample(dBA, g_spikes.isSpiking(), now);

    if (g_background.reportReady(now)) {
        publishBackground(g_background.takeReport(now));
    }
}
