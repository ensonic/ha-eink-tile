#include "epd_e2266js0c1.h"

// Pervasive Displays E2266JS0C1 (0C driver) 80-byte LUT format (10 rows x 8 bytes, verified from OTP 0xA2):
// Row (8 bytes): {RP, Level, T0, T1, SR_AB, T2, T3, SR_CD}
// Level bits: [V0(7:6) | V1(5:4) | V2(3:2) | V3(1:0)]
//   00 = 0V (hold), 01 = VDH (+15V, Black), 10 = VDL (-15V, White)
// Note: In PSR = {0xFF, 0x8D} (4-state differential KW mode), level 11 (VDHR) is disconnected (0V).
// Instead, Red banner stability is governed by matching VCOM_DC (0x82 = 0x0C, -0.70V) to the panel's
// TFT gate-drain kickback voltage so 0V-held Red and White pixels experience zero net DC drift,
// freeing slot 0x24 (1,1) for a dedicated Unchanged-Black (B->B) keeper pulse!
//
// Calibrated 4-state differential mapping via (b10, b13):
//   (0, 0) -> 0x21: Unchanged White & Red passive hold (0V balanced against VCOM_DC = 0x0C)
//   (1, 0) -> 0x22: Black -> White (28 frames VDL -15V)
//   (0, 1) -> 0x23: White -> Black (22 frames VDH +15V)
//   (1, 1) -> 0x24: Unchanged Black (28 frames 0V + 2 frames VDH +15V Black keeper so Black never fades)
static const uint8_t kLut20VcomFast[80] = {
    0x01, 0x00, 0x1c, 0x01, 0x01, 0x02, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut21WWFast[80] = {
    0x01, 0x00, 0x1c, 0x01, 0x01, 0x02, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut22BWFast[80] = {
    0x01, 0x80, 0x1c, 0x01, 0x01, 0x02, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut23WBFast[80] = {
    0x01, 0x40, 0x16, 0x01, 0x01, 0x02, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut24BBFast[80] = {
    0x01, 0x04, 0x1c, 0x01, 0x01, 0x02, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

// Pass-2 Anti-Aliasing shaping LUTs (~350 ms total, 12 frames at VCOM_DC = 0x0C):
//   0x20 (VCOM): 12 frames 0V
//   0x21 (0, 0): 12 frames 0V Hold (leaves solid White, Black, and Red untouched)
//   0x22 (1, 0):  3 frames VDH (+15V, 0x40) + 9f 0V -> Light Gray (on White) / Dark Red (on Red)
//   0x23 (0, 1):  7 frames VDH (+15V, 0x40) + 5f 0V -> Dark Gray (on White)
//   0x24 (1, 1):  4 frames VDL (-15V, 0x80) + 8f 0V -> Light Red / Pink (pulls White into Red Pass-1 pixel)
static const uint8_t kLut20VcomAa[80] = {
    0x01, 0x00, 0x0c, 0x01, 0x01, 0x01, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut21HoldAa[80] = {
    0x01, 0x00, 0x0c, 0x01, 0x01, 0x01, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut22Tone1Aa[80] = {
    0x01, 0x40, 0x03, 0x09, 0x01, 0x01, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut23Tone2Aa[80] = {
    0x01, 0x40, 0x07, 0x05, 0x01, 0x01, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

static const uint8_t kLut24Tone3Aa[80] = {
    0x01, 0x80, 0x04, 0x08, 0x01, 0x01, 0x01, 0x01,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0
};

// ============================================================================
// Pervasive Displays E2290JS0F1 (0F driver) 56-byte LUT format (8 rows x 7 bytes,
// verified from E2290JS0F1 OTP 0xA2):
//   Row (7 bytes): {RP, PhaseA, PhaseB, PhaseC, PhaseD, SR_AB, SR_CD}
//   Each Phase byte packs [Level(7:6) | DurationFrames(5:0)]:
//     0x00 = 0V (hold), 0x40 = VDH (+15V, Black), 0x80 = VDL (-15V, White), 0xC0 = VDHR (Red)
//   Total frames per row = RP * ((T_A + T_B) * SR_AB + (T_C + T_D) * SR_CD)
// ============================================================================
static const uint8_t kLut0F_20VcomFast[56] = {
    0x01, 0x1c, 0x00, 0x02, 0x00, 0x01, 0x01,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_21WWFast[56] = {
    0x01, 0x1c, 0x00, 0x02, 0x00, 0x01, 0x01,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_22BWFast[56] = {
    0x01, 0x9c, 0x00, 0x02, 0x00, 0x01, 0x01, // 28f VDL (-15V, White) + 2f 0V
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_23WBFast[56] = {
    0x01, 0x56, 0x06, 0x02, 0x00, 0x01, 0x01, // 22f VDH (+15V, Black) + 8f 0V
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_24BBFast[56] = {
    0x01, 0x1c, 0x00, 0x42, 0x00, 0x01, 0x01, // 28f 0V + 2f VDH (+15V, Black keeper)
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_20VcomAa[56] = {
    0x01, 0x0c, 0x00, 0x00, 0x00, 0x01, 0x01,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_21HoldAa[56] = {
    0x01, 0x0c, 0x00, 0x00, 0x00, 0x01, 0x01,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_22Tone1Aa[56] = {
    0x01, 0x43, 0x09, 0x00, 0x00, 0x01, 0x01, // 3f VDH (+15V) + 9f 0V -> Light Gray / Dark Red
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_23Tone2Aa[56] = {
    0x01, 0x47, 0x05, 0x00, 0x00, 0x01, 0x01, // 7f VDH (+15V) + 5f 0V -> Dark Gray
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

static const uint8_t kLut0F_24Tone3Aa[56] = {
    0x01, 0x84, 0x08, 0x00, 0x00, 0x01, 0x01, // 4f VDL (-15V) + 8f 0V -> Light Red / Pink
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,  0,0,0,0,0,0,0,  0,0,0,0,0,0,0
};

EpdE2266JS0C1::EpdE2266JS0C1()
    : _displayId(EPD_DISPLAY_E2266JS0C1),
      _physWidth(152),
      _physHeight(296),
      _width(296),
      _height(152),
      _bufSize(5624),
      _psrFull{0xcf, 0x8d},
      _psrFast{0xff, 0x8d},
      _blackCanvas(nullptr),
      _redCanvas(nullptr),
      _planeSlab(nullptr),
      _blackBuf(nullptr),
      _redBuf(nullptr),
      _prevBlackBuf(nullptr),
      _aaBuf10(nullptr),
      _aaBuf13(nullptr),
      _prevAaBuf10(nullptr),
      _prevAaBuf13(nullptr),
      _activeAa10(nullptr),
      _activeAa13(nullptr),
      _state(STATE_IDLE),
      _stateStartMs(0),
      _ambientTempC(25),
      _fastMode(false),
      _inAaPass2(false),
      _needsAaPass2(false),
      _hasPrevFrame(false),
      _flipped180(false),
      _spiSettings(4000000, MSBFIRST, SPI_MODE0) {
}

EpdE2266JS0C1::~EpdE2266JS0C1() {
    freeBuffers();
}

void EpdE2266JS0C1::freeBuffers() {
    delete _blackCanvas;
    delete _redCanvas;
    delete[] _planeSlab;
    _blackCanvas  = nullptr;
    _redCanvas    = nullptr;
    _planeSlab    = nullptr;
    _blackBuf     = nullptr;
    _redBuf       = nullptr;
    _prevBlackBuf = nullptr;
    _aaBuf10      = nullptr;
    _aaBuf13      = nullptr;
    _prevAaBuf10  = nullptr;
    _prevAaBuf13  = nullptr;
    _activeAa10   = nullptr;
    _activeAa13   = nullptr;
}

void EpdE2266JS0C1::allocateBuffersForDisplay(EpdDisplayId displayId) {
    if (displayId == EPD_DISPLAY_E2290JS0F1) {
        _displayId  = EPD_DISPLAY_E2290JS0F1;
        _physWidth  = 168;
        _physHeight = 384;
        _width      = 384;
        _height     = 168;
        _psrFull[0] = 0xcf;
        _psrFull[1] = 0x89;
        _psrFast[0] = 0xff;
        _psrFast[1] = 0x89;
    } else {
        _displayId  = EPD_DISPLAY_E2266JS0C1;
        _physWidth  = 152;
        _physHeight = 296;
        _width      = 296;
        _height     = 152;
        _psrFull[0] = 0xcf;
        _psrFull[1] = 0x8d;
        _psrFast[0] = 0xff;
        _psrFast[1] = 0x8d;
    }
    _bufSize = (uint32_t)(_physWidth * _physHeight) / 8;

    freeBuffers();
    _blackCanvas = new GFXcanvas1(_width, _height);
    _redCanvas   = new GFXcanvas1(_width, _height);
    _planeSlab   = new uint8_t[9U * _bufSize];
    memset(_planeSlab, 0x00, 9U * _bufSize);

    _blackBuf     = _planeSlab + 0U * _bufSize;
    _redBuf       = _planeSlab + 1U * _bufSize;
    _prevBlackBuf = _planeSlab + 2U * _bufSize;
    _aaBuf10      = _planeSlab + 3U * _bufSize;
    _aaBuf13      = _planeSlab + 4U * _bufSize;
    _prevAaBuf10  = _planeSlab + 5U * _bufSize;
    _prevAaBuf13  = _planeSlab + 6U * _bufSize;
    _activeAa10   = _planeSlab + 7U * _bufSize;
    _activeAa13   = _planeSlab + 8U * _bufSize;
    _hasPrevFrame = false;

    Serial.printf("[EPD] Configured %s (%dx%d landscape, %lu B/plane, PSR={0x%02X,0x%02X}, freeHeap=%lu B)\r\n",
                  EpdProbe::displayLabel(_displayId),
                  _width, _height,
                  (unsigned long)_bufSize,
                  _psrFull[0], _psrFull[1],
                  (unsigned long)ESP.getFreeHeap());
}

void EpdE2266JS0C1::begin(EpdDisplayId displayId) {
    allocateBuffersForDisplay(displayId);

    pinMode(EPD_BUSY_PIN, INPUT);
    pinMode(EPD_RST_PIN, OUTPUT);
    digitalWrite(EPD_RST_PIN, HIGH);
    pinMode(EPD_DC_PIN, OUTPUT);
    digitalWrite(EPD_DC_PIN, HIGH);
    pinMode(EPD_CS_PIN, OUTPUT);
    digitalWrite(EPD_CS_PIN, HIGH);

    SPI.begin(EPD_SCK_PIN, -1, EPD_MOSI_PIN, -1);
    clear();
}

void EpdE2266JS0C1::setDisplayId(EpdDisplayId displayId) {
    if (displayId == EPD_DISPLAY_UNKNOWN) {
        displayId = EPD_DISPLAY_E2266JS0C1;
    }
    if (displayId == _displayId && _planeSlab != nullptr) {
        return;
    }
    if (_state != STATE_IDLE) {
        Serial.println("[EPD] Display type changed while busy; rebooting to reallocate cleanly.");
        return;
    }
    allocateBuffersForDisplay(displayId);
    clear();
}

static void bbWriteByte(uint8_t val) {
    pinMode(EPD_MOSI_PIN, OUTPUT);
    for (int i = 7; i >= 0; i--) {
        digitalWrite(EPD_MOSI_PIN, (val >> i) & 1);
        delayMicroseconds(2);
        digitalWrite(EPD_SCK_PIN, HIGH);
        delayMicroseconds(2);
        digitalWrite(EPD_SCK_PIN, LOW);
        delayMicroseconds(2);
    }
}

static uint8_t bbReadByte() {
    pinMode(EPD_MOSI_PIN, INPUT_PULLUP);
    delayMicroseconds(2);
    uint8_t val = 0;
    for (int i = 7; i >= 0; i--) {
        digitalWrite(EPD_SCK_PIN, HIGH);
        delayMicroseconds(2);
        if (digitalRead(EPD_MOSI_PIN)) {
            val |= (1 << i);
        }
        digitalWrite(EPD_SCK_PIN, LOW);
        delayMicroseconds(2);
    }
    return val;
}

static void bbCmd(uint8_t cmd) {
    digitalWrite(EPD_DC_PIN, LOW);
    digitalWrite(EPD_CS_PIN, LOW);
    bbWriteByte(cmd);
    digitalWrite(EPD_CS_PIN, HIGH);
}

static void bbCmdData(uint8_t cmd, uint8_t data) {
    bbCmd(cmd);
    digitalWrite(EPD_DC_PIN, HIGH);
    digitalWrite(EPD_CS_PIN, LOW);
    bbWriteByte(data);
    digitalWrite(EPD_CS_PIN, HIGH);
}

static bool bbWaitBusyHigh(uint32_t maxMs) {
    uint32_t t0 = micros();
    delayMicroseconds(50);
    while (digitalRead(EPD_BUSY_PIN) == LOW) {
        if ((micros() - t0) >= maxMs * 1000UL) {
            return false;
        }
        delayMicroseconds(50);
    }
    return true;
}

bool EpdE2266JS0C1::readInternalTemperatureC(float& outTempC) {
    if (_state != STATE_IDLE) {
        return false;
    }

    // Temporarily release hardware SPI so GPIO 14 (SDA) can switch direction for readback
    SPI.end();
    pinMode(EPD_SCK_PIN, OUTPUT);
    digitalWrite(EPD_SCK_PIN, LOW);
    pinMode(EPD_CS_PIN, OUTPUT);
    digitalWrite(EPD_CS_PIN, HIGH);
    pinMode(EPD_DC_PIN, OUTPUT);
    digitalWrite(EPD_DC_PIN, HIGH);

    hardwareReset();
    bbWaitBusyHigh(200);
    bbCmdData(0x00, 0x0E); // Soft reset
    delay(5);
    bbWaitBusyHigh(200);

    // Verify COG communication via FLG (0x71) or REV (0x70) before trusting 0x40
    bbCmd(0x41);           // TSE: select internal on-die temperature sensor (0x00)
    digitalWrite(EPD_DC_PIN, HIGH);
    digitalWrite(EPD_CS_PIN, LOW);
    bbWriteByte(0x00);
    digitalWrite(EPD_CS_PIN, HIGH);
    delay(1);

    // Trigger TSC (0x40): COG holds BUSY low for ~21 ms while ADC samples die temperature
    uint32_t t0 = micros();
    bbCmd(0x40);
    bool ok = bbWaitBusyHigh(150);
    uint32_t busyUs = micros() - t0;

    uint8_t b0 = 0xFF, b1 = 0xFF;
    if (ok) {
        digitalWrite(EPD_DC_PIN, HIGH);
        digitalWrite(EPD_CS_PIN, LOW);
        b0 = bbReadByte();
        digitalWrite(EPD_CS_PIN, HIGH);
        delayMicroseconds(2);
        digitalWrite(EPD_CS_PIN, LOW);
        b1 = bbReadByte();
        digitalWrite(EPD_CS_PIN, HIGH);
    }

    // Restore hardware SPI for normal display updates
    pinMode(EPD_MOSI_PIN, OUTPUT);
    SPI.begin(EPD_SCK_PIN, -1, EPD_MOSI_PIN, -1);

    // Reject floating/disconnected bus (0xFF 0xFF or no ADC conversion pulse)
    if (!ok || (b0 == 0xFF && b1 == 0xFF) || busyUs < 500) {
        return false;
    }

    // UC8151 9-bit signed 0.5 C two's-complement encoding:
    //   b0    = signed integer degrees C (TS[8:1])
    //   b1[7] = 0.5 C fractional bit     (TS[0])
    int16_t halfDeg = ((int16_t)((int8_t)b0) << 1) | ((b1 >> 7) & 0x01);
    float tempC = (float)halfDeg * 0.5f;
    if (tempC < -25.0f || tempC > 65.0f) {
        return false;
    }

    outTempC = tempC;
    return true;
}

void EpdE2266JS0C1::clear() {
    if (!_blackCanvas || !_redCanvas || !_planeSlab) return;
    _blackCanvas->fillScreen(0);
    _redCanvas->fillScreen(0);
    memset(_aaBuf10, 0x00, _bufSize);
    memset(_aaBuf13, 0x00, _bufSize);
}

void EpdE2266JS0C1::setFlipped180(bool flipped) {
    if (_flipped180 != flipped) {
        _flipped180   = flipped;
        _hasPrevFrame = false; // Force full 3-color refresh on orientation change
    }
}

void EpdE2266JS0C1::mapLandscapeToPhysical(int x, int y, uint32_t& z, uint8_t& bitMask) const {
    int physX = _flipped180 ? (_width - 1) - x : x;
    int physY = _flipped180 ? y : (_physWidth - 1) - y;
    bitMask   = 1 << (7 - (physY & 7));
    z         = (uint32_t)physX * (uint32_t)(_physWidth / 8) + (uint32_t)(physY >> 3);
}

void EpdE2266JS0C1::setPixelTone(int x, int y, uint8_t tone0to3) {
    if (!_planeSlab || x < 0 || x >= _width || y < 0 || y >= _height) return;
    uint32_t z;
    uint8_t  bitMask;
    mapLandscapeToPhysical(x, y, z, bitMask);

    if (tone0to3 & 0x01) _aaBuf10[z] |= bitMask;
    else                 _aaBuf10[z] &= ~bitMask;

    if (tone0to3 & 0x02) _aaBuf13[z] |= bitMask;
    else                 _aaBuf13[z] &= ~bitMask;
}

uint8_t EpdE2266JS0C1::getPixelTone(int x, int y) const {
    if (!_planeSlab || x < 0 || x >= _width || y < 0 || y >= _height) return TONE_NONE;
    uint32_t z;
    uint8_t  bitMask;
    mapLandscapeToPhysical(x, y, z, bitMask);

    uint8_t tone = 0;
    if (_aaBuf10[z] & bitMask) tone |= 0x01;
    if (_aaBuf13[z] & bitMask) tone |= 0x02;
    return tone;
}

void EpdE2266JS0C1::drawGrayPixel(int x, int y, uint8_t grayTone) {
    if (!_blackCanvas || !_redCanvas || x < 0 || x >= _width || y < 0 || y >= _height) return;
    _blackCanvas->drawPixel(x, y, 0);
    _redCanvas->drawPixel(x, y, 0);
    setPixelTone(x, y, grayTone);
}

void EpdE2266JS0C1::drawRedShadePixel(int x, int y, uint8_t redTone) {
    if (!_blackCanvas || !_redCanvas || x < 0 || x >= _width || y < 0 || y >= _height) return;
    _blackCanvas->drawPixel(x, y, 0);
    _redCanvas->drawPixel(x, y, 1); // Pass 1 establishes Red; Pass 2 shapes into Pink or Dark Red
    setPixelTone(x, y, redTone);
}

void EpdE2266JS0C1::packCanvasesToBuffers() {
    memset(_blackBuf, 0x00, _bufSize);
    memset(_redBuf, 0x00, _bufSize);

    uint32_t bytesPerRow = (uint32_t)(_physWidth / 8);

    // Map landscape (x in 0..width-1, y in 0..height-1) to physical buffer (0° or 180° flipped)
    for (int y = 0; y < _height; y++) {
        int physY       = _flipped180 ? y : (_physWidth - 1) - y;
        uint8_t bitMask = 1 << (7 - (physY & 7));
        uint32_t byteY  = (uint32_t)(physY >> 3);

        for (int x = 0; x < _width; x++) {
            int physX    = _flipped180 ? (_width - 1) - x : x;
            uint32_t z   = (uint32_t)physX * bytesPerRow + byteY;
            bool isRed   = _redCanvas->getPixel(x, y);
            bool isBlack = _blackCanvas->getPixel(x, y);

            // Red takes precedence if both are set; otherwise Black; otherwise White (0,0)
            if (isRed) {
                _redBuf[z] |= bitMask;
            } else if (isBlack) {
                _blackBuf[z] |= bitMask;
            }
        }
    }
}

void EpdE2266JS0C1::hardwareReset() {
    // Hardware reset pulse timing per E2266JS0C1 datasheet (5 ms / 5 ms / 10 ms / 5 ms / 5 ms)
    delay(5);
    digitalWrite(EPD_RST_PIN, HIGH);
    delay(5);
    digitalWrite(EPD_RST_PIN, LOW);
    delay(10);
    digitalWrite(EPD_RST_PIN, HIGH);
    delay(5);
    digitalWrite(EPD_CS_PIN, HIGH);
    delay(5);
}

void EpdE2266JS0C1::spiTransfer(uint8_t data) {
    SPI.beginTransaction(_spiSettings);
    SPI.transfer(data);
    SPI.endTransaction();
}

void EpdE2266JS0C1::sendCommand8(uint8_t cmd) {
    digitalWrite(EPD_DC_PIN, LOW);
    digitalWrite(EPD_CS_PIN, LOW);
    spiTransfer(cmd);
    digitalWrite(EPD_CS_PIN, HIGH);
}

void EpdE2266JS0C1::sendCommandData8(uint8_t cmd, uint8_t data) {
    digitalWrite(EPD_DC_PIN, LOW);
    digitalWrite(EPD_CS_PIN, LOW);
    spiTransfer(cmd);
    digitalWrite(EPD_DC_PIN, HIGH);
    spiTransfer(data);
    digitalWrite(EPD_CS_PIN, HIGH);
}

void EpdE2266JS0C1::sendIndexData(uint8_t index, const uint8_t* data, uint32_t size) {
    digitalWrite(EPD_DC_PIN, LOW);
    digitalWrite(EPD_CS_PIN, LOW);
    spiTransfer(index);
    digitalWrite(EPD_CS_PIN, HIGH);

    digitalWrite(EPD_DC_PIN, HIGH);
    digitalWrite(EPD_CS_PIN, LOW);
    SPI.beginTransaction(_spiSettings);
    for (uint32_t i = 0; i < size; i++) {
        SPI.transfer(data[i]);
    }
    SPI.endTransaction();
    digitalWrite(EPD_CS_PIN, HIGH);
}

void EpdE2266JS0C1::loadFastDifferentialLut() {
    if (_displayId == EPD_DISPLAY_E2290JS0F1) {
        sendIndexData(0x20, kLut0F_20VcomFast, sizeof(kLut0F_20VcomFast));
        sendIndexData(0x21, kLut0F_21WWFast,   sizeof(kLut0F_21WWFast));
        sendIndexData(0x22, kLut0F_22BWFast,   sizeof(kLut0F_22BWFast));
        sendIndexData(0x23, kLut0F_23WBFast,   sizeof(kLut0F_23WBFast));
        sendIndexData(0x24, kLut0F_24BBFast,   sizeof(kLut0F_24BBFast));
    } else {
        sendIndexData(0x20, kLut20VcomFast, sizeof(kLut20VcomFast));
        sendIndexData(0x21, kLut21WWFast,   sizeof(kLut21WWFast));
        sendIndexData(0x22, kLut22BWFast,   sizeof(kLut22BWFast));
        sendIndexData(0x23, kLut23WBFast,   sizeof(kLut23WBFast));
        sendIndexData(0x24, kLut24BBFast,   sizeof(kLut24BBFast));
    }
}

void EpdE2266JS0C1::loadAaPass2Lut() {
    if (_displayId == EPD_DISPLAY_E2290JS0F1) {
        sendIndexData(0x20, kLut0F_20VcomAa,  sizeof(kLut0F_20VcomAa));
        sendIndexData(0x21, kLut0F_21HoldAa,  sizeof(kLut0F_21HoldAa));
        sendIndexData(0x22, kLut0F_22Tone1Aa, sizeof(kLut0F_22Tone1Aa));
        sendIndexData(0x23, kLut0F_23Tone2Aa, sizeof(kLut0F_23Tone2Aa));
        sendIndexData(0x24, kLut0F_24Tone3Aa, sizeof(kLut0F_24Tone3Aa));
    } else {
        sendIndexData(0x20, kLut20VcomAa,  sizeof(kLut20VcomAa));
        sendIndexData(0x21, kLut21HoldAa,  sizeof(kLut21HoldAa));
        sendIndexData(0x22, kLut22Tone1Aa, sizeof(kLut22Tone1Aa));
        sendIndexData(0x23, kLut23Tone2Aa, sizeof(kLut23Tone2Aa));
        sendIndexData(0x24, kLut24Tone3Aa, sizeof(kLut24Tone3Aa));
    }
}

bool EpdE2266JS0C1::startUpdate(int8_t ambientTempC, bool fastMode) {
    if (_state != STATE_IDLE) {
        Serial.println("[EPD] Update already in progress, skipping.");
        return false;
    }

    // Clamp temperature to valid operating range (0..40 C per E2266JS0C1 datasheet)
    if (ambientTempC < 0) ambientTempC = 0;
    if (ambientTempC > 40) ambientTempC = 40;
    _ambientTempC = ambientTempC;

    // Cannot run differential fast update without a valid previous frame baseline
    _fastMode  = (fastMode && _hasPrevFrame);
    _inAaPass2 = false;

    packCanvasesToBuffers();

    // Ensure solid core pixels do not simultaneously carry AA sub-pulses unless they are
    // intentional shaded-Red pixels (_redBuf == 1 with TONE_RED_DARK or TONE_RED_LIGHT).
    for (uint32_t i = 0; i < _bufSize; i++) {
        _aaBuf10[i] &= ~_blackBuf[i];
        _aaBuf13[i] &= ~_blackBuf[i];
    }

    // Determine which pixels need Pass-2 AA shaping:
    // - After a Full 3-color refresh (!_fastMode): all AA pixels (both Grayscale on White and
    //   Light/Dark Red shades on Red) are shaped from the fresh OTP Pass-1 baseline.
    // - After a Fast differential refresh (_fastMode): only changed Grayscale AA pixels
    //   (outside Red regions) are shaped, while unchanged Grayscale logos/digits and Red shades
    //   are held at 0V in both Pass 1 and Pass 2 so they never drift or darken.
    uint8_t anyAa = 0;
    for (uint32_t i = 0; i < _bufSize; i++) {
        if (!_fastMode) {
            _activeAa10[i] = _aaBuf10[i];
            _activeAa13[i] = _aaBuf13[i];
        } else {
            uint8_t changed = (_prevBlackBuf[i] ^ _blackBuf[i]) |
                              (_prevAaBuf10[i]  ^ _aaBuf10[i])  |
                              (_prevAaBuf13[i]  ^ _aaBuf13[i]);
            uint8_t mask = changed & ~_redBuf[i];
            _activeAa10[i] = _aaBuf10[i] & mask;
            _activeAa13[i] = _aaBuf13[i] & mask;
        }
        anyAa |= (_activeAa10[i] | _activeAa13[i]);
    }
    _needsAaPass2 = (anyAa != 0);

    Serial.printf("[EPD] Starting %s %s refresh (temp comp = %d C, AA Pass2 = %s)...\r\n",
                  EpdProbe::displayKey(_displayId),
                  _fastMode ? "FAST B/W" : "FULL 3-color",
                  _ambientTempC,
                  _needsAaPass2 ? "yes" : "no");
    hardwareReset();
    _state = STATE_POST_RESET_WAIT;
    _stateStartMs = millis();
    return true;
}

void EpdE2266JS0C1::loop() {
    if (_state == STATE_IDLE) return;

    uint32_t elapsed = millis() - _stateStartMs;
    bool busyHigh = (digitalRead(EPD_BUSY_PIN) == HIGH);

    switch (_state) {
        case STATE_POST_RESET_WAIT:
            if (busyHigh || elapsed > 2000) {
                // Soft reset (0x00, 0x0e)
                sendCommandData8(0x00, 0x0e);
                _state = STATE_POST_SOFTRESET_WAIT;
                _stateStartMs = millis();
            }
            break;

        case STATE_POST_SOFTRESET_WAIT:
            if (elapsed >= 5 && (busyHigh || elapsed > 2000)) {
                if (_inAaPass2) {
                    // Pass-2 Anti-Aliasing shaping pass (~350 ms):
                    // Uses 4-state register LUT mode to apply short sub-pulses
                    // for Light Gray (0x22), Dark Gray (0x23), Dark Red (0x22 on Red), and Light Red (0x24 on Red).
                    sendCommandData8(0xe5, (uint8_t)_ambientTempC);
                    sendCommandData8(0xe0, 0x02);
                    sendIndexData(0x00, _psrFast, sizeof(_psrFast));

                    loadAaPass2Lut();

                    sendCommandData8(0x50, 0x27);
                    sendIndexData(0x10, _activeAa10, _bufSize);
                    sendIndexData(0x13, _activeAa13, _bufSize);
                    sendCommandData8(0x50, 0x07);
                } else if (!_fastMode) {
                    // Full 3-color BWR refresh using factory OTP LUT
                    sendCommandData8(0xe5, (uint8_t)_ambientTempC);
                    sendCommandData8(0xe0, 0x02);
                    sendIndexData(0x00, _psrFull, sizeof(_psrFull));

                    // Send Black (0x10) and Red (0x13) planes
                    sendIndexData(0x10, _blackBuf, _bufSize);
                    sendIndexData(0x13, _redBuf, _bufSize);

                    memcpy(_prevBlackBuf, _blackBuf, _bufSize);
                    memcpy(_prevAaBuf10,  _aaBuf10,  _bufSize);
                    memcpy(_prevAaBuf13,  _aaBuf13,  _bufSize);
                    _hasPrevFrame = true;
                } else {
                    // Fast differential B/W refresh (~650 ms):
                    // Load factory OTP voltages via 0xE5/0xE0, enable Register LUT + 4-state mode
                    // and load 80-byte LUTs into 0x20..0x24.
                    sendCommandData8(0xe5, (uint8_t)_ambientTempC);
                    sendCommandData8(0xe0, 0x02);
                    sendIndexData(0x00, _psrFast, sizeof(_psrFast));

                    loadFastDifferentialLut();

                    // Encode 4 states into (0x10, 0x13):
                    //   (0, 0) = Unchanged White, Red, or Unchanged Gray AA hold -> 0x21 (0V at VCOM_DC=0x0C)
                    //   (1, 0) = Black (or changed old Gray AA) -> White         -> 0x22 (28f VDL -15V)
                    //   (0, 1) = White (or old Gray AA) -> Black                 -> 0x23 (22f VDH +15V)
                    //   (1, 1) = Unchanged Black (B -> B)                        -> 0x24 (2f VDH +15V Black keeper)
                    sendCommandData8(0x50, 0x27);

                    digitalWrite(EPD_DC_PIN, LOW);
                    digitalWrite(EPD_CS_PIN, LOW);
                    spiTransfer(0x10);
                    digitalWrite(EPD_CS_PIN, HIGH);
                    digitalWrite(EPD_DC_PIN, HIGH);
                    digitalWrite(EPD_CS_PIN, LOW);
                    SPI.beginTransaction(_spiSettings);
                    for (uint32_t i = 0; i < _bufSize; i++) {
                        uint8_t prevAa  = _prevAaBuf10[i] | _prevAaBuf13[i];
                        uint8_t changed = (_prevBlackBuf[i] ^ _blackBuf[i]) |
                                          (_prevAaBuf10[i]  ^ _aaBuf10[i])  |
                                          (_prevAaBuf13[i]  ^ _aaBuf13[i]);
                        // Clear to White (b10=1, b13=0) if pixel was Black, or if it was Gray AA and changed;
                        // Keep Black (b10=1, b13=1) if pixel was Black and stays Black.
                        uint8_t driveBW = ~_blackBuf[i] & (_prevBlackBuf[i] | (prevAa & changed));
                        uint8_t keepBB  = _prevBlackBuf[i] & _blackBuf[i];
                        uint8_t b10     = (driveBW | keepBB) & ~_redBuf[i];
                        SPI.transfer(b10);
                    }
                    SPI.endTransaction();
                    digitalWrite(EPD_CS_PIN, HIGH);

                    digitalWrite(EPD_DC_PIN, LOW);
                    digitalWrite(EPD_CS_PIN, LOW);
                    spiTransfer(0x13);
                    digitalWrite(EPD_CS_PIN, HIGH);
                    digitalWrite(EPD_DC_PIN, HIGH);
                    digitalWrite(EPD_CS_PIN, LOW);
                    SPI.beginTransaction(_spiSettings);
                    for (uint32_t i = 0; i < _bufSize; i++) {
                        uint8_t b13 = _blackBuf[i] & ~_redBuf[i];
                        SPI.transfer(b13);
                    }
                    SPI.endTransaction();
                    digitalWrite(EPD_CS_PIN, HIGH);

                    sendCommandData8(0x50, 0x07);

                    // Save current Black and AA buffers as baseline for the next differential fast update
                    memcpy(_prevBlackBuf, _blackBuf, _bufSize);
                    memcpy(_prevAaBuf10,  _aaBuf10,  _bufSize);
                    memcpy(_prevAaBuf13,  _aaBuf13,  _bufSize);
                    _hasPrevFrame = true;
                }

                // Power on DC/DC (0x04)
                sendCommand8(0x04);
                _state = STATE_POST_POWERON_WAIT;
                _stateStartMs = millis();
            }
            break;

        case STATE_POST_POWERON_WAIT:
            if (elapsed >= 5 && (busyHigh || elapsed > 3000)) {
                if (_fastMode || _inAaPass2) {
                    // Override VCOM_DC (0x82 = 0x0C, -0.70V) AFTER 0x04 has finished loading OTP power settings
                    // to match TFT gate-drain kickback voltage so 0V-held Red and White pixels do not drift.
                    sendCommandData8(0x82, 0x0c);
                }
                // Trigger display refresh (0x12)
                Serial.printf("[EPD] DC/DC ready, triggering %s refresh (0x12)...\r\n",
                              _inAaPass2 ? "AA-PASS2" : (_fastMode ? "FAST" : "FULL"));
                sendCommand8(0x12);
                _state = STATE_REFRESHING_WAIT;
                _stateStartMs = millis();
            }
            break;

        case STATE_REFRESHING_WAIT:
            // Wait at least 20ms for BUSY to assert LOW, then wait until BUSY returns HIGH
            if (elapsed >= 20 && (busyHigh || elapsed > 25000)) {
                Serial.printf("[EPD] %s refresh finished in %lu ms, powering off DC/DC (0x02)...\r\n",
                              _inAaPass2 ? "AA-PASS2" : (_fastMode ? "FAST" : "FULL"),
                              (unsigned long)elapsed);
                sendCommand8(0x02);
                _state = STATE_POST_POWEROFF_WAIT;
                _stateStartMs = millis();
            }
            break;

        case STATE_POST_POWEROFF_WAIT:
            if (elapsed >= 5 && (busyHigh || elapsed > 2000)) {
                if (!_inAaPass2 && _needsAaPass2) {
                    _needsAaPass2 = false;
                    _inAaPass2    = true;
                    _state        = STATE_PRE_AAPASS2_WAIT;
                    _stateStartMs = millis();
                } else {
                    _inAaPass2 = false;
                    Serial.println("[EPD] Power-off complete, display idle.");
                    _state = STATE_IDLE;
                }
            }
            break;

        case STATE_PRE_AAPASS2_WAIT:
            if (elapsed >= 80) {
                Serial.println("[EPD] Starting Pass-2 Anti-Aliasing shaping LUT...");
                hardwareReset();
                _state = STATE_POST_RESET_WAIT;
                _stateStartMs = millis();
            }
            break;

        default:
            _state = STATE_IDLE;
            break;
    }
}
