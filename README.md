# YamuraNodeV6.1
Visual Studio Code projects for YamuraLog nodes

Repository: https://github.com/bbsmith24/YamuraNodeV6.1

All nodes are PlatformIO projects for the Teensy 4.0:

| Project | Node | CAN ids |
|---|---|---|
| YamuraNode_AD | A2D + digital inputs | 0x30-0x3F |
| YamuraNode_Accel | IMU (accel + gyro) | 0x40 |
| YamuraNode_GPS | u-blox GPS | 0x50 |
| YamuraNode_GPSRTK | u-blox ZED-F9P RTK GPS (no CAN yet) | 0x50 (planned) |
| YamuraNode_IRTire | MLX90621 IR tire temperature | 0x60-0x6F |
| YamuraNode_Speed | Wheel speed | 0x80-0x8F |
| YamuraNode_RPM | Engine RPM (tach via optocoupler) + shift light | 0x90 |
| YamuraNode_OBDII | Hardwired OBD-II on the car's CAN bus (framework) | 0xA0-0xA1 |
| YamuraNode_BT | Bluetooth: OBD-II dongle + BLE TPMS sensors (Teensy + ESP32, framework) | 0xB0-0xB2 |
| YamuraNode_Analyze | CAN bus analyzer (serial monitor of all node messages) | listens to all |

YamuraLog_Common holds the message structures shared by all nodes.

## CAN FD pins on a custom PCB

The nodes talk CAN FD on **CAN3**, the only one of the i.MX RT1062's three CAN controllers that does CAN FD
(CAN1 and CAN2 are classic CAN only). On the Teensy 4.0, CAN3 comes out only on **pins 30 (CRX3) and 31 (CTX3)**,
and those are **copper pads on the bottom of the board**, not edge through-holes. They can't be moved:
FlexCAN_T4FD only runs CAN3 on 30/31, and as far as I know the chip's other CAN3 pin option isn't wired to any
Teensy pin. CAN1 (pins 22/23) and CAN2 (pins 0/1) are on edge pins, but can't join the hub's CAN FD bus.

Ways to reach pads 30/31 from a carrier PCB, best first:

1. **Solder the Teensy flat onto the PCB.** Put pads under the Teensy's bottom pads, each with a plated via through
   the middle. Solder the edge pins as usual, then heat each via from the back and feed in solder; it flows up and
   joins the pad. Solder paste and reflow also works. Solid and low-profile, but the Teensy isn't removable afterward.
2. **Spring pins on the PCB, Teensy on header sockets** (e.g. Mill-Max spring-loaded pins under pads 30/31). The
   Teensy stays removable, but the pin height must match the header stack and the contact pressure is light. In a
   car, strap the Teensy down or add a standoff so vibration can't lift it.
3. **Short wires from the pads to through-holes.** Fine for prototypes and bench nodes, not for anything that sees
   vibration.
4. **Use a Teensy 4.1.** On the 4.1, pins 30/31 are ordinary edge through-holes (the hub board uses one, on the
   YamuraHubV6.1 `teensy41` branch). See below.

Put the CAN FD transceiver right next to pads 30/31 so the traces are short.

**Plan (decided 2026-12-03):** the first custom node boards use a **socketed Teensy 4.1**, so it can be pulled for
reflashing. The A2D node will probably always use a 4.1, for its extra analog inputs. The PlatformIO projects still
target the Teensy 4.0 (`teensy40`): the bench nodes and existing node boxes use 4.0s. Add a 4.1 build target when
the first 4.1 board is built.

### Teensy 4.1 instead of 4.0?

No speed difference: same i.MX RT1062 at 600 MHz, same 1 MB of RAM, same CAN FD controller. A 4.1 node would run
exactly like a 4.0 node. What the 4.1 adds:

| | Teensy 4.0 | Teensy 4.1 |
|---|---|---|
| CAN FD (CAN3, pins 30/31) | bottom pads | edge through-holes |
| Flash | 2 MB | 8 MB |
| Pins / analog inputs / serial ports | 40 / 14 / 7 | 55 / 18 / 8 |
| Extras | | SD card slot, Ethernet, USB host, pads for extra RAM (PSRAM) |
| Size | 36 x 18 mm | 61 x 18 mm |

For the nodes, the only extras that matter are CAN on edge pins and, for an A2D node, more analog inputs. A 4.1
costs more and is longer. Use option 1 for nodes that are built once and left alone; use a 4.1 if you want to be
able to swap Teensys.

## Other boards with CAN FD (notes, 2026-12-04)

No other board is a drop-in replacement: the node framework uses Teensy-only libraries (FlexCAN_T4FD and the
Teensy core). Switching means rewriting the CAN layer and re-checking each node's peripherals.

| Board | Chip / speed | CAN FD ports | Notes |
|---|---|---|---|
| STM32 Nucleo-H723ZG / H743ZI2, WeAct H7 core boards | STM32H7, Cortex-M7 at 480-550 MHz | 2-3 | Closest to Teensy speed. Many pins, good ADCs (16-bit on the H7). Nucleo about $30, WeAct about $15-25 |
| STM32 Nucleo-G474RE, WeAct G474 core board | STM32G4, Cortex-M4F at 170 MHz | 3 | Plenty for a sensor node. Five fast 12-bit ADCs, better analog than the Teensy. About $10-20 |
| STM32 Nucleo-G0B1RE | STM32G0, Cortex-M0+ at 64 MHz | 2 | Cheap; fine for simple nodes (RPM, digital inputs) |
| Adafruit Feather M4 CAN Express | SAME51, Cortex-M4F at 120 MHz | 1 | Transceiver on the board, fewer pins. Not sure the Arduino library supports FD mode; check first |
| Microchip SAMC21 Xplained Pro | SAMC21, Cortex-M0+ at 48 MHz | 2 | Runs at 5 V; slow |
| NXP S32K144 EVB | S32K1, Cortex-M4F at 80-112 MHz | 1 or more | Automotive-grade parts, heavy vendor toolchain |
| NXP MIMXRT1060-EVK / RT1170-EVK | i.MX RT (the Teensy's chip family; RT1170 at 1 GHz) | 1-3 | Same silicon as the Teensy, but big, expensive evaluation boards with no Arduino-style core |

**No CAN FD:** every ESP32 variant (classic CAN only), Raspberry Pi Pico / Pico 2 (no CAN controller), and the
Arduino UNO R4 (classic CAN only). Any of them can get CAN FD from an external MCP2518FD controller on SPI, at
the cost of an extra chip, SPI latency and an interrupt line.

**Compared with the Teensy:**
- **Speed:** only the STM32H7 and NXP i.MX RT boards match 600 MHz. The nodes don't need it; a G4 is plenty for
  A/D, IMU, GPS, RPM and speed nodes.
- **Analog:** the STM32G4 and H7 ADCs are better than the Teensy 4's, which matters for the A2D node.
- **Software:** the Teensy's real advantage. PlatformIO supports the STM32 boards through stm32duino, but there's
  no CAN FD library as easy as FlexCAN_T4FD; CAN FD would likely go through ST's HAL drivers directly.
- **Size:** WeAct core boards are Teensy-sized and much cheaper. Nucleo boards are big: fine on the bench, but a
  core board or the bare chip suits a custom PCB better.

**Recommendation:** stay with the Teensy; the framework is done and works. For a second platform later, the
STM32G474 (three CAN FD ports, better analog, low cost), with the STM32H723 if a node ever needs Teensy-class
processing. To try it, port one simple node (RPM, say) to a G474 board and run it alongside the Teensy nodes on
the same bus.
