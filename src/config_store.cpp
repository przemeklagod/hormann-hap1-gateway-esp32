#include "config_store.h"

#include <Preferences.h>

namespace {
constexpr const char *kNamespace = "hcpgw";
}

ConfigStore configStore;

void ConfigStore::begin() {
    // Nothing to do: Preferences opens/closes its own namespace per call so
    // concurrent access from the web UI and the main loop stays safe.
}

DeviceConfig ConfigStore::load() {
    DeviceConfig config;
    Preferences prefs;
    // Read-write, not read-only: a read-only open logs a scary-looking (but
    // harmless) "nvs_open failed: NOT_FOUND" on the very first boot, before
    // anything has ever been saved and the namespace doesn't exist yet.
    prefs.begin(kNamespace, false);
    config.wifiSsid = prefs.getString("wifiSsid", config.wifiSsid);
    config.wifiPassword = prefs.getString("wifiPass", config.wifiPassword);
    config.mqttHost = prefs.getString("mqttHost", config.mqttHost);
    config.mqttPort = prefs.getUShort("mqttPort", config.mqttPort);
    config.mqttUser = prefs.getString("mqttUser", config.mqttUser);
    config.mqttPassword = prefs.getString("mqttPass", config.mqttPassword);
    config.deviceId = prefs.getString("deviceId", config.deviceId);
    config.rs485RxPin = prefs.getInt("rs485Rx", config.rs485RxPin);
    config.rs485TxPin = prefs.getInt("rs485Tx", config.rs485TxPin);
    config.rs485DePin = prefs.getInt("rs485De", config.rs485DePin);
    config.auxLightPin = prefs.getInt("auxLightPin", config.auxLightPin);
    config.auxLightActiveLow = prefs.getBool("auxLightInv", config.auxLightActiveLow);
    config.otaPassword = prefs.getString("otaPass", config.otaPassword);
    config.statusLedPin = prefs.getInt("statusLedPin", config.statusLedPin);
    config.wifiTxPowerQdbm = prefs.getInt("txPower", config.wifiTxPowerQdbm);
    prefs.end();
    return config;
}

void ConfigStore::save(const DeviceConfig &config) {
    Preferences prefs;
    prefs.begin(kNamespace, false);
    prefs.putString("wifiSsid", config.wifiSsid);
    prefs.putString("wifiPass", config.wifiPassword);
    prefs.putString("mqttHost", config.mqttHost);
    prefs.putUShort("mqttPort", config.mqttPort);
    prefs.putString("mqttUser", config.mqttUser);
    prefs.putString("mqttPass", config.mqttPassword);
    prefs.putString("deviceId", config.deviceId);
    prefs.putInt("rs485Rx", config.rs485RxPin);
    prefs.putInt("rs485Tx", config.rs485TxPin);
    prefs.putInt("rs485De", config.rs485DePin);
    prefs.putInt("auxLightPin", config.auxLightPin);
    prefs.putBool("auxLightInv", config.auxLightActiveLow);
    prefs.putString("otaPass", config.otaPassword);
    prefs.putInt("statusLedPin", config.statusLedPin);
    prefs.putInt("txPower", config.wifiTxPowerQdbm);
    prefs.end();
}

void ConfigStore::reset() {
    Preferences prefs;
    prefs.begin(kNamespace, false);
    prefs.clear();
    prefs.end();
}
