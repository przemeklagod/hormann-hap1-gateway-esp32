#include "status_led.h"

StatusLed statusLed;

namespace {
struct BlinkPeriod {
    uint32_t onMs;
    uint32_t offMs;
};

BlinkPeriod periodFor(LedState state) {
    switch (state) {
        case LedState::ApMode:
            return {800, 800};
        case LedState::Connecting:
            return {150, 150};
        case LedState::FactoryResetCountdown:
            return {80, 80};
        case LedState::BusWaiting:
            return {400, 400};
        case LedState::BusError:
            return {100, 400};
        case LedState::BusOk:
        default:
            return {0, 0}; // handled as solid-on in loop()
    }
}
}

void StatusLed::begin(int pin) {
    pin_ = pin;
    if (!isEnabled()) {
        return;
    }
    pinMode(pin_, OUTPUT);
    digitalWrite(pin_, LOW);
}

void StatusLed::setState(LedState state) {
    if (state == state_) {
        return;
    }
    state_ = state;
    ledOn_ = false;
    lastToggleMs_ = millis();
}

void StatusLed::loop() {
    if (!isEnabled()) {
        return;
    }

    if (state_ == LedState::BusOk) {
        digitalWrite(pin_, HIGH);
        return;
    }

    BlinkPeriod period = periodFor(state_);
    uint32_t currentPeriod = ledOn_ ? period.onMs : period.offMs;
    if (millis() - lastToggleMs_ >= currentPeriod) {
        ledOn_ = !ledOn_;
        digitalWrite(pin_, ledOn_ ? HIGH : LOW);
        lastToggleMs_ = millis();
    }
}
