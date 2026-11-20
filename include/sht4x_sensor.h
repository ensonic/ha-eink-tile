#pragma once

#include <Arduino.h>

// Lightweight Sensirion SHT40 / SHT41 / SHT45 I2C driver (no external library required).
// Supports both 0x44 (standard / Adafruit breakout) and 0x45 (B-variant) addresses
// with full Sensirion CRC-8 verification on serial-number probing and measurements.
class Sht4xSensor {
public:
    Sht4xSensor();

    void begin(int sdaPin, int sclPin);

    // Probe 0x44 and 0x45 via command 0x89 (Read Serial Number + CRC-8).
    // Returns true if an SHT4x sensor responded with valid CRCs.
    bool probe();

    // Perform a high-precision single-shot measurement (0xFD, ~10 ms).
    // Re-probes once automatically if not yet detected.
    bool read(float& outTempC, float& outHumidPct);

    bool     isDetected() const { return _addr != 0; }
    uint8_t  address()    const { return _addr; }
    uint32_t serial()     const { return _serial; }

private:
    bool     _busInitialized;
    uint8_t  _addr;
    uint32_t _serial;

    bool tryProbeAddress(uint8_t addr);
    static uint8_t crc8(const uint8_t* data, size_t len);
};
