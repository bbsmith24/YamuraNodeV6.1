# YamuraNode_Speed — Teensy 4.0 port

PlatformIO project for the YamuraLog wheel speed node, converted from the
Arduino sketch in YamuraLogV6.

Quick start (PlatformIO):

1. Install PlatformIO (VS Code extension) or use `platformio` CLI.
2. From this folder open the project in VS Code.
3. Build and upload to a connected Teensy 4.0:

```bash
platformio run -e teensy40 --target upload
```

For the base board stack (Teensy 4.1, `hardware/YamuraSpeedDaughter_T41`), use `-e teensy41` instead.

Notes:
- Libraries are declared in `platformio.ini` (`FlexCAN_T4` by tonton81, plus any sensor libraries).
- Shared message structures come from `../YamuraLog_Common/src/YamuraLog_Structures.h`.
- Wheel speed sensors on pins 5-8 (rising edge interrupts); no add-on devices.
- Each message holds the time since that wheel's previous pulse, in microseconds, with the top bit set to say so
  (`SPEED_PERIOD_US`). Older firmware sent milliseconds. The hub logs both; the viewer needs a version that knows the bit
  (after 1.0.40), or it shows about 0 mph.
- When pulses stop, the node sends a falling speed each time the wait doubles, then 0 after 1 second. It repeats the 0 once a second.
- CAN ids 0x80-0x8F, selected in bands of 4 by jumpers on pins 1-3.
