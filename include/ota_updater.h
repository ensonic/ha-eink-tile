#pragma once

#include <Arduino.h>

// Checks GitHub Releases for newer firmware versions and performs 1-click HTTPS OTA updates
// triggered from Home Assistant MQTT Update entity or the on-device Web UI.
class OtaUpdater {
public:
    using StateChangedCallback = void (*)();

    OtaUpdater();

    void begin(StateChangedCallback onStateChanged);

    // Call periodically from loop(); skips network work while busyPaused (e.g. e-paper refresh)
    void loop(bool wifiConnected, bool busyPaused);

    // Queue an asynchronous check or install on the next idle loop()
    void requestCheck();
    void requestInstall();

    // SemVer comparison: returns >0 if a > b, 0 if equal, <0 if a < b
    static int compareSemVer(const char* a, const char* b);

    const char* installedVersion() const;
    const char* latestVersion() const { return _latestVersion.c_str(); }
    // Version reported to Home Assistant (never reports an older version than installed)
    const char* reportedLatestVersion() const;
    const char* releaseUrl() const { return _releaseUrl.c_str(); }
    const char* lastError() const { return _lastError.c_str(); }

    bool updateAvailable() const { return _updateAvailable; }
    bool inProgress() const { return _inProgress; }
    uint8_t updatePercentage() const { return _updatePercentage; }
    bool hasChecked() const { return _hasChecked; }

private:
    StateChangedCallback _onStateChanged;

    bool     _hasChecked;
    bool     _checkRequested;
    bool     _installRequested;
    bool     _updateAvailable;
    bool     _inProgress;
    uint8_t  _updatePercentage;
    uint32_t _wifiConnectedSinceMs;
    uint32_t _lastCheckMs;

    String _latestVersion;
    String _releaseUrl;
    String _lastError;

    void performCheck();
    void performInstall();
    void notifyStateChanged();
};
