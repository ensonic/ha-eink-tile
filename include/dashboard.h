#pragma once

#include <Arduino.h>
#include <limits.h>
#include "epd_e2266js0c1.h"

// Fixed-capacity 60-minute ring buffer (1 sample/min, fixed-point value * 10)
// Reusable across Temperature, Humidity, PM2.5, VOC, etc.
static constexpr uint8_t kSparklineCapacity = 60;
static constexpr int16_t kSparklineInvalid  = INT16_MIN;

struct SparklineHistory {
    int16_t  samples[kSparklineCapacity];
    uint8_t  head;
    uint8_t  count;
    uint32_t lastPushMs;

    void reset();
    void record(float value, bool valid, uint32_t nowMs);
    int16_t at(uint8_t index) const;
};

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
// 60-minute rolling sparklines, localized RFC 822/1123 date formatting, and fast vs. full
// refresh scheduling.
class Dashboard {
public:
    explicit Dashboard(EpdE2266JS0C1& epd);

    // Record a periodic sensor reading into the 60-minute sparkline ring buffers
    void recordSample(float temperatureC, bool tempValid, float humidityPct, bool humidValid);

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

    SparklineHistory _tempHistory;
    SparklineHistory _humidHistory;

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
