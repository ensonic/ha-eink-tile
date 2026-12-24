#pragma once

#include <Arduino.h>

enum EpdDisplayId : uint8_t {
    EPD_DISPLAY_UNKNOWN    = 0,
    EPD_DISPLAY_E2266JS0C1 = 1,
    EPD_DISPLAY_E2290JS0F1 = 2
};

struct EpdProbeResult {
    EpdDisplayId detectedId;
    bool         responded;
    bool         busyActiveLow;
    uint8_t      rev[2];
    uint8_t      flg;
    uint8_t      otp[32];
    char         signature[64];
};

namespace EpdProbe {

// Safely probe the connected e-paper panel over half-duplex SPI without powering on
// the high-voltage DC/DC booster (0x04). Must be called before epd.begin() or while idle.
EpdProbeResult probe();

const char* displayKey(EpdDisplayId id);
const char* displayLabel(EpdDisplayId id);
bool isSupportedDisplayTypeConfig(const char* value);
EpdDisplayId resolveDisplayId(const char* configuredType, const EpdProbeResult& probe);

} // namespace EpdProbe
