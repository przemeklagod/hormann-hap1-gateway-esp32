#include "hcp1_protocol.h"

#include <cstring>

#include "log_buffer.h"

namespace hcp1 {

// CRC-8, polynomial 0x07, init 0xF3, as used on the HCP1 bus. Verified
// against real traffic by the stephan192/hoermann_door and steff393/hgdo
// projects - do not "simplify" this into a generic crc8() without re-testing
// against a real drive, the init value and table both matter.
static const uint8_t kCrcTable[256] = {
    0x00, 0x07, 0x0E, 0x09, 0x1C, 0x1B, 0x12, 0x15, 0x38, 0x3F, 0x36, 0x31, 0x24, 0x23, 0x2A, 0x2D,
    0x70, 0x77, 0x7E, 0x79, 0x6C, 0x6B, 0x62, 0x65, 0x48, 0x4F, 0x46, 0x41, 0x54, 0x53, 0x5A, 0x5D,
    0xE0, 0xE7, 0xEE, 0xE9, 0xFC, 0xFB, 0xF2, 0xF5, 0xD8, 0xDF, 0xD6, 0xD1, 0xC4, 0xC3, 0xCA, 0xCD,
    0x90, 0x97, 0x9E, 0x99, 0x8C, 0x8B, 0x82, 0x85, 0xA8, 0xAF, 0xA6, 0xA1, 0xB4, 0xB3, 0xBA, 0xBD,
    0xC7, 0xC0, 0xC9, 0xCE, 0xDB, 0xDC, 0xD5, 0xD2, 0xFF, 0xF8, 0xF1, 0xF6, 0xE3, 0xE4, 0xED, 0xEA,
    0xB7, 0xB0, 0xB9, 0xBE, 0xAB, 0xAC, 0xA5, 0xA2, 0x8F, 0x88, 0x81, 0x86, 0x93, 0x94, 0x9D, 0x9A,
    0x27, 0x20, 0x29, 0x2E, 0x3B, 0x3C, 0x35, 0x32, 0x1F, 0x18, 0x11, 0x16, 0x03, 0x04, 0x0D, 0x0A,
    0x57, 0x50, 0x59, 0x5E, 0x4B, 0x4C, 0x45, 0x42, 0x6F, 0x68, 0x61, 0x66, 0x73, 0x74, 0x7D, 0x7A,
    0x89, 0x8E, 0x87, 0x80, 0x95, 0x92, 0x9B, 0x9C, 0xB1, 0xB6, 0xBF, 0xB8, 0xAD, 0xAA, 0xA3, 0xA4,
    0xF9, 0xFE, 0xF7, 0xF0, 0xE5, 0xE2, 0xEB, 0xEC, 0xC1, 0xC6, 0xCF, 0xC8, 0xDD, 0xDA, 0xD3, 0xD4,
    0x69, 0x6E, 0x67, 0x60, 0x75, 0x72, 0x7B, 0x7C, 0x51, 0x56, 0x5F, 0x58, 0x4D, 0x4A, 0x43, 0x44,
    0x19, 0x1E, 0x17, 0x10, 0x05, 0x02, 0x0B, 0x0C, 0x21, 0x26, 0x2F, 0x28, 0x3D, 0x3A, 0x33, 0x34,
    0x4E, 0x49, 0x40, 0x47, 0x52, 0x55, 0x5C, 0x5B, 0x76, 0x71, 0x78, 0x7F, 0x6A, 0x6D, 0x64, 0x63,
    0x3E, 0x39, 0x30, 0x37, 0x22, 0x25, 0x2C, 0x2B, 0x06, 0x01, 0x08, 0x0F, 0x1A, 0x1D, 0x14, 0x13,
    0xAE, 0xA9, 0xA0, 0xA7, 0xB2, 0xB5, 0xBC, 0xBB, 0x96, 0x91, 0x98, 0x9F, 0x8A, 0x8D, 0x84, 0x83,
    0xDE, 0xD9, 0xD0, 0xD7, 0xC2, 0xC5, 0xCC, 0xCB, 0xE6, 0xE1, 0xE8, 0xEF, 0xFA, 0xFD, 0xF4, 0xF3,
};

const char *toString(CoverState state) {
    switch (state) {
        case CoverState::Open:
            return "open";
        case CoverState::Closed:
            return "closed";
        case CoverState::Opening:
            return "opening";
        case CoverState::Closing:
            return "closing";
        case CoverState::Vent:
            return "vent";
        case CoverState::Stopped:
            return "stopped";
        default:
            return "unknown";
    }
}

uint8_t Bus::crc8(const uint8_t *data, uint8_t length) {
    uint8_t crc = kCrcInit;
    for (uint8_t i = 0; i < length; i++) {
        crc = kCrcTable[data[i] ^ crc];
    }
    return crc;
}

void Bus::begin(HardwareSerial &serial, int rxPin, int txPin, int dePin,
                 uint8_t ownAddress, uint8_t masterAddress) {
    serial_ = &serial;
    dePin_ = dePin;
    ownAddress_ = ownAddress;
    masterAddress_ = masterAddress;

    pinMode(dePin_, OUTPUT);
    digitalWrite(dePin_, LOW); // LOW = listen, HIGH = transmit

    serial_->begin(19200, SERIAL_8N1, rxPin, txPin);
}

void Bus::loop() {
    receive();
    transmitPending();
}

void Bus::trigger(Action action) {
    switch (action) {
        case Action::Open:
            pendingResponse_ = 0x1001; // d0 bit0
            break;
        case Action::Close:
            pendingResponse_ = 0x1002; // d0 bit1
            break;
        case Action::Impulse:
            pendingResponse_ = 0x1004; // d0 bit2
            break;
        case Action::ToggleLight:
            pendingResponse_ = 0x1008; // d0 bit3
            break;
        case Action::Venting:
            pendingResponse_ = 0x1010; // d0 bit4
            break;
        case Action::EmergencyStop:
            pendingResponse_ = 0x0000; // d1 bit4 (S0 ok) cleared
            break;
        case Action::None:
        default:
            pendingResponse_ = kResponseDefault;
            break;
    }
}

void Bus::receive() {
    bool gotByte = false;

    while (serial_->available() > 0) {
        for (uint8_t i = 0; i < 4; i++) {
            rx_[i] = rx_[i + 1];
        }
        rx_[4] = static_cast<uint8_t>(serial_->read());
        gotByte = true;
    }

    if (!gotByte) {
        return;
    }

    // Slave scan: "28 82 01 80 06" (address, counter|len, cmd, sender, crc)
    if (rx_[0] == ownAddress_) {
        uint8_t length = rx_[1] & 0x0F;
        if (rx_[2] == kCmdSlaveScan && rx_[3] == masterAddress_ && length == 2 &&
            crc8(rx_, length + 3) == 0x00) {
            uint8_t counter = (rx_[1] & 0xF0) + 0x10;
            uint8_t frame[5];
            frame[0] = masterAddress_;
            frame[1] = 0x02 | counter;
            frame[2] = kUap1Type;
            frame[3] = ownAddress_;
            frame[4] = crc8(frame, 4);
            sendFrame(frame, 5);

            if (!loggedSlaveScan_) {
                loggedSlaveScan_ = true;
                logBuffer.println("[HCP1] slave scan matched our address, answering as UAP1");
            }
        }
    }

    // Broadcast status: "00 92 12 02 35" (address, counter|len, d0, d1, crc)
    if (rx_[0] == kBroadcastAddr) {
        uint8_t length = rx_[1] & 0x0F;
        if (length == 2 && crc8(rx_, length + 3) == 0x00) {
            uint8_t d0 = rx_[2];
            uint8_t d1 = rx_[3];
            state_.doorOpen = d0 & 0x01;
            state_.doorClosed = d0 & 0x02;
            state_.optionRelay = d0 & 0x04;
            state_.light = d0 & 0x08;
            state_.error = d0 & 0x10;
            state_.closingDirection = d0 & 0x20;
            state_.moving = d0 & 0x40;
            state_.venting = d0 & 0x80;
            state_.prewarn = d1 & 0x01;
            state_.valid = true;
            state_.lastUpdateMs = millis();
            updateCoverState();
        }
    }

    // Slave status request is only 4 bytes, so it lives at indices 1..4 of
    // the 5-byte sliding window: "28 A1 20 2E" (address, counter|len, cmd, crc)
    if (rx_[1] == ownAddress_) {
        uint8_t length = rx_[2] & 0x0F;
        if (rx_[3] == kCmdStatusRequest && length == 1 && crc8(&rx_[1], length + 3) == 0x00) {
            uint8_t counter = (rx_[2] & 0xF0) + 0x10;
            uint8_t frame[6];
            frame[0] = masterAddress_;
            frame[1] = 0x03 | counter;
            frame[2] = kCmdStatusResponse;
            frame[3] = static_cast<uint8_t>(pendingResponse_);
            frame[4] = static_cast<uint8_t>(pendingResponse_ >> 8);
            pendingResponse_ = kResponseDefault;
            frame[5] = crc8(frame, 5);
            sendFrame(frame, 6);

            if (!loggedFirstStatusRequest_) {
                loggedFirstStatusRequest_ = true;
                logBuffer.println("[HCP1] drive is now polling us for status - bus link is up");
            }
        }
    }
}

void Bus::sendFrame(const uint8_t *data, uint8_t length) {
    memcpy(tx_, data, length);
    txLength_ = length;
    txAt_ = millis() + kTxDelayMs;
    txPending_ = true;
}

void Bus::transmitPending() {
    if (!txPending_ || static_cast<int32_t>(millis() - txAt_) < 0) {
        return;
    }
    txPending_ = false;

    digitalWrite(dePin_, HIGH); // enable RS485 driver

    // The drive does not use a real UART break; instead it recognizes a
    // single 0x00 byte sent at half the normal baud rate as the frame's sync
    // break, because its bit period is then twice as long as expected.
    serial_->updateBaudRate(9600);
    serial_->write((uint8_t)0x00);
    serial_->flush();

    serial_->updateBaudRate(19200);
    serial_->write(tx_, txLength_);
    serial_->flush();

    digitalWrite(dePin_, LOW); // back to listening
}

void Bus::updateCoverState() {
    CoverState previous = state_.cover;

    if (state_.doorOpen) {
        state_.cover = CoverState::Open;
    } else if (state_.doorClosed) {
        state_.cover = CoverState::Closed;
    } else if (state_.venting) {
        state_.cover = CoverState::Vent;
    } else if (state_.moving) {
        state_.cover = state_.closingDirection ? CoverState::Closing : CoverState::Opening;
    } else {
        state_.cover = CoverState::Stopped;
    }

    if (state_.cover != previous) {
        logBuffer.printf("[HCP1] door state: %s -> %s\n", toString(previous), toString(state_.cover));
    }
}

} // namespace hcp1
