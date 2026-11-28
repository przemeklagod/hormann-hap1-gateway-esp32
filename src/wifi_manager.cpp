#include "wifi_manager.h"

#include <WiFi.h>

#include "log_buffer.h"

namespace {
constexpr uint32_t kStaConnectTimeoutMs = 15000;
constexpr uint32_t kReconnectIntervalMs = 30000;
}

WifiManager wifiManager;

void WifiManager::begin(const DeviceConfig &config) {
    if (config.wifiSsid.isEmpty()) {
        logBuffer.println("[WiFi] no SSID configured, going straight to AP mode");
        apMode_ = true;
    } else {
        logBuffer.printf("[WiFi] connecting to '%s'...\n", config.wifiSsid.c_str());
        WiFi.mode(WIFI_STA);
        WiFi.begin(config.wifiSsid.c_str(), config.wifiPassword.c_str());

        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - start < kStaConnectTimeoutMs) {
            delay(250);
        }
        apMode_ = WiFi.status() != WL_CONNECTED;
        if (!apMode_) {
            logBuffer.printf("[WiFi] connected, IP: %s\n", WiFi.localIP().toString().c_str());
        } else {
            logBuffer.println("[WiFi] connect timed out, falling back to AP mode");
        }
    }

    if (apMode_) {
        char ssid[32];
        uint8_t mac[6];
        WiFi.macAddress(mac);
        snprintf(ssid, sizeof(ssid), "HORMANN-GW-%02X%02X", mac[4], mac[5]);
        apSsid_ = ssid;

        WiFi.mode(WIFI_AP);
        WiFi.softAP(apSsid_.c_str());
        logBuffer.printf("[WiFi] AP '%s' started, open http://%s/config\n", apSsid_.c_str(),
                      WiFi.softAPIP().toString().c_str());
    }

    wasConnected_ = !apMode_;
    lastReconnectAttempt_ = millis();
}

void WifiManager::loop() {
    if (apMode_) {
        return;
    }

    if (WiFi.status() == WL_CONNECTED) {
        if (!wasConnected_) {
            logBuffer.printf("[WiFi] reconnected, IP: %s\n", WiFi.localIP().toString().c_str());
        }
        wasConnected_ = true;
        return;
    }

    if (wasConnected_) {
        logBuffer.println("[WiFi] connection lost, will retry");
        wasConnected_ = false;
    }

    if (millis() - lastReconnectAttempt_ < kReconnectIntervalMs) {
        return;
    }
    lastReconnectAttempt_ = millis();
    logBuffer.println("[WiFi] attempting to reconnect...");
    WiFi.reconnect();
}

bool WifiManager::isConnected() const {
    return !apMode_ && WiFi.status() == WL_CONNECTED;
}
