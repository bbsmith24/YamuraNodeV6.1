# YamuraLog GPS-RTK daughter board (rev A)

The RTK GPS node's daughter, stacked on the [base board](../YamuraBase_T41/README.md). It carries a **SparkFun GPS-RTK-SMA
breakout** (u-blox ZED-F9P, GPS-16481) and a **Seeed XIAO ESP32-S3**, the WiFi bridge that fetches RTK corrections
through a phone's hotspot.

2 layers, all through-hole, 99.5 x 68 mm: the same outline and holes as the base board (rev C). Both modules plug into sockets.

## Connections

Teensy pins match the `YamuraNode_GPSRTK` firmware. Every UART line and PPS has 1 k in series, because one board can be powered
from its USB while the others aren't.

| From | To | Use |
|---|---|---|
| GPS SDA, SCL | Teensy 18, 19 | receiver data and settings |
| XIAO D3 | GPS RX2 | corrections (RTCM3), 57,600 baud |
| GPS TX2 | XIAO D4 | position for the correction service (GGA) |
| XIAO D5 | Teensy 7 (RX2) | bridge status, 115,200 baud |
| Teensy 8 (TX2) | XIAO D10 | settings from the hub |
| GPS PPS | Teensy 9 | one pulse a second. **Not used by the firmware yet** |
| Teensy 13 | D3, green LED | on: 3D fix |
| Teensy 22 | D4, yellow LED | blinking: RTK float, on: RTK fixed |

- **Power:** each module gets the node's 5 V through its own Schottky diode (D1, D2) and makes its own 3.3 V. The diodes stop
  5 V from a USB cable in either module getting back into the node; Seeed requires one on the XIAO's 5V pin. The modules'
  3V3 pins are outputs and aren't connected.
- **I2C pull-ups** are on the breakout (2.2 k): leave its I2C jumper closed and its DSEL jumper open.

## The XIAO

The bridge firmware (`YamuraNode_GPSRTK/esp32`) has a build for it: `pio run -e xiao_s3 -t upload`. It compiles but hasn't
been run on a XIAO yet. Its pins:

| Firmware name | DevKit | XIAO pad | ESP32-S3 GPIO |
|---|---|---|---|
| `F9P_TX_PIN` (to GPS RX2) | 17 | D3 | 4 |
| `F9P_RX_PIN` (from GPS TX2) | 16 | D4 | 5 |
| `TEENSY_TX_PIN` (to Teensy 7) | 26 | D5 | 6 |
| `TEENSY_RX_PIN` (from Teensy 8) | 25 | D10 | 9 |
| `LED_PIN` | 2 | on the module | 21, on when low |

The XIAO ESP32-C3 and -C6 have the same pad layout and these pads are safe on them too, but their GPIO numbers differ, so they
would need their own build.

- **Antenna:** the S3 has no antenna of its own. Fit the one that comes with it, and stick it to a plastic part of the box, away
  from the GPS antenna lead. A metal box needs an external WiFi antenna.
- **USB** faces the same side as the Teensy's. It's too close to a wall to plug in with the boards in the box.

## Assembly

1. Solder the male pin strips to the **undersides** of both modules, so they plug in with their parts facing up.
2. **Support the breakout at its four holes** with 11 mm M3 standoffs (nylon is safest near its parts). Tightening an antenna plug
   twists the connector, and the pins alone shouldn't take that.
3. The breakout goes in with its antenna connector over the board edge; the XIAO with its USB at the opposite edge.

## Box

About **105 x 69 x 50 mm inside** (length x width x height), for both boards. Openings, as heights above the inside floor with
18 mm standoffs under the base board, all in the **bottom** wall (the DB9 side):

| Opening | Height | Across, from the boards' left edge |
|---|---|---|
| microSD slot | about 4-5.5 mm | see the base board |
| Two DB9s | about 5.5-18 mm | see the base board |
| Antenna connector | centre at about 44 mm | centre at 27.9 mm |

- The antenna connector reaches 7.7 mm past the board edge, about 5 mm outside a 2 mm wall. **Make its hole about 11 mm**, so the
  cable's nut passes through and tightens fully.
- Since it stands out on the same side as the DB9s, the stack goes in at an angle, or the box splits along that wall.
- Part heights are estimates: measure real modules before cutting.

Use an L1/L2 GNSS antenna with a metal ground plane at least 10 cm across, outside, with a clear view of the sky.

## Order as well as the BOM

[YamuraGPSRTKDaughter_full_BOM.csv](YamuraGPSRTKDaughter_full_BOM.csv) is the complete list, including sockets and hardware.
`fab/` has the gerbers and KiCad's own parts list.

## Check before ordering

1. **Your breakout is the -SMA version (GPS-16481)** and its pins match the labels on the board. The footprint comes from SparkFun's
   dimension drawing. The u.FL version (GPS-15136) wasn't checked.
2. Print the board at 1:1 and lay both modules on it.
3. The daughter's underside clears the base's front parts at 11 mm: trim the leads.

## Regenerating

`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, `gen/check_board.py` (traces every
connection in the finished board), ERC and DRC. It discards hand edits made in KiCad. STEP model:
`../step/YamuraGPSRTKDaughter_T41.step`, with box-shaped stand-ins for the modules.

## Check results (rev A)

- **ERC:** 0. **DRC with schematic parity:** 0 errors, 0 warnings, 0 unconnected pads, 0 mismatches.
- The header, its signals and the mounting holes line up with base board rev C.
- Not built or tested.
