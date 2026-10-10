#pragma once

#include <Arduino.h>

#include "config_store.h"
#include "hcp1_protocol.h"

class WebUi {
public:
    void begin(const DeviceConfig &config, hcp1::Bus &bus);
    void loop();

private:
    void handleRoot();
    void handleApiStatus();
    void handleApiCommand();
    void handleConfigGet();
    void handleConfigPost();
    void handleConfigReset();

    DeviceConfig config_;
    hcp1::Bus *bus_ = nullptr;
    uint32_t restartAtMs_ = 0;
};

extern WebUi webUi;
