#include "ota_updater.h"
#include "config.h"
#include "power_manager.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>

static constexpr uint32_t kInitialCheckDelayMs = 10000UL; // Wait 10s after Wi-Fi connect before first check
static constexpr uint32_t kRetryCheckDelayMs   = 300000UL; // Retry failed checks after 5 min

static void parseSemVer(const char* s, int& major, int& minor, int& patch) {
    major = 0;
    minor = 0;
    patch = 0;
    if (!s) return;
    if (*s == 'v' || *s == 'V') s++;
    sscanf(s, "%d.%d.%d", &major, &minor, &patch);
}

int OtaUpdater::compareSemVer(const char* a, const char* b) {
    int aMaj, aMin, aPat, bMaj, bMin, bPat;
    parseSemVer(a, aMaj, aMin, aPat);
    parseSemVer(b, bMaj, bMin, bPat);
    if (aMaj != bMaj) return (aMaj > bMaj) ? 1 : -1;
    if (aMin != bMin) return (aMin > bMin) ? 1 : -1;
    if (aPat != bPat) return (aPat > bPat) ? 1 : -1;
    return 0;
}

OtaUpdater::OtaUpdater()
    : _onStateChanged(nullptr),
      _hasChecked(false),
      _checkRequested(false),
      _installRequested(false),
      _updateAvailable(false),
      _inProgress(false),
      _updatePercentage(0),
      _wifiConnectedSinceMs(0),
      _lastCheckMs(0),
      _latestVersion(FW_VERSION),
      _releaseUrl(String("https://github.com/") + GITHUB_RELEASE_REPO + "/releases"),
      _lastError("") {
}

void OtaUpdater::begin(StateChangedCallback onStateChanged) {
    _onStateChanged = onStateChanged;
}

const char* OtaUpdater::installedVersion() const {
    return FW_VERSION;
}

const char* OtaUpdater::reportedLatestVersion() const {
    return _updateAvailable ? _latestVersion.c_str() : FW_VERSION;
}

void OtaUpdater::requestCheck() {
    _checkRequested = true;
}

void OtaUpdater::requestInstall() {
    _installRequested = true;
}

void OtaUpdater::notifyStateChanged() {
    if (_onStateChanged) {
        _onStateChanged();
    }
}

void OtaUpdater::loop(bool wifiConnected, bool busyPaused) {
    if (!wifiConnected) {
        _wifiConnectedSinceMs = 0;
        return;
    }

    uint32_t now = millis();
    if (_wifiConnectedSinceMs == 0) {
        _wifiConnectedSinceMs = (now == 0) ? 1 : now;
    }

    if (busyPaused || _inProgress) {
        return;
    }

    if (_installRequested) {
        _installRequested = false;
        performInstall();
        return;
    }

    bool periodicDue = false;
    if (!_hasChecked) {
        if ((now - _wifiConnectedSinceMs) >= kInitialCheckDelayMs &&
            (_lastCheckMs == 0 || (now - _lastCheckMs) >= kRetryCheckDelayMs)) {
            periodicDue = true;
        }
    } else if ((now - _lastCheckMs) >= OTA_CHECK_INTERVAL_MS) {
        periodicDue = true;
    }

    if (_checkRequested || periodicDue) {
        _checkRequested = false;
        performCheck();
    }
}

void OtaUpdater::performCheck() {
    PowerMgmt::HighPerfGuard perfGuard("GitHub OTA check");
    _lastCheckMs = millis();
    _lastError   = "";

    String url = String("https://github.com/") + GITHUB_RELEASE_REPO + "/releases/latest";
    Serial.printf("[OTA] Checking GitHub releases: %s\r\n", url.c_str());

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(10);

    HTTPClient http;
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setTimeout(10000);
    const char* headerKeys[] = { "Location" };
    http.collectHeaders(headerKeys, 1);

    if (!http.begin(client, url)) {
        _lastError = "HTTP begin failed";
        Serial.println("[OTA] Check failed: HTTPClient::begin() returned false.");
        return;
    }
    http.addHeader("User-Agent", String("ha-eink-tile/") + FW_VERSION);

    int code = http.sendRequest("HEAD");
    String loc = http.header("Location");
    http.end();

    if ((code == HTTP_CODE_FOUND || code == HTTP_CODE_MOVED_PERMANENTLY || code == 307 || code == 308) &&
        loc.length() > 0) {
        int tagIdx = loc.indexOf("/releases/tag/");
        if (tagIdx >= 0) {
            String tag = loc.substring(tagIdx + 14);
            int qIdx = tag.indexOf('?');
            if (qIdx >= 0) tag = tag.substring(0, qIdx);
            tag.trim();

            String ver = tag;
            if (ver.startsWith("v") || ver.startsWith("V")) {
                ver = ver.substring(1);
            }

            if (ver.length() > 0 && isdigit(ver[0])) {
                bool prevAvail = _updateAvailable;
                String prevVer = _latestVersion;

                _hasChecked      = true;
                _latestVersion   = ver;
                _releaseUrl      = loc;
                _updateAvailable = (compareSemVer(ver.c_str(), FW_VERSION) > 0);

                Serial.printf("[OTA] Latest GitHub release: v%s (installed: v%s, update=%s)\r\n",
                              _latestVersion.c_str(), FW_VERSION,
                              _updateAvailable ? "AVAILABLE" : "up-to-date");

                if (!prevAvail && _updateAvailable) {
                    notifyStateChanged();
                } else if (prevAvail != _updateAvailable || prevVer != _latestVersion || !_hasChecked) {
                    notifyStateChanged();
                } else {
                    // Always publish at least once after first successful check
                    notifyStateChanged();
                }
                return;
            }
        }
        _lastError = "No release tag found in redirect";
        Serial.printf("[OTA] Unexpected redirect location: %s\r\n", loc.c_str());
    } else if (code == HTTP_CODE_OK) {
        // Repo exists but has no published releases yet
        _hasChecked      = true;
        _updateAvailable = false;
        _latestVersion   = FW_VERSION;
        Serial.println("[OTA] No GitHub releases published yet.");
        notifyStateChanged();
    } else {
        _lastError = String("HTTP ") + code;
        Serial.printf("[OTA] Check failed: HTTP %d\r\n", code);
    }
}

void OtaUpdater::performInstall() {
    PowerMgmt::HighPerfGuard perfGuard("GitHub OTA install");
    // Re-check first if we haven't checked yet
    if (!_hasChecked) {
        performCheck();
    }
    if (!_updateAvailable || _latestVersion.length() == 0) {
        _lastError = "Already up to date";
        Serial.printf("[OTA] Install skipped: already on v%s (latest v%s)\r\n",
                      FW_VERSION, _latestVersion.c_str());
        notifyStateChanged();
        return;
    }

    String binName = String("ha-eink-tile-v") + _latestVersion + ".bin";
    String url = String("https://github.com/") + GITHUB_RELEASE_REPO +
                 "/releases/download/v" + _latestVersion + "/" + binName;

    Serial.printf("[OTA] Downloading firmware v%s from %s...\r\n", _latestVersion.c_str(), url.c_str());
    _inProgress       = true;
    _updatePercentage = 0;
    _lastError        = "";
    notifyStateChanged();

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(20);

    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(20000);

    if (!http.begin(client, url)) {
        _lastError  = "HTTP begin failed";
        _inProgress = false;
        Serial.println("[OTA] Download failed: HTTPClient::begin() returned false.");
        notifyStateChanged();
        return;
    }
    http.addHeader("User-Agent", String("ha-eink-tile/") + FW_VERSION);

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        _lastError  = String("Download HTTP ") + code;
        _inProgress = false;
        http.end();
        Serial.printf("[OTA] Download failed: HTTP %d\r\n", code);
        notifyStateChanged();
        return;
    }

    int contentLen = http.getSize();
    Serial.printf("[OTA] Streaming %d bytes to flash...\r\n", contentLen);
    if (!Update.begin((contentLen > 0) ? (size_t)contentLen : UPDATE_SIZE_UNKNOWN, U_FLASH)) {
        _lastError  = Update.errorString();
        _inProgress = false;
        http.end();
        Serial.printf("[OTA] Update.begin failed: %s\r\n", _lastError.c_str());
        notifyStateChanged();
        return;
    }

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buf[2048];
    size_t totalWritten = 0;
    bool checkedMagic   = false;
    uint8_t lastPct     = 0;
    uint32_t lastDataMs = millis();

    while (http.connected() && (contentLen <= 0 || totalWritten < (size_t)contentLen)) {
        size_t avail = stream->available();
        if (avail > 0) {
            size_t toRead = (avail > sizeof(buf)) ? sizeof(buf) : avail;
            int n = stream->readBytes(buf, toRead);
            if (n > 0) {
                lastDataMs = millis();
                if (!checkedMagic) {
                    checkedMagic = true;
                    if (buf[0] != 0xE9) {
                        _lastError = "Invalid ESP32 binary (missing 0xE9 magic)";
                        Update.abort();
                        break;
                    }
                }
                size_t w = Update.write(buf, (size_t)n);
                if (w != (size_t)n) {
                    _lastError = Update.errorString();
                    Update.abort();
                    break;
                }
                totalWritten += w;
                if (contentLen > 0) {
                    uint8_t pct = (uint8_t)min(99UL, (unsigned long)((totalWritten * 100ULL) / (size_t)contentLen));
                    if (pct >= lastPct + 10) {
                        lastPct           = pct;
                        _updatePercentage = pct;
                        Serial.printf("[OTA] Progress: %u%% (%u / %d bytes)\r\n",
                                      (unsigned)pct, (unsigned)totalWritten, contentLen);
                        notifyStateChanged();
                    }
                }
            }
        } else {
            if ((millis() - lastDataMs) > 15000UL) {
                _lastError = "Stream timeout";
                Update.abort();
                break;
            }
            delay(5);
        }
        yield();
    }

    http.end();

    if (_lastError.length() == 0 && totalWritten > 0 && Update.end(true)) {
        _updatePercentage = 100;
        _inProgress       = false;
        Serial.printf("[OTA] Success! Flashed %u bytes. Rebooting into v%s...\r\n",
                      (unsigned)totalWritten, _latestVersion.c_str());
        notifyStateChanged();
        delay(500);
        ESP.restart();
    } else {
        if (_lastError.length() == 0) {
            _lastError = Update.errorString();
            if (_lastError.length() == 0) _lastError = "Incomplete update";
        }
        Update.abort();
        _inProgress = false;
        Serial.printf("[OTA] Install failed: %s\r\n", _lastError.c_str());
        notifyStateChanged();
    }
}
