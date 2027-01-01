#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#include "config.h"
#include "app_config.h"
#include "epd_probe.h"
#include "epd_e2266js0c1.h"
#include "dashboard.h"
#include "sensor_manager.h"
#include "button_manager.h"
#include "ha_mqtt.h"
#include "web_portal.h"
#include "ota_updater.h"
#include "power_manager.h"

static EpdE2266JS0C1 epd;
static Dashboard     dashboard(epd);
static SensorManager sensors;
static ButtonManager buttons;
static HaMqtt        haMqtt;
static WebPortal     webPortal;
static OtaUpdater    otaUpdater;

static bool     gForceSensorRead     = false;
static bool     gForceDashboardPoll  = false;
static uint32_t gLastSensorReadMs    = 0;
static uint32_t gLastDashboardPollMs = 0;
static uint32_t gLastWifiRetryMs     = 0;
static bool     gLastMqttConnected   = false;
static EpdProbeResult gDisplayProbe{};
static EpdDisplayId   gActiveDisplayId = EPD_DISPLAY_E2266JS0C1;

static void syncDeviceModel() {
    String model = EpdProbe::displayLabel(gActiveDisplayId);
    const char* src = sensors.sourceName();
    if (src && strcmp(src, "None") != 0) {
        model += " + ";
        model += src;
    }
    haMqtt.setDeviceModel(model);
}

static void syncDisplayInfo() {
    gActiveDisplayId = EpdProbe::resolveDisplayId(gAppConfig.displayType, gDisplayProbe);
    webPortal.updateDisplayInfo(EpdProbe::displayLabel(gDisplayProbe.detectedId),
                                EpdProbe::displayLabel(gActiveDisplayId),
                                gDisplayProbe.signature);
    syncDeviceModel();
}

static DashboardData buildDashboardData() {
    DashboardData data{};
    data.temperatureC     = sensors.temperatureC();
    data.tempValid        = sensors.tempValid();
    data.humidityPct      = sensors.humidityPct();
    data.humidValid       = sensors.humidValid();
    data.sensorSourceName = sensors.sourceName();
    data.wifiConnected    = (WiFi.status() == WL_CONNECTED);
    if (data.wifiConnected) {
        snprintf(data.ipAddress, sizeof(data.ipAddress), "%s", WiFi.localIP().toString().c_str());
    } else {
        data.ipAddress[0] = '\0';
    }
    data.apActive         = webPortal.isApActive();
    data.apSsid           = webPortal.apSsid().c_str();
    data.mqttConfigured   = (strlen(gAppConfig.mqttHost) > 0);
    data.mqttConnected    = haMqtt.isConnected();
    data.updateAvailable  = otaUpdater.updateAvailable();
    snprintf(data.latestVersion, sizeof(data.latestVersion), "%s", otaUpdater.latestVersion());
    data.locale           = gAppConfig.locale;
    return data;
}

static void syncLiveTelemetry() {
    syncDeviceModel();
    haMqtt.publishState(sensors.temperatureC(),
                        sensors.tempValid(),
                        sensors.humidityPct(),
                        sensors.humidValid());
    webPortal.updateLiveMetrics(sensors.temperatureC(),
                                sensors.tempValid(),
                                sensors.humidityPct(),
                                sensors.humidValid(),
                                sensors.sourceName(),
                                haMqtt.isConnected());
}

static void syncOtaState() {
    webPortal.updateOtaStatus(otaUpdater.latestVersion(),
                              otaUpdater.updateAvailable(),
                              otaUpdater.releaseUrl(),
                              otaUpdater.inProgress(),
                              otaUpdater.updatePercentage(),
                              otaUpdater.lastError());
    haMqtt.publishUpdateState(otaUpdater.installedVersion(),
                              otaUpdater.reportedLatestVersion(),
                              otaUpdater.releaseUrl(),
                              otaUpdater.inProgress(),
                              otaUpdater.updatePercentage());
}

static void onOtaStateChanged() {
    syncOtaState();
}

static void onOtaCheckRequested() {
    otaUpdater.requestCheck();
}

static void onOtaInstallRequested() {
    Serial.println("[OTA] Remote GitHub firmware install requested.");
    otaUpdater.requestInstall();
}

static void onHaRefreshRequested() {
    Serial.println("[HA] Immediate full display refresh requested.");
    dashboard.requestRefresh(true);
    gForceDashboardPoll = true;
}

static void onHaStatusTextReceived(const String& text) {
    Serial.printf("[HA] New display status text: %s\r\n", text.c_str());
    dashboard.setStatusText(text);
    gForceDashboardPoll = true;
}

static void onButtonEvent(uint8_t buttonIndex, ButtonEventType eventType) {
    if (buttonIndex >= MAX_BUTTONS) return;
    const char* evtStr  = ButtonManager::eventName(eventType);
    const char* btnName = gAppConfig.buttonName[buttonIndex];
    Serial.printf("[BTN] Button %u ('%s', GPIO %d): %s\r\n",
                  (unsigned)(buttonIndex + 1),
                  btnName,
                  (int)gAppConfig.buttonGpio[buttonIndex],
                  evtStr);
    haMqtt.publishButtonEvent(buttonIndex, evtStr);
    webPortal.recordButtonEvent(btnName, evtStr);
}

static void onConfigUpdated(bool wifiChanged, bool mqttChanged) {
    Serial.println("[CFG] Applying updated runtime configuration...");
    sensors.applyCalibration(gAppConfig.tempOffsetC, gAppConfig.humidOffsetPct);
    dashboard.setHistoryWindows(gAppConfig.tempHistoryMin, gAppConfig.humidHistoryMin);
    epd.setFlipped180(gAppConfig.flipDisplay);
    syncDisplayInfo();
    epd.setDisplayId(gActiveDisplayId);
    buttons.configure(gAppConfig.buttonGpio, isTouchButtonMode() ? BTN_MODE_TOUCH : BTN_MODE_GPIO);

    WiFi.setHostname(gAppConfig.hostname);

    if (hasConfiguredWifi() && (wifiChanged || WiFi.status() != WL_CONNECTED)) {
        Serial.printf("[WiFi] Reconnecting to SSID '%s'...\r\n", gAppConfig.wifiSsid);
        WiFi.disconnect();
        WiFi.begin(gAppConfig.wifiSsid, gAppConfig.wifiPassword);
        PowerMgmt::applyWifiPowerProfile(webPortal.isApActive());
    } else if (!hasConfiguredWifi() && !webPortal.isApActive()) {
        webPortal.startApMode();
    }

    if (mqttChanged || !haMqtt.isConnected()) {
        haMqtt.reconnect();
    }
    syncLiveTelemetry();

    gForceSensorRead    = true;
    gForceDashboardPoll = true;
    dashboard.requestRefresh(true);
}

static bool setupWifiNonBlocking() {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(gAppConfig.hostname);
    PowerMgmt::applyWifiPowerProfile(false);

    if (hasConfiguredWifi()) {
        Serial.printf("[WiFi] Connecting to SSID '%s'...\r\n", gAppConfig.wifiSsid);
        WiFi.begin(gAppConfig.wifiSsid, gAppConfig.wifiPassword);
        // Wait up to 8 seconds at boot so initial screen render can have Wi-Fi & NTP time
        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && (millis() - start < 8000UL)) {
            delay(200);
            Serial.print(".");
        }
        Serial.println();
        if (WiFi.status() == WL_CONNECTED) {
            PowerMgmt::applyWifiPowerProfile(false);
            Serial.printf("[WiFi] Connected! IP: %s (http://%s/), RSSI: %d dBm\r\n",
                          WiFi.localIP().toString().c_str(),
                          WiFi.localIP().toString().c_str(),
                          WiFi.RSSI());
            // Start SNTP after Wi-Fi is connected so the first UDP request doesn't hit a 15s backoff
            configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
            Serial.print("[NTP] Waiting for time sync");
            struct tm ti;
            for (int i = 0; i < 20; i++) {
                if (getLocalTime(&ti, 500)) {
                    Serial.println(" synced!");
                    break;
                }
                Serial.print(".");
            }
            Serial.println();
            return false; // No fallback AP needed
        } else {
            configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
            Serial.println("[WiFi] Not connected after 8s; starting fallback SoftAP while retrying in background.");
            return true; // Start fallback AP
        }
    } else {
        Serial.println("[WiFi] No Wi-Fi SSID configured in NVS; starting First-Time Setup SoftAP.");
        return true; // Start First-Time Setup AP
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\r\n==================================================");
    Serial.println("HA E-Ink Tile v" FW_VERSION " (E-Paper + Home Assistant)");
    Serial.println("==================================================");

    PowerMgmt::init();
    loadAppConfig();

    gDisplayProbe = EpdProbe::probe();
    syncDisplayInfo();
    Serial.printf("[EPD] Active display: %s (config='%s')\r\n",
                  EpdProbe::displayLabel(gActiveDisplayId),
                  gAppConfig.displayType);

    epd.begin(gActiveDisplayId);
    epd.setFlipped180(gAppConfig.flipDisplay);
    dashboard.setHistoryWindows(gAppConfig.tempHistoryMin, gAppConfig.humidHistoryMin);
    sensors.begin(epd);
    buttons.begin(onButtonEvent);
    buttons.configure(gAppConfig.buttonGpio, isTouchButtonMode() ? BTN_MODE_TOUCH : BTN_MODE_GPIO);

    bool startFallbackAp = setupWifiNonBlocking();
    otaUpdater.begin(onOtaStateChanged);
    webPortal.setHistorySources(&dashboard.tempHistory(), &dashboard.humidHistory());
    webPortal.begin(onConfigUpdated, onHaRefreshRequested, startFallbackAp,
                    onOtaCheckRequested, onOtaInstallRequested);
    haMqtt.begin(onHaRefreshRequested, onHaStatusTextReceived, onOtaInstallRequested);
    haMqtt.loop();
    if (haMqtt.isConnected()) {
        gLastMqttConnected = true;
        syncOtaState();
    }

    // Only wait 2s for DHT22 power-up stabilization if DHT22 may be used (and GPIO 32 isn't a button)
    bool allowDht = !isButtonUsingGpio(DHT_PIN);
    bool wantDht = sensors.needsBootStabilization(gAppConfig.sensorType, allowDht);
    if (wantDht) {
        delay(2000);
    }
    sensors.read(gAppConfig.sensorType, gAppConfig.tempOffsetC, gAppConfig.humidOffsetPct, wantDht, allowDht);
    dashboard.recordSample(sensors.temperatureC(), sensors.tempValid(),
                           sensors.humidityPct(), sensors.humidValid());
    syncLiveTelemetry();
    gLastSensorReadMs = millis();

    // Trigger initial full 3-color dashboard render
    dashboard.renderNow(buildDashboardData(), false);
}

void loop() {
    uint32_t now = millis();

    // 1. Drive non-blocking e-paper state machine, buttons, Web Portal & Serial CLI
    epd.loop();
    buttons.loop(epd.isBusy() || webPortal.isOtaInProgress() || otaUpdater.inProgress());
    webPortal.loop();
    pollSerialConfigCommands(onConfigUpdated);

    // 2. Maintain Wi-Fi, MQTT & GitHub OTA update checker
    if (hasConfiguredWifi()) {
        if (WiFi.status() == WL_CONNECTED && webPortal.isApActive()) {
            // Turn off fallback SoftAP once Station mode connects
            webPortal.stopApMode();
            dashboard.requestRefresh(false);
        } else if (WiFi.status() != WL_CONNECTED && (now - gLastWifiRetryMs >= 30000UL)) {
            gLastWifiRetryMs = now;
            WiFi.reconnect();
        }
    }
    haMqtt.loop();
    bool mqttConn = haMqtt.isConnected();
    if (mqttConn != gLastMqttConnected) {
        gLastMqttConnected = mqttConn;
        webPortal.updateLiveMetrics(sensors.temperatureC(),
                                    sensors.tempValid(),
                                    sensors.humidityPct(),
                                    sensors.humidValid(),
                                    sensors.sourceName(),
                                    mqttConn);
        if (mqttConn) {
            // Publish current firmware/update state whenever MQTT (re)connects
            syncOtaState();
        }
        gForceDashboardPoll = true;
    }

    otaUpdater.loop(WiFi.status() == WL_CONNECTED, epd.isBusy() || webPortal.isOtaInProgress());

    // 3. Periodic (or config-triggered) sensor read & MQTT publish
    if ((gForceSensorRead && !epd.isBusy()) || (now - gLastSensorReadMs >= SENSOR_INTERVAL_MS)) {
        gForceSensorRead  = false;
        gLastSensorReadMs = now;
        sensors.read(gAppConfig.sensorType, gAppConfig.tempOffsetC, gAppConfig.humidOffsetPct,
                     false, !isButtonUsingGpio(DHT_PIN));
        dashboard.recordSample(sensors.temperatureC(), sensors.tempValid(),
                               sensors.humidityPct(), sensors.humidValid());
        syncLiveTelemetry();
        gForceDashboardPoll = true;
    }

    // 4. Evaluate dashboard refresh policy at 4 Hz (or immediately on events) when idle
    if (!epd.isBusy() &&
        (gForceDashboardPoll || (now - gLastDashboardPollMs >= DASHBOARD_POLL_INTERVAL_MS))) {
        gForceDashboardPoll  = false;
        gLastDashboardPollMs = now;
        dashboard.loop(buildDashboardData());
    }

    bool busyActive = epd.isBusy() || webPortal.isOtaInProgress() || otaUpdater.inProgress();
    delay(busyActive ? LOOP_BUSY_DELAY_MS : LOOP_IDLE_DELAY_MS);
}
