#pragma once

#include <Arduino.h>
#include "config.h"

enum ButtonEventType : uint8_t {
    BTN_EVT_SHORT_PRESS = 0,
    BTN_EVT_LONG_PRESS
};

enum ButtonInputMode : uint8_t {
    BTN_MODE_GPIO = 0,   // Active-low mechanical pushbutton wired between GPIO (INPUT_PULLUP) and GND
    BTN_MODE_TOUCH       // ESP32 native hardware capacitive touch via touchRead() (GPIO 4, 12, 32, 33)
};

// Non-blocking debounced button handler for up to MAX_BUTTONS buttons supporting both
// active-low mechanical switches (INPUT_PULLUP) and ESP32 native capacitive touch (touchRead).
// - Fires BTN_EVT_LONG_PRESS once while held >= BUTTON_LONG_PRESS_MS (600 ms).
// - Fires BTN_EVT_SHORT_PRESS immediately on release if long press did not fire.
class ButtonManager {
public:
    using EventCallback = void (*)(uint8_t buttonIndex, ButtonEventType eventType);

    ButtonManager();

    void begin(EventCallback onEvent);

    // Apply (or re-apply at runtime) the GPIO pin assignments (-1 = unused) and input mode.
    void configure(const int8_t pins[MAX_BUTTONS], ButtonInputMode mode = BTN_MODE_GPIO);

    // Poll debounced button states; call frequently from main loop().
    // Pass pauseTouch=true while the e-paper high-voltage booster is active to avoid RF/booster noise.
    void loop(bool pauseTouch = false);

    static const char* eventName(ButtonEventType evt);

private:
    struct ButtonState {
        int8_t   pin;
        bool     lastRawPressed;
        bool     stablePressed;
        bool     longPressFired;
        uint32_t lastDebounceMs;
        uint32_t pressedSinceMs;
        // Capacitive touch state (used only when _mode == BTN_MODE_TOUCH)
        float    touchBaseline;
        uint16_t lastTouchRaw;
        uint32_t lastTouchPollMs;
        uint32_t lastBaselineMs;
    };

    ButtonInputMode _mode;
    ButtonState     _buttons[MAX_BUTTONS];
    EventCallback   _onEvent;

    static uint16_t readTouchMedian3(int8_t pin);
    static float    touchPressThreshold(float baseline);
    static float    touchReleaseThreshold(float baseline);
};
