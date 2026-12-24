#include "ha_mqtt.h"
#include "app_config.h"
#include "config.h"
#include <ArduinoJson.h>

HaMqtt* HaMqtt::_instance = nullptr;

HaMqtt::HaMqtt()
    : _mqtt(_wifiClient),
      _deviceModel("BWR E-Paper"),
      _lastConnectAttemptMs(0),
      _onRefresh(nullptr),
      _onMessage(nullptr),
      _onUpdateInstall(nullptr) {
    _instance = this;
}

void HaMqtt::begin(RefreshCallback onRefresh,
                   MessageCallback onMessage,
                   UpdateInstallCallback onUpdateInstall) {
    _onRefresh       = onRefresh;
    _onMessage       = onMessage;
    _onUpdateInstall = onUpdateInstall;

    // Build unique ID from ESP32 MAC address (last 3 bytes)
    uint64_t mac = ESP.getEfuseMac();
    char macSuffix[16];
    snprintf(macSuffix, sizeof(macSuffix), "%02x%02x%02x",
             (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));

    _deviceId         = String("ha_eink_tile_") + macSuffix;
    _baseTopic        = _deviceId;
    _stateTopic       = _baseTopic + "/state";
    _availTopic       = _baseTopic + "/status";
    _cmdRefreshTopic  = _baseTopic + "/cmd/refresh";
    _cmdTextTopic     = _baseTopic + "/cmd/text";
    _stateTextTopic   = _baseTopic + "/text";
    _updateStateTopic = _baseTopic + "/update/state";
    _updateCmdTopic   = _baseTopic + "/update/cmd";

    // Increase buffer size for Home Assistant Auto-Discovery JSON payloads
    _mqtt.setBufferSize(1024);
    _mqtt.setServer(gAppConfig.mqttHost, gAppConfig.mqttPort);
    _mqtt.setCallback(mqttCallbackTrampoline);
}

void HaMqtt::reconnect() {
    if (_mqtt.connected()) {
        _mqtt.disconnect();
    }
    _mqtt.setServer(gAppConfig.mqttHost, gAppConfig.mqttPort);
    _lastConnectAttemptMs = 0;
}

bool HaMqtt::isConnected() {
    return WiFi.status() == WL_CONNECTED && _mqtt.connected();
}

void HaMqtt::setDeviceModel(const String& model) {
    if (model.length() == 0 || model == _deviceModel) {
        return;
    }
    _deviceModel = model;
    if (isConnected()) {
        Serial.printf("[MQTT] Device model updated to '%s', refreshing Home Assistant discovery...\r\n",
                      _deviceModel.c_str());
        publishDiscovery();
    }
}

void HaMqtt::loop() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (strlen(gAppConfig.mqttHost) == 0) return;

    if (!_mqtt.connected()) {
        uint32_t now = millis();
        if (_lastConnectAttemptMs == 0 || (now - _lastConnectAttemptMs >= 15000UL)) {
            _lastConnectAttemptMs = now;
            tryConnect();
        }
    } else {
        _mqtt.loop();
    }
}

void HaMqtt::tryConnect() {
    Serial.printf("[MQTT] Connecting to %s:%u as %s...\r\n",
                  gAppConfig.mqttHost, gAppConfig.mqttPort, _deviceId.c_str());

    bool ok;
    if (strlen(gAppConfig.mqttUser) > 0) {
        ok = _mqtt.connect(_deviceId.c_str(), gAppConfig.mqttUser, gAppConfig.mqttPassword,
                           _availTopic.c_str(), 0, true, "offline");
    } else {
        ok = _mqtt.connect(_deviceId.c_str(),
                           _availTopic.c_str(), 0, true, "offline");
    }

    if (ok) {
        Serial.println("[MQTT] Connected! Publishing Home Assistant Auto-Discovery...");
        _mqtt.publish(_availTopic.c_str(), "online", true);
        _mqtt.subscribe(_cmdRefreshTopic.c_str());
        _mqtt.subscribe(_cmdTextTopic.c_str());
        _mqtt.subscribe(_updateCmdTopic.c_str());
        publishDiscovery();
    } else {
        Serial.printf("[MQTT] Connect failed (rc=%d), will retry in 15s.\r\n", _mqtt.state());
    }
}

static void addDeviceBlock(JsonDocument& doc, const String& deviceId, const String& deviceModel) {
    JsonObject dev = doc["device"].to<JsonObject>();
    JsonArray ids  = dev["identifiers"].to<JsonArray>();
    ids.add(deviceId);
    dev["name"]              = gAppConfig.deviceName;
    dev["model"]             = deviceModel;
    dev["manufacturer"]      = "DIY (ESP32 / Pervasive Displays)";
    dev["sw_version"]        = FW_VERSION;
    if (WiFi.status() == WL_CONNECTED) {
        dev["configuration_url"] = String("http://") + WiFi.localIP().toString() + "/";
    }
}

void HaMqtt::publishDiscovery() {
    String payload;

    // 1. Temperature Sensor
    {
        JsonDocument doc;
        doc["name"]                  = "Temperature";
        doc["unique_id"]             = _deviceId + "_temperature";
        doc["state_topic"]           = _stateTopic;
        doc["availability_topic"]    = _availTopic;
        doc["device_class"]          = "temperature";
        doc["state_class"]           = "measurement";
        doc["unit_of_measurement"]   = "°C";
        doc["value_template"]        = "{{ value_json.temperature }}";
        addDeviceBlock(doc, _deviceId, _deviceModel);
        serializeJson(doc, payload);
        String topic = "homeassistant/sensor/" + _deviceId + "/temperature/config";
        _mqtt.publish(topic.c_str(), payload.c_str(), true);
    }

    // 2. Humidity Sensor
    {
        payload = "";
        JsonDocument doc;
        doc["name"]                  = "Humidity";
        doc["unique_id"]             = _deviceId + "_humidity";
        doc["state_topic"]           = _stateTopic;
        doc["availability_topic"]    = _availTopic;
        doc["device_class"]          = "humidity";
        doc["state_class"]           = "measurement";
        doc["unit_of_measurement"]   = "%";
        doc["value_template"]        = "{{ value_json.humidity }}";
        addDeviceBlock(doc, _deviceId, _deviceModel);
        serializeJson(doc, payload);
        String topic = "homeassistant/sensor/" + _deviceId + "/humidity/config";
        _mqtt.publish(topic.c_str(), payload.c_str(), true);
    }

    // 3. Wi-Fi Signal Strength (RSSI)
    {
        payload = "";
        JsonDocument doc;
        doc["name"]                  = "Wi-Fi Signal";
        doc["unique_id"]             = _deviceId + "_rssi";
        doc["state_topic"]           = _stateTopic;
        doc["availability_topic"]    = _availTopic;
        doc["device_class"]          = "signal_strength";
        doc["state_class"]           = "measurement";
        doc["unit_of_measurement"]   = "dBm";
        doc["entity_category"]       = "diagnostic";
        doc["value_template"]        = "{{ value_json.rssi }}";
        addDeviceBlock(doc, _deviceId, _deviceModel);
        serializeJson(doc, payload);
        String topic = "homeassistant/sensor/" + _deviceId + "/rssi/config";
        _mqtt.publish(topic.c_str(), payload.c_str(), true);
    }

    // 4. Refresh Display Button
    {
        payload = "";
        JsonDocument doc;
        doc["name"]                  = "Refresh Display";
        doc["unique_id"]             = _deviceId + "_refresh";
        doc["command_topic"]         = _cmdRefreshTopic;
        doc["availability_topic"]    = _availTopic;
        doc["icon"]                  = "mdi:refresh";
        addDeviceBlock(doc, _deviceId, _deviceModel);
        serializeJson(doc, payload);
        String topic = "homeassistant/button/" + _deviceId + "/refresh/config";
        _mqtt.publish(topic.c_str(), payload.c_str(), true);
    }

    // 5. Custom Status Text Entity (for displaying Home Assistant messages on bottom bar)
    {
        payload = "";
        JsonDocument doc;
        doc["name"]                  = "Display Status Text";
        doc["unique_id"]             = _deviceId + "_text";
        doc["command_topic"]         = _cmdTextTopic;
        doc["state_topic"]           = _stateTextTopic;
        doc["availability_topic"]    = _availTopic;
        doc["icon"]                  = "mdi:message-text-outline";
        doc["max"]                   = 42;
        addDeviceBlock(doc, _deviceId, _deviceModel);
        serializeJson(doc, payload);
        String topic = "homeassistant/text/" + _deviceId + "/text/config";
        _mqtt.publish(topic.c_str(), payload.c_str(), true);
    }

    // 6. Configurable Physical Pushbuttons (both MQTT event entities + device_automation triggers)
    for (int i = 0; i < MAX_BUTTONS; i++) {
        String numStr    = String(i + 1);
        String btnTopic  = _baseTopic + "/btn/" + numStr + "/event";
        String evTopic   = "homeassistant/event/" + _deviceId + "/button_" + numStr + "/config";
        String daShort   = "homeassistant/device_automation/" + _deviceId + "/button_" + numStr + "_short_press/config";
        String daLong    = "homeassistant/device_automation/" + _deviceId + "/button_" + numStr + "_long_press/config";

        if (gAppConfig.buttonGpio[i] >= 0) {
            const char* btnName = (strlen(gAppConfig.buttonName[i]) > 0)
                                      ? gAppConfig.buttonName[i]
                                      : "Button";

            // 6a. MQTT Event entity (appears on the HA Device Page with live state & history)
            {
                payload = "";
                JsonDocument doc;
                doc["name"]               = btnName;
                doc["unique_id"]          = _deviceId + "_button_" + numStr;
                doc["state_topic"]        = btnTopic;
                doc["availability_topic"] = _availTopic;
                doc["device_class"]       = "button";
                JsonArray types = doc["event_types"].to<JsonArray>();
                types.add("short_press");
                types.add("long_press");
                addDeviceBlock(doc, _deviceId, _deviceModel);
                serializeJson(doc, payload);
                _mqtt.publish(evTopic.c_str(), payload.c_str(), true);
            }

            // 6b. MQTT Device Automation triggers (native HA Automation UI dropdowns)
            const char* triggerTypes[2]    = { "button_short_press", "button_long_press" };
            const char* triggerPayloads[2] = { "short_press",        "long_press" };
            const String* triggerTopics[2] = { &daShort,             &daLong };
            for (int t = 0; t < 2; t++) {
                payload = "";
                JsonDocument doc;
                doc["automation_type"] = "trigger";
                doc["type"]            = triggerTypes[t];
                doc["subtype"]         = String("button_") + numStr;
                doc["topic"]           = btnTopic;
                doc["value_template"]  = "{{ value_json.event_type }}";
                doc["payload"]         = triggerPayloads[t];
                addDeviceBlock(doc, _deviceId, _deviceModel);
                serializeJson(doc, payload);
                _mqtt.publish(triggerTopics[t]->c_str(), payload.c_str(), true);
            }
        } else {
            // Button disabled: clear retained discovery payloads so HA removes stale entities/triggers
            _mqtt.publish(evTopic.c_str(), "", true);
            _mqtt.publish(daShort.c_str(), "", true);
            _mqtt.publish(daLong.c_str(),  "", true);
        }
    }

    // 7. Firmware Update Entity (Home Assistant Settings -> Updates + 1-click GitHub OTA)
    {
        payload = "";
        JsonDocument doc;
        doc["name"]               = "Firmware";
        doc["unique_id"]          = _deviceId + "_firmware_update";
        doc["device_class"]       = "firmware";
        doc["title"]              = "HA E-Ink Tile";
        doc["state_topic"]        = _updateStateTopic;
        doc["command_topic"]      = _updateCmdTopic;
        doc["payload_install"]    = "install";
        doc["availability_topic"] = _availTopic;
        addDeviceBlock(doc, _deviceId, _deviceModel);
        serializeJson(doc, payload);
        String topic = "homeassistant/update/" + _deviceId + "/firmware/config";
        _mqtt.publish(topic.c_str(), payload.c_str(), true);
    }
}

void HaMqtt::refreshDiscovery() {
    if (isConnected()) {
        publishDiscovery();
    }
}

void HaMqtt::publishButtonEvent(uint8_t buttonIndex, const char* eventType) {
    if (buttonIndex >= MAX_BUTTONS || !eventType || !isConnected()) return;

    String topic = _baseTopic + "/btn/" + String(buttonIndex + 1) + "/event";
    JsonDocument doc;
    doc["event_type"] = eventType;
    String payload;
    serializeJson(doc, payload);

    // IMPORTANT: retain = false so HA restarts / reconnects never falsely trigger button actions
    _mqtt.publish(topic.c_str(), payload.c_str(), false);
    Serial.printf("[MQTT] Published button event to %s: %s\r\n", topic.c_str(), payload.c_str());
}

void HaMqtt::publishState(float temperatureC, bool tempValid, float humidityPct, bool humidValid) {
    if (!isConnected()) return;

    JsonDocument doc;
    if (tempValid && !isnan(temperatureC)) {
        doc["temperature"] = serialized(String(temperatureC, 1));
    }
    if (humidValid && !isnan(humidityPct)) {
        doc["humidity"]    = serialized(String(humidityPct, 1));
    }
    doc["rssi"] = WiFi.RSSI();

    String payload;
    serializeJson(doc, payload);
    _mqtt.publish(_stateTopic.c_str(), payload.c_str(), true);
    Serial.printf("[MQTT] Published state to %s: %s\r\n", _stateTopic.c_str(), payload.c_str());
}

void HaMqtt::publishUpdateState(const char* installedVersion,
                                const char* latestVersion,
                                const char* releaseUrl,
                                bool inProgress,
                                uint8_t updatePercentage) {
    if (!isConnected()) return;

    JsonDocument doc;
    doc["installed_version"] = installedVersion ? installedVersion : FW_VERSION;
    doc["latest_version"]    = (latestVersion && strlen(latestVersion) > 0)
                                   ? latestVersion
                                   : (installedVersion ? installedVersion : FW_VERSION);
    doc["title"]             = "HA E-Ink Tile";
    if (releaseUrl && strlen(releaseUrl) > 0) {
        doc["release_url"] = releaseUrl;
    }
    doc["in_progress"] = inProgress;
    if (inProgress) {
        doc["update_percentage"] = updatePercentage;
    }

    String payload;
    serializeJson(doc, payload);
    _mqtt.publish(_updateStateTopic.c_str(), payload.c_str(), true);
    Serial.printf("[MQTT] Published update state to %s: %s\r\n", _updateStateTopic.c_str(), payload.c_str());
}

void HaMqtt::mqttCallbackTrampoline(char* topic, byte* payload, unsigned int length) {
    if (_instance) {
        _instance->handleMessage(topic, payload, length);
    }
}

void HaMqtt::handleMessage(char* topic, byte* payload, unsigned int length) {
    String msg;
    msg.reserve(length + 1);
    for (unsigned int i = 0; i < length; i++) {
        msg += (char)payload[i];
    }

    String topicStr(topic);
    Serial.printf("[MQTT] Received on %s: %s\r\n", topic, msg.c_str());

    if (topicStr == _cmdRefreshTopic) {
        if (_onRefresh) _onRefresh();
    } else if (topicStr == _cmdTextTopic) {
        _mqtt.publish(_stateTextTopic.c_str(), msg.c_str(), true);
        if (_onMessage) _onMessage(msg);
    } else if (topicStr == _updateCmdTopic) {
        if (msg.equalsIgnoreCase("install") && _onUpdateInstall) {
            _onUpdateInstall();
        }
    }
}
