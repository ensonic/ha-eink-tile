#include "dashboard.h"
#include "config.h"
#include "roboto_2bpp.h"
#include <time.h>
#include <math.h>
#include <string.h>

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

enum SmileyMood {
    MOOD_HAPPY = 0,
    MOOD_NEUTRAL,
    MOOD_SAD
};

static bool isEnglish(const char* locale) {
    return locale && strcmp(locale, "en") == 0;
}

// Format localized date & time following RFC 822 / RFC 1123 date layout
// ("<weekday>, DD Mon YYYY" — full localized weekday, 2-digit day, 3-letter month, 4-digit year, no dots):
//   DE: "Montag, 09 Nov 2026" and "20:15"
//   EN: "Monday, 09 Nov 2026" and "20:15"
static bool getLocalizedDateTime(const char* locale,
                                 String& outDate,
                                 String& outTime,
                                 int& outHour,
                                 int& outMinute) {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 10)) {
        outDate   = "HA E-INK TILE";
        outTime   = "--:--";
        outHour   = -1;
        outMinute = -1;
        return false;
    }

    const bool en    = isEnglish(locale);
    const char* wday = en ? kWeekdaysEn[timeinfo.tm_wday % 7] : kWeekdaysDe[timeinfo.tm_wday % 7];
    const char* mon  = en ? kMonthsEn[timeinfo.tm_mon % 12]   : kMonthsDe[timeinfo.tm_mon % 12];

    char dateBuf[48];
    snprintf(dateBuf, sizeof(dateBuf), "%s, %02d %s %04d",
             wday, timeinfo.tm_mday, mon, timeinfo.tm_year + 1900);
    outDate = dateBuf;

    char timeBuf[16];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
    outTime   = timeBuf;
    outHour   = timeinfo.tm_hour;
    outMinute = timeinfo.tm_min;
    return true;
}

// Evaluate comfort mood with +/-1.0% RH hysteresis to prevent threshold chatter
// on high-resolution sensors (e.g. SHT41 hovering near 30%, 40%, 60%, or 65%):
//   HAPPY:   enter [40..60],  stay [39..61]  (Black)
//   NEUTRAL: intermediate zones              (Black)
//   SAD:     enter <30 or >65, stay <31 or >64 (Red)
static SmileyMood evaluateComfortMood(float humidityPct, bool valid, int prevMood) {
    if (!valid || isnan(humidityPct)) {
        return MOOD_NEUTRAL;
    }

    if (prevMood == MOOD_HAPPY) {
        if (humidityPct >= 39.0f && humidityPct <= 61.0f) {
            return MOOD_HAPPY;
        }
    } else if (humidityPct >= 40.0f && humidityPct <= 60.0f) {
        return MOOD_HAPPY;
    }

    if (prevMood == MOOD_SAD) {
        if (humidityPct < 31.0f || humidityPct > 64.0f) {
            return MOOD_SAD;
        }
        return MOOD_NEUTRAL;
    }
    if (humidityPct < 30.0f || humidityPct > 65.0f) {
        return MOOD_SAD;
    }

    return MOOD_NEUTRAL;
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
static int drawRobotoBlack(EpdE2266JS0C1& epd, const EpdFont2bpp& font, int x, int y, const char* text) {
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

                if (px < 0 || px >= epd.width() || py < 0 || py >= epd.height()) continue;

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
static int drawRobotoWhiteOnRed(EpdE2266JS0C1& epd, const EpdFont2bpp& font, int x, int y, const char* text) {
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

                if (px < 0 || px >= epd.width() || py < 0 || py >= epd.height()) continue;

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
static void applyAaStrokeSample(EpdE2266JS0C1& epd, int px, int py, float dist, float coreHalfW, bool isRed) {
    if (px < 0 || px >= epd.width() || py < 0 || py >= epd.height()) return;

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
static void drawSmiley(EpdE2266JS0C1& epd, int cx, int cy, int r, SmileyMood mood) {
    const bool isRed = (mood == MOOD_SAD);
    const float ringR = (float)r - 0.5f;
    const int ir = r + 3;

    // 1. Outer face ring (distance-field circle of radius ringR)
    for (int dy = -ir; dy <= ir; dy++) {
        for (int dx = -ir; dx <= ir; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            float distFromRing = fabsf(d - ringR);
            applyAaStrokeSample(epd, cx + dx, cy + dy, distFromRing, 0.70f, isRed);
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
                applyAaStrokeSample(epd, ex + dx, ey + dy, d, 1.85f, isRed);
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
                applyAaStrokeSample(epd, cx + dx, py, perpDist, 0.68f, false);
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
                applyAaStrokeSample(epd, cx + dx, py, dist, 0.70f, false);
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
                applyAaStrokeSample(epd, cx + dx, py, perpDist, 0.68f, true);
            }
        }
    }
}

// Debounce delays for connectivity red-icon transitions so brief blips don't trigger 22s full refreshes
static constexpr uint32_t kConnErrorDebounceMs   = 15000UL;
static constexpr uint32_t kConnRecoverDebounceMs = 3000UL;

static bool resolveDebouncedError(bool rawErr,
                                  bool lastDispErr,
                                  uint32_t& pendingSinceMs,
                                  uint32_t now,
                                  bool immediate) {
    if (immediate || rawErr == lastDispErr) {
        pendingSinceMs = 0;
        return rawErr;
    }
    if (pendingSinceMs == 0) {
        pendingSinceMs = (now == 0) ? 1 : now;
        return lastDispErr;
    }
    uint32_t needed = rawErr ? kConnErrorDebounceMs : kConnRecoverDebounceMs;
    if ((now - pendingSinceMs) >= needed) {
        return rawErr;
    }
    return lastDispErr;
}

// Draw a 17x15 Wi-Fi icon (dot + 3 concentric 90-degree upper arc segments)
// centered horizontally at cx, with bottom of dot at bottomY, using sub-pixel Grayscale or Red AA.
static void drawWifiIcon(EpdE2266JS0C1& epd, int cx, int bottomY, bool isRed = false) {
    // 1. Anti-aliased bottom dot centered at (cx, bottomY - 1.3f)
    const float dotCy = (float)bottomY - 1.3f;
    for (int dy = -4; dy <= 2; dy++) {
        for (int dx = -3; dx <= 3; dx++) {
            int px = cx + dx;
            int py = bottomY + dy;
            float d = sqrtf((float)(dx * dx) + ((float)py - dotCy) * ((float)py - dotCy));
            applyAaStrokeSample(epd, px, py, d, 1.25f, isRed);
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
                applyAaStrokeSample(epd, cx + dx, (bottomY - 1) + dy, dist, 0.62f, isRed);
            }
        }
    }
}

// Draw a 17x16 Home Assistant logo (house with chimney + 3-node internal tree cutout)
// with top-left corner at (x, y), including 4-level Grayscale AA (Black) or Red-Shade AA (Red).
static void drawHomeAssistantIcon(EpdE2266JS0C1& epd, int x, int y, bool isRed = false) {
    // 0 = White, 1 = Light edge AA, 2 = Dark edge AA, 3 = Solid core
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
    GFXcanvas1& red   = epd.redCanvas();
    for (int row = 0; row < 16; row++) {
        const char* line = kHaMap[row];
        for (int col = 0; col < 17; col++) {
            char c = line[col];
            int px = x + col;
            int py = y + row;
            if (!isRed) {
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
            } else {
                if (c == '3' || c == '2') {
                    red.drawPixel(px, py, 1);
                    epd.setPixelTone(px, py, TONE_NONE);
                } else if (c == '1') {
                    epd.drawRedShadePixel(px, py, TONE_RED_LIGHT);
                } else {
                    red.drawPixel(px, py, 0);
                    epd.setPixelTone(px, py, TONE_NONE);
                }
            }
        }
    }
}

// Draw a 15x15 circular two-arrow update icon with top-left corner at (x, y)
// in Black + Grayscale AA or Red + Red-Shade AA.
static void drawUpdateIcon(EpdE2266JS0C1& epd, int x, int y, bool isRed = true) {
    static const char* const kUpdMap[15] = {
        "    1333331    ",
        "  13332123331  ",
        " 1332     2331 ",
        " 332       233 ",
        " 32       33333",
        "           333 ",
        "            3  ",
        "               ",
        "  3            ",
        " 333           ",
        "33333       23 ",
        " 332       233 ",
        " 1332     2331 ",
        "  13332123331  ",
        "    1333331    "
    };

    GFXcanvas1& black = epd.blackCanvas();
    GFXcanvas1& red   = epd.redCanvas();
    for (int row = 0; row < 15; row++) {
        const char* line = kUpdMap[row];
        for (int col = 0; col < 15; col++) {
            char c = line[col];
            int px = x + col;
            int py = y + row;
            if (c == ' ') continue;
            if (!isRed) {
                if (c == '3') {
                    black.drawPixel(px, py, 1);
                    epd.setPixelTone(px, py, TONE_NONE);
                } else if (c == '2') {
                    epd.drawGrayPixel(px, py, TONE_GRAY_DARK);
                } else if (c == '1') {
                    epd.drawGrayPixel(px, py, TONE_GRAY_LIGHT);
                }
            } else {
                if (c == '3' || c == '2') {
                    red.drawPixel(px, py, 1);
                    epd.setPixelTone(px, py, TONE_NONE);
                } else if (c == '1') {
                    epd.drawRedShadePixel(px, py, TONE_RED_LIGHT);
                }
            }
        }
    }
}

// Draw the Enlightenment-style Red titlebar (y = 0..29) on the left transitioning via
// 3 tapering forward-leaning diagonal stripes ('///') with Light-Red/Pink AA into White on the right.
static void drawHeaderRetroSlashes(EpdE2266JS0C1& epd) {
    GFXcanvas1& red = epd.redCanvas();
    static const float kIntervals[4][2] = {
        { -999.0f,  0.0f },        // Solid Red titlebar body on left
        {    1.3f,  1.3f + 4.2f }, // Wide Red slash   (4.2 px)
        {    7.5f,  7.5f + 2.4f }, // Medium Red slash (2.4 px)
        {   12.7f, 12.7f + 1.1f }  // Thin Red slash   (1.1 px)
    };
    static const float kSubOffsets[4] = { -0.375f, -0.125f, 0.125f, 0.375f };

    const int w = epd.width();
    const float edgeBase = (float)(w - 78) - 0.5f; // 217.5 on 296px, 305.5 on 384px
    const int maxPx = w - 58;                      // 238 on 296px, 326 on 384px

    for (int py = 0; py < 30; py++) {
        float edge = edgeBase + (14.5f - (float)py) * 0.24f;
        for (int px = 0; px < maxPx; px++) {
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

// Draw an anti-aliased 60-minute sparkline inside [x0 .. x0+boxW-1, y0 .. y0+boxH-1].
// Right-aligned ("now" at right edge, growing leftward over the first 60 minutes):
// - Subtle dotted Light-Gray baseline along bottom edge (y = y0 + boxH - 1)
// - Distance-field anti-aliased Black/Gray polyline connecting consecutive valid samples
// - Enforces minSpanTenths (e.g. 20 = 2.0 C, 100 = 10% RH) so steady readings stay calm & flat
// - Small anti-aliased dot at the rightmost (current) sample
static void drawAaSegment(EpdE2266JS0C1& epd,
                          float x0, float y0,
                          float x1, float y1,
                          float coreHalfW) {
    int minX = (int)floorf(fminf(x0, x1) - coreHalfW - 1.5f);
    int maxX = (int)ceilf(fmaxf(x0, x1) + coreHalfW + 1.5f);
    int minY = (int)floorf(fminf(y0, y1) - coreHalfW - 1.5f);
    int maxY = (int)ceilf(fmaxf(y0, y1) + coreHalfW + 1.5f);

    float dx   = x1 - x0;
    float dy   = y1 - y0;
    float len2 = dx * dx + dy * dy;

    for (int py = minY; py <= maxY; py++) {
        for (int px = minX; px <= maxX; px++) {
            float t = 0.0f;
            if (len2 > 1e-5f) {
                t = (((float)px - x0) * dx + ((float)py - y0) * dy) / len2;
                if (t < 0.0f) t = 0.0f;
                else if (t > 1.0f) t = 1.0f;
            }
            float cx = x0 + t * dx;
            float cy = y0 + t * dy;
            float ex = (float)px - cx;
            float ey = (float)py - cy;
            applyAaStrokeSample(epd, px, py, sqrtf(ex * ex + ey * ey), coreHalfW, false);
        }
    }
}

static void drawSparkline(EpdE2266JS0C1& epd,
                          const SparklineHistory& hist,
                          int x0, int y0, int boxW, int boxH,
                          int16_t minSpanTenths) {
    if (hist.windowMinutes == 0 || hist.count == 0 || boxW < 8 || boxH < 6) return;

    int16_t minV       = INT16_MAX;
    int16_t maxV       = INT16_MIN;
    uint8_t validCount = 0;
    for (uint8_t i = 0; i < hist.count; i++) {
        int16_t v = hist.at(i);
        if (v == kSparklineInvalid) continue;
        if (v < minV) minV = v;
        if (v > maxV) maxV = v;
        validCount++;
    }
    if (validCount == 0) return;

    // Center narrow variation inside minSpanTenths so sensor jitter stays flat
    float lo = (float)minV;
    float hi = (float)maxV;
    if ((hi - lo) < (float)minSpanTenths) {
        float mid = 0.5f * (lo + hi);
        lo = mid - 0.5f * (float)minSpanTenths;
        hi = mid + 0.5f * (float)minSpanTenths;
    }
    const float invSpan = 1.0f / (hi - lo);

    const float plotTop = (float)(y0 + 1);
    const float plotBot = (float)(y0 + boxH - 2);
    const float plotH   = plotBot - plotTop;
    const float xRight  = (float)(x0 + boxW - 2);
    const float stepX   = (float)(boxW - 3) / (float)(kSparklineCapacity - 1);

    bool  hasPrev = false;
    float prevX = 0.0f, prevY = 0.0f;
    bool  hasFirst = false;
    float firstX = 0.0f, firstY = 0.0f;
    bool  hasLast = false;
    float lastX = 0.0f, lastY = 0.0f;

    for (uint8_t i = 0; i < hist.count; i++) {
        int16_t v = hist.at(i);
        if (v == kSparklineInvalid) {
            hasPrev = false;
            continue;
        }
        float age  = (float)((hist.count - 1) - i);
        float sx   = xRight - age * stepX;
        float norm = ((float)v - lo) * invSpan;
        if (norm < 0.0f) norm = 0.0f;
        else if (norm > 1.0f) norm = 1.0f;
        float sy   = plotBot - norm * plotH;

        if (!hasFirst) {
            firstX   = sx;
            firstY   = sy;
            hasFirst = true;
        }
        if (hasPrev) {
            drawAaSegment(epd, prevX, prevY, sx, sy, 0.52f);
        }
        prevX   = sx;
        prevY   = sy;
        hasPrev = true;
        lastX   = sx;
        lastY   = sy;
        hasLast = true;
    }

    // Subtle dark-gray dotted lead-in for the unfilled left span after boot/reflash,
    // drawn horizontally at the first sample's Y height so it hints at the full graph width
    // and disappears naturally once the 60-slot buffer fills.
    if (hasFirst && firstX > (float)(x0 + 3)) {
        int leadY = (int)lroundf(firstY);
        for (int px = (int)floorf(firstX) - 3; px >= x0 + 1; px -= 4) {
            if (!epd.blackCanvas().getPixel(px, leadY)) {
                epd.setPixelTone(px, leadY, TONE_GRAY_DARK);
            }
            if (px - 1 >= x0 + 1 && !epd.blackCanvas().getPixel(px - 1, leadY)) {
                epd.setPixelTone(px - 1, leadY, TONE_GRAY_DARK);
            }
        }
    }

    // Crisp anti-aliased endpoint dot at the rightmost ("now") reading
    if (hasLast) {
        int ix = (int)lroundf(lastX);
        int iy = (int)lroundf(lastY);
        for (int dy = -3; dy <= 3; dy++) {
            for (int dx = -3; dx <= 3; dx++) {
                float ex = (float)(ix + dx) - lastX;
                float ey = (float)(iy + dy) - lastY;
                applyAaStrokeSample(epd, ix + dx, iy + dy, sqrtf(ex * ex + ey * ey), 1.15f, false);
            }
        }
    }
}

void SparklineHistory::reset(uint16_t windowMin) {
    head          = 0;
    count         = 0;
    windowMinutes = windowMin;
    bucketStartMs = 0;
    bucketSum     = 0.0f;
    bucketSamples = 0;
    for (uint8_t i = 0; i < kSparklineCapacity; i++) {
        samples[i] = kSparklineInvalid;
    }
}

void SparklineHistory::setWindowMinutes(uint16_t windowMin) {
    if (windowMin == windowMinutes) return;
    reset(windowMin);
}

void SparklineHistory::record(float value, bool valid, uint32_t nowMs) {
    if (windowMinutes == 0) return;

    const bool ok = (valid && !isnan(value));
    const int16_t enc = ok ? (int16_t)lroundf(value * 10.0f) : kSparklineInvalid;

    // 60 slots spanning windowMinutes => each slot represents windowMinutes seconds
    // Subtract 10s tolerance so 60s periodic ticks advance cleanly without skipping slots.
    const uint32_t bucketMs  = (uint32_t)windowMinutes * 1000UL;
    const uint32_t advanceMs = (bucketMs > 10000UL) ? (bucketMs - 10000UL) : bucketMs;

    if (count > 0 && bucketStartMs != 0 && (nowMs - bucketStartMs) < advanceMs) {
        uint8_t latestIdx = (head + kSparklineCapacity - 1) % kSparklineCapacity;
        if (ok) {
            bucketSum += value;
            bucketSamples++;
            samples[latestIdx] = (int16_t)lroundf((bucketSum / (float)bucketSamples) * 10.0f);
        } else if (bucketSamples == 0) {
            samples[latestIdx] = kSparklineInvalid;
        }
        return;
    }

    samples[head] = enc;
    head = (head + 1) % kSparklineCapacity;
    if (count < kSparklineCapacity) {
        count++;
    }
    bucketStartMs = (nowMs == 0) ? 1 : nowMs;
    bucketSum     = ok ? value : 0.0f;
    bucketSamples = ok ? 1 : 0;
}

int16_t SparklineHistory::at(uint8_t index) const {
    if (index >= count) return kSparklineInvalid;
    uint8_t oldest = (count < kSparklineCapacity) ? 0 : head;
    return samples[(oldest + index) % kSparklineCapacity];
}

Dashboard::Dashboard(EpdE2266JS0C1& epd)
    : _epd(epd),
      _forceRefresh(true),
      _forceFullRefresh(true),
      _lastDisplayMs(0),
      _lastDispTempC(NAN),
      _lastDispHumidPct(NAN),
      _lastDispMinute(-1),
      _lastFullRefreshHour(-1),
      _lastDispMood(-1),
      _lastDispWifiRed(false),
      _lastDispMqttRed(false),
      _lastDispUpdateRed(false),
      _wifiRedPendingMs(0),
      _mqttRedPendingMs(0),
      _lastDispLatestVer(""),
      _lastDispDate(""),
      _customStatusText("") {
    _lastIpAddress[0] = '\0';
    _tempHistory.reset();
    _humidHistory.reset();
}

void Dashboard::setHistoryWindows(uint16_t tempWindowMin, uint16_t humidWindowMin) {
    _tempHistory.setWindowMinutes(tempWindowMin);
    _humidHistory.setWindowMinutes(humidWindowMin);
}

void Dashboard::recordSample(float temperatureC, bool tempValid, float humidityPct, bool humidValid) {
    uint32_t nowMs = millis();
    _tempHistory.record(temperatureC, tempValid, nowMs);
    _humidHistory.record(humidityPct, humidValid, nowMs);
}

void Dashboard::requestRefresh(bool fullRefresh) {
    _forceRefresh = true;
    if (fullRefresh) {
        _forceFullRefresh = true;
    }
}

void Dashboard::setStatusText(const String& text) {
    _customStatusText = text;
    _forceRefresh     = true;
}

void Dashboard::renderNow(const DashboardData& data, bool preferFastUpdate) {
    _epd.clear();
    GFXcanvas1& black = _epd.blackCanvas();
    const bool en     = isEnglish(data.locale);

    const int w        = _epd.width();
    const int h        = _epd.height();
    const int footerY  = h - 30;               // 122 on 152px, 138 on 168px (keeps 30px footer)
    const int midYOff  = (h - 152) / 2;        // 0 on 152px, +8 on 168px
    const bool wide    = (w >= 360);
    const int divX     = wide ? 178 : 138;
    const int padL     = wide ? 18 : 10;
    const int tempValX = wide ? 16 : 8;
    const int humX     = divX + padL;

    // ------------------------------------------------------------------------
    // 1. Top Window Titlebar (y = 0..29, 30px tall)
    //    Left:   White localized date on Red background + Enlightenment '///' transition
    //    Right:  Larger 22px Bold HH:MM time in Black + Grayscale AA on open White area
    // ------------------------------------------------------------------------
    drawHeaderRetroSlashes(_epd);

    String dateStr, timeStr;
    int currentHour = -1, currentMinute = -1;
    getLocalizedDateTime(data.locale, dateStr, timeStr, currentHour, currentMinute);

    int dateAdv  = measureRobotoAdvance(kRobotoMedium16, dateStr.c_str());
    int dateMaxW = w - 89; // 207 on 296px, 295 on 384px
    int dateX    = (dateAdv <= dateMaxW) ? 6 : max(3, (dateMaxW + 6) - dateAdv);
    drawRobotoWhiteOnRed(_epd, kRobotoMedium16, dateX, 21, dateStr.c_str());

    // Draw larger HH:MM in 22px Roboto Bold right-aligned on the White right side of the header
    int timeMinX = 0, timeW = 0;
    measureRobotoBounds(kRobotoBold22, timeStr.c_str(), timeMinX, timeW);
    int timeX = (w - 4 - timeW) - timeMinX;
    drawRobotoBlack(_epd, kRobotoBold22, timeX, 23, timeStr.c_str());

    // ------------------------------------------------------------------------
    // 2. Window Frame (y = 30..h-1) & Main Sensor Area (y = 30..footerY-1)
    // ------------------------------------------------------------------------
    // Desktop-window-style Black border starting right below the top bar
    black.drawRect(0, 30, w, h - 30, 1);

    // Single vertical divider between Temperature and Humidity (no divider before Smiley)
    black.drawFastVLine(divX, 36, (footerY - 30) - 12, 1);

    // Section labels in 2-bit Roboto Bold 11px (localized DE / EN) + 60-min AA sparklines
    drawRobotoBlack(_epd, kRobotoBold10, padL, 46, en ? "TEMPERATURE" : "TEMPERATUR");
    drawRobotoBlack(_epd, kRobotoBold10, humX, 46, en ? "HUMIDITY" : "LUFTFEUCHTE");

    const int sparkW     = wide ? 64 : 36;
    const int sparkH     = wide ? 14 : 13;
    const int sparkY     = 35;
    const int tempSparkX = divX - (wide ? 8 : 5) - sparkW;
    const int humSparkX  = w - (wide ? 10 : 8) - sparkW;
    drawSparkline(_epd, _tempHistory,  tempSparkX, sparkY, sparkW, sparkH, 20);  // min span 2.0 C
    if (data.humidValid) {
        drawSparkline(_epd, _humidHistory, humSparkX, sparkY, sparkW, sparkH, 100); // min span 10.0 %
    }

    // Large Temperature value in 2-bit Roboto Bold 40px
    char tempBuf[16];
    if (data.tempValid && !isnan(data.temperatureC)) {
        snprintf(tempBuf, sizeof(tempBuf), "%.1f", data.temperatureC);
    } else {
        snprintf(tempBuf, sizeof(tempBuf), "--.-");
    }
    int tempEndX = drawRobotoBlack(_epd, kRobotoBold36, tempValX, 98 + midYOff, tempBuf);

    // Anti-aliased Degree symbol (°) + C
    int degX = tempEndX + 6;
    int degY = 73 + midYOff;
    for (int dy = -5; dy <= 5; dy++) {
        for (int dx = -5; dx <= 5; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            applyAaStrokeSample(_epd, degX + dx, degY + dy, fabsf(d - 2.6f), 0.62f, false);
        }
    }
    drawRobotoBlack(_epd, kRobotoBold16, degX + 6, 85 + midYOff, "C");

    // Large Humidity value in 2-bit Roboto Bold 40px + optional Comfort Smiley
    int dispMood = -1;
    if (data.humidValid && !isnan(data.humidityPct)) {
        char humBuf[16];
        snprintf(humBuf, sizeof(humBuf), "%.0f", data.humidityPct);
        int humEndX = drawRobotoBlack(_epd, kRobotoBold36, humX, 98 + midYOff, humBuf);
        drawRobotoBlack(_epd, kRobotoBold16, humEndX + 4, 85 + midYOff, "%");

        // Comfort Smiley in right zone (x=260 on 296px, x=344 on 384px)
        SmileyMood mood = evaluateComfortMood(data.humidityPct, true, _lastDispMood);
        int smileyX = wide ? (w - 40) : 260;
        int smileyR = (h >= 168) ? 23 : 21;
        drawSmiley(_epd, smileyX, 76 + midYOff, smileyR, mood);
        dispMood = (int)mood;
    } else if (data.tempValid) {
        // Fallback temperature-only sensor (e.g. built-in EPD COG sensor): show N/A and omit smiley
        drawRobotoBlack(_epd, kRobotoBold36, humX, 98 + midYOff, "N/A");
    } else {
        int humEndX = drawRobotoBlack(_epd, kRobotoBold36, humX, 98 + midYOff, "--");
        drawRobotoBlack(_epd, kRobotoBold16, humEndX + 4, 85 + midYOff, "%");
    }

    // ------------------------------------------------------------------------
    // 3. Bottom Status / Home Assistant Bar (y = footerY..h-1, 30px tall)
    // ------------------------------------------------------------------------
    black.drawFastHLine(0, footerY, w, 1);

    if (data.wifiConnected && data.ipAddress[0] != '\0') {
        snprintf(_lastIpAddress, sizeof(_lastIpAddress), "%s", data.ipAddress);
    }

    uint32_t nowMs   = millis();
    bool immediate   = (_lastDisplayMs == 0) || _forceFullRefresh || !preferFastUpdate;
    bool rawWifiRed  = !data.wifiConnected;
    bool rawMqttRed  = !data.apActive && data.mqttConfigured && (!data.wifiConnected || !data.mqttConnected);
    bool effWifiRed  = resolveDebouncedError(rawWifiRed, _lastDispWifiRed, _wifiRedPendingMs, nowMs, immediate);
    bool effMqttRed  = resolveDebouncedError(rawMqttRed, _lastDispMqttRed, _mqttRedPendingMs, nowMs, immediate);
    bool drawnWifiRed   = false;
    bool drawnMqttRed   = false;
    bool drawnUpdateRed = false;
    int  leftEndX       = 0;

    const int statusBaseY = footerY + 21; // 143 on 152px, 159 on 168px
    const int haIconY     = footerY + 6;  // 128 on 152px, 144 on 168px

    if (_customStatusText.length() > 0) {
        leftEndX = drawRobotoBlack(_epd, kRobotoMedium16, 8, statusBaseY, _customStatusText.c_str());
    } else if (effWifiRed && data.apActive) {
        drawWifiIcon(_epd, 17, statusBaseY, true);
        drawnWifiRed = true;
        String apMsg = String(data.apSsid ? data.apSsid : "Setup AP") + " | 192.168.4.1";
        leftEndX = drawRobotoBlack(_epd, kRobotoMedium16, 30, statusBaseY, apMsg.c_str());
    } else if (!data.tempValid && !data.humidValid) {
        const char* msg = en ? "Sensor: no signal" : "Sensor: kein Signal";
        leftEndX = drawRobotoBlack(_epd, kRobotoMedium16, 8, statusBaseY, msg);
    } else if (!effWifiRed) {
        drawWifiIcon(_epd, 17, statusBaseY, false);
        const char* ipStr = (data.ipAddress[0] != '\0') ? data.ipAddress : _lastIpAddress;
        int curX = drawRobotoBlack(_epd, kRobotoMedium16, 30, statusBaseY, ipStr);
        if (data.mqttConfigured) {
            curX = drawRobotoBlack(_epd, kRobotoMedium16, curX, statusBaseY, " | ");
            drawHomeAssistantIcon(_epd, curX, haIconY, effMqttRed);
            drawnMqttRed = effMqttRed;
            curX = drawRobotoBlack(_epd, kRobotoMedium16, curX + 21, statusBaseY, effMqttRed ? "off" : "OK");
        }
        leftEndX = curX;
    } else {
        drawWifiIcon(_epd, 17, statusBaseY, true);
        drawnWifiRed = true;
        int curX = drawRobotoBlack(_epd, kRobotoMedium16, 30, statusBaseY, en ? "offline" : "getrennt");
        if (data.mqttConfigured) {
            curX = drawRobotoBlack(_epd, kRobotoMedium16, curX, statusBaseY, " | ");
            drawHomeAssistantIcon(_epd, curX, haIconY, true);
            drawnMqttRed = true;
            curX = drawRobotoBlack(_epd, kRobotoMedium16, curX + 21, statusBaseY, "off");
        }
        leftEndX = curX;
    }

    // Right-aligned firmware version (tiny Roboto Bold 10) + red circular-arrows icon when an update is available
    String curVerStr = String("v") + FW_VERSION;
    const int rightEdge = w - 6;
    if (data.updateAvailable && data.latestVersion[0] != '\0') {
        String newVerStr = String("v") + data.latestVersion;
        int minOld = 0, wOld = 0, minNew = 0, wNew = 0;
        measureRobotoBounds(kRobotoBold10, curVerStr.c_str(), minOld, wOld);
        measureRobotoBounds(kRobotoBold10, newVerStr.c_str(), minNew, wNew);
        int maxW  = max(wOld, wNew);
        int iconX = rightEdge - maxW - 19;
        if (iconX >= leftEndX + 6) {
            drawUpdateIcon(_epd, iconX, footerY + 7, true);
            drawnUpdateRed = true;
            drawRobotoBlack(_epd, kRobotoBold10, (rightEdge - wOld) - minOld, footerY + 13, curVerStr.c_str());
            drawRobotoBlack(_epd, kRobotoBold10, (rightEdge - wNew) - minNew, footerY + 25, newVerStr.c_str());
        }
    } else {
        int minV = 0, wV = 0;
        measureRobotoBounds(kRobotoBold10, curVerStr.c_str(), minV, wV);
        int verX = (rightEdge - wV) - minV;
        if (verX >= leftEndX + 8) {
            drawRobotoBlack(_epd, kRobotoBold10, verX, footerY + 19, curVerStr.c_str());
        }
    }

    // Decide between Full 3-color OTP refresh and Fast B/W differential refresh:
    // Run a Full 3-color refresh ONLY when:
    // - Boot / forced full refresh (_forceFullRefresh)
    // - On the hour (currentMinute == 0 and hour changed)
    // - Red content actually changed (date string changed, entering/leaving MOOD_SAD,
    //   or Wi-Fi / Home Assistant / Update icon changing between Black and Red)
    bool dateChanged       = (dateStr != _lastDispDate);
    bool redMoodChanged    = (dispMood == MOOD_SAD) != (_lastDispMood == MOOD_SAD);
    bool redStatusChanged  = (drawnWifiRed != _lastDispWifiRed) ||
                             (drawnMqttRed != _lastDispMqttRed) ||
                             (drawnUpdateRed != _lastDispUpdateRed);
    bool redContentChanged = dateChanged || redMoodChanged || redStatusChanged;
    bool onTheHour         = (currentMinute == 0 && currentHour != -1 && currentHour != _lastFullRefreshHour);
    bool useFast           = preferFastUpdate && !_forceFullRefresh && !redContentChanged && !onTheHour;

    if (!useFast) {
        Serial.printf("[Dashboard] FULL refresh reason: preferFast=%d forceFull=%d onTheHour=%d date=%d redMood=%d redStatus=%d\r\n",
                      preferFastUpdate ? 1 : 0,
                      _forceFullRefresh ? 1 : 0,
                      onTheHour ? 1 : 0,
                      dateChanged ? 1 : 0,
                      redMoodChanged ? 1 : 0,
                      redStatusChanged ? 1 : 0);
    }

    int8_t panelTemp = (data.tempValid && !isnan(data.temperatureC))
                           ? (int8_t)lroundf(data.temperatureC)
                           : 25;
    if (_epd.startUpdate(panelTemp, useFast)) {
        _lastDisplayMs     = millis();
        _lastDispTempC     = data.tempValid  ? data.temperatureC : NAN;
        _lastDispHumidPct  = data.humidValid ? data.humidityPct  : NAN;
        _lastDispMinute    = currentMinute;
        _lastDispMood      = dispMood;
        _lastDispWifiRed   = drawnWifiRed;
        _lastDispMqttRed   = drawnMqttRed;
        _lastDispUpdateRed = drawnUpdateRed;
        _lastDispLatestVer = data.updateAvailable ? String(data.latestVersion) : String("");
        if (drawnWifiRed == rawWifiRed) _wifiRedPendingMs = 0;
        if (drawnMqttRed == rawMqttRed) _mqttRedPendingMs = 0;
        _lastDispDate      = dateStr;
        _forceRefresh      = false;
        if (!useFast) {
            _forceFullRefresh    = false;
            _lastFullRefreshHour = currentHour;
        }
    }
}

void Dashboard::loop(const DashboardData& data) {
    if (_epd.isBusy()) return;

    uint32_t now           = millis();
    uint32_t sinceLastDisp = now - _lastDisplayMs;
    bool shouldRefresh     = false;
    bool preferFastUpdate  = true;

    // Track debounced connectivity icon transitions (15s to show red error, 3s to recover to black OK)
    bool iconsVisible = (_customStatusText.length() == 0) &&
                        (data.apActive || data.tempValid || data.humidValid);
    bool rawWifiRed   = iconsVisible && !data.wifiConnected;
    bool rawMqttRed   = iconsVisible && !data.apActive && data.mqttConfigured &&
                        (!data.wifiConnected || !data.mqttConnected);
    bool effWifiRed   = resolveDebouncedError(rawWifiRed, _lastDispWifiRed, _wifiRedPendingMs, now, false);
    bool effMqttRed   = resolveDebouncedError(rawMqttRed, _lastDispMqttRed, _mqttRedPendingMs, now, false);
    bool wantUpdRed   = (_customStatusText.length() == 0) && !data.apActive &&
                        data.updateAvailable && (data.latestVersion[0] != '\0');
    bool updChanged   = (wantUpdRed != _lastDispUpdateRed) ||
                        (wantUpdRed && _lastDispLatestVer != String(data.latestVersion));
    bool connIconChanged = (effWifiRed != _lastDispWifiRed) || (effMqttRed != _lastDispMqttRed) || updChanged;

    String d, t;
    int curHour = -1, curMin = -1;
    bool timeValid = getLocalizedDateTime(data.locale, d, t, curHour, curMin);

    if (_forceRefresh) {
        shouldRefresh    = true;
        preferFastUpdate = !_forceFullRefresh;
    } else if (connIconChanged) {
        // Connectivity error or recovery persisted past debounce: trigger full 3-color icon update
        shouldRefresh    = true;
        preferFastUpdate = false;
    } else if (_lastDispMinute == -1 && timeValid && curMin != -1) {
        // If NTP synced after the initial boot screen, refresh immediately
        shouldRefresh    = true;
        preferFastUpdate = true;
    } else if (sinceLastDisp >= DISPLAY_MAX_INTERVAL_MS) {
        // Mandatory 24h anti-ghosting full refresh
        shouldRefresh    = true;
        preferFastUpdate = false;
    } else if (REFRESH_EVERY_MINUTE && timeValid && curMin != _lastDispMinute) {
        // Update right when the minute ticks over (full refresh on the hour is handled in renderNow)
        shouldRefresh    = true;
        preferFastUpdate = true;
    } else if (sinceLastDisp >= DISPLAY_MIN_INTERVAL_MS) {
        // Refresh if sensor changed significantly or every DISPLAY_MIN_INTERVAL_MS
        bool tempChanged  = data.tempValid && (isnan(_lastDispTempC) ||
                            fabsf(data.temperatureC - _lastDispTempC) >= TEMP_DELTA_THRESHOLD_C);
        bool humidChanged = (data.humidValid != !isnan(_lastDispHumidPct)) ||
                            (data.humidValid && (isnan(_lastDispHumidPct) ||
                            fabsf(data.humidityPct - _lastDispHumidPct) >= HUMID_DELTA_THRESHOLD_PCT));
        bool timeChanged  = timeValid && (curMin != _lastDispMinute);

        if (tempChanged || humidChanged || timeChanged) {
            shouldRefresh    = true;
            preferFastUpdate = true;
        }
    }

    if (shouldRefresh) {
        renderNow(data, preferFastUpdate);
    }
}
