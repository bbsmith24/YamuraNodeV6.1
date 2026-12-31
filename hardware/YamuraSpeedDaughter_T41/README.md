# YamuraLog wheel speed daughter board (rev A)

Reads a hall sensor at each of the four wheels, from one box. Stacks on the [base board](../YamuraBase_T41/README.md).

2 layers, all through-hole, 99.5 x 68 mm: the same outline and holes as the base board (rev C). The sensor connectors are the same
as the [A/D daughter's](../YamuraADDaughter_T41/README.md), in the same places as its ports 4-7.

## Sensors

Use a **3-wire hall switch with an open-collector (NPN) output**.

- **A switch, not a latch.** A latching type (sold for motors) needs alternate north and south poles, and would stay on with magnets that all face
  the same way.
- **Four evenly spaced magnets per wheel**, the same pole facing out. The viewer's speed conversion assumes four, on a 205/50R15 tire.
- Heat weakens magnets: keep them away from the brake rotor.

| Connector pin | Signal |
|---|---|
| 1 | V+ (5 V or 12 V, from JP1) |
| 2 | Signal |
| 3 | GND |

Seen from the top, each connector reads **GND SIG V+** left to right. It's a Molex Micro-Fit 3.0, 3-pin (43650-0300). Use shielded 3-wire
cable, with the shield connected to GND at the box end only.

| Port | Teensy pin | CAN id |
|---|---|---|
| Wheel 0 | 5 | 0x80 |
| Wheel 1 | 6 | 0x81 |
| Wheel 2 | 7 | 0x82 |
| Wheel 3 | 8 | 0x83 |

Any wheel can go on any port. Write down which is which.

## Jumpers

| Jumper | Setting |
|---|---|
| **JP1: sensor supply**, all four wheels | **5V** or **12V**. One jumper, always on the middle pin. No jumper: no supply |
| **JP2, JP3, JP4: box ID** (marked 1, 2, 3) | **Fit all three** for CAN ids 0x80-0x83 |

**Check JP1 before plugging the sensors in:** 12 V will probably destroy a 5 V sensor. The "12 V" is the car's supply less the diode drops
(about 11-14 V), unregulated.

For a second box, leave off just one ID jumper: 1 gives 0x84-0x87, 2 gives 0x88-0x8B, 3 gives 0x8C-0x8F.

## Setting the sensor gap

Each wheel has a red LED that lights while a magnet is in range. It needs power but no firmware. Turn the wheel by hand: the LED must blink
once per magnet.

## How each port works

- **Supply:** JP1, then a 0.25 A resettable fuse per wheel, so one damaged cable doesn't stop the other wheels.
- **Signal:** 2.2 k pull-up to 3.3 V, then 4.7 k and 10 nF to remove noise, then a 74HC14 Schmitt trigger for clean edges, then 1 k to the Teensy.
- **Edge:** the sensor pulls low at the magnet and the 74HC14 inverts it, so the Teensy sees a rising edge as each magnet arrives. That's the
  edge the firmware counts. An unplugged port stays quiet.
- **Protection:** the 74HC14 runs from 3.3 V, so it can't put more than that on the Teensy. If 16 V reaches a signal wire, 4.7 k limits
  the current into the chip to about 3 mA. There are no separate surge parts on the sensor wires.
- **Speed:** the filter delays each edge by up to about 0.1 ms, nearly the same every time, so it doesn't affect the speed reading.

## Firmware

`YamuraNode_Speed`, environment **`teensy41`** (the default, `teensy40`, is for the older Teensy 4.0 nodes):
`pio run -e teensy41 -t upload`. It times pulses to the microsecond and reports a stopped wheel as 0. Tested in simulation only, not on
this board. The viewer must be a version after 1.0.40; older ones show about 0 mph. The hub needs no change.

## Box

About **105 x 69 x 48 mm inside** (length x width x height) for both boards, on 18 mm standoffs. All connectors are on **one long wall** (the
DB9 side), so the other three walls can be plain.

| Opening | Height above the inside floor |
|---|---|
| microSD slot (optional) | about 4-5.5 mm |
| Two DB9s | about 5.5-18 mm |
| Four sensor connectors | about 32-39 mm |

The sensor connectors stand 2.3 mm past the board edge. Make each opening big enough for the plug and its latch. Heights are estimates: measure
real parts before cutting. The openings aren't sealed.

## Order as well as the BOM

[YamuraSpeedDaughter_full_BOM.csv](YamuraSpeedDaughter_full_BOM.csv) is the complete list. `fab/` has the gerbers and KiCad's own parts list.

## Check before ordering

1. The sensor's datasheet: open-collector output, switch (not latch), supply voltage, and which pole it needs.
2. The Micro-Fit parts, the MF-R025's size and the 74HC14's pinout against the makers' datasheets.
3. The daughter's underside clears the base's front parts at 11 mm: trim both boards' leads.

## Regenerating

`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, `gen/check_board.py` (traces every connection in the
finished board), ERC and DRC. It discards hand edits made in KiCad. The routing can differ a little from run to run, so read the DRC result each time; if it warns about a
GND pad's pour connection, run it again. Then export the gerbers again. STEP model: `../step/YamuraSpeedDaughter_T41.step`.

## Check results (rev A)

- **ERC:** 0. **DRC with schematic parity:** 0 errors, 0 warnings, 0 unconnected pads, 0 mismatches.
- The header, its signals and the mounting holes line up with base board rev C.
- Not built or tested.
