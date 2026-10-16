#pragma once

#include <Arduino.h>

#include "config_store.h"
#include "hcp1_protocol.h"

class MqttClient {
public:
    void begin(const DeviceConfig &config, hcp1::Bus &bus);
    void loop();
    bool isConnected() const;

    // Public only so the PubSubClient callback trampoline (a free function,
    // not a member) can reach it.
    void onMessage(char *topic, uint8_t *payload, unsigned int length);

private:
    void reconnect();
    void publishState(bool force);
    void publishDiscovery();

    DeviceConfig config_;
    hcp1::Bus *bus_ = nullptr;
    String base_;
    bool discoverySent_ = false;
    uint32_t lastReconnectAttempt_ = 0;
    uint32_t lastPublishMs_ = 0;
    hcp1::CoverState lastCover_ = hcp1::CoverState::Unknown;
    bool lastLight_ = false;
    bool lastError_ = false;
    bool lastPrewarn_ = false;
    bool lastAuxLight_ = false;
};

extern MqttClient mqttClient;
