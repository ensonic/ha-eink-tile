#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "app_config.h"

class WebPortal {
public:
    using ActionCallback = void (*)();

    WebPortal();

    void begin(ConfigUpdatedCallback onConfigUpdated,
               ActionCallback onRefreshRequested,
               bool startFallbackAp);

    void loop();

    void startApMode();
    void stopApMode();

    bool isApActive() const { return _apActive; }
    bool isOtaInProgress() const { return _otaInProgress; }
    const String& apSsid() const { return _apSsid; }

    void updateLiveMetrics(float tempC,
                           bool tempValid,
                           float humidPct,
                           bool humidValid,
                           const char* sensorSource,
                           bool mqttConnected);

    void recordButtonEvent(const char* buttonName, const char* eventType);

private:
    WebServer _server;
    DNSServer _dnsServer;

    bool _apActive;
    String _apSsid;
    bool _otaInProgress;
    bool _otaCheckedMagic;
    String _otaError;

    float _liveTempC;
    bool _liveTempValid;
    float _liveHumidPct;
    bool _liveHumidValid;
    String _liveSensorSource;
    bool _liveMqttConnected;
    String _lastButtonEvent;

    ConfigUpdatedCallback _onConfigUpdated;
    ActionCallback _onRefreshRequested;

    void handleRoot();
    void handleGetConfig();
    void handlePostConfig();
    void handleScanWifi();
    void handlePostRefresh();
    void handlePostReboot();
    void handlePostOtaUpload();
    void handlePostOtaComplete();
    void handleCaptiveRedirect();
};
