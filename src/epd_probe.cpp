#include "epd_probe.h"
#include "epd_e2266js0c1.h"
#include <SPI.h>
#include <string.h>

namespace EpdProbe {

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

static void bbReadBytes(uint8_t cmd, uint8_t* out, size_t len, bool frameEachByte) {
    bbCmd(cmd);
    digitalWrite(EPD_DC_PIN, HIGH);
    if (!frameEachByte) {
        digitalWrite(EPD_CS_PIN, LOW);
        for (size_t i = 0; i < len; i++) {
            out[i] = bbReadByte();
        }
        digitalWrite(EPD_CS_PIN, HIGH);
    } else {
        for (size_t i = 0; i < len; i++) {
            digitalWrite(EPD_CS_PIN, LOW);
            out[i] = bbReadByte();
            digitalWrite(EPD_CS_PIN, HIGH);
            delayMicroseconds(2);
        }
    }
}

static void hwReset() {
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

static bool waitBusyLevel(int targetLevel, uint32_t maxMs) {
    uint32_t t0 = millis();
    while (digitalRead(EPD_BUSY_PIN) != targetLevel) {
        if ((millis() - t0) >= maxMs) {
            return false;
        }
        delay(1);
    }
    return true;
}

static bool isAllSameByte(const uint8_t* buf, size_t len, uint8_t val) {
    for (size_t i = 0; i < len; i++) {
        if (buf[i] != val) return false;
    }
    return true;
}

EpdProbeResult probe() {
    EpdProbeResult res{};
    res.detectedId = EPD_DISPLAY_UNKNOWN;

    SPI.end();
    pinMode(EPD_BUSY_PIN, INPUT);
    pinMode(EPD_RST_PIN, OUTPUT);
    digitalWrite(EPD_RST_PIN, HIGH);
    pinMode(EPD_DC_PIN, OUTPUT);
    digitalWrite(EPD_DC_PIN, HIGH);
    pinMode(EPD_CS_PIN, OUTPUT);
    digitalWrite(EPD_CS_PIN, HIGH);
    pinMode(EPD_SCK_PIN, OUTPUT);
    digitalWrite(EPD_SCK_PIN, LOW);
    pinMode(EPD_MOSI_PIN, OUTPUT);
    digitalWrite(EPD_MOSI_PIN, LOW);

    hwReset();
    delay(20);
    res.busyActiveLow = (digitalRead(EPD_BUSY_PIN) == HIGH);

    if (res.busyActiveLow) {
        // UC8151 / Pervasive Displays iTC family (BUSY active-LOW)
        bbCmdData(0x00, 0x0E); // Soft reset
        delay(5);
        waitBusyLevel(HIGH, 200);

        bbReadBytes(0x70, res.rev, sizeof(res.rev), true);  // REV (chip revision)
        bbReadBytes(0x71, &res.flg, 1, true);               // FLG (status flags)

        // Read first 32 bytes from OTP (0xA2 ROTP) in continuous CS read (byte 0 is dummy on UC8151)
        bbReadBytes(0xA2, res.otp, sizeof(res.otp), false);

        // Reset COG out of OTP read state cleanly
        hwReset();
        waitBusyLevel(HIGH, 200);

        bool revValid = !(res.rev[0] == 0xFF && res.rev[1] == 0xFF);
        bool flgValid = (res.flg != 0xFF && res.flg != 0x00);
        bool otpHasData = !isAllSameByte(res.otp, sizeof(res.otp), 0xFF) &&
                          !isAllSameByte(res.otp, sizeof(res.otp), 0x00);
        bool otpMagic0C = (res.otp[1] == 0xA5 && res.otp[2] == 0xA5);
        bool otpMagic0F = (res.otp[1] == 0xA5 && res.otp[2] == 0x01 && res.otp[3] == 0x03 &&
                           res.otp[4] == 0x05 && res.otp[5] == 0x07);
        uint16_t otpW = res.otp[11];
        uint16_t otpH = ((uint16_t)res.otp[12] << 8) | res.otp[13];
        res.responded = revValid && (flgValid || otpHasData);

        if (otpMagic0C) {
            snprintf(res.signature, sizeof(res.signature),
                     "iTC REV=%02X%02X FLG=%02X PSR=%02X %ux%u",
                     res.rev[0], res.rev[1], res.flg, res.otp[3],
                     (unsigned)otpW, (unsigned)otpH);
        } else if (otpMagic0F) {
            snprintf(res.signature, sizeof(res.signature),
                     "iTC-0F REV=%02X%02X FLG=%02X OTP=%02X%02X%02X%02X",
                     res.rev[0], res.rev[1], res.flg,
                     res.otp[1], res.otp[2], res.otp[3], res.otp[4]);
        } else {
            snprintf(res.signature, sizeof(res.signature),
                     "iTC REV=%02X%02X FLG=%02X OTP=%02X%02X%02X%02X",
                     res.rev[0], res.rev[1], res.flg,
                     res.otp[1], res.otp[2], res.otp[3], res.otp[4]);
        }

        Serial.printf("[EPD-PROBE] %s (responded=%d)\r\n", res.signature, res.responded ? 1 : 0);
        Serial.print("[EPD-PROBE] OTP[0..31]:");
        for (size_t i = 0; i < sizeof(res.otp); i++) {
            Serial.printf(" %02X", res.otp[i]);
        }
        Serial.println();

        // Identify Pervasive Displays E2266JS0C1 (2.66" BWR, 152x296):
        //   REV=0001, OTP magic=A5 A5, PSR=CF (3-color BWR), resolution=152x296 (0x98, 0x0128)
        if (res.responded && res.rev[0] == 0x00 && res.rev[1] == 0x01 &&
            otpMagic0C && res.otp[3] == 0xCF && otpW == 152 && otpH == 296) {
            res.detectedId = EPD_DISPLAY_E2266JS0C1;
        }
        // Identify Pervasive Displays E2290JS0F1 (2.90" HR BWR, 168x384):
        //   REV=FF41, FLG=13, OTP[1..5]=A5 01 03 05 07 (0F temperature table header)
        else if (res.responded && res.rev[0] == 0xFF && res.rev[1] == 0x41 && otpMagic0F) {
            res.detectedId = EPD_DISPLAY_E2290JS0F1;
        }
    } else {
        // Possible Solomon Systech SSD168x family (BUSY active-HIGH) or no panel attached
        bbCmd(0x12); // SWRESET
        delay(10);
        bool ssdIdle = waitBusyLevel(LOW, 200);
        bbReadBytes(0x2F, &res.flg, 1, false);
        bbReadBytes(0x2E, res.otp, 10, false);
        res.responded = ssdIdle && (res.flg != 0xFF && res.flg != 0x00);
        snprintf(res.signature, sizeof(res.signature),
                 "SSD/BUSY_LO ID=%02X UID=%02X%02X%02X%02X",
                 res.flg, res.otp[0], res.otp[1], res.otp[2], res.otp[3]);
        Serial.printf("[EPD-PROBE] %s (responded=%d)\r\n", res.signature, res.responded ? 1 : 0);
    }

    // Restore MOSI pin direction for hardware SPI
    pinMode(EPD_MOSI_PIN, OUTPUT);

    Serial.printf("[EPD-PROBE] Detected display: %s\r\n", displayLabel(res.detectedId));
    return res;
}

const char* displayKey(EpdDisplayId id) {
    switch (id) {
        case EPD_DISPLAY_E2266JS0C1: return "e2266js0c1";
        case EPD_DISPLAY_E2290JS0F1: return "e2290js0f1";
        default:                     return "unknown";
    }
}

const char* displayLabel(EpdDisplayId id) {
    switch (id) {
        case EPD_DISPLAY_E2266JS0C1: return "VUSION 2.6\" BWR (E2266JS0C1)";
        case EPD_DISPLAY_E2290JS0F1: return "VUSION 2.9\" BWR (E2290JS0F1)";
        default:                     return "Unknown";
    }
}

bool isSupportedDisplayTypeConfig(const char* value) {
    if (!value) return false;
    return (strcmp(value, "auto") == 0) ||
           (strcmp(value, "e2266js0c1") == 0) ||
           (strcmp(value, "e2290js0f1") == 0);
}

EpdDisplayId resolveDisplayId(const char* configuredType, const EpdProbeResult& probe) {
    if (configuredType) {
        if (strcmp(configuredType, "e2266js0c1") == 0) return EPD_DISPLAY_E2266JS0C1;
        if (strcmp(configuredType, "e2290js0f1") == 0) return EPD_DISPLAY_E2290JS0F1;
    }
    if (probe.detectedId != EPD_DISPLAY_UNKNOWN) {
        return probe.detectedId;
    }
    // Safe fallback to the default confirmed driver if probe did not recognize the panel
    return EPD_DISPLAY_E2266JS0C1;
}

} // namespace EpdProbe
