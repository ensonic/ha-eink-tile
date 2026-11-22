#include "button_manager.h"

ButtonManager::ButtonManager()
    : _onEvent(nullptr) {
    for (uint8_t i = 0; i < MAX_BUTTONS; i++) {
        _buttons[i] = { -1, false, false, false, 0, 0 };
    }
}

void ButtonManager::begin(EventCallback onEvent) {
    _onEvent = onEvent;
}

void ButtonManager::configure(const int8_t pins[MAX_BUTTONS]) {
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
            if (!stillUsed) {
                pinMode(oldPin, INPUT);
            }
        }
    }

    uint32_t now = millis();
    for (uint8_t i = 0; i < MAX_BUTTONS; i++) {
        int8_t pin = pins[i];
        _buttons[i].pin            = pin;
        _buttons[i].longPressFired = false;
        _buttons[i].lastDebounceMs = now;
        _buttons[i].pressedSinceMs = now;

        if (pin >= 0) {
            pinMode(pin, INPUT_PULLUP);
            delayMicroseconds(20);
            bool pressed = (digitalRead(pin) == LOW);
            _buttons[i].lastRawPressed = pressed;
            _buttons[i].stablePressed  = pressed;
            // If held down at boot/reconfig, suppress spurious short press on release
            _buttons[i].longPressFired = pressed;
            Serial.printf("[BTN] Configured Button %u on GPIO %d (INPUT_PULLUP)\r\n",
                          (unsigned)(i + 1), (int)pin);
        } else {
            _buttons[i].lastRawPressed = false;
            _buttons[i].stablePressed  = false;
        }
    }
}

void ButtonManager::loop() {
    uint32_t now = millis();

    for (uint8_t i = 0; i < MAX_BUTTONS; i++) {
        ButtonState& b = _buttons[i];
        if (b.pin < 0) continue;

        bool rawPressed = (digitalRead(b.pin) == LOW);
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
                } else {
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
