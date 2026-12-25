#include "wifi_manager.h"

#include <WiFi.h>

#include "log_buffer.h"

namespace {
constexpr uint32_t kStaConnectTimeoutMs = 15000;
constexpr uint32_t kReconnectIntervalMs = 30000;
// Plain WiFi.reconnect() doesn't recover from every disconnect state the
// ESP32 WiFi driver can end up in. Escalate instead of retrying the same
// thing forever: a full re-init after a couple of minutes down, a full
// device restart if even that hasn't worked after a much longer outage -
// this device can end up installed somewhere with no easy access to a USB
// cable for a manual power cycle.
constexpr uint32_t kFullReinitAfterMs = 2 * 60 * 1000;
constexpr uint32_t kRestartAfterMs = 10 * 60 * 1000;

// Written from the WiFi event task, read from the main loop - logging is
// deferred to the loop so the log buffer is only ever written from there.
volatile uint8_t lastDisconnectReason = 0;
}

WifiManager wifiManager;

void WifiManager::begin(const DeviceConfig &config) {
    config_ = config;

    if (config.wifiSsid.isEmpty()) {
        logBuffer.println("[WiFi] no SSID configured, going straight to AP mode");
        apMode_ = true;
    } else {
        logBuffer.printf("[WiFi] connecting to '%s'...\n", config.wifiSsid.c_str());
        WiFi.onEvent(
            [](WiFiEvent_t, WiFiEventInfo_t info) {
                lastDisconnectReason = info.wifi_sta_disconnected.reason;
            },
            ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
        WiFi.mode(WIFI_STA);
        // Modem sleep (on by default) makes the ESP32 periodically miss
        // beacons, which some routers answer by dropping the client.
        WiFi.setSleep(false);
        WiFi.begin(config.wifiSsid.c_str(), config.wifiPassword.c_str());
        WiFi.setTxPower(static_cast<wifi_power_t>(config.wifiTxPowerQdbm));
        logBuffer.printf("[WiFi] TX power %.2f dBm\n", WiFi.getTxPower() / 4.0f);

        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - start < kStaConnectTimeoutMs) {
            delay(250);
        }
        apMode_ = WiFi.status() != WL_CONNECTED;
        if (!apMode_) {
            logBuffer.printf("[WiFi] connected, IP: %s, MAC: %s\n", WiFi.localIP().toString().c_str(),
                             WiFi.macAddress().c_str());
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
            logBuffer.printf("[WiFi] reconnected, IP: %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(),
                             WiFi.RSSI());
        }
        wasConnected_ = true;
        int8_t rssi = WiFi.RSSI();
        // Reads 0 once the driver has already dropped the link but status()
        // hasn't caught up yet - keep the last real value for the drop log.
        if (rssi != 0) {
            lastRssi_ = rssi;
        }
        return;
    }

    if (wasConnected_) {
        logBuffer.printf("[WiFi] connection lost (reason %u, last RSSI %d dBm), will retry\n",
                         lastDisconnectReason, lastRssi_);
        wasConnected_ = false;
        disconnectedSinceMs_ = millis();
    }

    if (millis() - lastReconnectAttempt_ < kReconnectIntervalMs) {
        return;
    }
    lastReconnectAttempt_ = millis();

    uint32_t downtimeMs = disconnectedSinceMs_ == 0 ? 0 : millis() - disconnectedSinceMs_;

    if (downtimeMs >= kRestartAfterMs) {
        logBuffer.println("[WiFi] still down after an extended outage, restarting device");
        delay(100);
        ESP.restart();
        return;
    }

    if (downtimeMs >= kFullReinitAfterMs) {
        logBuffer.println("[WiFi] still down, re-initializing WiFi from scratch");
        WiFi.disconnect();
        WiFi.mode(WIFI_STA);
        WiFi.setSleep(false);
        WiFi.begin(config_.wifiSsid.c_str(), config_.wifiPassword.c_str());
        WiFi.setTxPower(static_cast<wifi_power_t>(config_.wifiTxPowerQdbm));
        return;
    }

    logBuffer.println("[WiFi] attempting to reconnect...");
    WiFi.reconnect();
}

bool WifiManager::isConnected() const {
    return !apMode_ && WiFi.status() == WL_CONNECTED;
}
