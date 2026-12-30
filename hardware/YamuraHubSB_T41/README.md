# YamuraLog hub, single board (rev L)

The whole hub on one board, for the lowest box: Teensy 4.1, Adafruit AirLift, CAN FD transceiver, 5 V and
3.3 V supplies, and the 4.0" display, soldered in. It replaces the
[YamuraBase_T41](../YamuraBase_T41/README.md) + [YamuraHubDaughter_T41](../YamuraHubDaughter_T41/README.md)
stack where height matters. Pins come from `YamuraHubV6.1/src/main.h` (teensy41 branch), so the hub
firmware runs unchanged. It has the same DB9 female bus connectors as the base board.

2-layer, all through-hole, **116 × 93.5 mm**, built in KiCad 10 from `gen/design.py`.

## Box size (inside, approximate)

**121 × 97 × 27.5 mm** (length × width × height): 15 mm standoffs + 1.6 board + 5 display gap + 5.45 display + about
0.5 clearance under the lid. The board is 4 mm wider than the display on each side. The bottom long edge goes **against the box
wall**, with cut-outs for the two DB9s.

**LEDs:** on the board, centred under the display, bodies 4 mm off it so they reach through a 2 mm lid. Hole centres, from
the board's top-left corner seen from the front: REC x 54, GPS x 62, both y 77.3.

**Buttons and power switch:** make the box about 30 mm longer at the right-hand end (about 151 mm inside), as an open well
beside the board. The STEP model doesn't show it.

- **Buttons** go in the front face over the well, in a column, 25 mm apart centre to centre for race gloves. They have the
  box's full 27.5 mm depth, so up to about 25 mm with terminals and wires.
- **Power switch** goes in the top or side wall of the well, clear of the buttons' bodies. The AirLift antenna is at the
  other end of the top edge.
- **Wires** run from J5 and J7 behind the board straight into the well; the wire hole H9 isn't needed.

`../step/YamuraHubSB_box.step` is the model to design the box around.

## Layout

| Where | What |
|---|---|
| Front | the display, soldered into J2, on its own 4 M3 holes, H1-H4 (102 × 54.88 mm). Below it: D3 and D4 LEDs |
| Back | everything else, including J5 buttons and J7 power switch, close to the Teensy's end on either side of its USB plug, with about 18 mm in front of them for their plugs; 12.5 mm maximum height |
| Bottom long edge | J3/J4, the CAN DB9s (back side), 34 mm apart, through the box wall |
| Top edge | Teensy's microSD slot |
| Above the bottom edge, right | Teensy's USB, about 27 mm from the box wall: open the box to plug in |
| Top edge, left | AirLift antenna, no copper under it: keep metal away from this side of the box |

**Box mounting:** four M3 holes in the board's corners, H5-H8, outside the display, so their screws go in **from the front with
the display fitted**. Centres 3.5 mm in from each edge: 109 × 86.5 mm apart. The DB9 jackscrews also hold the bottom edge
to the box wall.

## Connectors

| Ref | Part | Pins |
|---|---|---|
| J3, J4 | DB9 female, right-angle, in parallel | 2 CAN_L, 7 CAN_H, 3/6/shell GND, 9 +12V bus |
| D3, D4 (front) | 5 mm LEDs | REC red (D21), GPS green (D22), 330 Ω each on the board |
| J5 (back) | JST XH 4-pin, right-angle (S4B-XH-A) | panel buttons: SEL (D16), UP (D17), DOWN (D18), GND |
| J7 (back) | JST XH 2-pin, right-angle (S2B-XH-A) | panel power switch, either way round |
| J2 | 14 holes for the display's own pins, soldered; display on the front | VCC and LED +5V, GND, CS D15, RST D4, RS D2, SDI D11, SCK D13; SDO, SD_CS and touch not connected |

- **12 V:** from the bus, pin 9 of J3 or J4 → F1 (1.1 A PTC, this board only) → J7 (power switch) → D1 (reverse polarity) → +12V, clamped by D2.
  Pin 9 runs straight through between J3 and J4, so the nodes' supply doesn't go through F1. One DB9 **power pigtail** at an
  end of the bus feeds every box: see Power in the [base board's README](../YamuraBase_T41/README.md#power) for its wiring.
- **Power switch (J7):** an on/off switch (SPST, 2 A or more at 12 V DC) on the panel turns off **the hub only**; the bus
  and the nodes stay on. It comes after F1, so its wires are fuse-protected. **With no switch, bridge J7** with a wire link
  in its plug, or the hub gets no power.
- **Whole-bus switch and 3 A inline fuse:** both go in the pigtail's +12V wire. That switch turns off the hub and every
  node; it's optional if you only want to switch the hub. Keep the fuse.
- **Stop logging before switching off** either way, or the end of the log can be lost.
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
| 2, 1 | 1x24 and 1x12 male pin strips | Teensy, AirLift |
| 1 | DB9 power pigtail: DB9 male, 120 Ω, 3 A inline fuse, on/off switch | whole bus |
| 4 | M3 standoff, 5 mm, female-female, with 8 M3 × 4 screws | board to display, H1-H4 |
| 4 | M3 standoff, 15 mm | box floor to board, H5-H8, screwed from the front |
| 1 | JST XHP-2 housing + 2 SXH-001T-P0.6 crimps, and an SPST panel switch, 2 A or more | J7 power switch |
| 1 | JST XHP-4 housing + 4 SXH-001T-P0.6 crimps, and 3 momentary panel buttons | J5 buttons |
| 2 pairs | 4-40 jackscrews | DB9s to the box wall |

## Assembly

- **Cut the Teensy's VUSB-VIN pad**, and **remove R2 (120 Ω) from the CAN module**.
- **Solder the display last.** It covers every joint on the front. Test it on jumper wires first, since it's hard to remove.
- **Trim every lead on the front to 1.5 mm or less** and check for shorts first: the display is 5 mm above it, and its own
  parts hang up to 2.2 mm down.
- **Fitting the display:** bolt it on with the 5 mm standoffs, then solder its 14 pins from the back and trim them to about
  1 mm.
- **LEDs:** solder D3 and D4 with their bodies 4 mm off the board; flat side and short lead to the square pad.
- **Panel wires:** plug them into J5 and J7 and pass them through H9 before screwing the board down. J5 and J7 can't be
  reached afterwards.
- **Fold F1 flat** over its outline on the board, body just clear of the surface. Standing up it is 14 mm tall.
- Low-profile sockets are shallow: trim the modules' pins if they don't seat fully.

## Check before ordering

1. **AirLift:** pin order VIN, 3Vo, GND, SCK, MISO, MOSI, CS, BUSY, RST, GP0, RXI, TXO, on the edge opposite the antenna.
2. **Display:** header 2.0 mm in from the left short edge, centred, pin 1 (VCC) nearest the bottom edge, front view.
3. **CAN module:** 3V3, GND, CTX, CRX, CANH, CANL, body within the outline on B.Fab.
4. **Sockets:** the heights here assume 5.0 mm sockets plus a 2.5 mm pin strip. Measure what you buy.
5. **Display pin length and gap:** the pins must reach through this board at a 5 mm gap. That takes about 7.5 mm of pin
   below the display's PCB, counting the plastic strip; about 8.5 mm is assumed. Use 4 mm standoffs if they're short, as
   long as the parts on the display's back clear the trimmed leads.

## Check results (rev L)

- **ERC:** 0 errors, 0 warnings.
- **DRC with schematic parity:** 0 errors, 0 unconnected, 0 mismatches. Six warnings: GND pads (A3, U2, A1, C4) with a
  partial pour connection, and two pin labels that touch a pad or an outline.
- Teensy nets compared with the hub carrier rev C: the same, apart from the dropped I2C pins and the renamed 3.3 V net.
  Display hole positions and pinout are the same as the hub daughter's.
- **Not built or checked against real parts.**

## Regenerating

From this folder, in Git Bash:
```
sh gen/build.sh
"C:/Program Files/KiCad/10.0/bin/python.exe" ../3dmodels/export_step.py YamuraHubSB_T41
```
The script builds the schematic, netlist and board, routes it, then runs ERC and DRC (reports in `gen/out/`).
Rebuilding discards hand edits made in KiCad.
