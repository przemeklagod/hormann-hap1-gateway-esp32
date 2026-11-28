#pragma once

#include <Arduino.h>

#include "config_store.h"

class WifiManager {
public:
    void begin(const DeviceConfig &config);
    void loop();
    bool isConnected() const;
    bool isApMode() const { return apMode_; }
    String apSsid() const { return apSsid_; }

private:
    bool apMode_ = false;
    String apSsid_;
    uint32_t lastReconnectAttempt_ = 0;
    bool wasConnected_ = false;
    uint32_t disconnectedSinceMs_ = 0;
    int8_t lastRssi_ = 0;
    DeviceConfig config_;
};

extern WifiManager wifiManager;
