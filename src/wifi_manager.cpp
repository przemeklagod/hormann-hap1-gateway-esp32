#include "wifi_manager.h"

#include <WiFi.h>

namespace {
constexpr uint32_t kStaConnectTimeoutMs = 15000;
constexpr uint32_t kReconnectIntervalMs = 30000;
}

WifiManager wifiManager;

void WifiManager::begin(const DeviceConfig &config) {
    if (config.wifiSsid.isEmpty()) {
        apMode_ = true;
    } else {
        WiFi.mode(WIFI_STA);
        WiFi.begin(config.wifiSsid.c_str(), config.wifiPassword.c_str());

        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - start < kStaConnectTimeoutMs) {
            delay(250);
        }
        apMode_ = WiFi.status() != WL_CONNECTED;
    }

    if (apMode_) {
        char ssid[32];
        uint8_t mac[6];
        WiFi.macAddress(mac);
        snprintf(ssid, sizeof(ssid), "HORMANN-GW-%02X%02X", mac[4], mac[5]);
        apSsid_ = ssid;

        WiFi.mode(WIFI_AP);
        WiFi.softAP(apSsid_.c_str());
    }

    lastReconnectAttempt_ = millis();
}

void WifiManager::loop() {
    if (apMode_) {
        return;
    }
    if (WiFi.status() == WL_CONNECTED) {
        return;
    }
    if (millis() - lastReconnectAttempt_ < kReconnectIntervalMs) {
        return;
    }
    lastReconnectAttempt_ = millis();
    WiFi.reconnect();
}

bool WifiManager::isConnected() const {
    return !apMode_ && WiFi.status() == WL_CONNECTED;
}
