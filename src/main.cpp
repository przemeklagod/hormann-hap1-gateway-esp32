#include <Arduino.h>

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

constexpr uint8_t kFactoryResetPressCount = 3;
constexpr uint32_t kFactoryResetWindowMs = 2500;

// EN can't be read as a GPIO while held - pulling it low resets the whole
// chip immediately, so there's no "press duration" to measure in running
// code. Instead this counts quick successive EN resets using RTC memory,
// which survives an EN reset (the 3.3V rail never drops) but is zeroed by an
// actual power cycle, so unplugging the board can't be mistaken for a press.
RTC_DATA_ATTR uint8_t resetPressCount;

bool consumeFactoryResetRequest() {
    resetPressCount++;
    if (resetPressCount >= kFactoryResetPressCount) {
        resetPressCount = 0;
        return true;
    }

    Serial.printf("[Boot] reset %u/%u - press EN again within %lums for factory reset\n",
                  resetPressCount, kFactoryResetPressCount, kFactoryResetWindowMs);
    uint32_t start = millis();
    while (millis() - start < kFactoryResetWindowMs) {
        delay(10);
    }
    resetPressCount = 0;
    return false;
}
}

void setup() {
    Serial.begin(115200);
    delay(200); // give the USB-UART bridge time to enumerate before we print
    Serial.println("\n[Boot] Hormann HCP1 Gateway starting");

    if (consumeFactoryResetRequest()) {
        Serial.println("[Boot] factory reset requested via EN button, clearing settings");
        configStore.reset();
        delay(200);
        ESP.restart();
    }

    configStore.begin();
    DeviceConfig config = configStore.load();
    Serial.printf("[Boot] deviceId=%s rs485 rx=%d tx=%d de=%d\n", config.deviceId.c_str(),
                  config.rs485RxPin, config.rs485TxPin, config.rs485DePin);

    wifiManager.begin(config);

    bus.begin(Serial2, config.rs485RxPin, config.rs485TxPin, config.rs485DePin);
    xTaskCreatePinnedToCore(busTask, "hcp1Bus", 4096, nullptr, configMAX_PRIORITIES - 1, &busTaskHandle, 1);
    Serial.println("[Boot] HCP1 bus task started, waiting for drive traffic...");

    mqttClient.begin(config, bus);
    Serial.println(config.mqttHost.isEmpty() ? "[Boot] MQTT disabled (no host configured)"
                                              : "[Boot] MQTT client configured");

    webUi.begin(config, bus);
    Serial.println("[Boot] Web server listening on port 80");

    Serial.println("[Boot] Setup complete, entering main loop");
}

void loop() {
    wifiManager.loop();
    mqttClient.loop();
    webUi.loop();
    delay(5);
}
