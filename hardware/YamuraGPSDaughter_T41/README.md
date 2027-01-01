# YamuraLog GPS daughter board (rev B)

The GPS node's daughter, stacked on the [base board](../YamuraBase_T41/README.md). It carries the **SparkFun GPS-15193**
breakout, a u-blox ZOE-M8Q receiver with an external antenna.

2 layers, all through-hole, 99.5 x 68 mm: the same outline and holes as the base board (rev C). The breakout plugs into sockets.

Use this node or the GPS-RTK node on a bus, not both: they share CAN id 0x50.

## Connections

| Breakout | Teensy | |
|---|---|---|
| SDA, SCL | 18, 19 | I2C, address 0x42 |
| PPS | 9, through 1 k | one pulse a second. **Not used by the firmware yet** |
| 3V3 | - | the base board's 3.3 V, through R1 |
| GND | - | |
| - | 22 | D2, green: receiving satellites |

- **3.3 V only, never 5 V:** the breakout has no regulator. It uses the base board's 3.3 V regulator. R1, C1 and C2 filter out
  that regulator's switching noise. R1 costs about 0.1 V at 50 mA.
- **I2C pull-ups** (2.2 k) are on the breakout: leave its I2C jumper closed and its SPI jumper open.

## Antenna

The breakout has a tiny U.FL connector, so you need a **U.FL to SMA cable** (100 mm, with a bulkhead SMA for the
box wall) and an **active GPS antenna with an SMA plug**, mounted outside with a clear view of the sky.

- The box drawn on the silkscreen shows where the SMA goes, over the board's DB9 edge. Nothing on the board is in its way.
- Plug the U.FL in once, straight down, and leave it: these connectors only last a few dozen matings.

## Firmware

`YamuraNode_GPS`, environment **`teensy41`** (the default, `teensy40`, is for the older Teensy 4.0 nodes):
`pio run -e teensy41 -t upload`. It compiles; it hasn't been run on this board.

## Assembly

1. Solder male pins to the **underside** of the breakout, so it plugs in with its parts facing up.
2. Fix its two holes with 11 mm M3 standoffs (nylon). They're a snug fit for M3.
3. Fit the antenna cable to the breakout before the lid goes on.

## Box

About **105 x 69 x 50 mm inside** (length x width x height) for both boards, on 18 mm standoffs. The antenna hole can be in the
same place as the GPS-RTK box's, so one box design suits both: in the DB9 wall, centred **27.9 mm** from the boards' left edge and
about **44 mm** above the floor. Drill it to suit the SMA (usually 6.5 mm). Heights are estimates.

## Order as well as the BOM

[YamuraGPSDaughter_full_BOM.csv](YamuraGPSDaughter_full_BOM.csv) is the complete list. `fab/` has the gerbers and KiCad's own
parts list.

## Check before ordering

1. The footprint comes from SparkFun's own board file. Print the board at 1:1 and lay your breakout on it.
2. The SAM-M8Q versions (GPS-15210, GPS-30018) have a built-in antenna and don't fit this footprint.

## Regenerating

`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, `gen/check_board.py` (traces every
connection in the finished board), ERC and DRC. It discards hand edits made in KiCad. STEP model:
`../step/YamuraGPSDaughter_T41.step`.

## Check results (rev B)

- **ERC:** 0. **DRC with schematic parity:** 0 errors, 0 warnings, 0 unconnected pads, 0 mismatches.
- The header, its signals and the mounting holes line up with base board rev C.
- Rev B only removes the status LED. The Teensy's own LED, also on pin 13, shows the node's status; it can only be seen with the box open.
- Not built or tested.
