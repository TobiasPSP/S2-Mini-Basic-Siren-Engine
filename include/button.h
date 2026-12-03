#pragma once
#include <Arduino.h>
struct Button {
    uint8_t pin;
    bool activeHigh = false;
    bool stable = false, raw = false;
    uint32_t changed_ms = 0;
    void begin() {
        pinMode(pin, activeHigh ? INPUT_PULLDOWN : INPUT_PULLUP);
        stable = raw = bool(digitalRead(pin));
    }
    bool pressed(uint32_t now_ms) {
        const bool current = digitalRead(pin);
        if (current != raw) {
            raw = current;
            changed_ms = now_ms;
        }
        if (stable == raw || uint32_t(now_ms - changed_ms) < 22) return false;
        stable = raw;
        return stable == activeHigh;
    }
};
