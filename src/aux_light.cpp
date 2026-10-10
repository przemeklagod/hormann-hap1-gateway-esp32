#include "aux_light.h"

AuxLight auxLight;

void AuxLight::begin(int pin, bool activeLow) {
    pin_ = pin;
    activeLow_ = activeLow;

    if (!isEnabled()) {
        return;
    }

    pinMode(pin_, OUTPUT);
    setOn(false);
}

void AuxLight::setOn(bool on) {
    if (!isEnabled()) {
        return;
    }

    on_ = on;
    digitalWrite(pin_, (on_ != activeLow_) ? HIGH : LOW);
}

void AuxLight::toggle() {
    setOn(!on_);
}
