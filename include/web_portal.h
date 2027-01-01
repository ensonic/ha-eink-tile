#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "app_config.h"
#include "dashboard.h"

class WebPortal {
public:
    using ActionCallback = void (*)();

    WebPortal();

    void begin(ConfigUpdatedCallback onConfigUpdated,
               ActionCallback onRefreshRequested,
               bool startFallbackAp,
               ActionCallback onOtaCheckRequested = nullptr,
               ActionCallback onOtaInstallRequested = nullptr);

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
    void updateDisplayInfo(const char* detectedDisplay,
                           const char* activeDisplay,
                           const char* probeSignature);
    void updateOtaStatus(const char* latestVersion,
                         bool updateAvailable,
                         const char* releaseUrl,
                         bool inProgress,
                         uint8_t percentage,
                         const char* lastError);

    void setHistorySources(const SparklineHistory* tempHistory,
                           const SparklineHistory* humidHistory);

private:
    WebServer _server;
    DNSServer _dnsServer;

    bool _apActive;
    String _apSsid;
    bool _otaInProgress;
    bool _otaHighPerfActive;
    bool _otaCheckedMagic;
    String _otaError;

    float _liveTempC;
    bool _liveTempValid;
    float _liveHumidPct;
    bool _liveHumidValid;
    String _liveSensorSource;
    bool _liveMqttConnected;
    String _lastButtonEvent;
    String _displayDetected;
    String _displayActive;
    String _displayProbeSig;
    String _otaLatestVersion;
    bool _otaUpdateAvailable;
    String _otaReleaseUrl;
    bool _otaRemoteInProgress;
    uint8_t _otaRemotePct;
    String _otaRemoteError;

    const SparklineHistory* _tempHistory;
    const SparklineHistory* _humidHistory;

    ConfigUpdatedCallback _onConfigUpdated;
    ActionCallback _onRefreshRequested;
    ActionCallback _onOtaCheckRequested;
    ActionCallback _onOtaInstallRequested;

    void handleRoot();
    void handleGetConfig();
    void handleGetHistory();
    void handlePostConfig();
    void handleScanWifi();
    void handlePostRefresh();
    void handlePostReboot();
    void handlePostOtaUpload();
    void handlePostOtaComplete();
    void handlePostOtaCheck();
    void handlePostOtaInstall();
    void handleCaptiveRedirect();
};
