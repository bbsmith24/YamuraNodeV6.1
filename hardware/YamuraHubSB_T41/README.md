# YamuraLog hub, single board (rev B)

The whole hub on one board, for the lowest box: Teensy 4.1, Adafruit AirLift, CAN FD transceiver, 5 V and
3.3 V supplies, and a socket for the 4.0" display. It replaces the
[YamuraBase_T41](../YamuraBase_T41/README.md) + [YamuraHubDaughter_T41](../YamuraHubDaughter_T41/README.md)
stack where height matters. Pins come from `YamuraHubV6.1/src/main.h` (teensy41 branch), so the hub
firmware runs unchanged. It has the same DB9 female bus connectors as the base board.

2-layer, all through-hole, **122 × 93 mm**, built in KiCad 10 from `gen/design.py`.

## Box size (inside, approximate)

**127 × 96 × 32 mm** (length × width × height). The board is 26.7 mm thick overall with the display on it
(12.1 back parts + 1.6 board + 7.5 display gap + 5.45 display), plus about 5 mm clearance. The bottom long edge goes
**against the box wall**, with cut-outs for the two DB9s.

The buttons and LEDs mount in the lid over the 25 mm strip below the display. They're above the board there, so
panel buttons can be about **12 mm deep** behind the lid, terminals included. Put the buttons on the right half: J5, J6 and
their plugs take the left.

`../step/YamuraHubSB_box.step` is the model to design the box around.

## Layout

| Where | What |
|---|---|
| Front | J2, the display socket; the display covers the top 68 mm of the board on 4 M3 holes (102 × 54.88 mm), shared with the box standoffs. J5 buttons and J6 LEDs, right-angle, on the strip below it |
| Back | everything else, 12.5 mm maximum height |
| Bottom long edge | J3/J4, the CAN DB9s (back side), 34 mm apart, through the box wall |
| Top edge | Teensy's microSD slot |
| Above the bottom edge, right | Teensy's USB, about 30 mm from the box wall: open the box to plug in |
| Left edge | AirLift antenna, no copper under it: keep metal away from this end of the box |

Two more M3 holes, H5 and H6, support the strip. The DB9 jackscrews hold that edge to the box wall.

## Connectors

| Ref | Part | Pins |
|---|---|---|
| J3, J4 | DB9 female, right-angle, in parallel | 2 CAN_L, 7 CAN_H, 3/6/shell GND, 9 +12V bus |
| J5 (front) | 1x4 right-angle pin header | SEL (D16), UP (D17), DOWN (D18), GND |
| J6 (front) | 1x3 right-angle pin header | REC red (D21), GPS green (D22), GND; 330 Ω on the board |
| J2 | 1x14 female, front | VCC and LED +5V, GND, CS D15, RST D4, RS D2, SDI D11, SCK D13; SDO, SD_CS and touch not connected |

- **12 V:** from the bus, pin 9 of J3 or J4 → F1 (1.1 A PTC, this board only) → D1 (reverse polarity) → +12V, clamped by D2.
  Pin 9 runs straight through between J3 and J4, so the nodes' supply doesn't go through F1. One DB9 **power pigtail** at an
  end of the bus feeds every box: see Power in the [base board's README](../YamuraBase_T41/README.md#power) for its wiring.
- **Power switch and 3 A inline fuse:** both go in the pigtail's +12V wire, so the hub box needs neither. The switch turns
  off the hub and every node. **Stop logging before switching off**, or the end of the log can be lost.
- **5 V:** U1, for the Teensy, AirLift and display. **3.3 V:** U2, for the CAN module only. The Teensy's own 3.3 V
  (+3V3_T) stays local, with C7/C8 hold-up for microSD hot-insert.
- **CAN:** FlexCAN_T4FD<CAN3>, pins 30/31. No termination on the board: use external 120 Ω plugs (DB9 male, 120 Ω
  from pin 2 to pin 7). Cables are DB9 male to male, straight through, pins 2, 3, 6, 7 and 9 wired; **never null-modem**.
  See the [base board's README](../YamuraBase_T41/README.md#termination).
- **Dropped from the older hub carrier:** its spare I2C/GPS header (D24/D25), which the firmware doesn't use.

## Order as well as the BOM

`fab/YamuraHubSB_T41_BOM.csv` lists the board's footprints. The A1-A3 lines are modules on sockets; also order:

| Qty | Part | For |
|---|---|---|
| 2 | 1x24 female header, **5 mm tall** | Teensy |
| 1 | 1x6 female header, **5 mm tall** | CAN module |
| 1 | 1x12 female header, **5 mm tall** | AirLift |
| 1 | 1x14 female header, **5 mm tall** (the J2 line) | display |
| 2, 1 | 1x24 and 1x12 male pin strips | Teensy, AirLift |
| 1 | DB9 power pigtail: DB9 male, 120 Ω, 3 A inline fuse, on/off switch | whole bus |
| 4 | M3 standoff, 7.5 mm | board to display |
| 6 | M3 standoff, 14 mm or longer | box floor to board |
| 2 pairs | 4-40 jackscrews | DB9s to the box wall |

## Assembly

- **Cut the Teensy's VUSB-VIN pad**, and **remove R2 (120 Ω) from the CAN module**.
- **Trim every lead flush on the front:** the display is 7.5 mm above it, and its own parts hang up to 2.2 mm down.
- **Fold F1 flat** over its outline on the board, body just clear of the surface. Standing up it is 14 mm tall.
- Low-profile sockets are shallow: trim the modules' pins if they don't seat fully.

## Check before ordering

1. **AirLift:** pin order VIN, 3Vo, GND, SCK, MISO, MOSI, CS, BUSY, RST, GP0, RXI, TXO, on the edge opposite the antenna.
2. **Display:** header 2.0 mm in from the left short edge, centred, pin 1 (VCC) nearest the bottom edge, front view.
3. **CAN module:** 3V3, GND, CTX, CRX, CANH, CANL, body within the outline on B.Fab.
4. **Sockets:** the heights here assume 5.0 mm sockets plus a 2.5 mm pin strip. Measure what you buy, and match the
   display standoffs to it.

## Check results (rev B)

- **ERC:** 0 errors, 0 warnings.
- **DRC with schematic parity:** 0 errors, 0 unconnected, 0 mismatches. Two warnings: GND pads with a partial pour
  connection, both also connected by tracks.
- Teensy nets compared with the hub carrier rev C: the same, apart from the dropped I2C pins and the renamed 3.3 V net.
  Display socket position and pinout are the same as the hub daughter's.
- **Not built or checked against real parts.**

## Regenerating

From this folder, in Git Bash:
```
sh gen/build.sh
"C:/Program Files/KiCad/10.0/bin/python.exe" ../3dmodels/export_step.py YamuraHubSB_T41
```
The script builds the schematic, netlist and board, routes it, then runs ERC and DRC (reports in `gen/out/`).
Rebuilding discards hand edits made in KiCad.
