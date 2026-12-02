# YamuraNode_OBDII — Teensy 4.0 hardwired OBD-II node

Polls OBD-II data straight from the car's CAN bus through the OBD-II connector, and sends it to the hub on CAN
FD. No dongle and no Bluetooth: about 50-150 requests a second, against 15-30 through a Bluetooth dongle
(`YamuraNode_BT`).

**Status: framework.** It builds, but nothing has run on a car yet. The hub logs 0xA0-0xA1 and YamuraView reads
them (see *Done elsewhere*).

```
 OBD-II connector ──CAN 500k──> transceiver ──> Teensy 4.0 CAN1        CAN3 ──CAN FD──> Hub
 (pins 6, 14, 4/5)                              (OBD requests/replies)   (0xA0, 0xA1)
```

Works with cars that use CAN for OBD-II: every car sold in the US from 2008, and many from about 2004. Older
protocols (J1850, ISO 9141, KWP2000 on the K-line) aren't supported.

## CAN messages

Defined in `YamuraLog_Common/src/YamuraLog_Structures.h`. 0xA0 is the "CAN" node type every node already
reserved; one per car, the low nibble is the record type. Both are 12 bytes and start with the hub-time timestamp
(ms).

| ID | Record | Contents |
|---|---|---|
| 0xA0 | OBD reading | mode, PID, byte count, raw data A-D, responding ECU (0 = engine). Same layout as the Bluetooth node's 0xB0, so YamuraView can use the same PID table |
| 0xA1 | Status, once a second | state (starting / polling / car not answering), configured PIDs the car supports, requests, replies, send failures |

## Wiring

| Teensy 4.0 | Transceiver | OBD-II connector |
|---|---|---|
| 22 (CTX1) | TXD | |
| 23 (CRX1) | RXD | |
| 3.3 V, GND | VCC, GND | |
| | CANH | pin 6 |
| | CANL | pin 14 |
| GND | | pin 4 (chassis) / 5 (signal ground) |

- Use a 3.3 V CAN transceiver (SN65HVD230 or similar), a second one besides the YamuraLog CAN FD transceiver
  on CAN3.
- **No terminating resistor** on the car side - the car's bus is already terminated at both ends.
- Power the node from the YamuraLog bus as usual. Don't take power from OBD pin 16 as well, but do connect
  the grounds.

## Configuration

`include/config.h`:
- **`OBD_BITRATE`:** 500000 for nearly every car, 250000 for a few.
- **`OBD_REQUEST_ID`:** `0x7E0` asks only the engine ECU, one reply per request (fastest). `0x7DF` asks every
  ECU, and the transmission and others may answer too.
- **PIDs:** PID and interval. At start-up the node asks the car for its supported PIDs (0x00, 0x20, 0x40,
  0x60) and drops configured PIDs the car doesn't have.

## How it works

1. **Start-up:** request the supported-PID bitmaps. No reply means the ignition is off, the bit rate is wrong,
   or it isn't connected; the state is "car not answering" and it tries again every 2 s.
2. **Polling:** one request in flight at a time, to whichever PID is most overdue. Each reply goes to the hub
   as a 0xA0 record. A request with no reply within 50 ms is dropped.
3. **Car stops answering:** after 10 requests in a row without a reply (ignition off), back to step 1.

On the car's bus it only ever sends OBD requests (ISO-TP single frames to `OBD_REQUEST_ID`). Everything else
on the bus is filtered out in hardware.

With `VERBOSE` defined in `src/main.cpp`, it prints the supported PIDs, skipped PIDs and once-a-second counts on
USB serial. `EXTRA_VERBOSE` adds every reply with its round-trip time.

## Done elsewhere

- **Hub (YamuraHubV6.1, `teensy41` branch, caf02a1):** `CAN_CANMessage()` (mailbox 8, 0xA0-0xAF) logs 0xA0 and
  0xA1 as 12-byte records, with the CAN id as the record type. Other ids in the range are dropped.
- **YamuraView (78224ad, after build 31):** 0xA0 is read like the Bluetooth node's 0xB0 - same layout, same PID
  table in `YamuraView.Core/ObdPids.cs`, same `OBD-*` channels (mph, °F, psi). 0xA1 gives `OBD-State`, `OBD-Rate`
  and `OBD-SendFail`. A channel profile (Channels > Channel Setup) can rename or rescale any of them.

## Still to do

1. **Multi-PID requests** (`01 0C 0D 11 ...`, up to 6 PIDs per request): faster, but the reply is a multi-frame
   ISO-TP message, which needs flow control.
2. **Broadcast frames:** many cars broadcast RPM, wheel speeds, steering angle and brake pressure on the bus
   continuously, faster than OBD polling. Their ids and formats are model-specific; a list of ids to log raw
   would add them. Logged as length-prefixed `0xE0` records, any frame length works and a viewer that doesn't
   decode them skips them safely.
3. **PID list from the hub:** the PIDs and intervals are compiled in (`include/config.h`). The hello/config
   messages the A2D node uses (0x700 / 0x600 + node id, `NodeConfigCrc`) would let the hub's `config.ini` set them,
   kept in EEPROM.
4. **Car test:** `VERBOSE` on, check the supported PIDs and the request rate, then `YamuraNode_Analyze` for the
   CAN FD frames, then open the log in YamuraView. The hub needs firmware caf02a1 or later, and YamuraView a build
   after 31.
