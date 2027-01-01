#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"

// Safe INPUT_PULLUP-capable GPIOs exposed on the Waveshare ESP32 header
static const int8_t kAllowedButtonPins[] = { 4, 16, 17, 18, 19, 23, 33 };
// Verified ESP32 native hardware capacitive touch GPIOs on Waveshare ESP32 header
// (T0=4, T5=12, T9=32, T8=33; note T2=GPIO2 is loaded on the Waveshare board)
static const int8_t kAllowedTouchPins[]  = { 4, 12, 32, 33 };

// Allowed per-sensor sparkline history windows in minutes (0 = Off, 60 = 1h .. 1440 = 24h)
static const uint16_t kAllowedHistoryMinutes[] = { 0, 60, 180, 360, 720, 1440 };

// Persistent runtime configuration stored in ESP32 NVS namespace "eink_tile" (at flash 0x9000)
struct AppConfig {
    char     deviceName[48];
    char     hostname[32];
    char     locale[4];          // "de" or "en"
    char     displayType[16];    // "auto" or confirmed display key (e.g. "e2266js0c1")
    bool     flipDisplay;        // false = 0° normal, true = 180° flipped
    char     sensorType[12];     // "auto", "sht4x", "dht22", or "epd"
    char     wifiSsid[64];
    char     wifiPassword[64];
    char     mqttHost[64];
    uint16_t mqttPort;
    char     mqttUser[48];
    char     mqttPassword[64];
    float    tempOffsetC;
    float    humidOffsetPct;
    uint16_t tempHistoryMin;               // Sparkline window in minutes (0, 60, 180, 360, 720, 1440)
    uint16_t humidHistoryMin;              // Sparkline window in minutes (0, 60, 180, 360, 720, 1440)
    char     buttonMode[8];                // "gpio" (INPUT_PULLUP) or "touch" (ESP32 touchRead)
    int8_t   buttonGpio[MAX_BUTTONS];      // -1 = Unused, or valid pin for buttonMode
    char     buttonName[MAX_BUTTONS][24];  // Friendly HA name (default "Button 1".."Button 4")
};

extern AppConfig gAppConfig;

// Returns true if pin == -1 (unused) or allowed for the given mode
bool isAllowedButtonGpio(int pin, bool touchMode = false);

// Returns true if minutes is one of kAllowedHistoryMinutes (0, 60, 180, 360, 720, 1440)
bool isAllowedHistoryMinutes(int minutes);

// Returns true if gAppConfig.buttonMode is "touch"
bool isTouchButtonMode();

// Returns true if any enabled button is currently assigned to the given GPIO
bool isButtonUsingGpio(int pin);

// Initialize defaults and load saved values from NVS namespace "eink_tile"
void loadAppConfig();

// Save current gAppConfig to NVS namespace "eink_tile"
void saveAppConfig();

// Reset gAppConfig to factory defaults (does not erase NVS unless saveAppConfig() is called)
void setDefaultAppConfig();

// Returns true if a non-empty Wi-Fi SSID is configured
bool hasConfiguredWifi();

// Serialize gAppConfig to JSON. If maskPasswords is true, non-empty passwords are replaced with "********".
void serializeAppConfigJson(JsonObject obj, bool maskPasswords = true);

// Apply partial or full JSON updates to gAppConfig.
// If validation fails (e.g. duplicate or disallowed button GPIO), sets *outError and returns false without mutating config.
bool updateAppConfigFromJson(JsonObjectConst obj,
                             bool& outWifiChanged,
                             bool& outMqttChanged,
                             String* outError = nullptr);

// Poll Serial for single-line "GET_CONFIG" or "CONFIG {...}" provisioning commands.
// Invokes onConfigUpdated(wifiChanged, mqttChanged) when updated via Serial.
using ConfigUpdatedCallback = void (*)(bool wifiChanged, bool mqttChanged);
void pollSerialConfigCommands(ConfigUpdatedCallback onUpdated);
