# YamuraNode_Accel — Teensy 4.0 / 4.1 port

PlatformIO project for the YamuraLog IMU (accel + gyro) node, converted from the
Arduino sketch in YamuraLogV6.

Quick start (PlatformIO):

1. Install PlatformIO (VS Code extension) or use `platformio` CLI.
2. From this folder open the project in VS Code.
3. Build and upload to the connected Teensy:

```bash
platformio run -e teensy40 --target upload              # MPU6050
platformio run -e teensy40_ism330dhcx --target upload   # ISM330DHCX
platformio run -e teensy41_ism330dhcx --target upload   # ISM330DHCX on a Teensy 4.1 (IMU daughter board)
```

Notes:
- Libraries are declared in `platformio.ini` (`FlexCAN_T4` by tonton81, plus any sensor libraries).
- Shared message structures come from `../YamuraLog_Common/src/YamuraLog_Structures.h`.
- The IMU is on I2C (SDA 18, SCL 19), ±4 g and ±500 deg/s, and is picked by the build:

  | Build | IMU | Low-pass filter (accel / gyro) |
  |---|---|---|
  | `teensy40` | MPU6050 (Adafruit MPU6050 library) | 44 / 42 Hz |
  | `teensy40_ism330dhcx`, `teensy41_ism330dhcx` | ISM330DHCX: Adafruit 4502 or SparkFun SEN-19895, at I2C address 0x6A or 0x6B (driver in `src/ISM330DHCX.h`) | 42 / 48 Hz |

- The filters keep vibration faster than the 100 Hz messages can show from appearing as slow movement.
- With the wrong build for the sensor, the USB serial port says it's not found every 5 seconds and nothing is sent.
- Mount a new sensor with its X, Y and Z arrows pointing the same way as the old one's.
- `teensy41_ism330dhcx` is for the [IMU daughter board](../hardware/YamuraIMUDaughter_T41/README.md) on the base board.
- The ISM330DHCX builds compile but haven't been run on hardware yet.
- The LSM9DS1 code path is kept
  behind `#define LSM9DS1`; to use it, add `sparkfun/SparkFun LSM9DS1 IMU` to `lib_deps`.
- Sends accel (g) + gyro (deg/s) as one 28-byte message on CAN id 0x40 at 100 Hz.
