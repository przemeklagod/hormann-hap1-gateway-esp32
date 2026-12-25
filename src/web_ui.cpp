#include "web_ui.h"

#include <ArduinoJson.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>

#include "aux_light.h"
#include "log_buffer.h"
#include "mqtt_client.h"
#include "wifi_manager.h"

namespace {
WebServer server(80);

const char kRootPage[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Hoermann HCP1 Gateway</title>
<style>
body{font-family:sans-serif;max-width:480px;margin:2em auto;padding:0 1em}
button{font-size:1em;padding:0.6em 1em;margin:0.3em 0.3em 0.3em 0}
#state{font-size:1.3em;font-weight:bold;margin:0.5em 0}
dl{display:grid;grid-template-columns:auto 1fr;gap:0.2em 1em}
</style></head><body>
<h2>Hoermann HCP1 Gateway</h2>
<div id="state">-</div>
<dl id="details"></dl>
<p>
<button onclick="cmd('open')">Open</button>
<button onclick="cmd('close')">Close</button>
<button onclick="cmd('impulse')">Impulse/Stop</button>
<button onclick="cmd('vent')">Vent</button>
<button onclick="cmd('toggle_light')">Light</button>
<button onclick="cmd('aux_light_toggle')">Area light</button>
</p>
<p><a href="/config">Configuration</a> &middot; <a href="/update">Firmware update</a> &middot; <a href="/logs">Logs</a></p>
<script>
function cmd(action){
  fetch('/api/command',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:action})});
}
function refresh(){
  fetch('/api/status').then(r=>r.json()).then(s=>{
    document.getElementById('state').textContent = s.doorState;
    document.getElementById('details').innerHTML =
      '<dt>Light</dt><dd>'+s.light+'</dd>'+
      '<dt>Error</dt><dd>'+s.error+'</dd>'+
      '<dt>Pre-warning</dt><dd>'+s.prewarn+'</dd>'+
      '<dt>Bus valid</dt><dd>'+s.valid+'</dd>'+
      '<dt>Bus age (ms)</dt><dd>'+s.busAgeMs+'</dd>'+
      '<dt>MQTT connected</dt><dd>'+s.mqttConnected+'</dd>'+
      '<dt>WiFi RSSI</dt><dd>'+s.wifiRssi+' dBm</dd>'+
      (s.auxLightEnabled ? '<dt>Area light</dt><dd>'+s.auxLight+'</dd>' : '');
  });
}
setInterval(refresh, 1000);
refresh();
</script></body></html>
)HTML";

// The ESP32 wifi_power_t levels, in quarter-dBm.
constexpr int kTxPowerOptionsQdbm[] = {78, 76, 74, 68, 60, 52, 44, 34, 28, 20, 8};

const char kConfigPageTemplate[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Hoermann HCP1 Gateway - Configuration</title>
<style>body{font-family:sans-serif;max-width:480px;margin:2em auto;padding:0 1em}
label{display:block;margin-top:0.8em}input{width:100%;padding:0.3em;box-sizing:border-box}
button{margin-top:1.2em;font-size:1em;padding:0.6em 1em}</style></head><body>
<h2>Configuration</h2>
<form method="POST" action="/config">
<label>WiFi SSID<input name="wifiSsid" value="%WIFI_SSID%"></label>
<label>WiFi password<input name="wifiPassword" type="password" value="%WIFI_PASS%"></label>
<label>MQTT host (empty disables MQTT)<input name="mqttHost" value="%MQTT_HOST%"></label>
<label>MQTT port<input name="mqttPort" value="%MQTT_PORT%"></label>
<label>MQTT user<input name="mqttUser" value="%MQTT_USER%"></label>
<label>MQTT password<input name="mqttPassword" type="password" value="%MQTT_PASS%"></label>
<label>Device ID (max 14 chars)<input name="deviceId" maxlength="14" value="%DEVICE_ID%"></label>
<label>RS485 RX pin<input name="rs485RxPin" value="%RS485_RX%"></label>
<label>RS485 TX pin<input name="rs485TxPin" value="%RS485_TX%"></label>
<label>RS485 DE pin<input name="rs485DePin" value="%RS485_DE%"></label>
<label>Area light relay GPIO (-1 disables)<input name="auxLightPin" value="%AUX_LIGHT_PIN%"></label>
<label><input name="auxLightActiveLow" type="checkbox" style="width:auto" %AUX_LIGHT_INV_CHECKED%> Relay is active-low (most cheap relay modules are)</label>
<label>Firmware update password (empty = no auth, anyone can flash)<input name="otaPassword" type="password" value="%OTA_PASS%"></label>
<label>Status LED GPIO (-1 disables)<input name="statusLedPin" value="%STATUS_LED_PIN%"></label>
<label>WiFi TX power (lower it if the router keeps dropping the board)<select name="wifiTxPower" style="width:100%;padding:0.3em">%TX_POWER_OPTIONS%</select></label>
<button type="submit">Save &amp; restart</button>
</form>
<form method="POST" action="/config/reset" onsubmit="return confirm('Erase all saved WiFi/MQTT settings and restart into AP mode?');">
<button type="submit">Factory reset</button>
</form>
<p><a href="/">Back</a></p>
</body></html>
)HTML";

const char kUpdatePage[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Hoermann HCP1 Gateway - Firmware update</title>
<style>body{font-family:sans-serif;max-width:480px;margin:2em auto;padding:0 1em}
button{margin-top:1em;font-size:1em;padding:0.6em 1em}</style></head><body>
<h2>Firmware update</h2>
<p>Upload a <code>firmware.bin</code> built for this board. The device
restarts automatically once the upload finishes.</p>
<form method="POST" action="/update" enctype="multipart/form-data" onsubmit="document.getElementById('submitBtn').disabled=true; document.getElementById('status').textContent='Uploading, do not close this page...';">
<input type="file" name="update" accept=".bin" required>
<button id="submitBtn" type="submit">Upload</button>
</form>
<p id="status"></p>
<p><a href="/">Back</a></p>
</body></html>
)HTML";

String htmlEscape(const String &value) {
    String out = value;
    out.replace("&", "&amp;");
    out.replace("\"", "&quot;");
    out.replace("<", "&lt;");
    return out;
}
}

WebUi webUi;

void WebUi::begin(const DeviceConfig &config, hcp1::Bus &bus) {
    config_ = config;
    bus_ = &bus;

    server.on("/", HTTP_GET, [this]() { handleRoot(); });
    server.on("/api/status", HTTP_GET, [this]() { handleApiStatus(); });
    server.on("/api/command", HTTP_POST, [this]() { handleApiCommand(); });
    server.on("/config", HTTP_GET, [this]() { handleConfigGet(); });
    server.on("/config", HTTP_POST, [this]() { handleConfigPost(); });
    server.on("/config/reset", HTTP_POST, [this]() { handleConfigReset(); });
    server.on("/update", HTTP_GET, [this]() { handleUpdateGet(); });
    server.on(
        "/update", HTTP_POST, [this]() { handleUpdateDone(); }, [this]() { handleUpdateUpload(); });
    server.on("/logs", HTTP_GET, [this]() { handleLogsGet(); });
    server.begin();
}

void WebUi::loop() {
    server.handleClient();

    if (restartAtMs_ != 0 && millis() >= restartAtMs_) {
        ESP.restart();
    }
}

void WebUi::handleRoot() {
    server.send_P(200, "text/html", kRootPage);
}

void WebUi::handleApiStatus() {
    const hcp1::DoorState &state = bus_->state();

    JsonDocument doc;
    doc["doorState"] = hcp1::toString(state.cover);
    doc["light"] = state.light;
    doc["venting"] = state.venting;
    doc["error"] = state.error;
    doc["prewarn"] = state.prewarn;
    doc["optionRelay"] = state.optionRelay;
    doc["valid"] = state.valid;
    doc["busAgeMs"] = state.lastUpdateMs == 0 ? -1 : static_cast<int32_t>(millis() - state.lastUpdateMs);
    doc["wifiApMode"] = wifiManager.isApMode();
    doc["wifiRssi"] = wifiManager.isApMode() ? 0 : WiFi.RSSI();
    doc["mac"] = WiFi.macAddress();
    doc["mqttConnected"] = mqttClient.isConnected();
    doc["auxLightEnabled"] = auxLight.isEnabled();
    doc["auxLight"] = auxLight.isOn();

    String payload;
    serializeJson(doc, payload);
    server.send(200, "application/json", payload);
}

void WebUi::handleApiCommand() {
    String action;

    if (server.hasArg("plain")) {
        JsonDocument doc;
        if (deserializeJson(doc, server.arg("plain")) == DeserializationError::Ok) {
            action = doc["action"].as<String>();
        }
    }
    if (action.isEmpty() && server.hasArg("action")) {
        action = server.arg("action");
    }

    if (action == "open") {
        bus_->trigger(hcp1::Action::Open);
    } else if (action == "close") {
        bus_->trigger(hcp1::Action::Close);
    } else if (action == "stop" || action == "impulse") {
        bus_->trigger(hcp1::Action::Impulse);
    } else if (action == "toggle_light") {
        bus_->trigger(hcp1::Action::ToggleLight);
    } else if (action == "vent") {
        bus_->trigger(hcp1::Action::Venting);
    } else if (action == "emergency_stop") {
        bus_->trigger(hcp1::Action::EmergencyStop);
    } else if (action == "aux_light_on") {
        auxLight.setOn(true);
    } else if (action == "aux_light_off") {
        auxLight.setOn(false);
    } else if (action == "aux_light_toggle") {
        auxLight.toggle();
    } else {
        server.send(400, "text/plain", "unknown action");
        return;
    }

    server.send(200, "text/plain", "ok");
}

void WebUi::handleConfigGet() {
    DeviceConfig current = configStore.load();
    String page = kConfigPageTemplate;
    page.replace("%WIFI_SSID%", htmlEscape(current.wifiSsid));
    page.replace("%WIFI_PASS%", htmlEscape(current.wifiPassword));
    page.replace("%MQTT_HOST%", htmlEscape(current.mqttHost));
    page.replace("%MQTT_PORT%", String(current.mqttPort));
    page.replace("%MQTT_USER%", htmlEscape(current.mqttUser));
    page.replace("%MQTT_PASS%", htmlEscape(current.mqttPassword));
    page.replace("%DEVICE_ID%", htmlEscape(current.deviceId));
    page.replace("%RS485_RX%", String(current.rs485RxPin));
    page.replace("%RS485_TX%", String(current.rs485TxPin));
    page.replace("%RS485_DE%", String(current.rs485DePin));
    page.replace("%AUX_LIGHT_PIN%", String(current.auxLightPin));
    page.replace("%AUX_LIGHT_INV_CHECKED%", current.auxLightActiveLow ? "checked" : "");
    page.replace("%OTA_PASS%", htmlEscape(current.otaPassword));
    page.replace("%STATUS_LED_PIN%", String(current.statusLedPin));

    String txOptions;
    for (int qdbm : kTxPowerOptionsQdbm) {
        txOptions += "<option value=\"" + String(qdbm) + "\"" + (qdbm == current.wifiTxPowerQdbm ? " selected" : "") +
                     ">" + String(qdbm / 4.0f, 1) + " dBm" + (qdbm == 78 ? " (max, default)" : "") + "</option>";
    }
    page.replace("%TX_POWER_OPTIONS%", txOptions);
    server.send(200, "text/html", page);
}

void WebUi::handleConfigPost() {
    DeviceConfig updated = configStore.load();
    updated.wifiSsid = server.arg("wifiSsid");
    updated.wifiPassword = server.arg("wifiPassword");
    updated.mqttHost = server.arg("mqttHost");
    int mqttPort = server.arg("mqttPort").toInt();
    if (mqttPort > 0) {
        updated.mqttPort = mqttPort;
    }
    updated.mqttUser = server.arg("mqttUser");
    updated.mqttPassword = server.arg("mqttPassword");
    updated.deviceId = server.arg("deviceId").substring(0, 14);
    updated.rs485RxPin = server.arg("rs485RxPin").toInt();
    updated.rs485TxPin = server.arg("rs485TxPin").toInt();
    updated.rs485DePin = server.arg("rs485DePin").toInt();

    String auxPinArg = server.arg("auxLightPin");
    updated.auxLightPin = auxPinArg.length() > 0 ? auxPinArg.toInt() : -1;
    updated.auxLightActiveLow = server.hasArg("auxLightActiveLow");
    updated.otaPassword = server.arg("otaPassword");

    String statusLedArg = server.arg("statusLedPin");
    updated.statusLedPin = statusLedArg.length() > 0 ? statusLedArg.toInt() : -1;

    int txPower = server.arg("wifiTxPower").toInt();
    for (int qdbm : kTxPowerOptionsQdbm) {
        if (qdbm == txPower) {
            updated.wifiTxPowerQdbm = txPower;
        }
    }

    configStore.save(updated);

    server.send(200, "text/html", "<p>Saved. Restarting&hellip;</p>");
    restartAtMs_ = millis() + 1000;
}

void WebUi::handleConfigReset() {
    configStore.reset();
    server.send(200, "text/html", "<p>Factory reset. Restarting into AP mode&hellip;</p>");
    restartAtMs_ = millis() + 1000;
}

void WebUi::handleLogsGet() {
    // Snapshot only, not live - for that, connect with telnet to port 23
    // (sends the same backlog, then streams new lines as they're logged).
    server.send(200, "text/plain", logBuffer.snapshot());
}

bool WebUi::isAuthorized() {
    return config_.otaPassword.isEmpty() || server.authenticate("admin", config_.otaPassword.c_str());
}

bool WebUi::requireAuth() {
    if (isAuthorized()) {
        return true;
    }
    server.requestAuthentication();
    return false;
}

void WebUi::handleUpdateGet() {
    if (!requireAuth()) {
        return;
    }
    server.send_P(200, "text/html", kUpdatePage);
}

void WebUi::handleUpdateUpload() {
    HTTPUpload &upload = server.upload();

    if (upload.status == UPLOAD_FILE_START) {
        // Checked here without sending a response: we're mid-multipart-body,
        // and responding early would confuse the server's upload state
        // machine. The actual 401 (if any) is sent from handleUpdateDone()
        // once the body has been fully consumed.
        updateAuthorized_ = isAuthorized();
        if (!updateAuthorized_) {
            logBuffer.println("[OTA] update rejected: bad or missing credentials");
            return;
        }
        logBuffer.printf("[OTA] update starting: %s\n", upload.filename.c_str());
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            Update.printError(logBuffer);
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (updateAuthorized_ && Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
            Update.printError(logBuffer);
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        if (updateAuthorized_) {
            if (Update.end(true)) {
                logBuffer.printf("[OTA] update successful: %u bytes\n", upload.totalSize);
            } else {
                Update.printError(logBuffer);
            }
        }
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        Update.end(false);
    }
}

void WebUi::handleUpdateDone() {
    if (!updateAuthorized_) {
        server.requestAuthentication();
        return;
    }

    bool ok = !Update.hasError();
    server.send(200, "text/html",
                ok ? "<p>Update OK. Restarting&hellip;</p>" : "<p>Update FAILED - check the serial log.</p>");
    if (ok) {
        restartAtMs_ = millis() + 1000;
    }
}
