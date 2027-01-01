# YamuraLog RPM daughter board (rev B)

Reads engine RPM from the car's tachometer wire and drives a shift light. Stacks on the [base board](../YamuraBase_T41/README.md).

2 layers, all through-hole, 99.5 x 68 mm: the same outline and holes as the base board (rev C). The connectors are the same Molex Micro-Fit
family as the [A/D daughter's](../YamuraADDaughter_T41/README.md), in the places of its ports 4 and 6.

## Connectors

| Connector | Pin 1 | Pin 2 | Pin 3 |
|---|---|---|---|
| **J10, tach** (3-pin, 43650-0300) | not used | tach wire | GND |
| **J11, shift light** (2-pin, 43650-0200) | +12 V, fused | light's ground side, switched | - |

Seen from the top, left to right: tach reads **GND TACH --**, the light reads **switched, +12V**.

| Teensy pin | Use |
|---|---|
| 5 | tach, falling edge |
| 9 | shift light, high = on |
| 13 | not connected here; the Teensy's own LED is on while tach pulses arrive |

## Tach wire

On the MR2 Spyder it's **pin C6 on the back of the combination meter**, "ECM (TACH Terminal)". The
[node's README](../../YamuraNode_RPM/README.md) says how to find it and check it before splicing.

- **It must be the 12 V tach signal, never an ignition coil's own wire.** Coil spikes reach hundreds of volts.
- **Put a 10 k resistor in the tach wire, right at the splice**, inside the heat-shrink. The board works the same with it, and a damaged cable can
  then no longer short the car's tach signal. It replaces the inline fuse in the node's README.
- Use shielded cable, with the shield on J10 pin 3 (GND) and not connected at the car end. The board gets its ground from the CAN bus cable.

## How the tach input works

- **Buffer:** the tach wire goes through 100 k to the gate of a small transistor (Q1), so it only ever sees 200 k. The dash tach won't notice it.
  Q1 then switches the optocoupler from the board's own 12 V.
- **Optocoupler:** the H11L1 has a Schmitt-trigger output, for one clean 3.3 V edge per pulse.
- **Noise and spikes:** 1 nF filters the gate (about 0.05 ms), and a 12 V zener clamps it.
- **Switching level:** about 4 V on the tach wire, up to 6.6 V with a worst-case transistor. It isn't suitable for a 5 V tach signal.
- **Edge:** tach high makes Teensy pin 5 low, so the firmware's falling-edge setting is right as it is.

## Shift light

A **12 V light, 0.25 A at most**. A bare LED needs its own series resistor. The board switches its ground side, and a resettable fuse protects
the 12 V. D3 protects the transistor if you connect a buzzer or relay. The 12 V is the car's supply less the diode drops (about 11-14 V).

## Firmware

`YamuraNode_RPM`, environment **`teensy41`** (the default, `teensy40`, is for the older Teensy 4.0 nodes):
`pio run -e teensy41 -t upload`. It compiles; it hasn't been run on this board. Settings such as the shift point are at the top of `src/main.cpp`.

## Bench test

With 12 V on the base board, touch a wire from +12 V to J10 pin 2: U1 pin 4 should drop from 3.3 V to near 0 V, and rise again when you let go.

## Box

About **105 x 69 x 48 mm inside** (length x width x height) for both boards, on 18 mm standoffs. All connectors are on **one long wall** (the
DB9 side).

| Opening | Height above the inside floor |
|---|---|
| microSD slot (optional) | about 4-5.5 mm |
| Two DB9s | about 5.5-18 mm |
| Tach and shift light | about 32-39 mm |

These two connectors stand 2.3 mm past the board edge. Make each opening big enough for the plug and its latch. Heights are estimates: measure
real parts before cutting. The openings aren't sealed.

## Order as well as the BOM

[YamuraRPMDaughter_full_BOM.csv](YamuraRPMDaughter_full_BOM.csv) is the complete list. `fab/` has the gerbers and KiCad's own parts list.

## Check before ordering

1. **Transistor pinouts**, flat side facing you, left to right: 2N7000 S G D, BC337 C B E (buy Diotec's **BC337-40BK**, still in production; its datasheet agrees). Some makers differ, and substitutes such as the 2N2222
   or BS170 often do.
2. The Micro-Fit parts, the MF-R025's size and the H11L1's pinout against the makers' datasheets.
3. The daughter's underside clears the base's front parts at 11 mm: trim both boards' leads.

## Regenerating

`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, `gen/check_board.py` (traces every connection in the
finished board), ERC and DRC. It discards hand edits made in KiCad. The routing can differ a little from run to run, so read the DRC result
each time; if it warns about a GND pad's pour connection, run it again. Then export the gerbers again. STEP model: `../step/YamuraRPMDaughter_T41.step`.

## Check results (rev B)

- **ERC:** 0. **DRC with schematic parity:** 0 errors, 0 warnings, 0 unconnected pads, 0 mismatches.
- The header, its signals and the mounting holes line up with base board rev C.
- Rev B only removes the status LED. The Teensy's own LED, also on pin 13, shows the node's status; it can only be seen with the box open.
- Not built or tested.
