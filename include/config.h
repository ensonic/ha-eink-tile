#pragma once

// ============================================================================
// Firmware Version (SemVer) & GitHub Releases OTA
// ============================================================================
#define FW_VERSION            "1.4.0"
#define GITHUB_RELEASE_REPO   "ensonic/ha-eink-tile"
#define OTA_CHECK_INTERVAL_MS (12UL * 3600UL * 1000UL) // Check GitHub every 12 hours

// ============================================================================
// Default Device & Network Settings (Overridden at runtime by NVS / Web UI)
// ============================================================================
// Credentials (Wi-Fi SSID/password, MQTT host/user/password, device name,
// locale, and sensor offsets) are stored in ESP32 Non-Volatile Storage (NVS)
// namespace "eink_tile" and can be configured via:
//   1. Web UI at http://<device-ip>/ (or First-Time SoftAP http://192.168.4.1/)
//   2. CLI / esptool provisioning: ./scripts/configure.py
#define DEFAULT_DEVICE_NAME  "HA E-Ink Tile"
#define DEFAULT_HOSTNAME     "ha-eink-tile"
#define DEFAULT_LOCALE       "de"
#define DEFAULT_DISPLAY_TYPE "auto"
#define DEFAULT_SENSOR_TYPE  "auto"
#define DEFAULT_MQTT_PORT    1883

// ============================================================================
// Time / NTP Configuration (Europe/Berlin CET/CEST)
// ============================================================================
#define NTP_SERVER_1        "pool.ntp.org"
#define NTP_SERVER_2        "time.nist.gov"
#define TZ_INFO             "CET-1CEST,M3.5.0,M10.5.0/3"

// ============================================================================
// External Climate Sensor Configuration
// ============================================================================
// Safe free GPIOs on Waveshare ESP32 Driver Board: GPIO 32, 33, 21, 22, 16, 17, 4
// (Avoid 34, 35, 36, 39 as they are INPUT-ONLY on ESP32!)
// (Avoid 13, 14, 15, 25, 26, 27 which are used by the e-paper panel)
#define I2C_SDA_PIN         21      // SHT40 / SHT41 / SHT45 I2C SDA
#define I2C_SCL_PIN         22      // SHT40 / SHT41 / SHT45 I2C SCL
#define DHT_PIN             32      // AM2303 / DHT22 1-Wire data pin
#define DHT_TYPE            DHT22   // AM2303 / AM2302 = DHT22

// ============================================================================
// Optional Pushbuttons (Active-Low to GND using Internal INPUT_PULLUP)
// ============================================================================
// Safe, non-strapping, INPUT_PULLUP-capable GPIOs exposed on the Waveshare
// E-Paper ESP32 Driver Board 40-pin header: 4, 16, 17, 18, 19, 23, 33
// (GPIO 34, 35, 36, 39 are input-only with NO internal pull-up resistors.)
#define MAX_BUTTONS             4
#define BUTTON_DEBOUNCE_MS      35UL
#define BUTTON_LONG_PRESS_MS    600UL

// ============================================================================
// Update Intervals & Thresholds
// ============================================================================
// How often to read the AM2303 sensor and publish to MQTT (ms)
#define SENSOR_INTERVAL_MS          60000UL       // 1 minute

// Minimum time between e-paper screen updates when sensor or clock changes (ms)
// Note: Full 3-color BWR refresh takes ~17.4s; updating every 5 min balances
// clock/sensor freshness with panel longevity.
#define DISPLAY_MIN_INTERVAL_MS     300000UL      // 5 minutes

// Mandatory refresh interval to prevent image sticking per E2266JS0C1 datasheet
#define DISPLAY_MAX_INTERVAL_MS     86400000UL    // 24 hours

// Minimum sensor change to trigger a display refresh (after DISPLAY_MIN_INTERVAL_MS)
#define TEMP_DELTA_THRESHOLD_C      0.2f
#define HUMID_DELTA_THRESHOLD_PCT   1.0f

// Set to 1 to refresh the e-paper every minute using fast flicker-free updates
// (with a full 3-color refresh on the hour), or 0 to refresh every 5 minutes.
#define REFRESH_EVERY_MINUTE        1

// ============================================================================
// Power & Thermal Management
// ============================================================================
// 80 MHz is the lowest CPU clock supported while Wi-Fi (80 MHz APB) is active;
// temporarily boost to 240 MHz + WIFI_PS_NONE during OTA TLS/flashing.
#define CPU_FREQ_IDLE_MHZ           80
#define CPU_FREQ_OTA_MHZ            240
#define WIFI_TX_POWER_LEVEL         WIFI_POWER_15dBm
#define LOOP_IDLE_DELAY_MS          10UL
#define LOOP_BUSY_DELAY_MS          5UL
#define DASHBOARD_POLL_INTERVAL_MS  250UL
