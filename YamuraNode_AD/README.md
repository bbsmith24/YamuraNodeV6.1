# YamuraNode_AD — Teensy 4.0 port

This workspace contains a Teensy 4.0-ready PlatformIO project for the YamuraLog A2D+Digital node.

Quick start (PlatformIO):

1. Install PlatformIO (VS Code extension) or use `platformio` CLI.
2. From this folder open the project in VS Code.
3. Build and upload to a connected Teensy 4.0:

```bash
platformio run -e teensy40 --target upload
```

## Ports

8 ports, port n on pin 14 + n (A0-A7). Each port is off, analog or digital (input with pull-up). For now
`SetupChannels()` sets ports 0-3 digital and 4-7 analog; the plan is for the hub to send each node its port
modes from `config.ini`.

## CAN message (0x30-0x3F, low nibble = node number)

```
timestamp (4) | analog mask (1) | digital mask (1) | digital bits (1) | analog values (2 bytes each)
```

Bit n of each mask, and of the digital bits, is port n. Analog values (raw ADC counts) follow in port order, one
per bit set in the analog mask, so the message is 7 + 2 × (analog ports) bytes: 15 with the default 4 analog
ports. The CAN FD frame is padded up to the next valid length (8, 12, 16, 20, 24). Layout:
`AD_Mask_Data` in `YamuraLog_Common`.

The hub logs it as a length-prefixed record (`0xE0`, CAN id, length, payload), and YamuraView names the channels
`AD<node>-A<port>` and `AD<node>-D<port>`.

**Flash nodes and hub together.** This replaces the fixed 21-byte message (`AD_v2`, all 8 analog values plus a
digital byte). A hub with mask-message firmware misreads an old node's message, and an old hub logs a new node's
message as an old fixed record. YamuraView still reads logs with the old records (channels `D_n` / `A2D_n`).

Notes:
- The project depends on the `FlexCAN_T4` library by tonton81 (declared in `platformio.ini`).
- Alternatively, you can use the Arduino + Teensyduino toolchain; copy `src/main.cpp` into an Arduino sketch and install `FlexCAN_T4` in the Arduino IDE.
