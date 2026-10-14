#include <Arduino.h>

#include "aux_light.h"
#include "config_store.h"
#include "hcp1_protocol.h"
#include "mqtt_client.h"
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
        Serial.printf("[Boot] BOOT button held - keep holding %lus for factory reset\n",
                      kFactoryResetHoldMs / 1000);
        return;
    }

    if (!factoryResetFired && millis() - bootButtonPressedAtMs >= kFactoryResetHoldMs) {
        factoryResetFired = true;
        Serial.println("[Boot] factory reset requested via BOOT button, clearing settings");
        configStore.reset();
        delay(200);
        ESP.restart();
    }
}
}

void setup() {
    Serial.begin(115200);
    delay(200); // give the USB-UART bridge time to enumerate before we print
    Serial.println("\n[Boot] Hormann HCP1 Gateway starting");

    pinMode(kBootButtonPin, INPUT_PULLUP);

    configStore.begin();
    DeviceConfig config = configStore.load();
    Serial.printf("[Boot] deviceId=%s rs485 rx=%d tx=%d de=%d\n", config.deviceId.c_str(),
                  config.rs485RxPin, config.rs485TxPin, config.rs485DePin);

    wifiManager.begin(config);

    bus.begin(Serial2, config.rs485RxPin, config.rs485TxPin, config.rs485DePin);
    xTaskCreatePinnedToCore(busTask, "hcp1Bus", 4096, nullptr, configMAX_PRIORITIES - 1, &busTaskHandle, 1);
    Serial.println("[Boot] HCP1 bus task started, waiting for drive traffic...");

    if (config.auxLightPin == kBootButtonPin || config.auxLightPin == config.rs485RxPin ||
        config.auxLightPin == config.rs485TxPin || config.auxLightPin == config.rs485DePin) {
        Serial.printf("[Boot] aux light GPIO%d clashes with a pin already in use, disabling it\n",
                      config.auxLightPin);
    } else {
        auxLight.begin(config.auxLightPin, config.auxLightActiveLow);
        Serial.println(auxLight.isEnabled() ? "[Boot] aux light relay configured"
                                             : "[Boot] aux light relay disabled (no pin set)");
    }

    mqttClient.begin(config, bus);
    Serial.println(config.mqttHost.isEmpty() ? "[Boot] MQTT disabled (no host configured)"
                                              : "[Boot] MQTT client configured");

    webUi.begin(config, bus);
    Serial.println("[Boot] Web server listening on port 80");
    if (config.otaPassword.isEmpty()) {
        Serial.println(
            "[Boot] WARNING: no OTA password set - anyone who can reach /update can flash firmware");
    }

    Serial.println("[Boot] Setup complete, entering main loop");
}

void loop() {
    checkFactoryResetButton();
    wifiManager.loop();
    mqttClient.loop();
    webUi.loop();
    delay(5);
}
