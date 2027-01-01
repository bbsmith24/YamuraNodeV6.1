# YamuraNode_AD — Teensy 4.0 / 4.1

This workspace contains a PlatformIO project for the Teensy 4.0 or 4.1 for the YamuraLog A2D+Digital node.

Quick start (PlatformIO):

1. Install PlatformIO (VS Code extension) or use `platformio` CLI.
2. From this folder open the project in VS Code.
3. Build and upload to a connected Teensy 4.0:

```bash
platformio run -e teensy40 --target upload
```

For the base board stack (Teensy 4.1, `hardware/YamuraADDaughter_T41`), use `-e teensy41` instead.

## Ports

8 ports, port n on pin 14 + n (A0-A7). Each port is off, analog or digital (input with pull-up). The
built-in default is ports 0-3 digital, 4-7 analog, sampled every 10 ms (100 Hz).

## Configuration from the hub

The port modes and sample rate come from an `[ad0]` ... `[ad15]` section in the hub's `config.ini` (node n
= CAN id 0x30 + n; see `config.ini.sample` in YamuraHubV6.1):

```ini
[ad0]
rate_ms=10
A0=digital, Brake Light
A4=analog, Throttle, %, 0, 1023, 0, 100
```

Only the mode (the first field) is used by the node; the name, units and scaling are for YamuraView. Ports
that aren't listed are off.

1. Every 5 s the node sends a **hello** on `0x700 + node id` (0x730 for node 0): firmware version, the CRC of
   the configuration it runs, and whether that came from flash or the built-in default.
2. If the CRC differs from `config.ini`, the hub sends the **configuration** on `0x600 + node id`: rate,
   8 port modes and their CRC. It doesn't while logging.
3. The node checks the CRC and the values, applies them (the sample timer stops for a moment), saves them
   in EEPROM and answers with a hello carrying the new CRC.

A node with no section in `config.ini`, or with no hub, keeps what it has. The configuration in EEPROM (the
Teensy emulates EEPROM in flash) survives power cycles and firmware uploads; a blank or failed EEPROM check
means the built-in default. The 15-second program-button restore wipes it.

Message layouts: `Node_Hello_Structure` and `AD_Config_Message` in `YamuraLog_Common`; `static_assert`s there
fail the build if a field moves from where the hub reads or writes it. With `VERBOSE` defined, the node prints
where its configuration came from and each change; the hub prints each configuration it sends.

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
