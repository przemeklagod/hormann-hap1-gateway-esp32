#include <Arduino.h>

#include "aux_light.h"
#include "config_store.h"
#include "hcp1_protocol.h"
#include "log_buffer.h"
#include "mqtt_client.h"
#include "status_led.h"
#include "web_ui.h"
#include "wifi_manager.h"

namespace {
hcp1::Bus bus;
TaskHandle_t busTaskHandle;

// The drive expects a response within a few ms of every poll on the HCP1
// bus; running it as a dedicated, high-priority task pinned to its own core
// keeps it responsive even while WiFi/MQTT/the web server are busy on the
// Arduino loop task.
void busTask(void *) {
    for (;;) {
        bus.loop();
        vTaskDelay(1);
    }
}

// Unlike EN, GPIO0 (the BOOT button) stays usable as a normal input once
// running - it only matters to the bootloader at power-up/reset - so holding
// it can be timed in the running firmware instead of needing a multi-reset
// trick.
constexpr int kBootButtonPin = 0;
constexpr uint32_t kFactoryResetHoldMs = 5000;

uint32_t bootButtonPressedAtMs = 0;
bool factoryResetFired = false;

void checkFactoryResetButton() {
    bool pressed = digitalRead(kBootButtonPin) == LOW;

    if (!pressed) {
        bootButtonPressedAtMs = 0;
        factoryResetFired = false;
        return;
    }

    if (bootButtonPressedAtMs == 0) {
        bootButtonPressedAtMs = millis();
        logBuffer.printf("[Boot] BOOT button held - keep holding %lus for factory reset\n",
                      kFactoryResetHoldMs / 1000);
        return;
    }

    if (!factoryResetFired && millis() - bootButtonPressedAtMs >= kFactoryResetHoldMs) {
        factoryResetFired = true;
        logBuffer.println("[Boot] factory reset requested via BOOT button, clearing settings");
        configStore.reset();
        delay(200);
        ESP.restart();
    }
}

LedState currentLedState() {
    if (bootButtonPressedAtMs != 0) {
        return LedState::FactoryResetCountdown;
    }
    if (wifiManager.isApMode()) {
        return LedState::ApMode;
    }
    if (!wifiManager.isConnected()) {
        return LedState::Connecting;
    }

    const hcp1::DoorState &state = bus.state();
    if (state.error) {
        return LedState::BusError;
    }

    bool busFresh = state.lastUpdateMs != 0 && (millis() - state.lastUpdateMs) < 2000;
    return busFresh ? LedState::BusOk : LedState::BusWaiting;
}
}

void setup() {
    Serial.begin(115200);
    delay(200); // give the USB-UART bridge time to enumerate before we print
    logBuffer.println("\n[Boot] Hormann HCP1 Gateway starting");

    pinMode(kBootButtonPin, INPUT_PULLUP);

    configStore.begin();
    DeviceConfig config = configStore.load();
    logBuffer.printf("[Boot] deviceId=%s rs485 rx=%d tx=%d de=%d\n", config.deviceId.c_str(),
                  config.rs485RxPin, config.rs485TxPin, config.rs485DePin);

    wifiManager.begin(config);

    logBuffer.begin();
    logBuffer.println("[Boot] telnet log server listening on port 23");

#ifdef HCPGW_NO_BUS
    logBuffer.println("[Boot] DIAGNOSTIC BUILD: HCP1 bus task and aux relay disabled");
#else
    bus.begin(Serial2, config.rs485RxPin, config.rs485TxPin, config.rs485DePin);
    xTaskCreatePinnedToCore(busTask, "hcp1Bus", 4096, nullptr, configMAX_PRIORITIES - 1, &busTaskHandle, 1);
    logBuffer.println("[Boot] HCP1 bus task started, waiting for drive traffic...");

#ifdef HCPGW_NO_AUX
    logBuffer.println("[Boot] DIAGNOSTIC BUILD: aux relay disabled");
#else
    bool auxLightClash = config.auxLightPin == kBootButtonPin || config.auxLightPin == config.rs485RxPin ||
                         config.auxLightPin == config.rs485TxPin || config.auxLightPin == config.rs485DePin ||
                         (config.statusLedPin >= 0 && config.auxLightPin == config.statusLedPin);
    if (auxLightClash) {
        logBuffer.printf("[Boot] aux light GPIO%d clashes with a pin already in use, disabling it\n",
                      config.auxLightPin);
    } else {
        auxLight.begin(config.auxLightPin, config.auxLightActiveLow);
        logBuffer.println(auxLight.isEnabled() ? "[Boot] aux light relay configured"
                                             : "[Boot] aux light relay disabled (no pin set)");
    }
#endif
#endif

    bool statusLedClash = config.statusLedPin == kBootButtonPin || config.statusLedPin == config.rs485RxPin ||
                          config.statusLedPin == config.rs485TxPin ||
                          config.statusLedPin == config.rs485DePin ||
                          (config.auxLightPin >= 0 && config.statusLedPin == config.auxLightPin);
    if (statusLedClash) {
        logBuffer.printf("[Boot] status LED GPIO%d clashes with a pin already in use, disabling it\n",
                      config.statusLedPin);
    } else {
        statusLed.begin(config.statusLedPin);
        logBuffer.println(statusLed.isEnabled() ? "[Boot] status LED configured"
                                              : "[Boot] status LED disabled (no pin set)");
    }

#ifdef HCPGW_NO_MQTT
    logBuffer.println("[Boot] DIAGNOSTIC BUILD: MQTT disabled");
#else
    mqttClient.begin(config, bus);
    logBuffer.println(config.mqttHost.isEmpty() ? "[Boot] MQTT disabled (no host configured)"
                                              : "[Boot] MQTT client configured");
#endif

    webUi.begin(config, bus);
    logBuffer.println("[Boot] Web server listening on port 80");
    if (config.otaPassword.isEmpty()) {
        logBuffer.println(
            "[Boot] WARNING: no OTA password set - anyone who can reach /update can flash firmware");
    }

    logBuffer.println("[Boot] Setup complete, entering main loop");
}

void loop() {
    checkFactoryResetButton();
    wifiManager.loop();
#ifndef HCPGW_NO_MQTT
    mqttClient.loop();
#endif
    webUi.loop();
    logBuffer.loop();
    statusLed.setState(currentLedState());
    statusLed.loop();
    delay(5);
}
