#include "sensor_manager.h"
#include <math.h>
#include <string.h>

SensorManager::SensorManager()
    : _epd(nullptr),
      _dht(DHT_PIN, DHT_TYPE),
      _dhtStarted(false),
      _source(SENSOR_NONE),
      _tempValid(false),
      _humidValid(false),
      _rawTemperatureC(NAN),
      _rawHumidityPct(NAN),
      _temperatureC(NAN),
      _humidityPct(NAN) {
}

void SensorManager::begin(EpdE2266JS0C1& epd) {
    _epd = &epd;
    _sht4x.begin(I2C_SDA_PIN, I2C_SCL_PIN);
}

const char* SensorManager::sourceName() const {
    switch (_source) {
        case SENSOR_SHT4X:        return "SHT4x";
        case SENSOR_DHT22:        return "AM2303";
        case SENSOR_EPD_INTERNAL: return "EPD Temp";
        default:                  return "None";
    }
}

bool SensorManager::needsBootStabilization(const char* sensorType, bool allowDht) {
    if (!allowDht) return false;
    if (!sensorType) sensorType = "auto";
    return (strcmp(sensorType, "dht22") == 0) ||
           (strcmp(sensorType, "auto") == 0 && !_sht4x.probe());
}

void SensorManager::applyCalibration(float tempOffsetC, float humidOffsetPct) {
    if (_tempValid && !isnan(_rawTemperatureC)) {
        _temperatureC = _rawTemperatureC + tempOffsetC;
    } else {
        _temperatureC = NAN;
    }

    if (_humidValid && !isnan(_rawHumidityPct)) {
        float h = _rawHumidityPct + humidOffsetPct;
        if (h < 0.0f)   h = 0.0f;
        if (h > 100.0f) h = 100.0f;
        _humidityPct = h;
    } else {
        _humidityPct = NAN;
    }
}

bool SensorManager::tryReadSht4x(float tempOffsetC, float humidOffsetPct) {
    float t = NAN, h = NAN;
    if (!_sht4x.read(t, h)) {
        return false;
    }
    _source          = SENSOR_SHT4X;
    _rawTemperatureC = t;
    _rawHumidityPct  = h;
    _tempValid       = true;
    _humidValid      = true;
    applyCalibration(tempOffsetC, humidOffsetPct);
    Serial.printf("[SHT4x] Raw: %.2f C / %.1f %%, Calibrated: %.1f C / %.1f %%\r\n",
                  _rawTemperatureC, _rawHumidityPct, _temperatureC, _humidityPct);
    return true;
}

bool SensorManager::tryReadDht22(float tempOffsetC, float humidOffsetPct, bool allowBlockingRetry) {
    if (!_dhtStarted) {
        _dht.begin();
        _dhtStarted = true;
    }
    float t = _dht.readTemperature();
    float h = _dht.readHumidity();

    // Retry once if the first read timed out and a DHT22 was previously active (or at boot)
    if ((isnan(t) || isnan(h)) && (allowBlockingRetry || _source == SENSOR_DHT22)) {
        delay(2000);
        t = _dht.readTemperature(false, true);
        h = _dht.readHumidity();
    }

    if (isnan(t) || isnan(h)) {
        return false;
    }

    _source          = SENSOR_DHT22;
    _rawTemperatureC = t;
    _rawHumidityPct  = h;
    _tempValid       = true;
    _humidValid      = true;
    applyCalibration(tempOffsetC, humidOffsetPct);
    Serial.printf("[DHT22] Raw: %.1f C / %.1f %%, Calibrated: %.1f C / %.1f %%\r\n",
                  _rawTemperatureC, _rawHumidityPct, _temperatureC, _humidityPct);
    return true;
}

bool SensorManager::tryReadEpdInternal(float tempOffsetC, float humidOffsetPct) {
    if (!_epd) return false;
    if (_epd->isBusy()) {
        // Keep previous EPD fallback reading until display finishes refreshing
        return (_source == SENSOR_EPD_INTERNAL && _tempValid);
    }
    float epdTemp = NAN;
    if (!_epd->readInternalTemperatureC(epdTemp)) {
        return false;
    }
    _source          = SENSOR_EPD_INTERNAL;
    _rawTemperatureC = epdTemp;
    _rawHumidityPct  = NAN;
    _tempValid       = true;
    _humidValid      = false;
    applyCalibration(tempOffsetC, humidOffsetPct);
    Serial.printf("[EPD-TEMP] COG sensor: Raw %.1f C, Calibrated %.1f C (humidity N/A)\r\n",
                  _rawTemperatureC, _temperatureC);
    return true;
}

void SensorManager::read(const char* sensorType,
                         float tempOffsetC,
                         float humidOffsetPct,
                         bool allowBlockingRetry,
                         bool allowDht) {
    if (!sensorType) sensorType = "auto";
    bool ok = false;

    if (strcmp(sensorType, "sht4x") == 0) {
        ok = tryReadSht4x(tempOffsetC, humidOffsetPct);
        if (!ok) {
            Serial.printf("[SHT4x] Not detected on I2C (SDA=%d, SCL=%d)\r\n", I2C_SDA_PIN, I2C_SCL_PIN);
        }
    } else if (strcmp(sensorType, "dht22") == 0) {
        if (!allowDht) {
            Serial.printf("[DHT22] Skipped: GPIO %d is currently assigned to a button.\r\n", DHT_PIN);
        } else {
            ok = tryReadDht22(tempOffsetC, humidOffsetPct, allowBlockingRetry);
            if (!ok) {
                Serial.printf("[DHT22] Read failed on GPIO %d\r\n", DHT_PIN);
            }
        }
    } else if (strcmp(sensorType, "epd") == 0) {
        ok = tryReadEpdInternal(tempOffsetC, humidOffsetPct);
        if (!ok) {
            Serial.println("[EPD-TEMP] Built-in COG sensor unavailable.");
        }
    } else {
        // "auto": SHT40/41/45 (I2C) -> AM2303/DHT22 (GPIO 32, if unused by buttons) -> Built-in EPD COG fallback
        ok = tryReadSht4x(tempOffsetC, humidOffsetPct) ||
             (allowDht && tryReadDht22(tempOffsetC, humidOffsetPct, allowBlockingRetry)) ||
             tryReadEpdInternal(tempOffsetC, humidOffsetPct);
        if (!ok) {
            Serial.println("[Sensor] Auto-detect found no responding sensor.");
        }
    }

    if (!ok) {
        _source          = SENSOR_NONE;
        _rawTemperatureC = NAN;
        _rawHumidityPct  = NAN;
        _temperatureC    = NAN;
        _humidityPct     = NAN;
        _tempValid       = false;
        _humidValid      = false;
    }
}
