#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>

// Waveshare E-Paper ESP32 Driver Board default pins
#define EPD_SCK_PIN   13
#define EPD_MOSI_PIN  14
#define EPD_CS_PIN    15
#define EPD_BUSY_PIN  25
#define EPD_RST_PIN   26
#define EPD_DC_PIN    27

// Pervasive Displays E2266JS0C1 physical & logical dimensions
#define EPD_PHYS_WIDTH    152
#define EPD_PHYS_HEIGHT   296
#define EPD_WIDTH         296   // Landscape width
#define EPD_HEIGHT        152   // Landscape height
#define EPD_BUF_SIZE      ((EPD_PHYS_WIDTH * EPD_PHYS_HEIGHT) / 8) // 5624 bytes

// Tone values for Pass-2 shaping LUTs (0x21..0x24):
// - On a White Pass-1 pixel: TONE_GRAY_LIGHT -> Light Gray, TONE_GRAY_DARK -> Dark Gray
// - On a Red Pass-1 pixel:   TONE_RED_DARK   -> Dark Red,   TONE_RED_LIGHT -> Light Red / Pink
enum EpdTone : uint8_t {
    TONE_NONE       = 0, // (0,0) -> 0x21: 0V Hold (leaves Solid White, Black, or Red untouched)
    TONE_GRAY_LIGHT = 1, // (1,0) -> 0x22: 3f VDH (+15V) -> Light Gray (on White)
    TONE_RED_DARK   = 1, // (1,0) -> 0x22: 3f VDH (+15V) -> Dark Red / Burgundy (on Red)
    TONE_GRAY_DARK  = 2, // (0,1) -> 0x23: 7f VDH (+15V) -> Dark Gray (on White)
    TONE_RED_LIGHT  = 3  // (1,1) -> 0x24: 4f VDL (-15V) -> Light Red / Pink (on Red)
};

class EpdE2266JS0C1 {
public:
    enum State {
        STATE_IDLE = 0,
        STATE_POST_RESET_WAIT,
        STATE_POST_SOFTRESET_WAIT,
        STATE_POST_POWERON_WAIT,
        STATE_REFRESHING_WAIT,
        STATE_POST_POWEROFF_WAIT,
        STATE_PRE_AAPASS2_WAIT
    };

    EpdE2266JS0C1();

    void begin();
    void clear();

    // Rotate logical 296x152 display output by 180 degrees (useful when mounting
    // the panel with the FPC ribbon exiting on the opposite side).
    void setFlipped180(bool flipped);
    bool isFlipped180() const { return _flipped180; }

    // Read the panel's on-die COG temperature sensor (0x41 TSE + 0x40 TSC, 0.5 C resolution)
    // via half-duplex bit-banged SPI on SDA (GPIO 14) without disturbing the displayed image.
    // Returns false if the display state machine is currently busy or readback is invalid.
    bool readInternalTemperatureC(float& outTempC);

    // 296x152 1-bit canvases (pixel value 1 = ink active, 0 = white/transparent)
    GFXcanvas1& blackCanvas() { return _blackCanvas; }
    GFXcanvas1& redCanvas()   { return _redCanvas; }

    // Set/query Pass-2 anti-aliasing tone (0..3) at landscape coordinates (x in 0..295, y in 0..151)
    void setPixelTone(int x, int y, uint8_t tone0to3);
    uint8_t getPixelTone(int x, int y) const;

    // Convenience helpers for drawing grayscale or shaded-red anti-aliased pixels
    void drawGrayPixel(int x, int y, uint8_t grayTone);
    void drawRedShadePixel(int x, int y, uint8_t redTone);

    // Start a non-blocking e-paper refresh (automatically chains Pass-2 AA shaping if AA pixels changed).
    // fastMode = false: Full 3-color BWR refresh via OTP LUT (~20s) + Pass-2 Grayscale & Red AA (~0.4s)
    // fastMode = true:  Flicker-free differential B/W refresh (~0.7s) + Pass-2 differential Grayscale AA (~0.4s)
    bool startUpdate(int8_t ambientTempC = 25, bool fastMode = false);

    // Drive the non-blocking state machine; call from main loop()
    void loop();

    bool isBusy() const { return _state != STATE_IDLE; }
    bool hasPrevFrame() const { return _hasPrevFrame; }
    State state() const { return _state; }

private:
    GFXcanvas1 _blackCanvas;
    GFXcanvas1 _redCanvas;

    uint8_t _blackBuf[EPD_BUF_SIZE];
    uint8_t _redBuf[EPD_BUF_SIZE];
    uint8_t _prevBlackBuf[EPD_BUF_SIZE];

    // Pass-2 2bpp tone buffers for the current frame, previous frame, and active delta
    uint8_t _aaBuf10[EPD_BUF_SIZE];
    uint8_t _aaBuf13[EPD_BUF_SIZE];
    uint8_t _prevAaBuf10[EPD_BUF_SIZE];
    uint8_t _prevAaBuf13[EPD_BUF_SIZE];
    uint8_t _activeAa10[EPD_BUF_SIZE];
    uint8_t _activeAa13[EPD_BUF_SIZE];

    State _state;
    uint32_t _stateStartMs;
    int8_t _ambientTempC;
    bool _fastMode;
    bool _inAaPass2;
    bool _needsAaPass2;
    bool _hasPrevFrame;
    bool _flipped180;
    SPISettings _spiSettings;

    void mapLandscapeToPhysical(int x, int y, uint32_t& z, uint8_t& bitMask) const;
    void packCanvasesToBuffers();
    void loadFastDifferentialLut();
    void loadAaPass2Lut();
    void hardwareReset();
    void spiTransfer(uint8_t data);
    void sendCommand8(uint8_t cmd);
    void sendCommandData8(uint8_t cmd, uint8_t data);
    void sendIndexData(uint8_t index, const uint8_t* data, uint32_t size);
};
