# YamuraLog hub, single board (rev F)

The whole hub on one board, for the lowest box: Teensy 4.1, Adafruit AirLift, CAN FD transceiver, 5 V and
3.3 V supplies, and the 4.0" display, soldered in. It replaces the
[YamuraBase_T41](../YamuraBase_T41/README.md) + [YamuraHubDaughter_T41](../YamuraHubDaughter_T41/README.md)
stack where height matters. Pins come from `YamuraHubV6.1/src/main.h` (teensy41 branch), so the hub
firmware runs unchanged. It has the same DB9 female bus connectors as the base board.

2-layer, all through-hole, **122 × 85 mm**, built in KiCad 10 from `gen/design.py`.

## Box size (inside, approximate)

**127 × 88 × 27.5 mm** (length × width × height): 15 mm standoffs + 1.6 board + 5 display gap + 5.45 display + about
0.5 clearance under the lid. The bottom long edge goes **against the box wall**, with cut-outs for the two DB9s and the
power switch.

**Buttons and LEDs are on the board**, below the display, and reach through holes in a 2 mm lid: SW1-SW3 are 13 mm tall, so
their tops come about level with the outside of the lid; D3 and D4 stand 4 mm off the board. Hole centres, in mm from the
board's top-left corner, seen from the front:

| | x | y |
|---|---|---|
| SEL, UP, DOWN | 14, 30, 46 | 68.8 |
| REC, GPS LEDs | 57, 64.8 | 68.8 |
| Box screws H5-H8 | 3.5, 118.5, 3.5, 118.5 | 3.9, 3.9, 66, 80 |

**Power switch:** a mini rocker (KCD11 type, about 10.5 × 15 mm, 18 mm deep) lies flat in front of the board and goes
through the same wall as the DB9s, centred at x = 101, 5.25 mm above the board's front. Its wires go through hole H9 to J7
on the back. **Size and cut-out are approximate: measure the switch before cutting.**

`../step/YamuraHubSB_box.step` is the model to design the box around.

## Layout

| Where | What |
|---|---|
| Front | the display, soldered into J2; it covers the top 68 mm of the board on 4 M3 holes (102 × 54.88 mm). Below it: SW1-SW3 buttons and D3/D4 LEDs |
| Back | everything else, including J7 power switch and the optional J5 buttons and J6 LEDs, right of the DB9s with a gap for the Teensy's USB plug; 12.5 mm maximum height |
| Bottom long edge | J3/J4, the CAN DB9s (back side), 34 mm apart, through the box wall |
| Top edge | Teensy's microSD slot |
| Above the bottom edge, right | Teensy's USB, about 22 mm from the box wall: open the box to plug in; a right-angle cable may be needed |
| Left edge | AirLift antenna, no copper under it: keep metal away from this end of the box |

**Box mounting:** four M3 holes, H5-H8, outside the display, so their screws go in **from the front with the display fitted**.
The display's own holes, H1-H4, only hold the display. The DB9 jackscrews hold the DB9 edge to the box wall.

**J5 and J6 are only needed for buttons or LEDs on the panel instead.** Extra buttons work alongside SW1-SW3, but fit LEDs in
one place only: D3/D4 or J6.

## Connectors

| Ref | Part | Pins |
|---|---|---|
| J3, J4 | DB9 female, right-angle, in parallel | 2 CAN_L, 7 CAN_H, 3/6/shell GND, 9 +12V bus |
| J5 (back) | JST XH 4-pin, right-angle (S4B-XH-A) | SEL (D16), UP (D17), DOWN (D18), GND |
| J6 (back) | JST XH 3-pin, right-angle (S3B-XH-A) | REC red (D21), GPS green (D22), GND; 330 Ω on the board |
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
| 4 | M3 standoff, 5 mm, female-female, with 8 screws | board to display, H1-H4 |
| 4 | M3 standoff, 15 mm | box floor to board, H5-H8, screwed from the front |
| 1 | JST XHP-2 housing + 2 SXH-001T-P0.6 crimps, and a KCD11-type SPST rocker switch | J7 power switch |
| 1 each | JST XHP-4 and XHP-3 housings + 7 SXH-001T-P0.6 crimps (22-28 AWG) | J5, J6: only for buttons or LEDs on the panel |
| 2 pairs | 4-40 jackscrews | DB9s to the box wall |

## Assembly

- **Cut the Teensy's VUSB-VIN pad**, and **remove R2 (120 Ω) from the CAN module**.
- **Solder the display last.** It covers every joint on the front. Test it on jumper wires first, since it's hard to remove.
- **Trim every lead on the front to 1.5 mm or less** and check for shorts first: the display is 5 mm above it, and its own
  parts hang up to 2.2 mm down.
- **Fitting the display:** unplug the AirLift, bolt the display on with the 5 mm standoffs, then solder its 14 pins from the
  back. Trim them to about 1 mm and cover them with Kapton tape before plugging the AirLift back in.
- **LEDs:** solder D3 and D4 with their bodies 4 mm off the board; flat side and short lead to the square pad.
- **Power switch:** plug its wires into J7, pass them through H9 and out of the switch's cut-out before fitting the board, then
  connect the switch and push it in from outside. J7 can't be reached once the board is screwed down.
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

## Check results (rev F)

- **ERC:** 0 errors, 0 warnings.
- **DRC with schematic parity:** 0 errors, 0 unconnected, 0 mismatches. Two warnings: GND pads (J6, SW3) with a
  partial pour connection.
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
