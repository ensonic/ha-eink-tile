#include "power_manager.h"
#include "config.h"
#include <WiFi.h>
#include <esp_wifi.h>

namespace PowerMgmt {

static bool    sApActive         = false;
static uint8_t sHighPerfRefCount = 0;

static void syncWifiSleepLocked() {
    wifi_mode_t mode = WiFi.getMode();
    if (mode == WIFI_OFF) {
        return;
    }

    WiFi.setTxPower(WIFI_TX_POWER_LEVEL);

    bool allowModemSleep = (!sApActive && sHighPerfRefCount == 0 && mode == WIFI_STA);
    wifi_ps_type_t targetPs = allowModemSleep ? WIFI_PS_MAX_MODEM : WIFI_PS_NONE;
    esp_err_t err = esp_wifi_set_ps(targetPs);
    if (err != ESP_OK) {
        Serial.printf("[PWR] esp_wifi_set_ps(%d) returned %d\r\n", (int)targetPs, (int)err);
    }
}

void init() {
    // Note: Bluetooth is never initialized in this firmware, so avoid calling btStop()
    // which would link the ESP32 BT controller (~200+ KB Flash) unnecessarily.
    Serial.flush();
    setCpuFrequencyMhz(CPU_FREQ_IDLE_MHZ);
    Serial.printf("[PWR] Low-heat profile active: CPU=%u MHz, APB=%lu MHz\r\n",
                  (unsigned)getCpuFrequencyMhz(),
                  (unsigned long)(getApbFrequency() / 1000000UL));
}

void applyWifiPowerProfile(bool apActive) {
    sApActive = apActive;
    syncWifiSleepLocked();

    wifi_ps_type_t activePs = WIFI_PS_NONE;
    esp_wifi_get_ps(&activePs);
    Serial.printf("[PWR] Wi-Fi profile: mode=%d, PS=%s, TX=%.2f dBm\r\n",
                  (int)WiFi.getMode(),
                  activePs == WIFI_PS_MAX_MODEM ? "MAX_MODEM" :
                  (activePs == WIFI_PS_MIN_MODEM ? "MIN_MODEM" : "NONE"),
                  (float)WiFi.getTxPower() * 0.25f);
}

void beginHighPerf(const char* reason) {
    bool entering = (sHighPerfRefCount == 0);
    sHighPerfRefCount++;
    if (entering) {
        Serial.flush();
        setCpuFrequencyMhz(CPU_FREQ_OTA_MHZ);
        syncWifiSleepLocked();
        Serial.printf("[PWR] High-perf boost (%u MHz, PS=NONE) for %s\r\n",
                      (unsigned)getCpuFrequencyMhz(),
                      reason ? reason : "task");
    }
}

void endHighPerf() {
    if (sHighPerfRefCount == 0) return;
    sHighPerfRefCount--;
    if (sHighPerfRefCount == 0) {
        Serial.flush();
        setCpuFrequencyMhz(CPU_FREQ_IDLE_MHZ);
        syncWifiSleepLocked();
        Serial.printf("[PWR] Restored low-heat profile (%u MHz, PS=%s)\r\n",
                      (unsigned)getCpuFrequencyMhz(),
                      (!sApActive && WiFi.getMode() == WIFI_STA) ? "MAX_MODEM" : "NONE");
    }
}

} // namespace PowerMgmt
