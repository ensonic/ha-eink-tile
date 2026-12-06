#pragma once

#include <Arduino.h>
#include <DHT.h>
#include "config.h"
#include "epd_e2266js0c1.h"
#include "sht4x_sensor.h"

enum SensorSource : uint8_t {
    SENSOR_NONE = 0,
    SENSOR_SHT4X,
    SENSOR_DHT22,
    SENSOR_EPD_INTERNAL
};

// Manages climate sensor auto-detection, explicit source selection, calibration offsets,
// and automatic fallback to the e-paper COG's built-in temperature sensor (0x40 TSC).
class SensorManager {
public:
    SensorManager();

    void begin(EpdE2266JS0C1& epd);

    // Returns true if the active/auto sensor selection may rely on a DHT22 that needs
    // a 2-second power-up stabilization wait at boot.
    bool needsBootStabilization(const char* sensorType, bool allowDht = true);

    // Read according to sensorType ("auto", "sht4x", "dht22", "epd") and apply offsets.
    void read(const char* sensorType,
              float tempOffsetC,
              float humidOffsetPct,
              bool allowBlockingRetry = false,
              bool allowDht = true);

    // Re-apply calibration offsets to the last raw reading (e.g. after Web UI save).
    void applyCalibration(float tempOffsetC, float humidOffsetPct);

    SensorSource source()       const { return _source; }
    const char*  sourceName()   const;
    float        temperatureC() const { return _temperatureC; }
    bool         tempValid()    const { return _tempValid; }
    float        humidityPct()  const { return _humidityPct; }
    bool         humidValid()   const { return _humidValid; }

private:
    EpdE2266JS0C1* _epd;
    Sht4xSensor    _sht4x;
    DHT            _dht;
    bool           _dhtStarted;

    SensorSource   _source;
    bool           _tempValid;
    bool           _humidValid;
    float          _rawTemperatureC;
    float          _rawHumidityPct;
    float          _temperatureC;
    float          _humidityPct;

    bool tryReadSht4x(float tempOffsetC, float humidOffsetPct);
    bool tryReadDht22(float tempOffsetC, float humidOffsetPct, bool allowBlockingRetry);
    bool tryReadEpdInternal(float tempOffsetC, float humidOffsetPct);
};
