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
}

void setup() {
    Serial.begin(115200);

    configStore.begin();
    DeviceConfig config = configStore.load();

    wifiManager.begin(config);

    bus.begin(Serial2, config.rs485RxPin, config.rs485TxPin, config.rs485DePin);
    xTaskCreatePinnedToCore(busTask, "hcp1Bus", 4096, nullptr, configMAX_PRIORITIES - 1, &busTaskHandle, 1);

    mqttClient.begin(config, bus);
    webUi.begin(config, bus);
}

void loop() {
    wifiManager.loop();
    mqttClient.loop();
    webUi.loop();
    delay(5);
}
