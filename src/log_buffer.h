#pragma once

#include <Arduino.h>
#include <WiFiClient.h>
#include <WiFiServer.h>

// Tees everything written to it (used in place of Serial throughout this
// codebase for log lines) to: the real Serial port, a RAM ring buffer kept
// for the /logs page, and any connected telnet client - debugging without a
// USB cable, over WiFi.
class LogBuffer : public Print {
public:
    void begin(uint16_t telnetPort = 23);
    void loop();
    size_t write(uint8_t c) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    String snapshot() const;

private:
    static constexpr size_t kCapacity = 8192;
    static constexpr uint8_t kMaxClients = 2;

    char buf_[kCapacity] = {0};
    size_t head_ = 0;
    bool wrapped_ = false;
    WiFiServer *server_ = nullptr;
    WiFiClient clients_[kMaxClients];
};

extern LogBuffer logBuffer;
