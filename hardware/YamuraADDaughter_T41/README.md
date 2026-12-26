# YamuraLog A/D daughter board (rev A)

Eight analog/digital inputs for the A/D node, stacked on the [base board](../YamuraBase_T41/README.md). Each port
powers its sensor from the node and takes a **3.3 V, 5 V or 12 V** signal, set by jumpers.

Ports 0-7 are the firmware's ports 0-7 (Teensy pins 14-21). 2 layers, all through-hole, 127 x 68 mm. It overhangs the base
board's left edge by 18 mm, above the CAN and 12 V plugs, where the box needs about 25 mm of room anyway.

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

Molex KK 254, 3-pin: **1 V+, 2 signal, 3 GND**. Seen from the top, ports 0-3 read V+ SIG GND left to right and ports 4-7
(bottom edge) read GND SIG V+. Wire each to a panel connector with a short pigtail.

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
| 8 | Molex 22-27-2031 KK 254 header, 3-pin | J10-J17 |
| 8 | Molex 22-01-3037 housing + 24 crimp terminals 08-50-0114 | sensor pigtails |
| up to 24 | jumper caps, 2.54 mm | 3 per port |
| 1 | male pin strip, 2.54 mm, 72 pins in all | JP1n (3 + 1 each), JP2n (3), JP3n (2) |
| 4 | M3 x 11 mm standoffs | base to daughter |

## Check before ordering

1. Part numbers above, the MF-R025's size and the MCP6004's pinout and input current rating (2 mA) against the makers' datasheets.
2. The daughter's underside clears the base's front parts at 11 mm: trim both boards' leads.
3. The node firmware still builds for `teensy40`; build it for `teensy41` for this stack.

## Regenerating

`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, `gen/check_ports.py` (traces every
port in the finished board), ERC and DRC. It discards hand edits made in KiCad. STEP model: `../step/YamuraADDaughter_T41.step`.

## Check results (rev A)

- **ERC:** 0. **DRC with schematic parity:** 0 errors, 0 unconnected pads, 0 mismatches.
- **DRC warnings:** five GND pads with a thin or partial pour connection; tracks connect them too.
- Not built or tested.
