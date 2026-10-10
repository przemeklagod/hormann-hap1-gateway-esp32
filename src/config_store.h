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
    // Matches the dev board wiring: RS485 transceiver RO->GPIO5, DI->GPIO19,
    // DE+RE tied together ->GPIO18.
    int rs485RxPin = 5;
    int rs485TxPin = 19;
    int rs485DePin = 18;
};

class ConfigStore {
public:
    void begin();
    DeviceConfig load();
    void save(const DeviceConfig &config);
    void reset();
};

extern ConfigStore configStore;
