# YamuraLog IMU daughter board (rev B)

The IMU node's daughter, stacked on the [base board](../YamuraBase_T41/README.md). It carries the **Adafruit 4502**
breakout: an ISM330DHCX accelerometer and gyro.

2 layers, all through-hole, 99.5 x 68 mm: the same outline and holes as the base board (rev C).

## Axes

The arrows on the silkscreen are the sensor's own axes, the same as those printed on the breakout. With the lid side facing you:

| Axis | Direction on the board |
|---|---|
| +X | toward the 50-pin header |
| +Y | toward the Teensy's USB side, away from the DB9s |
| +Z | up, out of the board toward the lid |

- At rest and level, Z reads about +1 g. Accelerating along an arrow reads positive.
- Gyro: turning counter-clockwise, seen with that axis's arrow pointing at you, reads positive.
- **In the car:** lid up, with the arrows square to the car. With the DB9s facing the rear, +Y is forward and +X is right.
- Copy the arrows onto the box lid: you can't see these once it's closed.

## Connections

| Breakout | Teensy | |
|---|---|---|
| SDA, SCL | 18, 19 | I2C, 400 kHz, address 0x6A |
| INT1 | 2 | data-ready signal. **Not used by the firmware yet** |
| VIN | - | 3.3 V from the base, through R1 with C1 and C2 as a noise filter |
| GND | - | both GND pins |

- **The breakout runs from 3.3 V only, never 5 V.** It pulls SDA and SCL up to its supply, and the Teensy's pins aren't 5 V tolerant.
- R2 and R3 add 4.7 k I2C pull-ups; the breakout's own 10 k is weak for 400 kHz.

## Firmware

`YamuraNode_Accel`: `pio run -e teensy41_ism330dhcx -t upload`. It compiles but hasn't been run on hardware yet.

## Assembly

1. **Solder the breakout in on both pin rows; don't use a socket.** In a socket it could shake separately from the board, and the
   sensor would measure that. Push it down square on the header strips, parts side up.
2. For extra stiffness, the breakout's two holes take M2.5 screws with 2.5 mm spacers. Use nylon screws.
3. Mount the box solidly to the car, not on foam or tape, close to the car's center if you can.

## Box

About **105 x 69 x 42 mm inside** (length x width x height) for both boards, on 18 mm standoffs. Openings are only the base
board's: DB9s and microSD slot. Part heights are estimates.

## Order as well as the BOM

[YamuraIMUDaughter_full_BOM.csv](YamuraIMUDaughter_full_BOM.csv) is the complete list. `fab/` has the gerbers and KiCad's
own parts list.

## Check before ordering

1. The footprint comes from Adafruit's drawing for this breakout family. Print the board at 1:1 and lay your breakout on it.
2. Check that the arrows printed on your breakout point the same way as the board's.

## Regenerating

`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, `gen/check_board.py` (traces every
connection in the finished board), ERC and DRC. It discards hand edits made in KiCad. STEP model:
`../step/YamuraIMUDaughter_T41.step`.

## Check results (rev B)

- **ERC:** 0. **DRC with schematic parity:** 0 errors, 0 warnings, 0 unconnected pads, 0 mismatches.
- The header, its signals and the mounting holes line up with base board rev C.
- Rev B only removes the status LED. The Teensy's own LED, also on pin 13, shows the node's status; it can only be seen with the box open.
- Not built or tested.
