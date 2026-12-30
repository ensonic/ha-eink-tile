#include <Arduino.h>
#include "dashboard.h"
#include "config.h"

MockSerial Serial;
uint32_t gMockMillis = 1000;
struct tm gMockLocalTime{};
bool gMockTimeValid = true;

static void setMockClock(int year, int mon, int mday, int wday, int hour, int min) {
    memset(&gMockLocalTime, 0, sizeof(gMockLocalTime));
    gMockLocalTime.tm_year = year - 1900;
    gMockLocalTime.tm_mon  = mon - 1;
    gMockLocalTime.tm_mday = mday;
    gMockLocalTime.tm_wday = wday;
    gMockLocalTime.tm_hour = hour;
    gMockLocalTime.tm_min  = min;
    gMockTimeValid = true;
}

static void feedSyntheticHistory(Dashboard& dash,
                                 const float* temps,
                                 const float* humids,
                                 bool humidValid,
                                 int count) {
    for (int i = 0; i < count; i++) {
        gMockMillis = (uint32_t)(i + 1) * 60000UL;
        dash.recordSample(temps[i], true, humidValid ? humids[i] : NAN, humidValid);
    }
}

static void renderScenario(const char* outPpm,
                           int w, int h,
                           const char* locale,
                           const float* temps,
                           const float* humids,
                           bool humidValid,
                           int count,
                           const char* ip,
                           bool updateAvail,
                           const char* latestVer) {
    EpdE2266JS0C1 epd(w, h);
    Dashboard dash(epd);
    feedSyntheticHistory(dash, temps, humids, humidValid, count);

    DashboardData d{};
    d.temperatureC     = temps[count - 1];
    d.tempValid        = true;
    d.humidityPct      = humidValid ? humids[count - 1] : NAN;
    d.humidValid       = humidValid;
    d.sensorSourceName = humidValid ? "SHT4x" : "EPD Temp";
    d.wifiConnected    = true;
    snprintf(d.ipAddress, sizeof(d.ipAddress), "%s", ip);
    d.apActive         = false;
    d.apSsid           = "";
    d.mqttConfigured   = true;
    d.mqttConnected    = true;
    d.updateAvailable  = updateAvail;
    snprintf(d.latestVersion, sizeof(d.latestVersion), "%s", latestVer ? latestVer : "");
    d.locale           = locale;

    dash.renderNow(d, false);
    if (!epd.writePpm(outPpm)) {
        fprintf(stderr, "Failed to write %s\n", outPpm);
        exit(1);
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <output_dir>\n", argv[0]);
        return 1;
    }
    std::string outDir(argv[1]);

    // Realistic 60-minute indoor curves (e.g. brief window ventilation + gentle warming)
    float temp26[60], hum26[60];
    float temp29[60], hum29[60];
    for (int i = 0; i < 60; i++) {
        float t = (float)i / 59.0f;
        // 2.66": calm room warming 20.1 -> 21.8 C with brief dip at 25 min, RH 52 -> 44 -> 49%
        temp26[i] = 20.3f + 1.4f * t - 0.9f * expf(-powf((t - 0.42f) / 0.14f, 2.0f));
        hum26[i]  = 52.0f - 8.5f * expf(-powf((t - 0.45f) / 0.22f, 2.0f)) + 2.0f * sinf(t * 5.0f);

        // 2.90": cozy living room 21.2 -> 22.4 C, dry winter air dropping 34 -> 27% (triggers Red Sad smiley!)
        temp29[i] = 21.2f + 1.2f * t + 0.25f * sinf(t * 6.0f);
        hum29[i]  = 34.5f - 7.5f * t - 1.5f * expf(-powf((t - 0.72f) / 0.18f, 2.0f));
    }

    // 1. 2.66" (296x152) German — Happy comfort zone + Temp & Humidity 60-min sparklines
    setMockClock(2026, 12, 30, 3, 20, 45);
    renderScenario((outDir + "/preview_26.ppm").c_str(),
                   296, 152, "de", temp26, hum26, true, 60,
                   "192.168.86.34", false, "");

    // 2. 2.90" (384x168) English — Dry air alert (Red Sad smiley) + OTA update indicator + sparklines
    setMockClock(2026, 12, 30, 3, 20, 45);
    renderScenario((outDir + "/preview_29.ppm").c_str(),
                   384, 168, "en", temp29, hum29, true, 60,
                   "192.168.86.80", true, "1.6.1");

    return 0;
}
