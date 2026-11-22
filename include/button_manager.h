#pragma once

#include <Arduino.h>
#include "config.h"

enum ButtonEventType : uint8_t {
    BTN_EVT_SHORT_PRESS = 0,
    BTN_EVT_LONG_PRESS
};

// Non-blocking debounced pushbutton handler for up to MAX_BUTTONS active-low
// buttons wired between a safe GPIO (INPUT_PULLUP) and GND.
// - Fires BTN_EVT_LONG_PRESS once while held >= BUTTON_LONG_PRESS_MS (600 ms).
// - Fires BTN_EVT_SHORT_PRESS immediately on release if long press did not fire.
class ButtonManager {
public:
    using EventCallback = void (*)(uint8_t buttonIndex, ButtonEventType eventType);

    ButtonManager();

    void begin(EventCallback onEvent);

    // Apply (or re-apply at runtime) the GPIO pin assignments (-1 = unused).
    void configure(const int8_t pins[MAX_BUTTONS]);

    // Poll debounced button states; call frequently from main loop().
    void loop();

    static const char* eventName(ButtonEventType evt);

private:
    struct ButtonState {
        int8_t   pin;
        bool     lastRawPressed;
        bool     stablePressed;
        bool     longPressFired;
        uint32_t lastDebounceMs;
        uint32_t pressedSinceMs;
    };

    ButtonState   _buttons[MAX_BUTTONS];
    EventCallback _onEvent;
};
