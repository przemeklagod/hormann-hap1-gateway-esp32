#include "mqtt_client.h"

#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include "aux_light.h"
#include "log_buffer.h"

namespace {
WiFiClient wifiClient;
PubSubClient pubsub(wifiClient);
constexpr uint32_t kReconnectIntervalMs = 5000;
constexpr uint32_t kStatePublishIntervalMs = 2000;

void onMessageTrampoline(char *topic, uint8_t *payload, unsigned int length);

// PubSubClient::publish() silently returns false (no send attempted at all)
// if the fully-encoded packet would exceed MQTT_MAX_PACKET_SIZE - easy to
// trip on a discovery payload with many fields and not notice, since smaller
// payloads published right next to it keep working fine.
void publishRetained(const String &topic, const String &payload) {
    if (!pubsub.publish(topic.c_str(), payload.c_str(), true)) {
        logBuffer.printf("[MQTT] publish failed (%u byte payload, limit %d): %s\n", payload.length(),
                      MQTT_MAX_PACKET_SIZE, topic.c_str());
    }
}
}

MqttClient mqttClient;

void MqttClient::begin(const DeviceConfig &config, hcp1::Bus &bus) {
    config_ = config;
    bus_ = &bus;
    base_ = "hormann/" + config_.deviceId + "/";

    if (config_.mqttHost.isEmpty()) {
        return;
    }

    pubsub.setServer(config_.mqttHost.c_str(), config_.mqttPort);
    pubsub.setCallback(onMessageTrampoline);
}

void MqttClient::loop() {
    if (config_.mqttHost.isEmpty() || WiFi.status() != WL_CONNECTED) {
        return;
    }

    if (!pubsub.connected()) {
        if (millis() - lastReconnectAttempt_ >= kReconnectIntervalMs) {
            lastReconnectAttempt_ = millis();
            reconnect();
        }
        return;
    }

    pubsub.loop();

    if (!discoverySent_) {
        publishDiscovery();
        discoverySent_ = true;
    }

    if (millis() - lastPublishMs_ >= kStatePublishIntervalMs) {
        lastPublishMs_ = millis();
        publishState(false);
    }
}

void MqttClient::reconnect() {
    String clientId = "hcpgw-" + config_.deviceId;
    String availTopic = base_ + "availability";

    logBuffer.printf("[MQTT] connecting to %s:%u...\n", config_.mqttHost.c_str(), config_.mqttPort);

    bool ok;
    if (config_.mqttUser.isEmpty()) {
        ok = pubsub.connect(clientId.c_str(), availTopic.c_str(), 0, true, "offline");
    } else {
        ok = pubsub.connect(clientId.c_str(), config_.mqttUser.c_str(), config_.mqttPassword.c_str(),
                             availTopic.c_str(), 0, true, "offline");
    }

    if (!ok) {
        // PubSubClient state codes: -4 timeout, -3 connection lost, -2 connect
        // failed (host/port unreachable), -1 disconnected, 1-5 broker refused
        // (bad protocol/id/unavailable/credentials/unauthorized).
        logBuffer.printf("[MQTT] connect failed, state=%d\n", pubsub.state());
        return;
    }

    logBuffer.println("[MQTT] connected");
    publishRetained(availTopic, "online");
    pubsub.subscribe((base_ + "command").c_str());
    pubsub.subscribe((base_ + "command/light").c_str());
    pubsub.subscribe((base_ + "command/vent").c_str());
    pubsub.subscribe((base_ + "command/impulse").c_str());
    pubsub.subscribe((base_ + "command/aux_light").c_str());
    discoverySent_ = false;
    lastCover_ = hcp1::CoverState::Unknown;
}

void MqttClient::publishState(bool force) {
    const hcp1::DoorState &state = bus_->state();

    bool changed = force || state.cover != lastCover_ || state.light != lastLight_ ||
                   state.error != lastError_ || state.prewarn != lastPrewarn_ ||
                   auxLight.isOn() != lastAuxLight_;
    if (!changed) {
        return;
    }
    lastCover_ = state.cover;
    lastLight_ = state.light;
    lastError_ = state.error;
    lastPrewarn_ = state.prewarn;
    lastAuxLight_ = auxLight.isOn();

    JsonDocument doc;
    doc["doorState"] = hcp1::toString(state.cover);
    doc["light"] = state.light;
    doc["venting"] = state.venting;
    doc["error"] = state.error;
    doc["prewarn"] = state.prewarn;
    doc["optionRelay"] = state.optionRelay;
    doc["valid"] = state.valid;
    doc["busAgeMs"] = state.lastUpdateMs == 0 ? -1 : static_cast<int32_t>(millis() - state.lastUpdateMs);
    if (auxLight.isEnabled()) {
        doc["auxLight"] = auxLight.isOn();
    }

    String payload;
    serializeJson(doc, payload);
    publishRetained(base_ + "state", payload);
}

void MqttClient::publishDiscovery() {
    String availTopic = base_ + "availability";
    String stateTopic = base_ + "state";
    String id = config_.deviceId;

    JsonDocument device;
    device["identifiers"][0] = id;
    device["name"] = "Hoermann " + id;
    device["manufacturer"] = "Hoermann";
    device["model"] = "HCP1 Gateway (ESP32)";

    {
        JsonDocument doc;
        doc["name"] = "Door";
        doc["unique_id"] = id + "_cover";
        doc["device_class"] = "garage";
        doc["command_topic"] = base_ + "command";
        doc["state_topic"] = stateTopic;
        doc["availability_topic"] = availTopic;
        doc["payload_open"] = "OPEN";
        doc["payload_close"] = "CLOSE";
        doc["payload_stop"] = "STOP";
        doc["state_open"] = "open";
        doc["state_closed"] = "closed";
        doc["state_opening"] = "opening";
        doc["state_closing"] = "closing";
        doc["state_stopped"] = "stopped";
        doc["value_template"] = "{{ 'open' if value_json.doorState == 'vent' else value_json.doorState }}";
        doc["device"] = device;
        String payload;
        serializeJson(doc, payload);
        publishRetained("homeassistant/cover/" + id + "/config", payload);
    }
    {
        JsonDocument doc;
        doc["name"] = "Light";
        doc["unique_id"] = id + "_light";
        doc["command_topic"] = base_ + "command/light";
        doc["state_topic"] = stateTopic;
        doc["availability_topic"] = availTopic;
        doc["payload_on"] = "ON";
        doc["payload_off"] = "OFF";
        doc["state_on"] = "True";
        doc["state_off"] = "False";
        doc["value_template"] = "{{ value_json.light }}";
        doc["device"] = device;
        String payload;
        serializeJson(doc, payload);
        publishRetained("homeassistant/switch/" + id + "_light/config", payload);
    }
    {
        JsonDocument doc;
        doc["name"] = "Ventilation position";
        doc["unique_id"] = id + "_vent";
        doc["command_topic"] = base_ + "command/vent";
        doc["payload_press"] = "PRESS";
        doc["availability_topic"] = availTopic;
        doc["device"] = device;
        String payload;
        serializeJson(doc, payload);
        publishRetained("homeassistant/button/" + id + "_vent/config", payload);
    }
    {
        JsonDocument doc;
        doc["name"] = "Error";
        doc["unique_id"] = id + "_error";
        doc["device_class"] = "problem";
        doc["state_topic"] = stateTopic;
        doc["availability_topic"] = availTopic;
        doc["payload_on"] = "True";
        doc["payload_off"] = "False";
        doc["value_template"] = "{{ value_json.error }}";
        doc["device"] = device;
        String payload;
        serializeJson(doc, payload);
        publishRetained("homeassistant/binary_sensor/" + id + "_error/config", payload);
    }
    if (auxLight.isEnabled()) {
        JsonDocument doc;
        doc["name"] = "Area light";
        doc["unique_id"] = id + "_aux_light";
        doc["command_topic"] = base_ + "command/aux_light";
        doc["state_topic"] = stateTopic;
        doc["availability_topic"] = availTopic;
        doc["payload_on"] = "ON";
        doc["payload_off"] = "OFF";
        doc["state_on"] = "True";
        doc["state_off"] = "False";
        doc["value_template"] = "{{ value_json.auxLight }}";
        doc["device"] = device;
        String payload;
        serializeJson(doc, payload);
        publishRetained("homeassistant/switch/" + id + "_aux_light/config", payload);
    }
}

bool MqttClient::isConnected() const {
    return pubsub.connected();
}

void MqttClient::onMessage(char *topic, uint8_t *payload, unsigned int length) {
    String topicStr(topic);
    String payloadStr;
    payloadStr.reserve(length);
    for (unsigned int i = 0; i < length; i++) {
        payloadStr += static_cast<char>(payload[i]);
    }
    payloadStr.toUpperCase();

    if (topicStr == base_ + "command") {
        if (payloadStr == "OPEN") {
            bus_->trigger(hcp1::Action::Open);
        } else if (payloadStr == "CLOSE") {
            bus_->trigger(hcp1::Action::Close);
        } else if (payloadStr == "STOP") {
            bus_->trigger(hcp1::Action::Impulse);
        }
    } else if (topicStr == base_ + "command/light") {
        // The bus only exposes a toggle, not independent on/off, so only
        // actually toggle when the requested state differs from the last
        // broadcast light state.
        bool lightOn = bus_->state().light;
        if (payloadStr == "TOGGLE" || (payloadStr == "ON" && !lightOn) ||
            (payloadStr == "OFF" && lightOn)) {
            bus_->trigger(hcp1::Action::ToggleLight);
        }
    } else if (topicStr == base_ + "command/vent") {
        bus_->trigger(hcp1::Action::Venting);
    } else if (topicStr == base_ + "command/impulse") {
        bus_->trigger(hcp1::Action::Impulse);
    } else if (topicStr == base_ + "command/aux_light") {
        if (payloadStr == "ON") {
            auxLight.setOn(true);
        } else if (payloadStr == "OFF") {
            auxLight.setOn(false);
        } else if (payloadStr == "TOGGLE") {
            auxLight.toggle();
        }
    }

    publishState(true);
}

namespace {
void onMessageTrampoline(char *topic, uint8_t *payload, unsigned int length) {
    mqttClient.onMessage(topic, payload, length);
}
}
