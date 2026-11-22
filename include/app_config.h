#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"

// Safe INPUT_PULLUP-capable GPIOs exposed on the Waveshare ESP32 header
static const int8_t kAllowedButtonPins[] = { 4, 16, 17, 18, 19, 23, 33 };

// Persistent runtime configuration stored in ESP32 NVS namespace "eink_tile" (at flash 0x9000)
struct AppConfig {
    char     deviceName[48];
    char     hostname[32];
    char     locale[4];          // "de" or "en"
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
    int8_t   buttonGpio[MAX_BUTTONS];      // -1 = Unused, or one of kAllowedButtonPins
    char     buttonName[MAX_BUTTONS][24];  // Friendly HA name (default "Button 1".."Button 4")
};

extern AppConfig gAppConfig;

// Returns true if pin == -1 (unused) or in kAllowedButtonPins
bool isAllowedButtonGpio(int pin);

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
