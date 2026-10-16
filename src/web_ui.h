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
    void handleUpdateGet();
    void handleUpdateUpload();
    void handleUpdateDone();
    void handleLogsGet();
    bool isAuthorized();
    bool requireAuth();

    DeviceConfig config_;
    hcp1::Bus *bus_ = nullptr;
    uint32_t restartAtMs_ = 0;
    bool updateAuthorized_ = false;
};

extern WebUi webUi;
