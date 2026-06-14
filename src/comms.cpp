#include "comms.h"

// Reconnect backoff bounds.
static const uint32_t kBackoffStartMs = 1000;
static const uint32_t kBackoffMaxMs = 30000;

void Comms::begin(const char* ssid, const char* wifiPass,
                  const char* host, uint16_t port,
                  const char* user, const char* pass,
                  const char* clientId,
                  const char* willTopic, const char* willPayload) {
    host_ = host;
    port_ = port;
    // Treat empty credentials as anonymous.
    user_ = (user && user[0]) ? user : nullptr;
    pass_ = (pass && pass[0]) ? pass : nullptr;
    clientId_ = clientId;
    willTopic_ = willTopic;
    willPayload_ = willPayload;

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.persistent(false);
    WiFi.begin(ssid, wifiPass);

    mqtt_.setServer(host_, port_);
    mqtt_.setBufferSize(1024);  // headroom for the event-completion envelope payload (ADR 0011)
    mqtt_.setCallback([this](char* t, uint8_t* p, unsigned int l) {
        onRawMessage(t, p, l);
    });
}

void Comms::loop() {
    if (WiFi.status() == WL_CONNECTED) {
        maintainMqtt();
    }
    if (mqtt_.connected()) {
        mqtt_.loop();
    }
}

bool Comms::connected() {
    return WiFi.status() == WL_CONNECTED && mqtt_.connected();
}

void Comms::maintainMqtt() {
    if (mqtt_.connected()) return;

    uint32_t now = millis();
    if (mqttBackoffMs_ != 0 && (now - lastMqttAttemptMs_) < mqttBackoffMs_) return;
    lastMqttAttemptMs_ = now;

    // Retained LWT so a node that drops off is visibly "offline" at the broker.
    bool ok = mqtt_.connect(clientId_, user_, pass_,
                            willTopic_, /*willQos=*/0, /*willRetain=*/true,
                            willPayload_);
    if (ok) {
        mqttBackoffMs_ = 0;
        if (onConnect_) onConnect_();
        flushQueue();
    } else {
        mqttBackoffMs_ = mqttBackoffMs_ == 0
                             ? kBackoffStartMs
                             : min(mqttBackoffMs_ * 2, kBackoffMaxMs);
    }
}

bool Comms::subscribe(const char* topic) {
    return mqtt_.subscribe(topic);
}

bool Comms::publish(const char* topic, const char* payload, bool retained,
                    bool queueIfOffline) {
    if (mqtt_.connected() && mqtt_.publish(topic, payload, retained)) {
        return true;
    }
    if (queueIfOffline) {
        if (qCount_ == kQueueCap) {
            // Drop oldest to make room.
            qHead_ = (qHead_ + 1) % kQueueCap;
            qCount_--;
        }
        int tail = (qHead_ + qCount_) % kQueueCap;
        queue_[tail].topic = topic;
        queue_[tail].payload = payload;
        queue_[tail].retained = retained;
        qCount_++;
    }
    return false;
}

void Comms::flushQueue() {
    while (qCount_ > 0) {
        Pending& p = queue_[qHead_];
        if (!mqtt_.publish(p.topic.c_str(), p.payload.c_str(), p.retained)) {
            break;  // still failing — keep the rest buffered for next time
        }
        qHead_ = (qHead_ + 1) % kQueueCap;
        qCount_--;
    }
}

void Comms::onRawMessage(char* topic, uint8_t* payload, unsigned int len) {
    if (!onMessage_) return;
    // PubSubClient payloads are not null-terminated; make a safe copy.
    String body;
    body.reserve(len);
    for (unsigned int i = 0; i < len; i++) body += (char)payload[i];
    onMessage_(topic, body.c_str());
}
