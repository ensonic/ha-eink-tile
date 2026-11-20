#include "sht4x_sensor.h"
#include <Wire.h>

static const uint8_t kSht4xAddresses[2] = { 0x44, 0x45 };
static const uint8_t kCmdMeasureHigh    = 0xFD; // High-repeatability measurement (max 8.3 ms)
static const uint8_t kCmdReadSerial     = 0x89; // Read 32-bit serial number
static const uint8_t kCmdSoftReset      = 0x94; // Soft reset (max 1 ms)

Sht4xSensor::Sht4xSensor()
    : _busInitialized(false),
      _addr(0),
      _serial(0) {
}

void Sht4xSensor::begin(int sdaPin, int sclPin) {
    Wire.begin(sdaPin, sclPin);
    Wire.setClock(100000);
    Wire.setTimeOut(50);
    _busInitialized = true;
}

uint8_t Sht4xSensor::crc8(const uint8_t* data, size_t len) {
    // Sensirion CRC-8: polynomial 0x31 (x^8 + x^5 + x^4 + 1), init 0xFF
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

bool Sht4xSensor::tryProbeAddress(uint8_t addr) {
    // Send soft reset first to ensure clean state
    Wire.beginTransmission(addr);
    Wire.write(kCmdSoftReset);
    if (Wire.endTransmission() != 0) {
        return false;
    }
    delay(2);

    // Request 32-bit serial number (0x89) and verify both CRC-8 bytes
    Wire.beginTransmission(addr);
    Wire.write(kCmdReadSerial);
    if (Wire.endTransmission() != 0) {
        return false;
    }
    delay(2);

    if (Wire.requestFrom((int)addr, 6) != 6) {
        return false;
    }

    uint8_t buf[6];
    for (int i = 0; i < 6; i++) {
        buf[i] = Wire.read();
    }

    if (crc8(&buf[0], 2) != buf[2] || crc8(&buf[3], 2) != buf[5]) {
        return false;
    }

    _addr   = addr;
    _serial = ((uint32_t)buf[0] << 24) |
              ((uint32_t)buf[1] << 16) |
              ((uint32_t)buf[3] << 8)  |
              ((uint32_t)buf[4]);
    return true;
}

bool Sht4xSensor::probe() {
    if (!_busInitialized) return false;
    _addr   = 0;
    _serial = 0;

    for (size_t i = 0; i < sizeof(kSht4xAddresses); i++) {
        if (tryProbeAddress(kSht4xAddresses[i])) {
            Serial.printf("[SHT4x] Detected at I2C 0x%02X (serial=0x%08lX)\r\n",
                          _addr, (unsigned long)_serial);
            return true;
        }
    }
    return false;
}

bool Sht4xSensor::read(float& outTempC, float& outHumidPct) {
    if (!_busInitialized) return false;

    if (_addr == 0 && !probe()) {
        return false;
    }

    Wire.beginTransmission(_addr);
    Wire.write(kCmdMeasureHigh);
    if (Wire.endTransmission() != 0) {
        // Sensor may have been unplugged; clear cached address so next call re-probes
        _addr = 0;
        return false;
    }

    delay(10); // Datasheet max high-precision conversion time is 8.3 ms

    if (Wire.requestFrom((int)_addr, 6) != 6) {
        _addr = 0;
        return false;
    }

    uint8_t buf[6];
    for (int i = 0; i < 6; i++) {
        buf[i] = Wire.read();
    }

    if (crc8(&buf[0], 2) != buf[2] || crc8(&buf[3], 2) != buf[5]) {
        Serial.println("[SHT4x] CRC mismatch on measurement.");
        return false;
    }

    uint16_t rawT  = ((uint16_t)buf[0] << 8) | buf[1];
    uint16_t rawRH = ((uint16_t)buf[3] << 8) | buf[4];

    float t  = -45.0f + 175.0f * ((float)rawT  / 65535.0f);
    float rh =  -6.0f + 125.0f * ((float)rawRH / 65535.0f);
    if (rh < 0.0f)   rh = 0.0f;
    if (rh > 100.0f) rh = 100.0f;

    outTempC    = t;
    outHumidPct = rh;
    return true;
}
