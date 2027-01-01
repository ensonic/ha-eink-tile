#include "app_config.h"
#include "config.h"
#include "epd_probe.h"
#include <Preferences.h>
#include <WiFi.h>

AppConfig gAppConfig;
static Preferences sPrefs;
static String sSerialLine;

static const char* const kNvsNamespace = "eink_tile";
static const char* const kPasswordMask = "********";

static void safeCopyStr(char* dst, size_t dstSize, const char* src) {
    if (!src) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, dstSize - 1);
    dst[dstSize - 1] = '\0';
}

bool isAllowedButtonGpio(int pin, bool touchMode) {
    if (pin == -1) return true;
    const int8_t* list = touchMode ? kAllowedTouchPins : kAllowedButtonPins;
    size_t count = touchMode
        ? (sizeof(kAllowedTouchPins) / sizeof(kAllowedTouchPins[0]))
        : (sizeof(kAllowedButtonPins) / sizeof(kAllowedButtonPins[0]));
    for (size_t i = 0; i < count; i++) {
        if (list[i] == pin) return true;
    }
    return false;
}

bool isAllowedHistoryMinutes(int minutes) {
    size_t count = sizeof(kAllowedHistoryMinutes) / sizeof(kAllowedHistoryMinutes[0]);
    for (size_t i = 0; i < count; i++) {
        if ((int)kAllowedHistoryMinutes[i] == minutes) return true;
    }
    return false;
}

bool isTouchButtonMode() {
    return strcmp(gAppConfig.buttonMode, "touch") == 0;
}

bool isButtonUsingGpio(int pin) {
    for (int i = 0; i < MAX_BUTTONS; i++) {
        if (gAppConfig.buttonGpio[i] == pin) return true;
    }
    return false;
}

static void defaultButtonName(int idx, char* dst, size_t dstSize) {
    snprintf(dst, dstSize, "Button %d", idx + 1);
}

void setDefaultAppConfig() {
    memset(&gAppConfig, 0, sizeof(gAppConfig));
    safeCopyStr(gAppConfig.deviceName,   sizeof(gAppConfig.deviceName),   DEFAULT_DEVICE_NAME);
    safeCopyStr(gAppConfig.hostname,     sizeof(gAppConfig.hostname),     DEFAULT_HOSTNAME);
    safeCopyStr(gAppConfig.locale,       sizeof(gAppConfig.locale),       DEFAULT_LOCALE);
    safeCopyStr(gAppConfig.displayType,  sizeof(gAppConfig.displayType),  DEFAULT_DISPLAY_TYPE);
    gAppConfig.flipDisplay = false;
    safeCopyStr(gAppConfig.sensorType,   sizeof(gAppConfig.sensorType),   DEFAULT_SENSOR_TYPE);
    safeCopyStr(gAppConfig.wifiSsid,     sizeof(gAppConfig.wifiSsid),     "");
    safeCopyStr(gAppConfig.wifiPassword, sizeof(gAppConfig.wifiPassword), "");
    safeCopyStr(gAppConfig.mqttHost,     sizeof(gAppConfig.mqttHost),     "");
    gAppConfig.mqttPort = DEFAULT_MQTT_PORT;
    safeCopyStr(gAppConfig.mqttUser,     sizeof(gAppConfig.mqttUser),     "");
    safeCopyStr(gAppConfig.mqttPassword, sizeof(gAppConfig.mqttPassword), "");
    gAppConfig.tempOffsetC     = 0.0f;
    gAppConfig.humidOffsetPct  = 0.0f;
    gAppConfig.tempHistoryMin  = 60;
    gAppConfig.humidHistoryMin = 60;
    safeCopyStr(gAppConfig.buttonMode, sizeof(gAppConfig.buttonMode), "gpio");
    for (int i = 0; i < MAX_BUTTONS; i++) {
        gAppConfig.buttonGpio[i] = -1;
        defaultButtonName(i, gAppConfig.buttonName[i], sizeof(gAppConfig.buttonName[i]));
    }
}

void loadAppConfig() {
    setDefaultAppConfig();

    if (!sPrefs.begin(kNvsNamespace, true)) {
        Serial.println("[CFG] NVS namespace 'eink_tile' not initialized yet; using defaults.");
        return;
    }

    if (sPrefs.isKey("dev_name")) {
        String s = sPrefs.getString("dev_name", DEFAULT_DEVICE_NAME);
        safeCopyStr(gAppConfig.deviceName, sizeof(gAppConfig.deviceName), s.c_str());
    }
    if (sPrefs.isKey("hostname")) {
        String s = sPrefs.getString("hostname", DEFAULT_HOSTNAME);
        safeCopyStr(gAppConfig.hostname, sizeof(gAppConfig.hostname), s.c_str());
    }
    if (sPrefs.isKey("locale")) {
        String s = sPrefs.getString("locale", DEFAULT_LOCALE);
        safeCopyStr(gAppConfig.locale, sizeof(gAppConfig.locale), s.c_str());
    }
    if (sPrefs.isKey("disp_type")) {
        String s = sPrefs.getString("disp_type", DEFAULT_DISPLAY_TYPE);
        if (EpdProbe::isSupportedDisplayTypeConfig(s.c_str())) {
            safeCopyStr(gAppConfig.displayType, sizeof(gAppConfig.displayType), s.c_str());
        }
    }
    if (sPrefs.isKey("flip_180")) {
        gAppConfig.flipDisplay = sPrefs.getBool("flip_180", false);
    }
    if (sPrefs.isKey("sensor")) {
        String s = sPrefs.getString("sensor", DEFAULT_SENSOR_TYPE);
        safeCopyStr(gAppConfig.sensorType, sizeof(gAppConfig.sensorType), s.c_str());
    }
    if (sPrefs.isKey("wifi_ssid")) {
        String s = sPrefs.getString("wifi_ssid", "");
        safeCopyStr(gAppConfig.wifiSsid, sizeof(gAppConfig.wifiSsid), s.c_str());
    }
    if (sPrefs.isKey("wifi_pass")) {
        String s = sPrefs.getString("wifi_pass", "");
        safeCopyStr(gAppConfig.wifiPassword, sizeof(gAppConfig.wifiPassword), s.c_str());
    }
    if (sPrefs.isKey("mqtt_host")) {
        String s = sPrefs.getString("mqtt_host", "");
        safeCopyStr(gAppConfig.mqttHost, sizeof(gAppConfig.mqttHost), s.c_str());
    }
    if (sPrefs.isKey("mqtt_port")) {
        gAppConfig.mqttPort = sPrefs.getUShort("mqtt_port", DEFAULT_MQTT_PORT);
    }
    if (sPrefs.isKey("mqtt_user")) {
        String s = sPrefs.getString("mqtt_user", "");
        safeCopyStr(gAppConfig.mqttUser, sizeof(gAppConfig.mqttUser), s.c_str());
    }
    if (sPrefs.isKey("mqtt_pass")) {
        String s = sPrefs.getString("mqtt_pass", "");
        safeCopyStr(gAppConfig.mqttPassword, sizeof(gAppConfig.mqttPassword), s.c_str());
    }
    if (sPrefs.isKey("temp_c100")) {
        int16_t c100 = sPrefs.getShort("temp_c100", 0);
        gAppConfig.tempOffsetC = (float)c100 / 100.0f;
    }
    if (sPrefs.isKey("hum_p100")) {
        int16_t p100 = sPrefs.getShort("hum_p100", 0);
        gAppConfig.humidOffsetPct = (float)p100 / 100.0f;
    }
    if (sPrefs.isKey("t_hist_m")) {
        uint16_t m = sPrefs.getUShort("t_hist_m", 60);
        if (isAllowedHistoryMinutes((int)m)) gAppConfig.tempHistoryMin = m;
    }
    if (sPrefs.isKey("h_hist_m")) {
        uint16_t m = sPrefs.getUShort("h_hist_m", 60);
        if (isAllowedHistoryMinutes((int)m)) gAppConfig.humidHistoryMin = m;
    }
    if (sPrefs.isKey("btn_mode")) {
        String s = sPrefs.getString("btn_mode", "gpio");
        if (s == "touch" || s == "gpio") {
            safeCopyStr(gAppConfig.buttonMode, sizeof(gAppConfig.buttonMode), s.c_str());
        }
    }
    bool touchMode = isTouchButtonMode();
    for (int i = 0; i < MAX_BUTTONS; i++) {
        char pinKey[12], nameKey[12];
        snprintf(pinKey,  sizeof(pinKey),  "btn%d_pin",  i + 1);
        snprintf(nameKey, sizeof(nameKey), "btn%d_name", i + 1);
        if (sPrefs.isKey(pinKey)) {
            int pin = (int)sPrefs.getShort(pinKey, -1);
            bool dup = false;
            if (pin >= 0) {
                for (int j = 0; j < i; j++) {
                    if (gAppConfig.buttonGpio[j] == pin) dup = true;
                }
            }
            gAppConfig.buttonGpio[i] = (isAllowedButtonGpio(pin, touchMode) && !dup) ? (int8_t)pin : -1;
        }
        if (sPrefs.isKey(nameKey)) {
            String s = sPrefs.getString(nameKey, "");
            s.trim();
            if (s.length() > 0) {
                safeCopyStr(gAppConfig.buttonName[i], sizeof(gAppConfig.buttonName[i]), s.c_str());
            }
        }
    }

    sPrefs.end();

    Serial.printf("[CFG] Loaded NVS config: name='%s', host='%s', locale='%s', display='%s', sensor='%s', ssid='%s', mqtt='%s:%u', offsets=(%.2f C, %.2f %%), btn_mode='%s', btns=(%d,%d,%d,%d)\r\n",
                  gAppConfig.deviceName,
                  gAppConfig.hostname,
                  gAppConfig.locale,
                  gAppConfig.displayType,
                  gAppConfig.sensorType,
                  gAppConfig.wifiSsid,
                  gAppConfig.mqttHost,
                  (unsigned)gAppConfig.mqttPort,
                  gAppConfig.tempOffsetC,
                  gAppConfig.humidOffsetPct,
                  gAppConfig.buttonMode,
                  (int)gAppConfig.buttonGpio[0],
                  (int)gAppConfig.buttonGpio[1],
                  (int)gAppConfig.buttonGpio[2],
                  (int)gAppConfig.buttonGpio[3]);
}

void saveAppConfig() {
    if (!sPrefs.begin(kNvsNamespace, false)) {
        Serial.println("[CFG] ERROR: Failed to open NVS namespace 'eink_tile' for writing!");
        return;
    }

    sPrefs.putString("dev_name",  gAppConfig.deviceName);
    sPrefs.putString("hostname",  gAppConfig.hostname);
    sPrefs.putString("locale",    gAppConfig.locale);
    sPrefs.putString("disp_type", gAppConfig.displayType);
    sPrefs.putBool("flip_180",    gAppConfig.flipDisplay);
    sPrefs.putString("sensor",    gAppConfig.sensorType);
    sPrefs.putString("wifi_ssid", gAppConfig.wifiSsid);
    sPrefs.putString("wifi_pass", gAppConfig.wifiPassword);
    sPrefs.putString("mqtt_host", gAppConfig.mqttHost);
    sPrefs.putUShort("mqtt_port", gAppConfig.mqttPort);
    sPrefs.putString("mqtt_user", gAppConfig.mqttUser);
    sPrefs.putString("mqtt_pass", gAppConfig.mqttPassword);
    sPrefs.putShort("temp_c100",  (int16_t)lroundf(gAppConfig.tempOffsetC * 100.0f));
    sPrefs.putShort("hum_p100",   (int16_t)lroundf(gAppConfig.humidOffsetPct * 100.0f));
    sPrefs.putUShort("t_hist_m",  gAppConfig.tempHistoryMin);
    sPrefs.putUShort("h_hist_m",  gAppConfig.humidHistoryMin);
    sPrefs.putString("btn_mode",  gAppConfig.buttonMode);
    for (int i = 0; i < MAX_BUTTONS; i++) {
        char pinKey[12], nameKey[12];
        snprintf(pinKey,  sizeof(pinKey),  "btn%d_pin",  i + 1);
        snprintf(nameKey, sizeof(nameKey), "btn%d_name", i + 1);
        sPrefs.putShort(pinKey, (int16_t)gAppConfig.buttonGpio[i]);
        sPrefs.putString(nameKey, gAppConfig.buttonName[i]);
    }

    sPrefs.end();
    Serial.println("[CFG] Saved configuration to NVS ('eink_tile').");
}

bool hasConfiguredWifi() {
    return strlen(gAppConfig.wifiSsid) > 0 &&
           strcmp(gAppConfig.wifiSsid, "YOUR_WIFI_SSID") != 0;
}

void serializeAppConfigJson(JsonObject obj, bool maskPasswords) {
    obj["device_name"]      = gAppConfig.deviceName;
    obj["hostname"]         = gAppConfig.hostname;
    obj["locale"]           = gAppConfig.locale;
    obj["display_type"]     = gAppConfig.displayType;
    obj["flip_display"]     = gAppConfig.flipDisplay;
    obj["sensor_type"]      = gAppConfig.sensorType;
    obj["wifi_ssid"]        = gAppConfig.wifiSsid;
    if (maskPasswords) {
        obj["wifi_password"] = (strlen(gAppConfig.wifiPassword) > 0) ? kPasswordMask : "";
    } else {
        obj["wifi_password"] = gAppConfig.wifiPassword;
    }
    obj["mqtt_host"]        = gAppConfig.mqttHost;
    obj["mqtt_port"]        = gAppConfig.mqttPort;
    obj["mqtt_user"]        = gAppConfig.mqttUser;
    if (maskPasswords) {
        obj["mqtt_password"] = (strlen(gAppConfig.mqttPassword) > 0) ? kPasswordMask : "";
    } else {
        obj["mqtt_password"] = gAppConfig.mqttPassword;
    }
    obj["temp_offset_c"]    = serialized(String(gAppConfig.tempOffsetC, 2));
    obj["humid_offset_pct"] = serialized(String(gAppConfig.humidOffsetPct, 2));
    obj["temp_history_min"] = gAppConfig.tempHistoryMin;
    obj["humid_history_min"] = gAppConfig.humidHistoryMin;
    obj["button_mode"]      = gAppConfig.buttonMode;
    for (int i = 0; i < MAX_BUTTONS; i++) {
        char gpioKey[12], nameKey[12];
        snprintf(gpioKey, sizeof(gpioKey), "btn%d_gpio", i + 1);
        snprintf(nameKey, sizeof(nameKey), "btn%d_name", i + 1);
        obj[gpioKey] = gAppConfig.buttonGpio[i];
        obj[nameKey] = gAppConfig.buttonName[i];
    }
}

bool updateAppConfigFromJson(JsonObjectConst obj,
                             bool& outWifiChanged,
                             bool& outMqttChanged,
                             String* outError) {
    outWifiChanged = false;
    outMqttChanged = false;
    bool anyChanged = false;
    if (outError) *outError = "";

    // Resolve target button_mode first so GPIO validation uses the matching allowlist
    char proposedMode[8];
    safeCopyStr(proposedMode, sizeof(proposedMode), gAppConfig.buttonMode);
    if (!obj["button_mode"].isNull()) {
        const char* v = obj["button_mode"].as<const char*>();
        if (!v || (strcmp(v, "gpio") != 0 && strcmp(v, "touch") != 0)) {
            if (outError) {
                *outError = String("Invalid button_mode (expected 'gpio' or 'touch')");
            }
            return false;
        }
        safeCopyStr(proposedMode, sizeof(proposedMode), v);
    }
    bool proposedTouchMode = (strcmp(proposedMode, "touch") == 0);

    // Validate button GPIOs first (allowlist + no duplicates) before mutating any state
    int8_t proposedPins[MAX_BUTTONS];
    for (int i = 0; i < MAX_BUTTONS; i++) {
        proposedPins[i] = gAppConfig.buttonGpio[i];
        char gpioKey[12];
        snprintf(gpioKey, sizeof(gpioKey), "btn%d_gpio", i + 1);
        if (!obj[gpioKey].isNull()) {
            int pin = obj[gpioKey].as<int>();
            if (!isAllowedButtonGpio(pin, proposedTouchMode)) {
                if (outError) {
                    *outError = String("Invalid GPIO ") + pin + " for Button " + (i + 1) +
                                " in '" + proposedMode + "' mode";
                }
                return false;
            }
            proposedPins[i] = (int8_t)pin;
        } else if (!isAllowedButtonGpio(proposedPins[i], proposedTouchMode)) {
            // Auto-clear previously saved pin that is incompatible with newly selected mode
            proposedPins[i] = -1;
        }
    }
    for (int i = 0; i < MAX_BUTTONS; i++) {
        if (proposedPins[i] < 0) continue;
        for (int j = i + 1; j < MAX_BUTTONS; j++) {
            if (proposedPins[i] == proposedPins[j]) {
                if (outError) {
                    *outError = String("Duplicate GPIO ") + proposedPins[i] +
                                " assigned to Button " + (i + 1) + " and Button " + (j + 1);
                }
                return false;
            }
        }
    }

    if (!obj["device_name"].isNull()) {
        const char* v = obj["device_name"].as<const char*>();
        if (v && strcmp(v, gAppConfig.deviceName) != 0) {
            safeCopyStr(gAppConfig.deviceName, sizeof(gAppConfig.deviceName), v);
            outMqttChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["hostname"].isNull()) {
        const char* v = obj["hostname"].as<const char*>();
        if (v && strlen(v) > 0 && strcmp(v, gAppConfig.hostname) != 0) {
            safeCopyStr(gAppConfig.hostname, sizeof(gAppConfig.hostname), v);
            outWifiChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["locale"].isNull()) {
        const char* v = obj["locale"].as<const char*>();
        if (v && (strcmp(v, "de") == 0 || strcmp(v, "en") == 0) && strcmp(v, gAppConfig.locale) != 0) {
            safeCopyStr(gAppConfig.locale, sizeof(gAppConfig.locale), v);
            anyChanged = true;
        }
    }
    if (!obj["display_type"].isNull()) {
        const char* v = obj["display_type"].as<const char*>();
        if (EpdProbe::isSupportedDisplayTypeConfig(v) && strcmp(v, gAppConfig.displayType) != 0) {
            safeCopyStr(gAppConfig.displayType, sizeof(gAppConfig.displayType), v);
            anyChanged = true;
        }
    }
    if (!obj["flip_display"].isNull()) {
        bool f = obj["flip_display"].as<bool>();
        if (f != gAppConfig.flipDisplay) {
            gAppConfig.flipDisplay = f;
            anyChanged = true;
        }
    }
    if (!obj["sensor_type"].isNull()) {
        const char* v = obj["sensor_type"].as<const char*>();
        bool validSensor = v && (strcmp(v, "auto") == 0 ||
                                 strcmp(v, "sht4x") == 0 ||
                                 strcmp(v, "dht22") == 0 ||
                                 strcmp(v, "epd") == 0);
        if (validSensor && strcmp(v, gAppConfig.sensorType) != 0) {
            safeCopyStr(gAppConfig.sensorType, sizeof(gAppConfig.sensorType), v);
            anyChanged = true;
        }
    }
    if (!obj["wifi_ssid"].isNull()) {
        const char* v = obj["wifi_ssid"].as<const char*>();
        if (v && strcmp(v, gAppConfig.wifiSsid) != 0) {
            safeCopyStr(gAppConfig.wifiSsid, sizeof(gAppConfig.wifiSsid), v);
            outWifiChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["wifi_password"].isNull()) {
        const char* v = obj["wifi_password"].as<const char*>();
        if (v && strcmp(v, kPasswordMask) != 0 && strcmp(v, gAppConfig.wifiPassword) != 0) {
            safeCopyStr(gAppConfig.wifiPassword, sizeof(gAppConfig.wifiPassword), v);
            outWifiChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["mqtt_host"].isNull()) {
        const char* v = obj["mqtt_host"].as<const char*>();
        if (v && strcmp(v, gAppConfig.mqttHost) != 0) {
            safeCopyStr(gAppConfig.mqttHost, sizeof(gAppConfig.mqttHost), v);
            outMqttChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["mqtt_port"].isNull()) {
        uint16_t p = obj["mqtt_port"].as<uint16_t>();
        if (p > 0 && p != gAppConfig.mqttPort) {
            gAppConfig.mqttPort = p;
            outMqttChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["mqtt_user"].isNull()) {
        const char* v = obj["mqtt_user"].as<const char*>();
        if (v && strcmp(v, gAppConfig.mqttUser) != 0) {
            safeCopyStr(gAppConfig.mqttUser, sizeof(gAppConfig.mqttUser), v);
            outMqttChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["mqtt_password"].isNull()) {
        const char* v = obj["mqtt_password"].as<const char*>();
        if (v && strcmp(v, kPasswordMask) != 0 && strcmp(v, gAppConfig.mqttPassword) != 0) {
            safeCopyStr(gAppConfig.mqttPassword, sizeof(gAppConfig.mqttPassword), v);
            outMqttChanged = true;
            anyChanged = true;
        }
    }
    if (!obj["temp_offset_c"].isNull()) {
        float f = obj["temp_offset_c"].as<float>();
        if (fabsf(f - gAppConfig.tempOffsetC) > 0.001f) {
            gAppConfig.tempOffsetC = f;
            anyChanged = true;
        }
    }
    if (!obj["humid_offset_pct"].isNull()) {
        float f = obj["humid_offset_pct"].as<float>();
        if (fabsf(f - gAppConfig.humidOffsetPct) > 0.001f) {
            gAppConfig.humidOffsetPct = f;
            anyChanged = true;
        }
    }
    if (!obj["temp_history_min"].isNull()) {
        int m = obj["temp_history_min"].as<int>();
        if (!isAllowedHistoryMinutes(m)) {
            if (outError) {
                *outError = String("Invalid temp_history_min (expected 0, 60, 180, 360, 720, or 1440)");
            }
            return false;
        }
        if ((uint16_t)m != gAppConfig.tempHistoryMin) {
            gAppConfig.tempHistoryMin = (uint16_t)m;
            anyChanged = true;
        }
    }
    if (!obj["humid_history_min"].isNull()) {
        int m = obj["humid_history_min"].as<int>();
        if (!isAllowedHistoryMinutes(m)) {
            if (outError) {
                *outError = String("Invalid humid_history_min (expected 0, 60, 180, 360, 720, or 1440)");
            }
            return false;
        }
        if ((uint16_t)m != gAppConfig.humidHistoryMin) {
            gAppConfig.humidHistoryMin = (uint16_t)m;
            anyChanged = true;
        }
    }

    if (strcmp(proposedMode, gAppConfig.buttonMode) != 0) {
        safeCopyStr(gAppConfig.buttonMode, sizeof(gAppConfig.buttonMode), proposedMode);
        anyChanged = true;
    }

    for (int i = 0; i < MAX_BUTTONS; i++) {
        if (proposedPins[i] != gAppConfig.buttonGpio[i]) {
            gAppConfig.buttonGpio[i] = proposedPins[i];
            outMqttChanged = true;
            anyChanged = true;
        }
        char nameKey[12];
        snprintf(nameKey, sizeof(nameKey), "btn%d_name", i + 1);
        if (!obj[nameKey].isNull()) {
            String s = obj[nameKey].as<String>();
            s.trim();
            char buf[24];
            if (s.length() == 0) {
                defaultButtonName(i, buf, sizeof(buf));
            } else {
                safeCopyStr(buf, sizeof(buf), s.c_str());
            }
            if (strcmp(buf, gAppConfig.buttonName[i]) != 0) {
                safeCopyStr(gAppConfig.buttonName[i], sizeof(gAppConfig.buttonName[i]), buf);
                outMqttChanged = true;
                anyChanged = true;
            }
        }
    }

    return anyChanged;
}

void pollSerialConfigCommands(ConfigUpdatedCallback onUpdated) {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == '\r') continue;
        if (c == '\n') {
            sSerialLine.trim();
            if (sSerialLine == "GET_CONFIG") {
                JsonDocument doc;
                JsonObject obj = doc.to<JsonObject>();
                serializeAppConfigJson(obj, true);
                obj["wifi_connected"] = (WiFi.status() == WL_CONNECTED);
                obj["wifi_ip"]        = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : "";
                String out;
                serializeJson(doc, out);
                Serial.printf("[CFG-JSON] %s\r\n", out.c_str());
            } else if (sSerialLine.startsWith("CONFIG ")) {
                String jsonPart = sSerialLine.substring(7);
                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, jsonPart);
                if (err) {
                    Serial.printf("[CFG-ERR] Invalid JSON: %s\r\n", err.c_str());
                } else {
                    bool wifiChanged = false, mqttChanged = false;
                    String valErr;
                    updateAppConfigFromJson(doc.as<JsonObjectConst>(), wifiChanged, mqttChanged, &valErr);
                    if (valErr.length() > 0) {
                        Serial.printf("[CFG-ERR] %s\r\n", valErr.c_str());
                    } else {
                        saveAppConfig();
                        Serial.println("[CFG-OK] Saved configuration to NVS.");
                        if (onUpdated) {
                            onUpdated(wifiChanged, mqttChanged);
                        }
                        JsonDocument outDoc;
                        JsonObject obj = outDoc.to<JsonObject>();
                        serializeAppConfigJson(obj, true);
                        obj["wifi_connected"] = (WiFi.status() == WL_CONNECTED);
                        obj["wifi_ip"]        = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : "";
                        String out;
                        serializeJson(outDoc, out);
                        Serial.printf("[CFG-JSON] %s\r\n", out.c_str());
                    }
                }
            }
            sSerialLine = "";
        } else if (sSerialLine.length() < 1024) {
            sSerialLine += c;
        }
    }
}
