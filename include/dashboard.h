#pragma once

#include <Arduino.h>
#include "epd_e2266js0c1.h"

// Immutable snapshot of telemetry & connectivity passed from main.cpp to Dashboard
struct DashboardData {
    float       temperatureC;
    bool        tempValid;
    float       humidityPct;
    bool        humidValid;
    const char* sensorSourceName;
    bool        wifiConnected;
    char        ipAddress[20];
    bool        apActive;
    const char* apSsid;
    bool        mqttConfigured;
    bool        mqttConnected;
    bool        updateAvailable;
    char        latestVersion[20];
    const char* locale;           // "de" or "en"
};

// Owns all e-paper dashboard layout, 2-bit Roboto typography, anti-aliased icons/artwork,
// localized RFC 822/1123 date formatting, and fast vs. full refresh scheduling.
class Dashboard {
public:
    explicit Dashboard(EpdE2266JS0C1& epd);

    // Queue a refresh on the next loop() once the display is idle
    void requestRefresh(bool fullRefresh = false);

    // Set or clear custom status text pushed from Home Assistant
    void setStatusText(const String& text);

    // Render the dashboard immediately and start an e-paper refresh
    void renderNow(const DashboardData& data, bool preferFastUpdate);

    // Evaluate refresh schedule (forced, NTP sync, minute tick, 24h max, sensor delta)
    // and trigger renderNow() whenever the display is idle.
    void loop(const DashboardData& data);

private:
    EpdE2266JS0C1& _epd;

    bool     _forceRefresh;
    bool     _forceFullRefresh;
    uint32_t _lastDisplayMs;
    float    _lastDispTempC;
    float    _lastDispHumidPct;
    int      _lastDispMinute;
    int      _lastFullRefreshHour;
    int      _lastDispMood;
    bool     _lastDispWifiRed;
    bool     _lastDispMqttRed;
    bool     _lastDispUpdateRed;
    uint32_t _wifiRedPendingMs;
    uint32_t _mqttRedPendingMs;
    char     _lastIpAddress[20];
    String   _lastDispLatestVer;
    String   _lastDispDate;
    String   _customStatusText;
};
