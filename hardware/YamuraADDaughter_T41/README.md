# YamuraLog A/D daughter board (rev D)

Eight analog/digital inputs for the A/D node, stacked on the [base board](../YamuraBase_T41/README.md). Each port
powers its sensor from the node and takes a **3.3 V, 5 V or 12 V** signal, set by jumpers.

Ports 0-7 are the firmware's ports 0-7 (Teensy pins 14-21). 2 layers, all through-hole, 99.5 x 68 mm: the same outline
and holes as the base board (rev C; an older base board doesn't fit).

## Jumpers (n = port)

| Jumper | Settings |
|---|---|
| **JP1n: sensor supply** (T shape) | middle pin to **3.3**, **5** or **12**. Every setting uses the middle pin, so only one fits. No jumper: no supply |
| **JP2n: signal range** | **5V**: 0-5 V sensor. **12V**: 0-12 V sensor. **No jumper**: 0-3.3 V sensor, or any on/off signal |
| **JP3n: pull-up** (PU) | on: 4.7 k from the signal to 3.3 V |

| Sensor | JP1n | JP2n | JP3n |
|---|---|---|---|
| 3.3 V analog, or a pot | 3.3 | none | off |
| 5 V analog | 5 | 5V | off |
| 12 V analog | 12 | 12V | off |
| Switch to ground | none | none | on |
| Open-collector (NPN) sensor | what the sensor needs | none | on |
| 5 V or 12 V on/off signal | 5 or 12 | none | off |
| Two-wire thermistor (signal to GND) | none | none | on |

**Check JP1n before plugging a sensor in:** 12 V on a 3.3 V or 5 V sensor will probably destroy it.

## Ranges

| JP2n | Ratio | Full scale | Sensor volts = pin volts x |
|---|---|---|---|
| none | 1 | 3.3 V | 1.000 |
| 5V | 0.600 | 5.5 V | 1.667 |
| 12V | 0.194 | 17.0 V | 5.167 |

The firmware sends the raw reading and doesn't know the jumper settings, so put the ratio in the channel's scaling.

## Sensor connectors (J1n)

Molex Micro-Fit 3.0, 3-pin, right-angle, shrouded and latching (43650-0300): **1 V+, 2 signal, 3 GND**. Seen from the top,
ports 0-3 (top edge) read V+ SIG GND left to right and ports 4-7 (bottom edge) read GND SIG V+.

**The sensors plug in from outside the box**, through both long walls; there are no pigtails or panel connectors.

- The headers stand **2.3 mm past the board edges**, so with the board edge against a 2 mm wall they end about flush with its outside.
- **Make each opening big enough for the plug with its latch**, not just for the header: the plug goes over the header's latch
  ramp. Measure a real header and plug, and leave about 1 mm all round. Header positions are in the STEP model; its header
  height (7 mm) is an estimate.
- The base board's DB9s and microSD slot are in the bottom wall too, below ports 4-7.
- Connectors stand out on **both** long sides, so the board can't drop into a one-piece box: make at least one long wall
  removable, or split the box along the connector line.
- Connectors and openings aren't sealed. Cover the openings of unused ports.

## Box size

About **105 x 69 x 48 mm inside** (length x width x height), or 109 x 73 x 52 mm outside with 2 mm walls. This is for the
base board and this board stacked.

| Direction | What sets it |
|---|---|
| Length, 105 mm | 99.5 mm boards + about 2.5 mm at each end |
| Width, 69 mm | 68 mm boards, long walls against the board edges |
| Height, 48 mm | 2 clearance + 16 parts under the base board + 1.6 base board + 11 gap + 1.6 A/D board + about 13 parts on top + about 2 clearance |

Openings, as heights above the inside floor with 18 mm standoffs under the base board. "Top" and "bottom" are the long
walls as seen from above; the port heights are for the headers alone, before the allowance for plug and latch:

| Opening | Wall | Height |
|---|---|---|
| microSD slot | bottom | about 4-5.5 mm |
| Two DB9s | bottom | about 5.5-18 mm |
| Ports 4-7 | bottom | about 32-39 mm |
| Ports 0-3 | top | about 32-39 mm |

Outside the box, allow about 50 mm at the bottom wall for DB9 plugs and cables, and 25-30 mm at the top wall for sensor plugs.

The 13 mm for the parts on top (the MF-R025 fuses are the tallest) and the 7 mm header height are estimates: **measure
real parts before cutting**. Bending the fuses over could save about 3-4 mm of height.

## How each port works

- **Supply:** JP1n, then a 0.25 A resettable fuse (Fn), so one shorted sensor cable doesn't stop the node. Allow for all
  sensors together: 5 V and 3.3 V are 1 A each and shared with the node. The 12 V is the car's supply less the diode
  drops (about 11-14 V), unregulated.
- **Signal:** 100 k into a divider and a 10 nF filter, then an op-amp follower (MCP6004) and 1 k to the Teensy.
- **Protection:** the followers run from 3.3 V, so they can't put more than that on a Teensy pin. With 16 V on the signal and no
  range jumper, 100 k limits the op-amp's input current to 0.12 mA.
- **Accuracy:** 1 % resistors. Input resistance is 250 k on 5V and 124 k on 12V, so a 10 k pot reads up to 1 % (5V) or
  2 % (12V) low at mid-travel. The 3.3 V sensor supply and the Teensy's own 3.3 V reference are separate
  regulators, so a 3.3 V pot can be off by their difference (a few percent): calibrate it.
- **Speed:** the filter is 160 Hz with no range jumper, 265 Hz on 5V and 820 Hz on 12V. Fine for sampled sensors; it's not for wheel-speed or tach pulses.
- An unused port with nothing connected floats: set it to off in the hub's config.

## Order as well as the BOM (`fab/YamuraADDaughter_T41_BOM.csv`)

| Qty | Part | For |
|---|---|---|
| 1 | 2x25 male pin header, 2.54 mm | J1, on the underside |
| 2 | DIP-14 sockets | U1, U2 |
| 8 | Molex 43650-0300 Micro-Fit 3.0 header, 3-pin | J10-J17 |
| 8 | Molex 43645-0300 plug housing + 24 female crimp terminals 43030-0007 | sensor cables |
| up to 24 | jumper caps, 2.54 mm | 3 per port |
| 1 | male pin strip, 2.54 mm, 72 pins in all | JP1n (3 + 1 each), JP2n (3), JP3n (2) |
| 4 | M3 x 11 mm standoffs | base to daughter |

## Check before ordering

1. Part numbers above, the MF-R025's size and the MCP6004's pinout and input current rating (2 mA) against the makers' datasheets.
2. The daughter's underside clears the base's front parts at 11 mm: trim both boards' leads.
3. Build the node firmware for this stack with `pio run -e teensy41` in `YamuraNode_AD` (its default is still the Teensy 4.0).

## Regenerating

`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, `gen/check_ports.py` (traces every
port in the finished board), ERC and DRC. It discards hand edits made in KiCad. STEP model: `../step/YamuraADDaughter_T41.step`.

## Check results (rev D)

- **ERC:** 0. **DRC with schematic parity:** 0 errors, 0 unconnected pads, 0 mismatches.
- **DRC warnings:** two GND pads with a thin or partial pour connection; tracks connect them too.
- Rev D only removes the status LED (D1, R1). The Teensy's own LED, also on pin 13, shows the node's status; it can only be seen with the box open.
- Not built or tested.
