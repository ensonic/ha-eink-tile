#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Persistent runtime configuration stored in ESP32 NVS namespace "eink_tile" (at flash 0x9000)
struct AppConfig {
    char     deviceName[48];
    char     hostname[32];
    char     locale[4];          // "de" or "en"
    char     sensorType[12];     // "auto", "sht4x", "dht22", or "epd"
    char     wifiSsid[64];
    char     wifiPassword[64];
    char     mqttHost[64];
    uint16_t mqttPort;
    char     mqttUser[48];
    char     mqttPassword[64];
    float    tempOffsetC;
    float    humidOffsetPct;
};

extern AppConfig gAppConfig;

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
// Returns true if Wi-Fi or MQTT connection parameters changed.
bool updateAppConfigFromJson(JsonObjectConst obj, bool& outWifiChanged, bool& outMqttChanged);

// Poll Serial for single-line "GET_CONFIG" or "CONFIG {...}" provisioning commands.
// Invokes onConfigUpdated(wifiChanged, mqttChanged) when updated via Serial.
using ConfigUpdatedCallback = void (*)(bool wifiChanged, bool mqttChanged);
void pollSerialConfigCommands(ConfigUpdatedCallback onUpdated);
