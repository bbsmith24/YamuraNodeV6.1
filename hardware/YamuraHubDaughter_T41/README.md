# YamuraLog hub daughter board (rev B)

The hub's box-specific parts, on a daughter board that stacks on the
[YamuraBase_T41](../YamuraBase_T41/README.md) base board: the 4.0″ display, the Adafruit AirLift and
the panel button/LED connections. The base board carries the Teensy 4.1, power, the CAN transceiver
and the bus connectors.

A 2-layer, all through-hole board, 122 × 68 mm (the display plus margins, the same as the hub carrier
rev B), built in KiCad 10 with the same scripted flow as the base board. Pins come from
`YamuraHubV6.1/src/main.h` (teensy41 branch), so the hub firmware runs unchanged.

| File | Contents |
|---|---|
| `YamuraHubDaughter_T41.kicad_pro / .kicad_sch / .kicad_pcb` | KiCad project, schematic and board |
| `YamuraHubD.pretty`, `YamuraHubD.kicad_sym` | `Daughter_Interface` (copied from the base board) and project symbols |
| `fab/` | Gerbers + drill (`YamuraHubDaughter_T41_gerbers.zip`) and BOM |
| `docs/` | Schematic PDF, renders, layer plots |
| `gen/` | Generator scripts; `gen/design.py` is the source of truth |

## Stack
From the box floor up, on **four shared M3 screw axes** (102 × 54.88 mm, the display's own hole pattern):

1. **Base board:** 109 × 68 mm, all parts on its back.
2. **11 mm standoffs:** the base's J5 (2x25 female) takes J1 (2x25 **male header on this board's underside**).
3. **This board:** 122 × 68 mm, centred over the base (6.5 mm overhang each side).
4. **5 mm standoffs:** the display stands on its own 4 holes (the same 4 holes), its pins soldered into J2.
   That is 6 mm lower than rev A, which had a socket.

## What's on it

| Ref | Part | Side | Connections |
|---|---|---|---|
| J1 | 2x25 male pin header (to base J5) | underside | +5V, GND, and the Teensy pins below |
| J2 | 14 holes for the display's own pins, **soldered, no socket** | display on the front | VCC and LED (backlight) on +5V, GND, LCD_CS = D15, LCD_RST = D4, LCD_RS = D2, SDI = MOSI (D11), SCK (D13). **SDO, SD_CS and the 4 touch pins are not connected** |
| A1 | Adafruit AirLift (4201), **soldered flat** by its 12-pin header | underside | VIN +5V, GND, SCK/MISO/MOSI (D13/D12/D11), CS = D5, BUSY = D9, RST = D6. 3Vo, GP0, RXI, TXO not connected |
| J3 | 1x4 header: panel buttons | underside, right overhang | SEL = D16, UP = D17, DOWN = D18, GND (buttons to GND, internal pull-ups) |
| J4 | 1x3 header: panel LEDs | underside, right overhang | REC (red) via R1 from D21, GPS (green) via R2 from D22, GND |
| R1, R2 | 330 Ω | underside | LED current limit |
| C1 | 47 µF 16 V | underside, right overhang | +5V bulk for the AirLift's transmit bursts and the backlight |
| C2, C3 | 100 nF | underside: C2 at the AirLift, C3 at the display | +5V decoupling |

**Display SDO stays unconnected:** the ST7796S doesn't release SDO when it isn't selected, so on
the shared MISO line it would fight the AirLift. The firmware never reads the display.

## AirLift placement
There's no room for a socketed AirLift in the 11 mm stack, so it's soldered by its own header pins,
hanging under this board with its header at x = 33 mm (pin 1 VIN at the top). Its body extends left
toward the board edge, and its **antenna end sits over the left overhang**, beyond the base board,
with a copper keep-out on this board above it (x 0-7.3 mm; the display header's pads start at x 9).
Height: header spacer 2.5 mm + module about 4.8 mm leaves about 3.7 mm above the base board's front.
**Trim the base board's leads flush under it,** especially the CAN module socket pins.

## Check before ordering
1. **AirLift pin order and antenna end.** The footprint assumes the header runs, in order, VIN, 3Vo,
   GND, SCK, MISO, MOSI, CS, BUSY, RST, GP0, RXI, TXO, along the edge **opposite** the antenna (as
   on the hub carrier). If yours differs, change `pins`/`pinnames` and `AIRLIFT_*` in `gen/design.py`
   and regenerate.
2. **Display header position:** assumes the MSP4031 header is 2.0 mm in from the left short edge,
   centred (13.93 mm from top and bottom), pin 1 (VCC) nearest the bottom edge, front view (from the
   LCDwiki outline drawing, the same as the hub carrier). Measure yours.
3. **Display pin length and gap:** the display's pins must reach through this board at a 5 mm gap. That takes about 7.5 mm
   of pin below the display's PCB, counting the plastic strip; about 8.5 mm is assumed. The parts on the display's back
   (about 2.2 mm tall) must also clear the trimmed leads. Measure both; use 4 mm standoffs if the pins are short.

## Assembly notes
**The order matters:** the AirLift covers the display's solder joints, and the display covers everything soldered on the front.

1. **Test the display and the AirLift first**, on jumper wires. Neither is easy to remove later.
2. Fit all the underside parts except the AirLift itself. For A1, solder only a 12-pin male strip: plastic against this
   board's underside, short ends soldered on the front, long pins pointing down.
3. **Trim every lead on the front to 1.5 mm or less**, and check this board for shorts while you can still reach it.
4. Bolt the display on with the four 5 mm standoffs, then solder its 14 pins from the underside. Trim them to about 1 mm
   and cover them with Kapton tape.
5. Slide the AirLift onto its pins, solder it on its exposed face and trim the pins.

To replace the display later, the AirLift has to come off first.

- The buttons and LEDs are panel-mounted: wire them to J3/J4 (buttons to GND; LED anodes to REC/GPS, cathodes to GND).

## 3D models
STEP files of this board and the whole hub stack are in `../step/`; see [3dmodels](../3dmodels/README.md).

## Regenerating
`sh gen/build.sh` in Git Bash, from this folder: schematic, netlist, board, routing, ERC and DRC.
If the base board's `Daughter_Interface` footprint changes, copy it into `YamuraHubD.pretty` first.
Rebuilding discards hand edits made in KiCad.

## Check results (rev B)
- **ERC:** 0 errors, 0 warnings.
- **DRC with schematic parity:** 0 unconnected pads, 0 board/schematic mismatches, 0 errors.
- **One DRC warning:** a GND pad on A1 with a partial pour connection; it's also connected by a track.
- Not built or checked against the real parts yet.
