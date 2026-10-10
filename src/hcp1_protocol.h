#pragma once

#include <Arduino.h>

// HCP1 is the bus protocol used by older Hoermann Series 3 operators (E3/P3,
// LineaMatic P) between the drive and a UAP1 adapter board. It predates the
// Modbus-based HCP2 protocol used by Series 4 operators and the UAP1-HCP /
// HAP1-HCP boards - the two are not compatible.
//
// Protocol reference (reverse-engineered by the community):
// https://github.com/stephan192/hoermann_door/blob/main/docs/hoermann.md
namespace hcp1 {

enum class Action : uint8_t {
    None = 0,
    Open,
    Close,
    // Mirrors the remote control button: stops if moving, reverses direction
    // if stopped. This is the documented d0 bit2 "trigger impulse".
    Impulse,
    ToggleLight,
    Venting,
    // Clears the d1 bit4 "S0 ok" flag instead of setting a command bit. The
    // known working firmware (hgdo) uses this for its "stop" action: it halts
    // the drive immediately but the display shows error 4 (emergency stop)
    // until the next successful open/close. Prefer Impulse unless the drive
    // doesn't react cleanly to it.
    EmergencyStop,
};

enum class CoverState : uint8_t {
    Unknown = 0,
    Open,
    Closed,
    Opening,
    Closing,
    Vent,
    Stopped,
};

const char *toString(CoverState state);

struct DoorState {
    bool doorOpen = false;
    bool doorClosed = false;
    bool moving = false;
    bool closingDirection = false;
    bool venting = false;
    bool error = false;
    bool light = false;
    bool optionRelay = false;
    bool prewarn = false;
    bool valid = false;
    uint32_t lastUpdateMs = 0;
    CoverState cover = CoverState::Unknown;
};

// Emulates a UAP1 adapter board on the HCP1 bus: listens for the broadcast
// status frame the drive sends continuously, answers the drive's slave scan
// and status request polls, and queues the next action to report back on the
// following status request.
class Bus {
public:
    void begin(HardwareSerial &serial, int rxPin, int txPin, int dePin,
               uint8_t ownAddress = kDefaultOwnAddress,
               uint8_t masterAddress = kDefaultMasterAddress);

    // Call as often as possible from the owning task; the drive expects a
    // response within a few milliseconds of every status request, and will
    // raise error 7 and stop accepting commands if it is kept waiting.
    void loop();

    void trigger(Action action);

    const DoorState &state() const { return state_; }

    static constexpr uint8_t kDefaultOwnAddress = 0x28;    // UAP1 bus address
    static constexpr uint8_t kDefaultMasterAddress = 0x80; // drive's address

private:
    static constexpr uint8_t kBroadcastAddr = 0x00;
    static constexpr uint8_t kUap1Type = 0x14;
    static constexpr uint8_t kCmdSlaveScan = 0x01;
    static constexpr uint8_t kCmdStatusRequest = 0x20;
    static constexpr uint8_t kCmdStatusResponse = 0x29;
    static constexpr uint8_t kCrcInit = 0xF3;
    static constexpr uint32_t kTxDelayMs = 3;
    static constexpr uint16_t kResponseDefault = 0x1000; // no command, S0 ok

    void receive();
    void transmitPending();
    void sendFrame(const uint8_t *data, uint8_t length);
    void updateCoverState();
    static uint8_t crc8(const uint8_t *data, uint8_t length);

    HardwareSerial *serial_ = nullptr;
    int dePin_ = -1;
    uint8_t ownAddress_ = kDefaultOwnAddress;
    uint8_t masterAddress_ = kDefaultMasterAddress;

    uint8_t rx_[5] = {0, 0, 0, 0, 0};
    uint16_t pendingResponse_ = kResponseDefault;

    uint8_t tx_[6] = {0};
    uint8_t txLength_ = 0;
    uint32_t txAt_ = 0;
    bool txPending_ = false;

    bool loggedSlaveScan_ = false;
    bool loggedFirstStatusRequest_ = false;

    DoorState state_;
};

} // namespace hcp1
