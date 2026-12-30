#pragma once
#define EPD_E2266JS0C1_H

#include <Arduino.h>
#include <vector>

enum EpdTone : uint8_t {
    TONE_NONE       = 0,
    TONE_GRAY_LIGHT = 1,
    TONE_RED_DARK   = 1,
    TONE_GRAY_DARK  = 2,
    TONE_RED_LIGHT  = 3
};

class GFXcanvas1 {
public:
    GFXcanvas1(int w, int h) : _w(w), _h(h), _buf((size_t)(w * h), 0) {}

    void fillScreen(uint8_t c) {
        std::fill(_buf.begin(), _buf.end(), c ? 1 : 0);
    }

    void drawPixel(int x, int y, uint8_t c) {
        if (x < 0 || x >= _w || y < 0 || y >= _h) return;
        _buf[(size_t)(y * _w + x)] = c ? 1 : 0;
    }

    uint8_t getPixel(int x, int y) const {
        if (x < 0 || x >= _w || y < 0 || y >= _h) return 0;
        return _buf[(size_t)(y * _w + x)];
    }

    void drawFastHLine(int x, int y, int w, uint8_t c) {
        for (int i = 0; i < w; i++) drawPixel(x + i, y, c);
    }

    void drawFastVLine(int x, int y, int h, uint8_t c) {
        for (int i = 0; i < h; i++) drawPixel(x, y + i, c);
    }

    void drawRect(int x, int y, int w, int h, uint8_t c) {
        drawFastHLine(x, y, w, c);
        drawFastHLine(x, y + h - 1, w, c);
        drawFastVLine(x, y, h, c);
        drawFastVLine(x + w - 1, y, h, c);
    }

private:
    int _w;
    int _h;
    std::vector<uint8_t> _buf;
};

class EpdE2266JS0C1 {
public:
    EpdE2266JS0C1(int w = 296, int h = 152)
        : _w(w), _h(h), _black(w, h), _red(w, h), _tone((size_t)(w * h), TONE_NONE) {}

    int width() const { return _w; }
    int height() const { return _h; }

    GFXcanvas1& blackCanvas() { return _black; }
    GFXcanvas1& redCanvas() { return _red; }

    void clear() {
        _black.fillScreen(0);
        _red.fillScreen(0);
        std::fill(_tone.begin(), _tone.end(), TONE_NONE);
    }

    void setPixelTone(int x, int y, uint8_t tone) {
        if (x < 0 || x >= _w || y < 0 || y >= _h) return;
        _tone[(size_t)(y * _w + x)] = tone & 0x03;
    }

    uint8_t getPixelTone(int x, int y) const {
        if (x < 0 || x >= _w || y < 0 || y >= _h) return TONE_NONE;
        return _tone[(size_t)(y * _w + x)];
    }

    void drawGrayPixel(int x, int y, uint8_t grayTone) {
        _black.drawPixel(x, y, 0);
        _red.drawPixel(x, y, 0);
        setPixelTone(x, y, grayTone);
    }

    void drawRedShadePixel(int x, int y, uint8_t redTone) {
        _black.drawPixel(x, y, 0);
        _red.drawPixel(x, y, 1);
        setPixelTone(x, y, redTone);
    }

    bool startUpdate(int8_t /*ambientTempC*/, bool /*fastMode*/) { return true; }
    bool isBusy() const { return false; }

    bool writePpm(const char* path) const {
        FILE* f = fopen(path, "wb");
        if (!f) return false;
        fprintf(f, "P6\n%d %d\n255\n", _w, _h);
        for (int y = 0; y < _h; y++) {
            for (int x = 0; x < _w; x++) {
                uint8_t rgb[3] = {0xF5, 0xF3, 0xEE}; // Warm matte e-paper White
                bool isRed   = _red.getPixel(x, y) != 0;
                bool isBlack = _black.getPixel(x, y) != 0;
                uint8_t t    = getPixelTone(x, y);

                if (isRed) {
                    if (t == TONE_RED_DARK) {
                        rgb[0] = 0x7F; rgb[1] = 0x16; rgb[2] = 0x16; // Dark Red / Burgundy
                    } else if (t == TONE_RED_LIGHT) {
                        rgb[0] = 0xDF; rgb[1] = 0x86; rgb[2] = 0x86; // Light Red / Pink AA
                    } else {
                        rgb[0] = 0xC6; rgb[1] = 0x28; rgb[2] = 0x28; // Solid E-Paper Red
                    }
                } else if (isBlack) {
                    rgb[0] = 0x1C; rgb[1] = 0x1E; rgb[2] = 0x21;     // Solid E-Paper Black
                } else if (t == TONE_GRAY_DARK) {
                    rgb[0] = 0x6E; rgb[1] = 0x72; rgb[2] = 0x78;     // Dark Gray AA
                } else if (t == TONE_GRAY_LIGHT) {
                    rgb[0] = 0xBD; rgb[1] = 0xBB; rgb[2] = 0xB6;     // Light Gray AA
                }
                fwrite(rgb, 1, 3, f);
            }
        }
        fclose(f);
        return true;
    }

private:
    int _w;
    int _h;
    GFXcanvas1 _black;
    GFXcanvas1 _red;
    std::vector<uint8_t> _tone;
};
