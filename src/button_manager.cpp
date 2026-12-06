#include "button_manager.h"
#include <math.h>

static constexpr uint32_t kTouchPollIntervalMs     = 15UL;
static constexpr uint32_t kTouchBaselineIntervalMs = 100UL;

ButtonManager::ButtonManager()
    : _mode(BTN_MODE_GPIO),
      _onEvent(nullptr) {
    for (uint8_t i = 0; i < MAX_BUTTONS; i++) {
        _buttons[i] = { -1, false, false, false, 0, 0, 0.0f, 0, 0, 0 };
    }
}

void ButtonManager::begin(EventCallback onEvent) {
    _onEvent = onEvent;
}

uint16_t ButtonManager::readTouchMedian3(int8_t pin) {
    uint16_t a = touchRead(pin);
    uint16_t b = touchRead(pin);
    uint16_t c = touchRead(pin);
    if (a > b) { uint16_t t = a; a = b; b = t; }
    if (b > c) { uint16_t t = b; b = c; c = t; }
    if (a > b) { uint16_t t = a; a = b; b = t; }
    return b;
}

float ButtonManager::touchPressThreshold(float baseline) {
    float drop = fmaxf(8.0f, baseline * 0.22f);
    return fmaxf(1.0f, baseline - drop);
}

float ButtonManager::touchReleaseThreshold(float baseline) {
    float drop = fmaxf(5.0f, baseline * 0.14f);
    return fmaxf(1.0f, baseline - drop);
}

void ButtonManager::configure(const int8_t pins[MAX_BUTTONS], ButtonInputMode mode) {
    // Release any previously enabled pins that are no longer used
    for (uint8_t i = 0; i < MAX_BUTTONS; i++) {
        int8_t oldPin = _buttons[i].pin;
        if (oldPin >= 0) {
            bool stillUsed = false;
            for (uint8_t j = 0; j < MAX_BUTTONS; j++) {
                if (pins[j] == oldPin) {
                    stillUsed = true;
                    break;
                }
            }
            if (!stillUsed || mode != _mode) {
                pinMode(oldPin, INPUT);
            }
        }
    }

    _mode = mode;
    uint32_t now = millis();

    for (uint8_t i = 0; i < MAX_BUTTONS; i++) {
        int8_t pin = pins[i];
        _buttons[i].pin             = pin;
        _buttons[i].longPressFired  = false;
        _buttons[i].lastDebounceMs  = now;
        _buttons[i].pressedSinceMs  = now;
        _buttons[i].touchBaseline   = 0.0f;
        _buttons[i].lastTouchRaw    = 0;
        _buttons[i].lastTouchPollMs = now;
        _buttons[i].lastBaselineMs  = now;

        if (pin < 0) {
            _buttons[i].lastRawPressed = false;
            _buttons[i].stablePressed  = false;
            continue;
        }

        if (_mode == BTN_MODE_TOUCH) {
            // Ensure no internal pull-up is active on the capacitive sense pin
            pinMode(pin, INPUT);
            delay(2);

            // Calibrate untouched baseline from 16 samples (trimmed mean of middle 8)
            uint16_t samples[16];
            for (int s = 0; s < 16; s++) {
                samples[s] = touchRead(pin);
                delay(1);
            }
            for (int a = 0; a < 15; a++) {
                for (int b = a + 1; b < 16; b++) {
                    if (samples[b] < samples[a]) {
                        uint16_t tmp = samples[a];
                        samples[a] = samples[b];
                        samples[b] = tmp;
                    }
                }
            }
            uint32_t sum = 0;
            for (int s = 4; s < 12; s++) sum += samples[s];
            float base = (float)sum / 8.0f;

            _buttons[i].touchBaseline  = base;
            _buttons[i].lastTouchRaw   = (uint16_t)lroundf(base);
            _buttons[i].lastRawPressed = false;
            _buttons[i].stablePressed  = false;

            Serial.printf("[BTN] Configured Button %u on GPIO %d (TOUCH, base=%.1f, press<=%.1f, release>=%.1f)\r\n",
                          (unsigned)(i + 1),
                          (int)pin,
                          base,
                          touchPressThreshold(base),
                          touchReleaseThreshold(base));
        } else {
            pinMode(pin, INPUT_PULLUP);
            delayMicroseconds(20);
            bool pressed = (digitalRead(pin) == LOW);
            _buttons[i].lastRawPressed = pressed;
            _buttons[i].stablePressed  = pressed;
            // If held down at boot/reconfig, suppress spurious short press on release
            _buttons[i].longPressFired = pressed;
            Serial.printf("[BTN] Configured Button %u on GPIO %d (INPUT_PULLUP)\r\n",
                          (unsigned)(i + 1), (int)pin);
        }
    }
}

void ButtonManager::loop(bool pauseTouch) {
    if (_mode == BTN_MODE_TOUCH && pauseTouch) {
        return;
    }

    uint32_t now = millis();

    for (uint8_t i = 0; i < MAX_BUTTONS; i++) {
        ButtonState& b = _buttons[i];
        if (b.pin < 0) continue;

        bool rawPressed = b.lastRawPressed;

        if (_mode == BTN_MODE_TOUCH) {
            if ((now - b.lastTouchPollMs) < kTouchPollIntervalMs) {
                continue;
            }
            b.lastTouchPollMs = now;

            uint16_t val = readTouchMedian3(b.pin);
            b.lastTouchRaw = val;

            // Ignore invalid zero-baseline channels (e.g. hardware-loaded pin)
            if (b.touchBaseline < 10.0f) {
                continue;
            }

            float pressThr   = touchPressThreshold(b.touchBaseline);
            float releaseThr = touchReleaseThreshold(b.touchBaseline);

            if (!b.lastRawPressed) {
                rawPressed = ((float)val <= pressThr);
            } else {
                rawPressed = ((float)val < releaseThr);
            }

            // Slow auto-baseline tracking when idle & near baseline (compensates temp/humidity drift)
            if (!rawPressed && !b.stablePressed &&
                (now - b.lastBaselineMs) >= kTouchBaselineIntervalMs) {
                b.lastBaselineMs = now;
                float maxDrift = fmaxf(6.0f, b.touchBaseline * 0.12f);
                if (fabsf((float)val - b.touchBaseline) <= maxDrift) {
                    b.touchBaseline = b.touchBaseline * 0.995f + (float)val * 0.005f;
                }
            }
        } else {
            rawPressed = (digitalRead(b.pin) == LOW);
        }

        if (rawPressed != b.lastRawPressed) {
            b.lastRawPressed = rawPressed;
            b.lastDebounceMs = now;
        }

        if ((now - b.lastDebounceMs) >= BUTTON_DEBOUNCE_MS) {
            if (rawPressed != b.stablePressed) {
                b.stablePressed = rawPressed;
                if (b.stablePressed) {
                    b.pressedSinceMs = now;
                    b.longPressFired = false;
                    if (_mode == BTN_MODE_TOUCH) {
                        Serial.printf("[BTN] Touch Button %u (GPIO %d) DOWN (raw=%u, base=%.1f)\r\n",
                                      (unsigned)(i + 1), (int)b.pin, (unsigned)b.lastTouchRaw, b.touchBaseline);
                    }
                } else {
                    if (_mode == BTN_MODE_TOUCH) {
                        Serial.printf("[BTN] Touch Button %u (GPIO %d) UP (raw=%u, base=%.1f, held=%lums)\r\n",
                                      (unsigned)(i + 1), (int)b.pin, (unsigned)b.lastTouchRaw,
                                      b.touchBaseline, (unsigned long)(now - b.pressedSinceMs));
                    }
                    // Released: emit short_press immediately if long_press hasn't fired
                    if (!b.longPressFired && _onEvent) {
                        _onEvent(i, BTN_EVT_SHORT_PRESS);
                    }
                    b.longPressFired = false;
                }
            } else if (b.stablePressed && !b.longPressFired) {
                if ((now - b.pressedSinceMs) >= BUTTON_LONG_PRESS_MS) {
                    b.longPressFired = true;
                    if (_onEvent) {
                        _onEvent(i, BTN_EVT_LONG_PRESS);
                    }
                }
            }
        }
    }
}

const char* ButtonManager::eventName(ButtonEventType evt) {
    return (evt == BTN_EVT_LONG_PRESS) ? "long_press" : "short_press";
}
