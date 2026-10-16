#pragma once

#include <Arduino.h>

enum class LedState {
    ApMode,                // slow blink: waiting for WiFi configuration
    Connecting,            // fast blink: joining the configured WiFi
    FactoryResetCountdown, // very fast blink: BOOT button held, counting down
    BusWaiting,            // medium blink: WiFi up, no recent HCP1 bus traffic
    BusError,              // short flash, long pause: drive reports an error
    BusOk,                 // solid on: WiFi up, bus reporting normally
};

// Non-blocking (millis()-based) status LED. Disabled unless begin() is given
// a real pin.
class StatusLed {
public:
    void begin(int pin);
    void setState(LedState state);
    void loop();
    bool isEnabled() const { return pin_ >= 0; }

private:
    int pin_ = -1;
    LedState state_ = LedState::ApMode;
    bool ledOn_ = false;
    uint32_t lastToggleMs_ = 0;
};

extern StatusLed statusLed;
