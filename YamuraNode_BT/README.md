# YamuraNode_BT — Teensy 4.0 + ESP32 Bluetooth node

Reads Bluetooth devices in the car and sends their data to the hub on CAN FD:
- **OBD-II** through an ELM327-compatible dongle (Kiwi and similar), over Bluetooth Classic or BLE
- **TPMS** from BLE tire pressure sensors, by listening to their advertisements (no pairing)

**Status: framework.** Both projects build, but nothing has run on hardware yet. The TPMS decoder has no
sensor formats yet (see *TPMS*). The hub logs 0xB0-0xB2 and YamuraView reads them (see *Done elsewhere*).

```
 OBD dongle ───BT/BLE──┐
 TPMS sensors ───BLE───┤   ESP32 ──Serial2 921600──> Teensy 4.0 ──CAN FD──> Hub
                           (Bluetooth)               (hub time, YamuraLog structures)
```

| Folder | What |
|---|---|
| `src/`, `include/config.h`, `platformio.ini` | Teensy 4.0: CAN FD node, configuration |
| `esp32/` | ESP32 Bluetooth firmware (its own PlatformIO project) |
| `common/BT_Link.h` | serial protocol between the two, used by both projects |

## Why two processors

- **The Teensy keeps the node framework:** CAN FD, `YamuraLog_Common`, and the hub heartbeat (0x10) for hub
  time. The ESP32's CAN controller is CAN 2.0 only, so it can't talk to the hub directly.
- **The ESP32 has both Bluetooth kinds.** It must be the original ESP32 (WROOM-32E, or **WROOM-32UE** with an
  external antenna, recommended in a car): many OBD dongles are Bluetooth Classic, TPMS sensors are BLE, and the
  ESP32-S3/C3/C6 and nRF52 are BLE-only.
- The ESP32 firmware uses the core's Bluedroid BLE library, not NimBLE: NimBLE can't run alongside
  `BluetoothSerial` (Classic).

## CAN messages

Defined in `YamuraLog_Common/src/YamuraLog_Structures.h`. One BT node per car; the low nibble of the ID is the
record type. All are 12 bytes and start with the hub-time timestamp (ms).

| ID | Record | Contents |
|---|---|---|
| 0xB0 | OBD reading | mode, PID, byte count, raw data A-D. The viewer applies the PID's formula, e.g. RPM = (256A + B) / 4 |
| 0xB1 | TPMS reading | wheel (FL/FR/RL/RR), flags, pressure (0.1 kPa), temperature (0.1 °C), battery %, RSSI |
| 0xB2 | Link status, once a second | OBD state (off / searching / init / polling / no reply), OBD RSSI, wheels heard in the last 60 s, ESP32 alive, OBD requests and replies in the last second |

Timestamps are the time each reading reached the ESP32: the ESP32 sends the reading's age with it, and the Teensy
subtracts it.

## Wiring

| Teensy 4.0 | ESP32 | |
|---|---|---|
| 8 (TX2) | GPIO16 (RX2) | link, 921600 baud |
| 7 (RX2) | GPIO17 (TX2) | link |
| 2 | EN | reset: the Teensy pulls it low for 50 ms at start-up, otherwise leaves it as an input |
| GND | GND | |

Power the ESP32 from its own 3.3 V regulator: it draws 150-300 mA peaks with Bluetooth running, more than the
Teensy's 3.3 V output should supply. CAN FD transceiver and 12 V input as on the other nodes.

On a bare WROOM module (no DevKit), the board needs what a DevKit has: 10 kΩ pull-up and 1 µF to GND on EN
(Espressif's reference circuit; the Teensy only pulls EN low), and a programming header for UART0 (see
*Building and flashing*). GPIO0 has an internal pull-up, so the ESP32 boots normally with GPIO0 unconnected.

## Configuration

`include/config.h` on the Teensy. The Teensy sends it to the ESP32 every time the ESP32 starts:
- **OBD dongle:** `OBD_TRANSPORT` (`LINK_OBD_NONE`, `LINK_OBD_CLASSIC` or `LINK_OBD_BLE`), name or MAC, and for
  BLE the serial service and characteristic UUIDs (look the dongle up in nRF Connect).
- **PIDs:** mode, PID and interval. Each request takes about 30-60 ms through the dongle and the car, so the total
  across all PIDs is about 15-30 requests a second.
- **TPMS sensors:** wheel, decoder format and MAC address.

## OBD-II

The ESP32 runs OBD in its own task: connect, initialize the ELM327 (`ATZ`, `ATE0`, `ATL0`, `ATS0`, `ATH0`,
`ATSP0`, then `0100` to find the car's protocol), then poll whichever PID is most overdue. If the link drops or
the car stops answering (10 requests in a row), it starts over after 5 s. Not done yet: multi-PID requests
(`01 0C 0D 11`, about 3× the rate on most CAN cars).

## TPMS

The ESP32 scans BLE continuously and passively, at 50% duty so the OBD link keeps its share.
- **No sensors configured: discovery mode.** Every advertiser with manufacturer data is printed on the Teensy's
  USB serial (each at most every 5 s): address, RSSI, name and the manufacturer data in hex. Use it to find your
  sensors' addresses.
- **Working out a sensor's format:** list the sensor with `TPMS_FORMAT_LOG_ONLY`, watch its manufacturer data while
  changing the pressure (or use nRF Connect), and find the pressure, temperature and battery bytes. Then add a
  `TPMS_FORMAT_xx` case in `DecodeTpms()` in `esp32/src/Tpms.cpp`. Each brand has its own layout, and some
  app-only sensors are proprietary or encrypted, so check a sensor before buying a set.

## Building and flashing

- **Teensy:** `pio run -e teensy40 -t upload` in this folder.
- **ESP32:** `pio run -t upload` in `esp32/`, over the ESP32's own UART0 (GPIO1 TX, GPIO3 RX). The ESP32's ROM
  bootloader only listens on UART0, so the ESP32 can't be flashed through the Teensy: the link is on GPIO16/17
  (UART2).
  - **DevKit:** plug its USB port in. The DevKit's USB-serial chip and auto-reset do the rest, with the Teensy
    connected or not (the Teensy only ever pulls EN low, never high).
  - **Bare module:** a header with GND, GPIO1 (TX0), GPIO3 (RX0), EN and GPIO0 (power the node while flashing),
    for a USB-serial adapter with DTR/RTS auto-reset (ESP-Prog, or a CP2102/CH340 board with the
    two-transistor circuit). Without auto-reset: hold GPIO0 to GND, pulse EN low, then upload.
  - After flashing, reset the Teensy (or power-cycle the node) so the Teensy resets the ESP32 and sends it the
    configuration. If the ESP32 was reset without the Teensy, the Teensy pushes the configuration when it hears the
    ESP32's hello.
- With `VERBOSE` defined in `src/main.cpp`, the Teensy prints readings and link events on USB serial. ESP32 log
  lines (discovery, OBD connection, errors) are always printed there.

## Done elsewhere

- **Hub (YamuraHubV6.1, `teensy41` branch, 87a3b67):** mailbox 9 receives 0xB0-0xBF and logs 0xB0, 0xB1 and 0xB2
  as 12-byte records, with the CAN id as the record type. Other ids in the range are dropped.
- **YamuraView (f35b5dd, after build 31):** reads the three records. OBD replies are decoded with the mode 01 PID
  table in `YamuraView.Core/ObdPids.cs` (mph, °F, psi); a PID that isn't in the table gets an `OBD-mmpp` channel
  with the raw value, so add a line to the table for any new PID you poll. Channels: `OBD-*`,
  `TPMS-<wheel>-Pressure/Temp/Battery/Alarm`, `BT-OBD-State`, `BT-OBD-Rate`, `BT-TPMS-Seen` and `BT-Alive`.
  The hardwired OBD-II node's 0xA0 readings (78224ad) land in the same `OBD-*` channels.
- **YamuraView channel profiles (055546b, 7a18fc0):** Channels > Channel Setup can rename and rescale any of these
  channels per car, and set its display filter, Strip Chart graph, line width and color.

## Still to do

1. **TPMS decoders** for the sensors you use.
2. **Multi-PID OBD requests.**
3. **Configuration from the hub:** the dongle, PIDs and TPMS sensors are compiled into `include/config.h`. The
   hello/config messages the A2D node uses (0x700 / 0x600 + node id, `NodeConfigCrc` in `YamuraLog_Common`) would
   let the hub's `config.ini` set them, kept in the Teensy's EEPROM and pushed to the ESP32 as now.
4. **Bench tests**, in this order: ESP32 DevKit alone (discovery output) → ESP32 + dongle (ELM327 init and request
   rate) → link to the Teensy (`YamuraNode_Analyze` shows the CAN frames) → hub logging → open the log in
   YamuraView. The hub needs firmware 87a3b67 or later, and YamuraView a build after 31.
