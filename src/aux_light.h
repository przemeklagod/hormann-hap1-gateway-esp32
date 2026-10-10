#pragma once

#include <Arduino.h>

// Drives an auxiliary relay for garage area lighting. Independent from the
// drive's own lamp relay (HCP1 only exposes that one as a toggle) - this is
// a plain, independently switchable GPIO output.
class AuxLight {
public:
    void begin(int pin, bool activeLow);
    void setOn(bool on);
    void toggle();
    bool isOn() const { return on_; }
    bool isEnabled() const { return pin_ >= 0; }

private:
    int pin_ = -1;
    bool activeLow_ = false;
    bool on_ = false;
};

extern AuxLight auxLight;
