#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include <math.h>
#include <DHT.h>

#include "config.h"
#include "app_config.h"
#include "epd_e2266js0c1.h"
#include "sht4x_sensor.h"
#include "button_manager.h"
#include "ha_mqtt.h"
#include "web_portal.h"
#include "roboto_2bpp.h"

static EpdE2266JS0C1 epd;
static Sht4xSensor   sht4x;
static ButtonManager buttons;
static DHT           dht(DHT_PIN, DHT_TYPE);
static HaMqtt        haMqtt;
static WebPortal     webPortal;

// Active sensor source
enum SensorSource {
    SENSOR_NONE = 0,
    SENSOR_SHT4X,
    SENSOR_DHT22,
    SENSOR_EPD_INTERNAL
};

static const char* sensorSourceName(SensorSource src) {
    switch (src) {
        case SENSOR_SHT4X:        return "SHT4x";
        case SENSOR_DHT22:        return "AM2303";
        case SENSOR_EPD_INTERNAL: return "EPD Temp";
        default:                  return "None";
    }
}

// Sensor state
static SensorSource gSensorSource      = SENSOR_NONE;
static bool         gTempValid         = false;
static bool         gHumidValid        = false;
static bool         gForceSensorRead   = false;
static float        gRawTemperatureC   = NAN;
static float        gRawHumidityPct    = NAN;
static float        gTemperatureC      = NAN;
static float        gHumidityPct       = NAN;
static float        gLastDispTempC     = NAN;
static float        gLastDispHumidPct  = NAN;

// Display & timing state
static bool     gForceRefresh        = true;
static bool     gForceFullRefresh    = true;
static uint32_t gLastSensorReadMs    = 0;
static uint32_t gLastDisplayMs       = 0;
static uint32_t gLastWifiRetryMs     = 0;
static int      gLastDispMinute      = -1;
static int      gLastFullRefreshHour = -1;
static int      gLastDispMood        = -1;
static String   gLastDispDate        = "";
static String   gCustomStatusText    = "";

// German & English weekday and month names
static const char* const kWeekdaysDe[7] = {
    "Sonntag", "Montag", "Dienstag", "Mittwoch",
    "Donnerstag", "Freitag", "Samstag"
};

static const char* const kMonthsDe[12] = {
    "Jan", "Feb", "Mar", "Apr", "Mai", "Jun",
    "Jul", "Aug", "Sep", "Okt", "Nov", "Dez"
};

static const char* const kWeekdaysEn[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday"
};

static const char* const kMonthsEn[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

static bool isEnglishLocale() {
    return strcmp(gAppConfig.locale, "en") == 0;
}

enum SmileyMood {
    MOOD_HAPPY = 0,
    MOOD_NEUTRAL,
    MOOD_SAD
};

// Format localized date & time following RFC 822 / RFC 1123 date layout
// ("<weekday>, DD Mon YYYY" — full localized weekday, 2-digit day, 3-letter month, 4-digit year, no dots):
//   DE: "Montag, 09 Nov 2026" and "20:15"
//   EN: "Monday, 09 Nov 2026" and "20:15"
static bool getLocalizedDateTime(String& outDate, String& outTime, int& outHour, int& outMinute) {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 10)) {
        outDate = "HA E-INK TILE";
        outTime = "--:--";
        outHour = -1;
        outMinute = -1;
        return false;
    }

    const bool en    = isEnglishLocale();
    const char* wday = en ? kWeekdaysEn[timeinfo.tm_wday % 7] : kWeekdaysDe[timeinfo.tm_wday % 7];
    const char* mon  = en ? kMonthsEn[timeinfo.tm_mon % 12]   : kMonthsDe[timeinfo.tm_mon % 12];

    char dateBuf[48];
    snprintf(dateBuf, sizeof(dateBuf), "%s, %02d %s %04d",
             wday, timeinfo.tm_mday, mon, timeinfo.tm_year + 1900);
    outDate = dateBuf;

    char timeBuf[16];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
    outTime = timeBuf;
    outHour = timeinfo.tm_hour;
    outMinute = timeinfo.tm_min;
    return true;
}

static SmileyMood evaluateComfortMood(float humidityPct, bool valid) {
    if (!valid || isnan(humidityPct)) {
        return MOOD_NEUTRAL;
    }
    if (humidityPct >= 40.0f && humidityPct <= 60.0f) {
        return MOOD_HAPPY;
    }
    if ((humidityPct >= 30.0f && humidityPct < 40.0f) ||
        (humidityPct > 60.0f && humidityPct <= 65.0f)) {
        return MOOD_NEUTRAL;
    }
    return MOOD_SAD;
}

// Measure total horizontal advance of a 2-bit Roboto string
static int measureRobotoAdvance(const EpdFont2bpp& font, const char* text) {
    int curX = 0;
    for (const char* p = text; *p; ++p) {
        uint8_t c = (uint8_t)*p;
        if (c < font.first || c > font.last) continue;
        curX += font.glyphs[c - font.first].xAdvance;
    }
    return curX;
}

// Measure horizontal bounding box (xMinOffset, width) of a 2-bit Roboto string
static void measureRobotoBounds(const EpdFont2bpp& font, const char* text, int& outMinX, int& outWidth) {
    int curX = 0;
    int minX = 32767;
    int maxX = -32767;
    for (const char* p = text; *p; ++p) {
        uint8_t c = (uint8_t)*p;
        if (c < font.first || c > font.last) continue;
        const EpdGlyph2bpp& g = font.glyphs[c - font.first];
        if (g.width > 0) {
            int gx0 = curX + g.xOffset;
            int gx1 = gx0 + g.width;
            if (gx0 < minX) minX = gx0;
            if (gx1 > maxX) maxX = gx1;
        }
        curX += g.xAdvance;
    }
    if (minX > maxX) {
        outMinX  = 0;
        outWidth = curX;
    } else {
        outMinX  = minX;
        outWidth = maxX - minX;
    }
}

// Render native 2-bit (4-level) FreeType-hinted Roboto text in Black + Grayscale AA on White
static int drawRobotoBlack(const EpdFont2bpp& font, int x, int y, const char* text) {
    GFXcanvas1& black = epd.blackCanvas();
    int curX = x;

    for (const char* p = text; *p; ++p) {
        uint8_t c = (uint8_t)*p;
        if (c < font.first || c > font.last) continue;
        const EpdGlyph2bpp& g = font.glyphs[c - font.first];

        const uint8_t* bmp = font.bitmap + g.bitmapOffset;
        int bitIdx = 0;
        for (int row = 0; row < g.height; row++) {
            int py = y + g.yOffset + row;
            for (int col = 0; col < g.width; col++) {
                int px = curX + g.xOffset + col;
                uint8_t b = pgm_read_byte(&bmp[bitIdx >> 2]);
                uint8_t shift = 6 - ((bitIdx & 3) * 2);
                uint8_t level = (b >> shift) & 0x03;
                bitIdx++;

                if (px < 0 || px >= EPD_WIDTH || py < 0 || py >= EPD_HEIGHT) continue;

                if (level == 3) {
                    black.drawPixel(px, py, 1);
                    epd.setPixelTone(px, py, TONE_NONE);
                } else if (level == 2 && !black.getPixel(px, py)) {
                    epd.setPixelTone(px, py, TONE_GRAY_DARK);
                } else if (level == 1 && !black.getPixel(px, py)) {
                    if (epd.getPixelTone(px, py) != TONE_GRAY_DARK) {
                        epd.setPixelTone(px, py, TONE_GRAY_LIGHT);
                    }
                }
            }
        }
        curX += g.xAdvance;
    }
    return curX;
}

// Render native 2-bit (4-level) FreeType-hinted Roboto text as White cutout + Light-Red/Pink AA on Red
static int drawRobotoWhiteOnRed(const EpdFont2bpp& font, int x, int y, const char* text) {
    GFXcanvas1& red = epd.redCanvas();
    int curX = x;

    for (const char* p = text; *p; ++p) {
        uint8_t c = (uint8_t)*p;
        if (c < font.first || c > font.last) continue;
        const EpdGlyph2bpp& g = font.glyphs[c - font.first];

        const uint8_t* bmp = font.bitmap + g.bitmapOffset;
        int bitIdx = 0;
        for (int row = 0; row < g.height; row++) {
            int py = y + g.yOffset + row;
            for (int col = 0; col < g.width; col++) {
                int px = curX + g.xOffset + col;
                uint8_t b = pgm_read_byte(&bmp[bitIdx >> 2]);
                uint8_t shift = 6 - ((bitIdx & 3) * 2);
                uint8_t level = (b >> shift) & 0x03;
                bitIdx++;

                if (px < 0 || px >= EPD_WIDTH || py < 0 || py >= EPD_HEIGHT) continue;

                if (level >= 2) {
                    // Levels 2 & 3 (>=50% coverage) form the crisp 2px Solid White glyph stroke
                    red.drawPixel(px, py, 0);
                    epd.setPixelTone(px, py, TONE_NONE);
                } else if (level == 1 && red.getPixel(px, py)) {
                    // Level 1 (~35% sub-pixel edge) becomes Light Red / Pink on the Red banner
                    epd.drawRedShadePixel(px, py, TONE_RED_LIGHT);
                }
            }
        }
        curX += g.xAdvance;
    }
    return curX;
}

// Helper: Apply a distance-field anti-aliased stroke sample at (px, py)
// When isRed == false: Solid Black core + Dark Gray (TONE_GRAY_DARK) + Light Gray (TONE_GRAY_LIGHT)
// When isRed == true:  Dark Red (TONE_RED_DARK) center spine + Solid Red body + Light Red (TONE_RED_LIGHT) outer edge
static void applyAaStrokeSample(int px, int py, float dist, float coreHalfW, bool isRed) {
    if (px < 0 || px >= EPD_WIDTH || py < 0 || py >= EPD_HEIGHT) return;

    if (!isRed) {
        GFXcanvas1& black = epd.blackCanvas();
        if (dist <= coreHalfW) {
            black.drawPixel(px, py, 1);
            epd.setPixelTone(px, py, TONE_NONE);
        } else if (!black.getPixel(px, py)) {
            uint8_t curTone = epd.getPixelTone(px, py);
            if (dist <= coreHalfW + 0.55f) {
                epd.setPixelTone(px, py, TONE_GRAY_DARK);
            } else if (dist <= coreHalfW + 1.05f && curTone != TONE_GRAY_DARK) {
                epd.setPixelTone(px, py, TONE_GRAY_LIGHT);
            }
        }
    } else {
        GFXcanvas1& red = epd.redCanvas();
        if (dist <= coreHalfW * 0.45f) {
            // Deep Dark Red / Burgundy spine at the very center of the stroke
            epd.drawRedShadePixel(px, py, TONE_RED_DARK);
        } else if (dist <= coreHalfW + 0.15f) {
            // Saturated Red main body
            red.drawPixel(px, py, 1);
            epd.setPixelTone(px, py, TONE_NONE);
        } else if (!red.getPixel(px, py)) {
            if (dist <= coreHalfW + 0.85f) {
                // Smooth Light Red / Pink outer anti-aliased fringe against White background
                epd.drawRedShadePixel(px, py, TONE_RED_LIGHT);
            }
        }
    }
}

// Draw a 44x44 comfort smiley centered at (cx, cy) using distance-field Grayscale or Red-Shade anti-aliasing
static void drawSmiley(int cx, int cy, int r, SmileyMood mood) {
    const bool isRed = (mood == MOOD_SAD);
    const float ringR = (float)r - 0.5f;
    const int ir = r + 3;

    // 1. Outer face ring (distance-field circle of radius ringR)
    for (int dy = -ir; dy <= ir; dy++) {
        for (int dx = -ir; dx <= ir; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            float distFromRing = fabsf(d - ringR);
            applyAaStrokeSample(cx + dx, cy + dy, distFromRing, 0.70f, isRed);
        }
    }

    // 2. Eyes at (cx - 7, cy - 6) and (cx + 7, cy - 6)
    const int eyeOffsets[2] = {-7, 7};
    for (int e = 0; e < 2; e++) {
        int ex = cx + eyeOffsets[e];
        int ey = cy - 6;
        for (int dy = -4; dy <= 4; dy++) {
            for (int dx = -4; dx <= 4; dx++) {
                float d = sqrtf((float)(dx * dx + dy * dy));
                applyAaStrokeSample(ex + dx, ey + dy, d, 1.85f, isRed);
            }
        }
    }

    // 3. Mouth
    if (mood == MOOD_HAPPY) {
        // Smile arc (parabola curving down in screen Y)
        for (int dx = -11; dx <= 11; dx++) {
            float yCenter = (float)cy + 7.5f - (float)(dx * dx) / 18.0f;
            float slope   = -2.0f * (float)dx / 18.0f;
            float norm    = sqrtf(1.0f + slope * slope);
            for (int py = cy - 1; py <= cy + 11; py++) {
                float perpDist = fabsf((float)py - yCenter) / norm;
                if (abs(dx) == 11) perpDist += 0.45f; // Taper arc tips smoothly
                applyAaStrokeSample(cx + dx, py, perpDist, 0.68f, false);
            }
        }
    } else if (mood == MOOD_NEUTRAL) {
        // Straight neutral line with anti-aliased rounded caps
        for (int py = cy + 5; py <= cy + 8; py++) {
            for (int dx = -10; dx <= 10; dx++) {
                float clampedX = (dx < -8) ? -8.0f : ((dx > 8) ? 8.0f : (float)dx);
                float ddx = (float)dx - clampedX;
                float ddy = (float)py - ((float)cy + 6.5f);
                float dist = sqrtf(ddx * ddx + ddy * ddy);
                applyAaStrokeSample(cx + dx, py, dist, 0.70f, false);
            }
        }
    } else {
        // Frown arc in Red + Dark Red spine + Light Red/Pink outer fringe
        for (int dx = -11; dx <= 11; dx++) {
            float yCenter = (float)cy + 4.5f + (float)(dx * dx) / 18.0f;
            float slope   = 2.0f * (float)dx / 18.0f;
            float norm    = sqrtf(1.0f + slope * slope);
            for (int py = cy + 2; py <= cy + 14; py++) {
                float perpDist = fabsf((float)py - yCenter) / norm;
                if (abs(dx) == 11) perpDist += 0.45f;
                applyAaStrokeSample(cx + dx, py, perpDist, 0.68f, true);
            }
        }
    }
}

// Draw a 17x15 Wi-Fi icon (dot + 3 concentric 90-degree upper arc segments)
// centered horizontally at cx, with bottom of dot at bottomY, using sub-pixel Grayscale AA.
static void drawWifiIcon(int cx, int bottomY) {
    // 1. Anti-aliased bottom dot centered at (cx, bottomY - 1.3f)
    const float dotCy = (float)bottomY - 1.3f;
    for (int dy = -4; dy <= 2; dy++) {
        for (int dx = -3; dx <= 3; dx++) {
            int px = cx + dx;
            int py = bottomY + dy;
            float d = sqrtf((float)(dx * dx) + ((float)py - dotCy) * ((float)py - dotCy));
            applyAaStrokeSample(px, py, d, 1.25f, false);
        }
    }

    // 2. 3 concentric upper-quadrant arcs at radii 5, 9, 13 with distance-field AA
    const float radii[3] = {5.0f, 9.0f, 13.0f};
    for (int i = 0; i < 3; i++) {
        float r = radii[i];
        float maxAngle = 0.7854f; // 45 degrees from vertical
        int bound = (int)ceilf(r + 2.0f);
        for (int dy = -bound; dy <= 0; dy++) {
            for (int dx = -bound; dx <= bound; dx++) {
                float d = sqrtf((float)(dx * dx + dy * dy));
                if (fabsf(d - r) > 1.85f) continue;

                float angle = atan2f(fabsf((float)dx), (float)(-dy));
                float dist;
                if (angle <= maxAngle) {
                    dist = fabsf(d - r);
                } else {
                    // Distance to the 45-degree arc endpoint cap
                    float endX = r * sinf(maxAngle);
                    float endY = -r * cosf(maxAngle);
                    float ex = fabsf((float)dx) - endX;
                    float ey = (float)dy - endY;
                    dist = sqrtf(ex * ex + ey * ey);
                }
                applyAaStrokeSample(cx + dx, (bottomY - 1) + dy, dist, 0.62f, false);
            }
        }
    }
}

// Draw a 17x16 Home Assistant logo (house with chimney + 3-node internal tree cutout)
// with top-left corner at (x, y), including 4-level Grayscale AA on the 45-deg roof and tree branches.
static void drawHomeAssistantIcon(int x, int y) {
    // 0 = White, 1 = Light Gray (TONE_GRAY_LIGHT), 2 = Dark Gray (TONE_GRAY_DARK), 3 = Solid Black
    static const char* const kHaMap[16] = {
        "       131       ", // Row 0: roof peak with AA shoulder
        "      13331 2331 ", // Row 1: roof + chimney top AA
        "     13333323331 ", // Row 2: roof + chimney
        "    133333333331 ", // Row 3: roof slope
        "   1333333333331 ", // Row 4: roof slope
        "  133332002333331", // Row 5: top tree node cutout with AA ring
        " 1333330002333333", // Row 6: top tree node cutout
        "13333332132333333", // Row 7: eave + top stem
        "33320023133200233", // Row 8: L/R tree nodes with AA corners
        "12320023133200231", // Row 9: L/R tree nodes + eave overhang AA
        "  3332131312333  ", // Row 10: 45-deg branches with AA diagonals
        "  3333210123333  ", // Row 11: branches join stem with AA
        "  3333331333333  ", // Row 12: lower stem
        "  3333331333333  ", // Row 13: lower stem
        "  3333331333333  ", // Row 14: lower stem
        "  3333330333333  "  // Row 15: base
    };

    GFXcanvas1& black = epd.blackCanvas();
    for (int row = 0; row < 16; row++) {
        const char* line = kHaMap[row];
        for (int col = 0; col < 17; col++) {
            char c = line[col];
            int px = x + col;
            int py = y + row;
            if (c == '3') {
                black.drawPixel(px, py, 1);
                epd.setPixelTone(px, py, TONE_NONE);
            } else if (c == '2') {
                epd.drawGrayPixel(px, py, TONE_GRAY_DARK);
            } else if (c == '1') {
                epd.drawGrayPixel(px, py, TONE_GRAY_LIGHT);
            } else {
                black.drawPixel(px, py, 0);
                epd.setPixelTone(px, py, TONE_NONE);
            }
        }
    }
}

// Draw the Enlightenment-style Red titlebar (y = 0..29) on the left transitioning via
// 3 tapering forward-leaning diagonal stripes ('///') with Light-Red/Pink AA into White on the right.
static void drawHeaderRetroSlashes() {
    GFXcanvas1& red = epd.redCanvas();
    static const float kIntervals[4][2] = {
        { -999.0f,  0.0f },        // Solid Red titlebar body on left
        {    1.3f,  1.3f + 4.2f }, // Wide Red slash   (4.2 px)
        {    7.5f,  7.5f + 2.4f }, // Medium Red slash (2.4 px)
        {   12.7f, 12.7f + 1.1f }  // Thin Red slash   (1.1 px)
    };
    static const float kSubOffsets[4] = { -0.375f, -0.125f, 0.125f, 0.375f };

    for (int py = 0; py < 30; py++) {
        float edge = 217.5f + (14.5f - (float)py) * 0.24f;
        for (int px = 0; px < 238; px++) {
            float rel = (float)px - edge;
            if (rel <= -0.5f) {
                red.drawPixel(px, py, 1);
                continue;
            }
            int hits = 0;
            for (int s = 0; s < 4; s++) {
                float r = rel + kSubOffsets[s];
                for (int k = 0; k < 4; k++) {
                    if (r >= kIntervals[k][0] && r <= kIntervals[k][1]) {
                        hits++;
                        break;
                    }
                }
            }
            if (hits >= 3) {
                red.drawPixel(px, py, 1);
                epd.setPixelTone(px, py, TONE_NONE);
            } else if (hits >= 1) {
                epd.drawRedShadePixel(px, py, TONE_RED_LIGHT);
            }
        }
    }
}

static void renderDashboard(bool preferFastUpdate) {
    epd.clear();
    GFXcanvas1& black = epd.blackCanvas();

    // ------------------------------------------------------------------------
    // 1. Top Window Titlebar (y = 0..29, 30px tall)
    //    Left:   White localized date on Red background + Enlightenment '///' transition
    //    Right:  Larger 22px Bold HH:MM time in Black + Grayscale AA on open White area
    // ------------------------------------------------------------------------
    drawHeaderRetroSlashes();

    String dateStr, timeStr;
    int currentHour = -1, currentMinute = -1;
    getLocalizedDateTime(dateStr, timeStr, currentHour, currentMinute);

    int dateAdv = measureRobotoAdvance(kRobotoMedium16, dateStr.c_str());
    int dateX   = (dateAdv <= 207) ? 6 : max(3, 213 - dateAdv);
    drawRobotoWhiteOnRed(kRobotoMedium16, dateX, 21, dateStr.c_str());

    // Draw larger HH:MM in 22px Roboto Bold right-aligned on the White right side of the header
    int timeMinX = 0, timeW = 0;
    measureRobotoBounds(kRobotoBold22, timeStr.c_str(), timeMinX, timeW);
    int timeX = (EPD_WIDTH - 4 - timeW) - timeMinX;
    drawRobotoBlack(kRobotoBold22, timeX, 23, timeStr.c_str());

    // ------------------------------------------------------------------------
    // 2. Window Frame (y = 30..151) & Main Sensor Area (y = 30..121)
    // ------------------------------------------------------------------------
    // Desktop-window-style Black border starting right below the top bar
    black.drawRect(0, 30, EPD_WIDTH, EPD_HEIGHT - 30, 1);

    // Single vertical divider between Temperature and Humidity (no divider before Smiley)
    black.drawFastVLine(138, 36, 80, 1);

    // Section labels in 2-bit Roboto Bold 11px (localized DE / EN)
    drawRobotoBlack(kRobotoBold10, 10, 46, isEnglishLocale() ? "TEMPERATURE" : "TEMPERATUR");
    drawRobotoBlack(kRobotoBold10, 148, 46, isEnglishLocale() ? "HUMIDITY" : "LUFTFEUCHTE");

    // Large Temperature value in 2-bit Roboto Bold 40px
    char tempBuf[16];
    if (gTempValid && !isnan(gTemperatureC)) {
        snprintf(tempBuf, sizeof(tempBuf), "%.1f", gTemperatureC);
    } else {
        snprintf(tempBuf, sizeof(tempBuf), "--.-");
    }
    int tempEndX = drawRobotoBlack(kRobotoBold36, 8, 98, tempBuf);

    // Anti-aliased Degree symbol (°) + C
    int degX = tempEndX + 6;
    int degY = 73;
    for (int dy = -5; dy <= 5; dy++) {
        for (int dx = -5; dx <= 5; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            applyAaStrokeSample(degX + dx, degY + dy, fabsf(d - 2.6f), 0.62f, false);
        }
    }
    drawRobotoBlack(kRobotoBold16, degX + 6, 85, "C");

    // Large Humidity value in 2-bit Roboto Bold 40px + optional Comfort Smiley
    int dispMood = -1;
    if (gHumidValid && !isnan(gHumidityPct)) {
        char humBuf[16];
        snprintf(humBuf, sizeof(humBuf), "%.0f", gHumidityPct);
        int humEndX = drawRobotoBlack(kRobotoBold36, 148, 98, humBuf);
        drawRobotoBlack(kRobotoBold16, humEndX + 4, 85, "%");

        // Comfort Smiley in right zone (centered at x=260, y=76)
        SmileyMood mood = evaluateComfortMood(gHumidityPct, true);
        drawSmiley(260, 76, 21, mood);
        dispMood = (int)mood;
    } else if (gTempValid) {
        // Fallback temperature-only sensor (e.g. built-in EPD COG sensor): show N/A and omit smiley
        drawRobotoBlack(kRobotoBold36, 148, 98, "N/A");
    } else {
        int humEndX = drawRobotoBlack(kRobotoBold36, 148, 98, "--");
        drawRobotoBlack(kRobotoBold16, humEndX + 4, 85, "%");
    }

    // ------------------------------------------------------------------------
    // 3. Bottom Status / Home Assistant Bar (y = 122..151)
    // ------------------------------------------------------------------------
    black.drawFastHLine(0, 122, EPD_WIDTH, 1);

    if (gCustomStatusText.length() > 0) {
        drawRobotoBlack(kRobotoMedium16, 8, 143, gCustomStatusText.c_str());
    } else if (WiFi.status() != WL_CONNECTED && webPortal.isApActive()) {
        String apMsg = "AP: " + webPortal.apSsid() + " | 192.168.4.1";
        drawRobotoBlack(kRobotoMedium16, 8, 143, apMsg.c_str());
    } else if (!gTempValid && !gHumidValid) {
        String msg = isEnglishLocale() ? "Sensor: no signal" : "Sensor: kein Signal";
        drawRobotoBlack(kRobotoMedium16, 8, 143, msg.c_str());
    } else if (WiFi.status() == WL_CONNECTED) {
        drawWifiIcon(17, 143);
        int curX = drawRobotoBlack(kRobotoMedium16, 30, 143, WiFi.localIP().toString().c_str());
        if (haMqtt.isConnected()) {
            curX = drawRobotoBlack(kRobotoMedium16, curX, 143, " | ");
            drawHomeAssistantIcon(curX, 128);
            drawRobotoBlack(kRobotoMedium16, curX + 21, 143, "OK");
        }
    } else {
        String srcOk = String(sensorSourceName(gSensorSource)) + " OK | ";
        int wfX = drawRobotoBlack(kRobotoMedium16, 8, 143, srcOk.c_str());
        drawWifiIcon(wfX + 9, 143);
        drawRobotoBlack(kRobotoMedium16, wfX + 22, 143, isEnglishLocale() ? "offline" : "getrennt");
    }

    // Decide between Full 3-color OTP refresh and Fast B/W differential refresh:
    // Run a Full 3-color refresh when:
    // - Boot / forced full refresh (gForceFullRefresh)
    // - On the hour (currentMinute == 0 and hour changed)
    // - Red content changed (date string changed or comfort smiley mood/visibility changed)
    bool redContentChanged = (dateStr != gLastDispDate) || (dispMood != gLastDispMood);
    bool onTheHour         = (currentMinute == 0 && currentHour != -1 && currentHour != gLastFullRefreshHour);
    bool useFast           = preferFastUpdate && !gForceFullRefresh && !redContentChanged && !onTheHour;

    int8_t panelTemp = (gTempValid && !isnan(gTemperatureC))
                           ? (int8_t)lroundf(gTemperatureC)
                           : 25;
    if (epd.startUpdate(panelTemp, useFast)) {
        gLastDisplayMs     = millis();
        gLastDispTempC     = gTempValid  ? gTemperatureC : NAN;
        gLastDispHumidPct  = gHumidValid ? gHumidityPct  : NAN;
        gLastDispMinute    = currentMinute;
        gLastDispMood      = dispMood;
        gLastDispDate      = dateStr;
        gForceRefresh      = false;
        if (!useFast) {
            gForceFullRefresh    = false;
            gLastFullRefreshHour = currentHour;
        }
    }
}

static void applySensorCalibration() {
    if (gTempValid && !isnan(gRawTemperatureC)) {
        gTemperatureC = gRawTemperatureC + gAppConfig.tempOffsetC;
    } else {
        gTemperatureC = NAN;
    }

    if (gHumidValid && !isnan(gRawHumidityPct)) {
        float h = gRawHumidityPct + gAppConfig.humidOffsetPct;
        if (h < 0.0f) h = 0.0f;
        if (h > 100.0f) h = 100.0f;
        gHumidityPct = h;
    } else {
        gHumidityPct = NAN;
    }
}

static void syncLiveTelemetry() {
    haMqtt.publishState(gTemperatureC, gTempValid, gHumidityPct, gHumidValid);
    webPortal.updateLiveMetrics(gTemperatureC,
                                gTempValid,
                                gHumidityPct,
                                gHumidValid,
                                sensorSourceName(gSensorSource),
                                haMqtt.isConnected());
}

static bool tryReadSht4x() {
    float t = NAN, h = NAN;
    if (!sht4x.read(t, h)) {
        return false;
    }
    gSensorSource    = SENSOR_SHT4X;
    gRawTemperatureC = t;
    gRawHumidityPct  = h;
    gTempValid       = true;
    gHumidValid      = true;
    applySensorCalibration();
    Serial.printf("[SHT4x] Raw: %.2f C / %.1f %%, Calibrated: %.1f C / %.1f %%\r\n",
                  gRawTemperatureC, gRawHumidityPct, gTemperatureC, gHumidityPct);
    return true;
}

static bool tryReadDht22(bool allowBlockingRetry) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();

    // Retry once if the first read timed out and a DHT22 was previously active (or at boot)
    if ((isnan(t) || isnan(h)) && (allowBlockingRetry || gSensorSource == SENSOR_DHT22)) {
        delay(2000);
        t = dht.readTemperature(false, true);
        h = dht.readHumidity();
    }

    if (isnan(t) || isnan(h)) {
        return false;
    }

    gSensorSource    = SENSOR_DHT22;
    gRawTemperatureC = t;
    gRawHumidityPct  = h;
    gTempValid       = true;
    gHumidValid      = true;
    applySensorCalibration();
    Serial.printf("[DHT22] Raw: %.1f C / %.1f %%, Calibrated: %.1f C / %.1f %%\r\n",
                  gRawTemperatureC, gRawHumidityPct, gTemperatureC, gHumidityPct);
    return true;
}

static bool tryReadEpdInternal() {
    if (epd.isBusy()) {
        // Keep previous EPD fallback reading until display finishes refreshing
        return (gSensorSource == SENSOR_EPD_INTERNAL && gTempValid);
    }
    float epdTemp = NAN;
    if (!epd.readInternalTemperatureC(epdTemp)) {
        return false;
    }
    gSensorSource    = SENSOR_EPD_INTERNAL;
    gRawTemperatureC = epdTemp;
    gRawHumidityPct  = NAN;
    gTempValid       = true;
    gHumidValid      = false;
    applySensorCalibration();
    Serial.printf("[EPD-TEMP] COG sensor: Raw %.1f C, Calibrated %.1f C (humidity N/A)\r\n",
                  gRawTemperatureC, gTemperatureC);
    return true;
}

static void readSensor(bool allowBlockingRetry = false) {
    bool ok = false;

    if (strcmp(gAppConfig.sensorType, "sht4x") == 0) {
        ok = tryReadSht4x();
        if (!ok) {
            Serial.printf("[SHT4x] Not detected on I2C (SDA=%d, SCL=%d)\r\n", I2C_SDA_PIN, I2C_SCL_PIN);
        }
    } else if (strcmp(gAppConfig.sensorType, "dht22") == 0) {
        ok = tryReadDht22(allowBlockingRetry);
        if (!ok) {
            Serial.printf("[DHT22] Read failed on GPIO %d\r\n", DHT_PIN);
        }
    } else if (strcmp(gAppConfig.sensorType, "epd") == 0) {
        ok = tryReadEpdInternal();
        if (!ok) {
            Serial.println("[EPD-TEMP] Built-in COG sensor unavailable.");
        }
    } else {
        // "auto": SHT40/41/45 (I2C) -> AM2303/DHT22 (GPIO 32) -> Built-in EPD COG fallback
        ok = tryReadSht4x() || tryReadDht22(allowBlockingRetry) || tryReadEpdInternal();
        if (!ok) {
            Serial.println("[Sensor] Auto-detect found no responding sensor.");
        }
    }

    if (!ok) {
        gSensorSource    = SENSOR_NONE;
        gRawTemperatureC = NAN;
        gRawHumidityPct  = NAN;
        gTemperatureC    = NAN;
        gHumidityPct     = NAN;
        gTempValid       = false;
        gHumidValid      = false;
    }

    syncLiveTelemetry();
}

static void onHaRefreshRequested() {
    Serial.println("[HA] Immediate full display refresh requested.");
    gForceFullRefresh = true;
    gForceRefresh     = true;
}

static void onHaStatusTextReceived(const String& text) {
    Serial.printf("[HA] New display status text: %s\r\n", text.c_str());
    gCustomStatusText = text;
    gForceRefresh     = true;
}

static void onButtonEvent(uint8_t buttonIndex, ButtonEventType eventType) {
    if (buttonIndex >= MAX_BUTTONS) return;
    const char* evtStr  = ButtonManager::eventName(eventType);
    const char* btnName = gAppConfig.buttonName[buttonIndex];
    Serial.printf("[BTN] Button %u ('%s', GPIO %d): %s\r\n",
                  (unsigned)(buttonIndex + 1),
                  btnName,
                  (int)gAppConfig.buttonGpio[buttonIndex],
                  evtStr);
    haMqtt.publishButtonEvent(buttonIndex, evtStr);
    webPortal.recordButtonEvent(btnName, evtStr);
}

static void onConfigUpdated(bool wifiChanged, bool mqttChanged) {
    Serial.println("[CFG] Applying updated runtime configuration...");
    applySensorCalibration();
    epd.setFlipped180(gAppConfig.flipDisplay);
    buttons.configure(gAppConfig.buttonGpio);

    WiFi.setHostname(gAppConfig.hostname);

    if (hasConfiguredWifi() && (wifiChanged || WiFi.status() != WL_CONNECTED)) {
        Serial.printf("[WiFi] Reconnecting to SSID '%s'...\r\n", gAppConfig.wifiSsid);
        WiFi.disconnect();
        WiFi.begin(gAppConfig.wifiSsid, gAppConfig.wifiPassword);
    } else if (!hasConfiguredWifi() && !webPortal.isApActive()) {
        webPortal.startApMode();
    }

    if (mqttChanged || !haMqtt.isConnected()) {
        haMqtt.reconnect();
    }
    syncLiveTelemetry();

    gForceSensorRead  = true;
    gForceFullRefresh = true;
    gForceRefresh     = true;
}

static bool setupWifiNonBlocking() {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(gAppConfig.hostname);

    if (hasConfiguredWifi()) {
        Serial.printf("[WiFi] Connecting to SSID '%s'...\r\n", gAppConfig.wifiSsid);
        WiFi.begin(gAppConfig.wifiSsid, gAppConfig.wifiPassword);
        // Wait up to 8 seconds at boot so initial screen render can have Wi-Fi & NTP time
        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && (millis() - start < 8000UL)) {
            delay(200);
            Serial.print(".");
        }
        Serial.println();
        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("[WiFi] Connected! IP: %s (http://%s/)\r\n",
                          WiFi.localIP().toString().c_str(),
                          WiFi.localIP().toString().c_str());
            // Start SNTP after Wi-Fi is connected so the first UDP request doesn't hit a 15s backoff
            configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
            Serial.print("[NTP] Waiting for time sync");
            struct tm ti;
            for (int i = 0; i < 20; i++) {
                if (getLocalTime(&ti, 500)) {
                    Serial.println(" synced!");
                    break;
                }
                Serial.print(".");
            }
            Serial.println();
            return false; // No fallback AP needed
        } else {
            configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
            Serial.println("[WiFi] Not connected after 8s; starting fallback SoftAP while retrying in background.");
            return true; // Start fallback AP
        }
    } else {
        Serial.println("[WiFi] No Wi-Fi SSID configured in NVS; starting First-Time Setup SoftAP.");
        return true; // Start First-Time Setup AP
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\r\n==================================================");
    Serial.println("HA E-Ink Tile (2.66\" BWR + Home Assistant)");
    Serial.println("==================================================");

    loadAppConfig();

    epd.begin();
    epd.setFlipped180(gAppConfig.flipDisplay);
    sht4x.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    dht.begin();
    buttons.begin(onButtonEvent);
    buttons.configure(gAppConfig.buttonGpio);

    bool startFallbackAp = setupWifiNonBlocking();
    webPortal.begin(onConfigUpdated, onHaRefreshRequested, startFallbackAp);
    haMqtt.begin(onHaRefreshRequested, onHaStatusTextReceived);
    haMqtt.loop();

    // Only wait 2s for DHT22 power-up stabilization if DHT22 may be used
    bool wantDht = (strcmp(gAppConfig.sensorType, "dht22") == 0) ||
                   (strcmp(gAppConfig.sensorType, "auto") == 0 && !sht4x.probe());
    if (wantDht) {
        delay(2000);
    }
    readSensor(wantDht);
    gLastSensorReadMs = millis();

    // Trigger initial full 3-color dashboard render
    renderDashboard(false);
}

void loop() {
    uint32_t now = millis();

    // 1. Drive non-blocking e-paper state machine, buttons, Web Portal & Serial CLI
    epd.loop();
    buttons.loop();
    webPortal.loop();
    pollSerialConfigCommands(onConfigUpdated);

    // 2. Maintain Wi-Fi & MQTT connection
    if (hasConfiguredWifi()) {
        if (WiFi.status() == WL_CONNECTED && webPortal.isApActive()) {
            // Turn off fallback SoftAP once Station mode connects
            webPortal.stopApMode();
            gForceRefresh = true;
        } else if (WiFi.status() != WL_CONNECTED && (now - gLastWifiRetryMs >= 30000UL)) {
            gLastWifiRetryMs = now;
            WiFi.reconnect();
        }
    }
    haMqtt.loop();
    webPortal.updateLiveMetrics(gTemperatureC,
                                gTempValid,
                                gHumidityPct,
                                gHumidValid,
                                sensorSourceName(gSensorSource),
                                haMqtt.isConnected());

    // 3. Periodic (or config-triggered) sensor read & MQTT publish
    if ((gForceSensorRead && !epd.isBusy()) || (now - gLastSensorReadMs >= SENSOR_INTERVAL_MS)) {
        gForceSensorRead  = false;
        gLastSensorReadMs = now;
        readSensor(false);
    }

    // 4. Decide whether to refresh the e-paper screen (only when idle)
    if (!epd.isBusy()) {
        uint32_t sinceLastDisp = now - gLastDisplayMs;
        bool shouldRefresh     = false;
        bool preferFastUpdate  = true;

        String d, t;
        int curHour = -1, curMin = -1;
        bool timeValid = getLocalizedDateTime(d, t, curHour, curMin);

        if (gForceRefresh) {
            shouldRefresh    = true;
            preferFastUpdate = !gForceFullRefresh;
        } else if (gLastDispMinute == -1 && timeValid && curMin != -1) {
            // If NTP synced after the initial boot screen, refresh immediately
            shouldRefresh    = true;
            preferFastUpdate = true;
        } else if (sinceLastDisp >= DISPLAY_MAX_INTERVAL_MS) {
            // Mandatory 24h anti-ghosting full refresh
            shouldRefresh    = true;
            preferFastUpdate = false;
        } else if (REFRESH_EVERY_MINUTE && timeValid && curMin != gLastDispMinute) {
            // Update right when the minute ticks over (full refresh on the hour is handled in renderDashboard)
            shouldRefresh    = true;
            preferFastUpdate = true;
        } else if (sinceLastDisp >= DISPLAY_MIN_INTERVAL_MS) {
            // Refresh if sensor changed significantly or every DISPLAY_MIN_INTERVAL_MS
            bool tempChanged  = gTempValid && (isnan(gLastDispTempC) ||
                                fabsf(gTemperatureC - gLastDispTempC) >= TEMP_DELTA_THRESHOLD_C);
            bool humidChanged = (gHumidValid != !isnan(gLastDispHumidPct)) ||
                                (gHumidValid && (isnan(gLastDispHumidPct) ||
                                fabsf(gHumidityPct - gLastDispHumidPct) >= HUMID_DELTA_THRESHOLD_PCT));
            bool timeChanged  = timeValid && (curMin != gLastDispMinute);

            if (tempChanged || humidChanged || timeChanged) {
                shouldRefresh    = true;
                preferFastUpdate = true;
            }
        }

        if (shouldRefresh) {
            renderDashboard(preferFastUpdate);
        }
    }

    delay(2);
}
