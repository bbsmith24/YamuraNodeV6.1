# YamuraNode_Analyze — Teensy 4.1 CAN FD bus analyzer

PlatformIO project for the YamuraLog CAN bus analyzer, converted from the CAN_Sniffer Arduino
sketch in YamuraLogV6. It listens to every YamuraLog CAN id and prints the message types you
pick from a serial menu.

Quick start (PlatformIO):

1. Install PlatformIO (VS Code extension) or use `platformio` CLI.
2. From this folder open the project in VS Code.
3. Build and upload to a connected Teensy 4.1, then open the serial monitor (115200):

```bash
platformio run -e teensy41 --target upload
```

```bash
platformio device monitor
```

Serial menu: H hub, D A/D, i/I IMU, g/G GPS, T IR tire, W wheel speed, S shock, R RPM, X CAN,
C node configuration, A all, U unformatted, E bus status, L listen-only on/off, B send a heartbeat,
M menu (all off).

## Bus status (E)

Once a second:

```
123456	Bus	142 frames/s	load 3.4% (3.9% max stuffing)	listen-only	error active (OK)	synced	RX err 0	TX err 0	FD RX err 0	FD TX err 0	errors/s: none
```

- **load**: the share of the last second the bus was carrying frames. Each received frame's time
  is worked out from its format (classic or FD, bit rate switch, 11 or 29-bit id) and length at
  the configured arbitration and data rates, from start of frame through the intermission.
  Stuff bits depend on the data, so the first figure has none and the second has the most a
  frame could have; the real load is between them.
- Error frames, overload frames and frames the analyzer lost (see `OVERRUN`) aren't counted, so
  with errors on the bus the real load is higher.
- In normal mode (L off) the analyzer's own heartbeat (B) isn't counted either.
- A common rule of thumb is to keep the load under about 70%: above that, the lowest-priority
  (highest id) frames wait noticeably for the bus. Raising the CAN FD data rate (`FD_BAUD`)
  shortens the long FD frames most.

Notes:
- `FlexCAN_T4` is declared in `platformio.ini`; `TimeLib` and `USBHost_t36` come with the Teensy platform.
- Shared message structures come from `../YamuraLog_Common/src/YamuraLog_Structures.h`.
- IMU messages show gyro rates too when the node sends the 28-byte accel + gyro message.
