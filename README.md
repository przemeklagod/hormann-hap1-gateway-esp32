# hormann-hap1-gateway-esp32

ESP32 gateway for Hoermann garage door operators that speak the older
**HCP1** bus protocol (Series 3: Supramatic E3/P3, LineaMatic P). It emulates
a UAP1 adapter board on the bus and exposes the door over MQTT (with Home
Assistant auto-discovery), a small web UI, and a JSON HTTP API.

> **Not for Series 4 operators (SupraMatic/ProMatic Series 4, Rollmatic v2,
> HAP1-HCP/UAP1-HCP boards).** Those use the unrelated, Modbus-based **HCP2**
> protocol - see [HCPBridgeMqtt](https://github.com/Gifford47/HCPBridgeMqtt)
> or the ESPHome [`hoermann_hcp`](https://esphome.io/components/cover/hoermann_hcp/)
> component instead.

## Protocol

Reverse-engineered by the community, documented in detail at
[stephan192/hoermann_door](https://github.com/stephan192/hoermann_door/blob/main/docs/hoermann.md).
This implementation is a port of the working ESP8266 reference in
[steff393/hgdo](https://github.com/steff393/hgdo) to ESP32 hardware UART.

- RS485, half-duplex, **19200 baud, 8N1**.
- Every frame is `[sync][address][counter|length][data...][crc8]`. The "sync"
  is not a real UART break: the drive recognizes a single `0x00` byte sent at
  half the normal baud rate (9600) as the break, because its bit period is
  then twice as long as expected. See `transmitPending()` in
  `src/hcp1_protocol.cpp`.
- CRC-8, polynomial `0x07`, init `0xF3`, computed from the address byte
  through the last data byte (a correct frame's CRC check over the whole
  frame, including the CRC byte itself, lands on `0x00`).
- The drive broadcasts its status continuously (door open/closed/moving/
  direction/venting/error/light) and separately polls the UAP1 address
  (`0x28`) with a slave scan (once, at startup/bus scan) and then repeated
  status requests. **Once you answer a status request, the drive expects a
  timely response to every subsequent one** - if it stops getting one it
  raises error 7 and refuses to move the door.
- There is no position feedback in HCP1, only open/closed/moving/direction -
  unlike HCP2 there's no percentage position to report.

Full byte-level details (addresses, commands, bit layouts) are documented as
comments in `src/hcp1_protocol.h`/`.cpp`.

### Door commands

The bus only has five command bits plus one "emergency cut-off ok" bit, sent
as the response to the next status request and then reset automatically:

| Action | Behaviour |
|---|---|
| Open / Close | Starts the door moving in that direction |
| Impulse | Mirrors the remote control button: stop if moving, reverse if stopped |
| ToggleLight | Only a toggle - there's no independent on/off bit |
| Venting | Drives to the ventilation position |
| EmergencyStop | Clears the "cut-off ok" bit instead of setting a command bit. This is what the known-working `hgdo` firmware uses for "stop": it halts immediately but the display shows error 4 (emergency stop) until the next successful open/close. The gateway defaults MQTT/HTTP "stop" to **Impulse** instead; use `emergency_stop` explicitly if Impulse doesn't behave as expected on your drive. |

## Hardware

- ESP32 dev board + a 3.3V-capable RS485 transceiver (e.g. MAX3485, or a
  MAX485 module powered from 3.3V - a 5V-powered MAX485's outputs are not
  3.3V safe on the ESP32's RX pin).
- The transceiver's combined DE/RE direction pin is driven by one GPIO
  (`rs485DePin`): HIGH to transmit, LOW to listen.
- Bus connector pinout (from `hoermann_door`'s reverse engineering): pin 2 =
  24VDC, pin 3 = GND, pin 5 = RS485 DATA-, pin 6 = RS485 DATA+. The ESP32
  itself still needs its own 3.3V/5V supply - don't feed the bus's 24V
  directly into it.

Default GPIOs (changeable in the web UI under **Configuration**, stored in
flash): RX = GPIO5, TX = GPIO19, DE = GPIO18.

### Optional: garage area light relay

A separate relay can be wired to any free GPIO to switch garage area
lighting (a floodlight/lamp near the door) - independent from the drive's own
lamp relay, which HCP1 only exposes as a toggle. Set the GPIO in `/config`
("Area light relay GPIO"); `-1` (the default) disables it entirely, and
nothing is wired to the pin unless you set one. Most cheap 1/2-channel relay
modules energize on a LOW signal - leave "Relay is active-low" checked for
those, uncheck it for solid-state relays or modules that are active-high.
Setting the pin to one already used for RS485 or the BOOT button is detected
at boot and the relay is disabled with a warning on serial, rather than
silently clashing with it.

### Optional: status LED

A single LED on any free GPIO (e.g. GPIO23 on boards that have one onboard)
gives a visual read of the gateway's state without needing a serial monitor.
Set it in `/config` ("Status LED GPIO"); `-1` (the default) disables it. Same
pin-clash detection as the area light relay applies.

| Pattern | Meaning |
|---|---|
| Slow blink (800ms) | AP fallback mode, waiting for WiFi configuration |
| Fast blink (150ms) | Joining the configured WiFi |
| Very fast blink (80ms) | BOOT button held, counting down to factory reset |
| Medium blink (400ms) | WiFi up, no HCP1 bus traffic in the last 2s |
| Short flash, long pause | WiFi and bus up, but the drive reports an error |
| Solid on | Everything normal: WiFi connected, bus reporting |

### WiFi TX power

`/config` has a "WiFi TX power" setting (19.5 dBm by default, the ESP32
maximum). If the router keeps dropping the board even with a strong RSSI
(disconnect reasons 3/4/203/209 in the log), lowering it to e.g. 15 dBm
can help: it cuts the current spikes while transmitting, which on a weak
supply or a board with poor antenna matching corrupt what the board sends
while it still hears the router fine. Takes effect after Save & restart.

## Building and flashing

```bash
pio run -e esp32dev -t upload
pio device monitor
```

`platformio.ini` targets a generic `esp32dev` board; change `board` if you're
using a different ESP32 variant.

## First run / configuration

On first boot (no WiFi configured) the device starts an open access point
named `HORMANN-GW-xxxx` (last two MAC bytes). Connect to it and open
`http://192.168.4.1/config` to set your WiFi, MQTT broker and GPIO pins. The
device restarts and joins your network once saved.

All configuration is stored in NVS (`Preferences`) - there is no config file
to edit and no separate firmware build per feature.

### Factory reset

Two ways to clear saved WiFi/MQTT/pin settings and go back to the AP:

- **Web UI**: the "Factory reset" button at the bottom of `/config`.
- **BOOT button**: hold the dev board's BOOT button (GPIO0) for 5 seconds
  while the device is running. Unlike EN, GPIO0 only matters to the
  bootloader at power-up/reset - once running it's a normal input, so the
  hold duration is simply timed in the main loop (`checkFactoryResetButton()`
  in `src/main.cpp`), no reboot gymnastics needed. The serial log shows
  `BOOT button held - keep holding 5s for factory reset` while timing.

## MQTT

Topics live under `hormann/<device_id>/`:

| Topic | Direction | Content |
|---|---|---|
| `availability` | out | `online` / `offline` (LWT, retained) |
| `state` | out | JSON: `doorState`, `light`, `venting`, `error`, `prewarn`, `optionRelay`, `valid`, `busAgeMs` (retained) |
| `command` | in | `OPEN`, `CLOSE`, `STOP` (cover-style, `STOP` maps to Impulse) |
| `command/light` | in | `ON`, `OFF`, `TOGGLE` |
| `command/vent` | in | any payload triggers the vent position |
| `command/impulse` | in | any payload triggers Impulse |
| `command/aux_light` | in | `ON`, `OFF`, `TOGGLE` (only if the area light relay is configured) |

`state` also carries `auxLight` (bool) when the area light relay is
configured; the key is omitted entirely when it isn't.

Home Assistant MQTT discovery (`homeassistant/.../config`) is published once
per connection for a `cover`, a light `switch`, a vent `button`, an error
`binary_sensor`, and - only if its GPIO is set - an area light `switch`.

## HTTP API

- `GET /api/status` - JSON door state (superset of the MQTT `state` topic:
  also includes `wifiApMode`, `mqttConnected` and `wifiRssi` (dBm, 0 in AP
  mode) for diagnosing connectivity without a serial monitor).
- `POST /api/command` - JSON body `{"action": "open"}` or form field
  `action=open`. Valid actions: `open`, `close`, `stop` (alias for
  `impulse`), `impulse`, `toggle_light`, `vent`, `emergency_stop`,
  `aux_light_on`, `aux_light_off`, `aux_light_toggle`.
- `GET /` - status page with control buttons.
- `GET /config` / `POST /config` - configuration form.
- `GET /update` / `POST /update` - firmware update page / upload endpoint.
- `GET /logs` - plain-text snapshot of the in-RAM log buffer.

## Remote logging (no USB required)

Every log line (boot sequence, WiFi/MQTT/bus events, OTA progress) goes
through a small RAM ring buffer (8KB) instead of straight to `Serial`, so it
stays available after flashing over the air, when there's no serial monitor
to attach:

- **`GET /logs`** - a point-in-time text snapshot of the buffer. Good for a
  quick look, but you have to reload to see anything new.
- **Telnet, port 23** - connect with any telnet client (`telnet <ip> 23`,
  or PuTTY in raw/telnet mode) to get the same backlog immediately, followed
  by a live stream of every new line as it's logged - the closest thing to
  `pio device monitor` without a cable. Up to 2 telnet clients at a time; a
  3rd connection attempt is dropped.

The buffer is still mirrored to the physical `Serial` port as before, so a
USB connection keeps working exactly the same.

## Firmware update over the web

`/update` accepts a `.bin` built for this board (`pio run -e esp32dev`, then
upload `.pio/build/esp32dev/firmware.bin`) via a plain HTML file upload -
flashes it to the inactive OTA partition using the ESP32 `Update` library and
restarts automatically once it finishes. The default partition scheme for
`esp32dev` already has two OTA app slots, so no `partitions.csv` changes are
needed.

Set an **OTA password** in `/config` (HTTP Basic Auth, user `admin`) before
relying on this - it's empty by default, and the AP fallback mode has no
WiFi password at all, so anyone in range could otherwise flash arbitrary
firmware. The device logs a warning on every boot while it's unset.

## Compatibility

Tested protocol documentation covers Supramatic/ProMatic E3/P3 and
LineaMatic P. If your drive's UAP1-style connector uses RS485 at 19200 8N1
and the bus addresses above respond to a scan, it's very likely compatible;
drives on the newer HCP2/Modbus bus are not.
