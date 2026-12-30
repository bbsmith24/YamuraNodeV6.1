# YamuraLog base board, Teensy 4.1 (rev C)

One base board for every node box (the hub has its own board, [YamuraHubSB_T41](../YamuraHubSB_T41/README.md)).
It carries the parts every box shares; the box-specific parts go on a **daughter board** plugged into the 2x25 header J5. See
[DESIGN.md](DESIGN.md) for the survey of the existing boards, the full J5 pin table (which box uses
which pin) and the decisions behind the design.

A 2-layer, all through-hole board, 99.5 × 68 mm (inside the board makers' cheap 100 × 100 mm size), built in KiCad 10 with the same scripted flow as
the hub carrier (`YamuraHubV6.1/hardware/YamuraHub_T41`).

| File | Contents |
|---|---|
| `YamuraBase_T41.kicad_pro / .kicad_sch / .kicad_pcb` | KiCad project, schematic and board |
| `YamuraBase.pretty` | Project footprints: `Teensy41`, and `Daughter_Interface` (reference for daughter boards) |
| `YamuraBase.kicad_sym` | Project symbols: Teensy 4.1, CAN breakout, daughter header (pins named with the Teensy alt functions) |
| `DESIGN.md` | Design proposal, J5 pinout, decisions |
| `gen/` | Scripts that generate the whole design from `gen/design.py` |

## What's on it

**Layout:** every part is on the **back**; the front carries only J5 (2x25 female socket) and the four
M3 holes. The holes are **92.5 × 54.88 mm** apart, 3.5 mm in from the left and right
edges. A daughter board plugs into J5 from the front and stacks **11 mm** above the base on
M3 × 11 mm standoffs in the same four holes (8.5 mm socket + 2.5 mm pin header). The same holes take
the box standoffs underneath.

- **Teensy 4.1 (A1)** on female headers, USB at the top edge, microSD slot at the bottom edge.
  J5 sits between the Teensy's two rows: its pin tails go into the gap under the socketed Teensy.
- **12 V in:** from the bus, pin 9 of J3 or J4, through D2 (1N5822, reverse polarity) to +12V. See Power below.
- **Clamp and filtering:** D3 (1.5KE20A TVS), C1 47 µF + C6 100 nF on +12V.
- **5 V:** U1 R-78E5.0-1.0 (1 A switcher), C2 47 µF + C3 100 nF. Feeds the Teensy VIN and J5.
- **3.3 V:** U2 R-78E3.3-1.0 (1 A switcher), C4 47 µF + C5 100 nF. Feeds J5 and the CAN module.
  The Teensy's own 3.3 V (net +3V3_T) stays local, with C7 220 µF + C8 10 µF hold-up for
  microSD hot-insert (hub rev C fix). It is not on J5.
- **CAN FD (A2):** 1x6 socket for the generic SN65HVD230 "VP230" breakout, pin order **3V3, GND,
  CTX, CRX, CANH, CANL**. FlexCAN_T4FD<CAN3> on Teensy pins 30 (CRX3) and 31 (CTX3).
  The module's body sits over the zone marked on the back fab layer, beside the socket; nothing tall is placed there.
- **CAN bus (J3, J4):** two right-angle DB9 **females** soldered to the board, in parallel (bus in / bus out):

  | Pin | Signal |
  |---|---|
  | 2 | CAN_L |
  | 7 | CAN_H |
  | 3, 6, shell | GND |
  | 9 | +12V bus |

- **Bottom edge:** J3 and J4 sit side by side (34 mm apart) next to the Teensy's microSD slot. Their flanges are just
  outside the board edge, so this edge goes against the box wall, with two DB9 cut-outs; the jackscrews hold
  board and wall together.
- **Height:** nothing on the back is taller than the socketed Teensy, about 16 mm (socket 8.5, pin strip 2.5,
  board 1.6, USB 3). The DB9s are 12.5 mm.

- **Power LED (D4, R1)** on +5V.
- **J5 daughter header:** header pin = **Teensy pin + 7** for Teensy pins 0-29, **+ 5** for 32-41.
  Pin 1 +12V, 2/3/6/49/50 GND, 4/5 +5V, 47/48 +3V3. All signals are 3.3 V logic, not 5 V tolerant.
  Full table in DESIGN.md.

## Power

All 12 V comes in on the bus, on DB9 pin 9. There's no separate power connector on any box. **One power pigtail**
plugs into the spare DB9 of the box at one end of the bus and feeds every box:

| Pigtail DB9 (male) | Wire |
|---|---|
| pin 9 | +12V, through the 3 A inline fuse (close to the battery or fuse box) and the on/off switch |
| pins 3 and 6 | ground, both |
| pins 2 to 7 | 120 Ω resistor, inside the hood |

- **The resistor matters:** the pigtail takes the DB9 a terminator plug would use, so it has to be that end's terminator
  too. The other end of the bus gets an ordinary terminator plug.
- **Use only one.** Don't also power the bus from an older rev C hub, which feeds pin 9 from its own 12 V connector.
- **The 3 A fuse protects the cables and the DB9 pins.** Don't fit a bigger one without checking the connectors' rating.
- **Unplugging a cable mid-bus** cuts power to every box beyond it, so stop logging first.

## Termination

None on the board. **Remove R2 (the 120 Ω chip resistor next to CANH/CANL) from every CAN
module** before fitting it. Terminate the bus with
**external plugs** at its two physical ends: a DB9 **male** with a 120 Ω (¼ W, 1 %) resistor between pin 2 (CAN_L)
and pin 7 (CAN_H). Each end box has a spare bus connector for it. With power off, CAN_H to CAN_L should
read 60 Ω on any connector.

**Cables:** DB9 male to male, straight through, with pins 2, 3, 6, 7 and 9 all wired. **Never use a null-modem
cable:** it swaps pins 2 and 3, which grounds CAN_L. Pin 9 carries 12 V, so don't plug the bus into a PC serial port.

**Mixing with older boxes:** the pinout is the hub rev C board's, so no adapter is needed, only the right
genders: rev C has DB9 males, so its cable is female at that end.

## Daughter boards

`YamuraBase.pretty/Daughter_Interface` is a reference footprint for a daughter layout: the 2x25
pads at J5's positions, the four M3 holes and the base outline (F.Fab and Dwgs.User). Its origin is
the base board's top-left corner. Place it at (0, 0), front side, and fit a 2x25 male pin header on the
daughter's **underside** in those pads. The pin numbering is then the same as J5, seen from the top. A daughter can
be any size; this outline is the base board's.

A 2x25 shrouded box header fits J5's footprint too, if a box would rather use a 50-way IDC ribbon
than stacking.

Daughter design notes:
- **Pin 13 is SCK and the Teensy's LED.** Most node firmware blinks it as the status LED; a
  daughter that uses SPI needs the status LED moved (the GPSRTK already uses pin 22).
- **I2C pull-ups go on the daughter** (to +3V3).
- **USB-only power:** with the VUSB-VIN pad cut, U1/U2 are off on USB alone. Put series resistors
  on links to parts that may be unpowered while the Teensy drives them, or bench with 12 V applied.
- **OBD-II box:** its second transceiver (CAN1, Teensy 22/23 = J5 29/30) goes on the daughter, with
  its terminator removed (the car's bus is already terminated).

## Assembly notes
- **Cut the Teensy's VUSB-VIN pad** on its underside.
- **Remove R2 on the CAN module.**
- **Mount the module** with its body over the marked zone beside A2 (either face of the module
  works; the pin order on the socket is what matters).
- **Solder J5 on the front,** everything else on the back.

## 3D models
STEP files for box design are in `../step/`; see [3dmodels](../3dmodels/README.md).

## Regenerating
Everything here is generated from `gen/design.py`. From this folder, in Git Bash:
```
sh gen/build.sh
"C:/Program Files/KiCad/10.0/bin/python.exe" ../3dmodels/export_step.py YamuraBase_T41
```
The script builds the schematic, netlist and board, routes it, then runs ERC and DRC (reports in `gen/out/`).
Rebuilding this way discards any hand edits made in KiCad.

Fab outputs: `fab/YamuraBase_T41_gerbers.zip` (Gerbers + Excellon drill) and
`fab/YamuraBase_T41_BOM.csv`. The BOM lists the board's footprints only. Also order:
2 × 1x24 female headers for the Teensy, a 1x6 female header for A2 (the BOM line is the socket
footprint, not the module), the CAN module itself,
DB9 jackscrews (4-40) for the box wall, DB9 males for cables and terminators, and M3 × 11 mm standoffs for the daughter. Renders and layer plots are in `docs/`.

## Check results (rev C)
- **ERC:** 0 errors, 0 warnings.
- **DRC with schematic parity:** 0 unconnected pads, 0 board/schematic mismatches, 0 errors.
- **Remaining DRC warnings, not errors:**
  - 50 × *PTH inside courtyard*: J5's pins sit inside the Teensy's courtyard. That's deliberate:
    J5 is on the front between the Teensy's rows, and its pin tails sit in the 8.5 mm gap under the socketed
    Teensy. The rule is set to warning in the project file.
  - 3 × *starved thermal*: GND pads with a partial pour connection; all are also connected by
    tracks (same as the hub carrier).
- **Not checked on hardware.** Before ordering, check the VP230 module's pin order against the
  socket (3V3, GND, CTX, CRX, CANH, CANL) and that its body clears the parts beside it.
