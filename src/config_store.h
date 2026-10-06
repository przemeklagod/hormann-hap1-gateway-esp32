#pragma once

#include <Arduino.h>

struct DeviceConfig {
    String wifiSsid;
    String wifiPassword;
    String mqttHost;
    uint16_t mqttPort = 1883;
    String mqttUser;
    String mqttPassword;
    // Keep at or below 14 chars: it is used verbatim in MQTT topics and HA
    // discovery unique_ids.
    String deviceId = "hormann-gw";
    int rs485RxPin = 16;
    int rs485TxPin = 17;
    int rs485DePin = 4;
};

class ConfigStore {
public:
    void begin();
    DeviceConfig load();
    void save(const DeviceConfig &config);
    void reset();
};

extern ConfigStore configStore;
