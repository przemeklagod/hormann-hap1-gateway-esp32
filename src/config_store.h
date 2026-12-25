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
    // Separate relay for garage area lighting, independent from the drive's
    // own lamp (that one only exposes a toggle via the HCP1 bus). -1 disables
    // it; most cheap 1/2-channel relay modules energize on LOW, hence
    // auxLightActiveLow.
    int auxLightPin = -1;
    bool auxLightActiveLow = true;
    // HTTP Basic Auth password (user "admin") for the /update OTA page.
    // Empty disables auth entirely - anyone who can reach the web UI can
    // then flash arbitrary firmware, which matters most in the open,
    // password-less AP fallback mode.
    String otaPassword;
    // Onboard status LED (e.g. GPIO23 on the WROOM-32E board). -1 disables it.
    int statusLedPin = -1;
    // WiFi TX power in quarter-dBm, i.e. an ESP32 wifi_power_t value
    // (78 = 19.5 dBm, the ESP32 maximum and Arduino default).
    int wifiTxPowerQdbm = 78;
};

class ConfigStore {
public:
    void begin();
    DeviceConfig load();
    void save(const DeviceConfig &config);
    void reset();
};

extern ConfigStore configStore;
