#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <functional>

// Wi-Fi + MQTT transport. Non-blocking: call loop() every iteration. Maintains
// the Wi-Fi and MQTT connections with backoff, exposes a generic publish/
// subscribe, sets a retained Last-Will so the broker can flag an offline node,
// and buffers a bounded number of messages while disconnected (ADR 0007).

class Comms {
public:
    using MessageCb = std::function<void(const char* topic, const char* payload)>;
    using ConnectCb = std::function<void()>;

    // Empty user => anonymous connection. willTopic/willPayload set the retained LWT.
    void begin(const char* ssid, const char* wifiPass,
               const char* host, uint16_t port,
               const char* user, const char* pass,
               const char* clientId,
               const char* willTopic, const char* willPayload);

    // Called once per delivered inbound message (payload is null-terminated).
    void setOnMessage(MessageCb cb) { onMessage_ = cb; }
    // Called immediately after each (re)connect — use to (re)subscribe and announce.
    void setOnConnect(ConnectCb cb) { onConnect_ = cb; }

    void loop();
    bool connected();
    bool subscribe(const char* topic);

    // Publish. If offline and queueIfOffline is true, the message is buffered and
    // flushed on reconnect (oldest dropped if the buffer is full).
    bool publish(const char* topic, const char* payload, bool retained,
                 bool queueIfOffline);

private:
    void maintainMqtt();
    void flushQueue();
    void onRawMessage(char* topic, uint8_t* payload, unsigned int len);

    WiFiClient net_;
    PubSubClient mqtt_{net_};

    const char* host_ = nullptr;
    uint16_t port_ = 1883;
    const char* user_ = nullptr;
    const char* pass_ = nullptr;
    const char* clientId_ = nullptr;
    const char* willTopic_ = nullptr;
    const char* willPayload_ = nullptr;

    MessageCb onMessage_;
    ConnectCb onConnect_;

    uint32_t lastMqttAttemptMs_ = 0;
    uint32_t mqttBackoffMs_ = 0;

    // Bounded offline buffer.
    static const int kQueueCap = 16;
    struct Pending { String topic; String payload; bool retained; };
    Pending queue_[kQueueCap];
    int qHead_ = 0;
    int qCount_ = 0;
};
