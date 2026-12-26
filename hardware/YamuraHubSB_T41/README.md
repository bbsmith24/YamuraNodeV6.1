# YamuraLog hub, single board (rev A)

The whole hub on one board, for the lowest box: Teensy 4.1, Adafruit AirLift, CAN FD transceiver, 5 V and
3.3 V supplies, and a socket for the 4.0" display. It replaces the
[YamuraBase_T41](../YamuraBase_T41/README.md) + [YamuraHubDaughter_T41](../YamuraHubDaughter_T41/README.md)
stack where height matters. Pins come from `YamuraHubV6.1/src/main.h` (teensy41 branch), so the hub
firmware runs unchanged. It uses the same Mini-Fit Jr bus connectors as the base board, so nodes on the
base board plug straight in.

2-layer, all through-hole, **122 × 68 mm**, built in KiCad 10 from `gen/design.py`.

## Box size (inside, approximate)

**127 × 98 × 32 mm** (length × width × height). The board is 26.7 mm thick overall with the display on it
(12.1 back parts + 1.6 board + 7.5 display gap + 5.45 display), plus about 5 mm clearance.
The width is the 68 mm board, a **25 mm strip below it** for the plugs and wires, and 5 mm clearance.
The buttons and LEDs mount in the lid over that strip. Panel buttons can be about **14 mm deep** behind the
lid there before they meet the plugs.

`../step/YamuraHubSB_box.step` is the model to design the box around.

## Layout

| Where | What |
|---|---|
| Front | only J2, the display socket. The display covers the board on 4 M3 holes (102 × 54.88 mm), shared with the box standoffs |
| Back | everything else, 12.5 mm maximum height |
| Bottom long edge | J1 12 V in, J3/J4 CAN bus, J5 buttons, J6 LEDs: all right-angle, facing the strip |
| Top edge | Teensy's microSD slot |
| Bottom edge, right | Teensy's USB (reached through the strip) |
| Left edge | AirLift antenna, no copper under it: keep metal away from this end of the box |

A fifth M3 hole (H5) between J1 and J4 is a support against the push of plugging in. Its screw head sits under
the display, so use a low-profile (button) head.

## Connectors

| Ref | Part | Pins |
|---|---|---|
| J1 | Mini-Fit Jr 2-pin right-angle, 5569-02A2 | 1 +12V, 2 GND |
| J3, J4 | Mini-Fit Jr 2x2 right-angle, 5569-04A2, in parallel | 1 CANH, 2 CANL, 3 +12V bus, 4 GND |
| J5 | 1x4 right-angle pin header | SEL (D16), UP (D17), DOWN (D18), GND |
| J6 | 1x3 right-angle pin header | REC red (D21), GPS green (D22), GND; 330 Ω on the board |
| J2 | 1x14 female, front | VCC and LED +5V, GND, CS D15, RST D4, RS D2, SDI D11, SCK D13; SDO, SD_CS and touch not connected |

- **12 V:** J1 → D1 (reverse polarity) → +12V, clamped by D2. F1 (1.1 A PTC) always feeds the bus for the
  nodes. Unlike the base board there's no bus-power input or feed jumper: the hub is always the source.
- **Power switch (off the board):** the board has none; it runs whenever J1 has 12 V. Fit an on/off panel switch (3 A or
  more at 12 V **DC**) in the +12V wire between the panel connector and J1 pin 1. It switches the hub and every node
  powered from the bus. Most toggles are deeper than the 14 mm free over the plugs, so mount it on a side wall.
  **Stop logging before switching off**, or the end of the log can be lost.
- **Inline fuse (off the board):** 3 A, in the supply wire close to the battery or fuse box. F1 protects only the bus
  feed, not the hub's own supply wire.
- **5 V:** U1, for the Teensy, AirLift and display. **3.3 V:** U2, for the CAN module only. The Teensy's own 3.3 V
  (+3V3_T) stays local, with C7/C8 hold-up for microSD hot-insert.
- **CAN:** FlexCAN_T4FD<CAN3>, pins 30/31. No termination on the board: use external 120 Ω plugs.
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
| 1 | On/off panel switch, 3 A or more at 12 V DC | +12V wire to J1 |
| 1 | Inline fuse holder with 3 A fuse | 12 V supply wire |
| 4 | M3 standoff, 7.5 mm | board to display |
| 4-5 | M3 standoff, 14 mm or longer | box floor to board |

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

## Check results (rev A)

- **ERC:** 0 errors, 0 warnings.
- **DRC with schematic parity:** 0 errors, 0 unconnected, 0 mismatches. Two warnings: GND pads with a partial pour
  connection, both also connected by tracks.
- Teensy nets compared with the hub carrier rev C: the same, apart from the dropped I2C pins and the renamed 3.3 V net.
  Display socket position and pinout are the same as the hub daughter's.
- **Not built or checked against real parts.**

## Regenerating

From this folder:
```
python gen/build_sch.py
kicad-cli sch export netlist -o gen/out/YamuraHubSB_T41.net YamuraHubSB_T41.kicad_sch
"C:/Program Files/KiCad/10.0/bin/python.exe" gen/build_pcb.py
"C:/Program Files/KiCad/10.0/bin/python.exe" gen/route.py
kicad-cli sch erc -o gen/out/erc.rpt YamuraHubSB_T41.kicad_sch
kicad-cli pcb drc --schematic-parity -o gen/out/drc.rpt YamuraHubSB_T41.kicad_pcb
"C:/Program Files/KiCad/10.0/bin/python.exe" ../3dmodels/export_step.py YamuraHubSB_T41
```
Rebuilding discards hand edits made in KiCad.
