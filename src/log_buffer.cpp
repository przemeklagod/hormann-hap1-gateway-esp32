#include "log_buffer.h"

LogBuffer logBuffer;

void LogBuffer::begin(uint16_t telnetPort) {
    server_ = new WiFiServer(telnetPort);
    server_->begin();
    server_->setNoDelay(true);
}

void LogBuffer::loop() {
    if (!server_ || !server_->hasClient()) {
        return;
    }

    WiFiClient newClient = server_->available();
    for (uint8_t i = 0; i < kMaxClients; i++) {
        if (clients_[i] && clients_[i].connected()) {
            continue;
        }
        clients_[i] = newClient;
        clients_[i].print(snapshot());
        return;
    }

    // No free slot - drop it rather than blocking on a third connection.
    newClient.stop();
}

size_t LogBuffer::write(uint8_t c) {
    Serial.write(c);

    buf_[head_] = static_cast<char>(c);
    head_ = (head_ + 1) % kCapacity;
    if (head_ == 0) {
        wrapped_ = true;
    }

    for (uint8_t i = 0; i < kMaxClients; i++) {
        if (clients_[i] && clients_[i].connected()) {
            clients_[i].write(c);
        }
    }

    return 1;
}

size_t LogBuffer::write(const uint8_t *buffer, size_t size) {
    for (size_t i = 0; i < size; i++) {
        write(buffer[i]);
    }
    return size;
}

String LogBuffer::snapshot() const {
    String out;
    if (wrapped_) {
        out.reserve(kCapacity);
        for (size_t i = head_; i < kCapacity; i++) {
            out += buf_[i];
        }
        for (size_t i = 0; i < head_; i++) {
            out += buf_[i];
        }
    } else {
        out.reserve(head_);
        for (size_t i = 0; i < head_; i++) {
            out += buf_[i];
        }
    }
    return out;
}
