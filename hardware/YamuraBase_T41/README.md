# YamuraLog base board, Teensy 4.1 (rev A)

One base board for the hub and every node box. It carries the parts every box shares; the
box-specific parts go on a **daughter board** plugged into the 2x25 header J5. See
[DESIGN.md](DESIGN.md) for the survey of the existing boards, the full J5 pin table (which box uses
which pin) and the decisions behind the design.

A 2-layer, all through-hole board, 109 × 68 mm, built in KiCad 10 with the same scripted flow as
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
M3 holes. The holes are on the hub display's pattern (**102 × 54.88 mm**, MSP4031), so base,
daughter and display share four screw axes. A daughter board plugs into J5 from the front and stacks **11 mm** above the base on
M3 × 11 mm standoffs in the same four holes (8.5 mm socket + 2.5 mm pin header). The same holes take
the box standoffs underneath.

- **Teensy 4.1 (A1)** on female headers, USB at the top edge, microSD slot at the bottom edge.
  J5 sits between the Teensy's two rows: its pin tails go into the gap under the socketed Teensy.
- **12 V in (J1):** Molex Mini-Fit Jr 2-pin right-angle (5569-02A2, peg lock), pin 1 +12V, pin 2 GND. A pigtail runs to
  the box's panel quick-connect. D1 (1N5822) gives reverse-polarity protection.
- **Bus power in:** D2 (1N5822) from the bus +12V pin, so a node runs from the bus alone. D1 and D2 diode-OR onto +12V.
- **Bus power out:** F1 (Bourns MF-R110, 1.1 A PTC; its footprint is KiCad's MF-RG1100, which has the same lead spacing) and **JP1 "FEED BUS"**. Close JP1 on the **hub only**: it feeds
  +12V to the bus. Leave it open on nodes.
- **Clamp and filtering:** D3 (1.5KE20A TVS), C1 47 µF + C6 100 nF on +12V.
- **5 V:** U1 R-78E5.0-1.0 (1 A switcher), C2 47 µF + C3 100 nF. Feeds the Teensy VIN and J5.
- **3.3 V:** U2 R-78E3.3-1.0 (1 A switcher), C4 47 µF + C5 100 nF. Feeds J5 and the CAN module.
  The Teensy's own 3.3 V (net +3V3_T) stays local, with C7 220 µF + C8 10 µF hold-up for
  microSD hot-insert (hub rev C fix). It is not on J5.
- **CAN FD (A2):** 1x6 socket for the generic SN65HVD230 "VP230" breakout, pin order **3V3, GND,
  CTX, CRX, CANH, CANL**. FlexCAN_T4FD<CAN3> on Teensy pins 30 (CRX3) and 31 (CTX3).
  The module's body sits over the zone marked on the back fab layer, beside the socket; nothing tall is placed there.
- **CAN bus (J3, J4):** two Molex Mini-Fit Jr 2x2 right-angle (5569-04A2, peg lock) in parallel (bus in / bus
  out), each on a pigtail to a Mini-Fit Jr panel connector:

  | Pin | Signal |
  |---|---|
  | 1 | CAN_H |
  | 2 | CAN_L |
  | 3 | +12V bus |
  | 4 | GND |

- **Connector edge:** J1, J3 and J4 are right-angle headers in a row on the left edge (seen from
  the top), mating faces 0.5 mm in from the edge. The plugs go in sideways, so nothing on the back stands
  taller than the socketed Teensy (about 16 mm: socket 8.5, pin strip 2.5, board 1.6, USB 3). Leave about 25 mm in the box beside that edge
  for the mated plugs and the pigtail bends. The peg-lock versions are used because the flanged ones
  (5569-xxA1) are too wide for all three to fit between the mounting holes.

- **Power LED (D4, R1)** on +5V.
- **J5 daughter header:** header pin = **Teensy pin + 7** for Teensy pins 0-29, **+ 5** for 32-41.
  Pin 1 +12V, 2/3/6/49/50 GND, 4/5 +5V, 47/48 +3V3. All signals are 3.3 V logic, not 5 V tolerant.
  Full table in DESIGN.md.

## Termination

None on the board. **Remove R2 (the 120 Ω chip resistor next to CANH/CANL) from every CAN
module** before fitting it. Terminate the bus with **external plugs** at its two physical ends: a
Mini-Fit Jr 4-pin cable housing with a 120 Ω (¼ W, 1 %) resistor between pin 1 (CAN_H) and pin 2
(CAN_L). Each end box has a spare bus connector for it. With power off, CAN_H to CAN_L should
read 60 Ω on any connector.

**Mixing with older boxes:** the hub rev C board and the existing nodes use DB9s (2 CAN_L, 7 CAN_H,
3/6 GND, 9 +12V). Joining them to a Mini-Fit bus needs an adapter cable wired per the table above.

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
- **Close JP1 on the hub only.**
- **Solder J5 on the front,** everything else on the back.

## 3D models
STEP files for box design are in `../step/`; see [3dmodels](../3dmodels/README.md).

## Regenerating
Everything here is generated from `gen/design.py`. Run from this folder:
```
python gen/build_sch.py                                                   # schematic + symbol library
kicad-cli sch export netlist -o gen/out/YamuraBase_T41.net YamuraBase_T41.kicad_sch
"C:/Program Files/KiCad/10.0/bin/python.exe" gen/build_pcb.py             # footprints, placement, nets
"C:/Program Files/KiCad/10.0/bin/python.exe" gen/route.py                 # grid router + GND pours
kicad-cli sch erc -o gen/out/erc.rpt YamuraBase_T41.kicad_sch
kicad-cli pcb drc --schematic-parity -o gen/out/drc.rpt YamuraBase_T41.kicad_pcb
```
Rebuilding this way discards any hand edits made in KiCad.

Fab outputs: `fab/YamuraBase_T41_gerbers.zip` (Gerbers + Excellon drill) and
`fab/YamuraBase_T41_BOM.csv`. The BOM lists the board's footprints only. Also order:
2 × 1x24 female headers for the Teensy, a 1x6 female header for A2 (the BOM line is the socket
footprint, not the module), the CAN module itself, a jumper shunt for JP1, Mini-Fit Jr housings and crimps for the pigtails and terminator plugs,
the panel connectors, and M3 × 11 mm standoffs for the daughter. Renders and layer plots are in `docs/`.

## Check results (rev A)
- **ERC:** 0 errors, 0 warnings.
- **DRC with schematic parity:** 0 unconnected pads, 0 board/schematic mismatches, 0 errors.
- **Remaining DRC warnings, not errors:**
  - 50 × *PTH inside courtyard*: J5's pins sit inside the Teensy's courtyard. That's deliberate:
    J5 is on the front between the Teensy's rows, and its pin tails sit in the 8.5 mm gap under the socketed
    Teensy. The rule is set to warning in the project file.
  - 2 × *starved thermal*: two GND pads with a partial pour connection; both are also connected by
    tracks (same as the hub carrier).
- **Not checked on hardware.** Before ordering, check the VP230 module's pin order against the
  socket (3V3, GND, CTX, CRX, CANH, CANL) and that its body clears the parts beside it.
