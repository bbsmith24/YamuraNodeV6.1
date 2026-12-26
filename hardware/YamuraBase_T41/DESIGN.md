# YamuraLog base board + daughter-board interface (design proposal, draft for approval)

One base board for the hub and every node box: the parts all boxes share. A daughter board on a
50-pin header carries the box-specific parts (AirLift, display, IMU, GPS, ESP32, A/D input
conditioning, OBD-II transceiver, and so on).

Status: **proposal, waiting for approval**. Nothing is laid out yet.

## What the survey found

| Source | Pins / parts it uses |
|---|---|
| Hub carrier rev C (`YamuraHubV6.1/hardware/YamuraHub_T41`) | 12 V in on J1 → D1 1N5822 → TVS 1.5KE20A → R-78E5.0 (5 V); Teensy's own 3V3 for the CAN board; 220 µF + 10 µF hold-up on 3V3 (SD hot-insert); Waveshare SN65HVD230 on a 4-pin socket (CAN3 30/31); 2 × DB9 male in parallel; 1.1 A PTC to DB9 pin 9. Box-specific: AirLift (SPI 11/12/13, CS 5, RST 6, BUSY 9), display (CS 15, DC 2, RST 4), buttons 16/17/18, LEDs 21/22, I2C2 24/25 spare |
| YamuraNode_AD | A0-A7 = pins 14-21 (8 ports, analog or digital); LED 13 |
| YamuraNode_Accel (IMU) | I2C 18/19 (MPU6050 / LSM9DS1); LED 13 |
| YamuraNode_GPS | I2C 18/19 (u-blox); LEDs 13, 22 (`GNSS_CS 10` is defined but unused) |
| YamuraNode_GPSRTK (4.1) | I2C 18/19 (ZED-F9P); Serial2 7/8 to the ESP32 NTRIP bridge; LEDs 13, 22 |
| YamuraNode_IRTire | I2C 18/19 (MLX90621); LED 13 |
| YamuraNode_Speed | ID jumpers 1/2/3; wheel inputs 5/6/7/8 (interrupts); LED 13 |
| YamuraNode_RPM | tach input 5 (H11L1 opto); shift light 9; LED 13 |
| YamuraNode_OBDII | **CAN1 22 (CTX1) / 23 (CRX1)** to a second transceiver, car bus (no termination); LED 13 |
| YamuraNode_BT | Serial2 7/8 to an ESP32; ESP32 EN on pin 2; LED 13 |
| YamuraNode_Analyze (4.1) | CAN3 only; LED 13 |

Common to every box: Teensy 4.1, 12 V in, 5 V and 3.3 V, filtering, CAN3 → SN65HVD230 → bus
connector (DB9 on the existing boxes; Molex Mini-Fit Jr on this board).
No node project has a hardware folder yet; the hub carrier is the only KiCad design, and its
scripted flow (`gen/design.py` → schematic → netlist → board → grid router) is reused here.

## Base board contents

| Block | Parts | Notes |
|---|---|---|
| Teensy 4.1 | 2 × 1x24 female sockets | USB at one board edge, microSD slot at the opposite edge (hub card swap) |
| 12 V in | J1 Molex Mini-Fit Jr 2-pin right-angle header (5569-02A2), D1 1N5822 | for the hub, or a node powered on its own; a pigtail runs to a panel quick-connect |
| Bus power in | D2 1N5822 from the bus +12V pin | nodes are powered from the bus; D1/D2 diode-OR onto +12V |
| Bus power out | F1 1.1 A PTC + **JP1 "FEED BUS"** | close on the hub only: +12V → F1 → bus +12V |
| Transient clamp | D3 1.5KE20A on +12V, C 47 µF 35 V + 100 nF | same as the hub |
| 5 V | U1 R-78E5.0-1.0 (1 A switcher), 47 µF + 100 nF out | Teensy VIN, header +5V |
| 3.3 V | **U2 R-78E3.3-1.0 (1 A switcher)**, 47 µF + 100 nF out | header +3V3 and the CAN module. The Teensy's own 3V3 (≈250 mA spare) can't carry an ESP32 or AirLift transmitting |
| Teensy 3V3 hold-up | 220 µF low-ESR + 10 µF on the Teensy's 3V3 pin | hub rev C fix for SD hot-insert; this rail is NOT on the header |
| CAN3 | 1x6 socket for the generic SN65HVD230 "VP230" breakout: **3V3, GND, CTX, CRX, CANH, CANL** (2.54 mm) | the user's modules (photo 2026-12-20); CANH/CANL go straight through the socket, no flying wires. The module's **R2 (next to CANH/CANL) is its 120 Ω terminator: remove it** |
| Termination | **none on the board**: external DB9 terminator plug | see Termination below |
| CAN bus | J3, J4 Molex Mini-Fit Jr 2x2 right-angle headers (5569-04A2), in parallel (pass-through) | **replaces the DB9s** (see CAN bus connectors below); each wired by a short pigtail to a Mini-Fit Jr panel-mount connector |
| Power LED | 3 mm LED + 1 k on +5V | optional, shows the box is powered |
| Daughter header | J5 2x25, 2.54 mm | see the pinout table below |
| Mounting | 4 × M3 on a 102 × 54.88 mm pattern (the hub display's holes); board 109 × 68 mm | shared by the box standoffs (below), the daughter standoffs (above) and, on the hub, the display standoffs: one set of screw axes |

All through-hole, 2 layers, like the hub carrier. Every Teensy pin except CAN3 (30/31) goes to the header,
so a new box never needs a base-board change.

### Mechanical stack (proposed)

The hub carrier rev B puts all its parts on the back so the display can sit flat on the front.
The base board does the same:

- **Back side:** Teensy, regulators, caps, CAN module, Molex headers: everything.
- **No connector is tied to a board edge:** every external connection (12 V, both CAN bus
  connectors) is a panel connector on a pigtail, so the board can sit anywhere in the box.
- **Front side:** only J5 (2x25 female socket) and the mounting holes.
- **Daughter:** plugs into J5 with a 2x25 male header on its underside. A standard 8.5 mm
  socket plus a 2.5 mm pin header gives an **11 mm board-to-board stack**, held by M3 × 11 mm standoffs on the
  four base corner holes. The daughter can be any size; the reference outline matches the
  base outline and hole pattern.
- **Ribbon option:** a 2x25 shrouded box header fits the same J5 footprint, so a daughter (or a
  panel) can also be connected with a 50-way IDC ribbon cable instead of stacking.

### CAN bus connectors (decided 2026-12-20: Molex instead of DB9)

Each box has two Mini-Fit Jr 4-pin panel connectors wired in parallel (bus in and bus out),
each on a pigtail to a 2x2 Mini-Fit Jr header on the board (J3, J4). Smaller than a DB9, latching,
and easier to plug and unplug.

| Mini-Fit pin | Signal | Was DB9 pin |
|---|---|---|
| 1 | CAN_H | 7 |
| 2 | CAN_L | 2 |
| 3 | +12V bus | 9 |
| 4 | GND | 3, 6, shell |

CAN_H and CAN_L share one row so the pair can stay twisted up to the housing. A short to +12V on
pin 3 can't damage the transceiver: the SN65HVD230 bus pins are rated −4 to +16 V.
Use the same family and gender throughout so any cable fits any box (cables: plug housing both ends;
boxes: panel-mount receptacle).

**Compatibility:** the hub rev C board and the existing node boxes have DB9s. Mixing them on one
bus needs an adapter cable (DB9 female ↔ Mini-Fit Jr, wired per the table above).

### Termination

The SN65HVD230 modules each have a built-in 120 Ω terminator (with a hub and a node both
fitted that's how the bus read 30 Ω). Termination is taken off the boards entirely and done with
**external terminator plugs** (decided 2026-12-20):

1. **Remove the 120 Ω chip resistor from every module** before fitting it (with the module
   unpowered, CANH-CANL should read open, not 120 Ω). No box terminates the bus by itself.
2. **Terminator plug:** a Mini-Fit Jr 4-pin cable housing (the same as a cable end) with a
   120 Ω resistor (¼ W, 1 %) between **pin 1 (CAN_H) and pin 2 (CAN_L)**, nothing else connected.
3. Every box has two bus connectors in parallel, so the box at each physical end of the bus has
   one spare: plug a terminator into it. Two plugs per bus.
4. Check with power off: CAN_H to CAN_L on any bus connector should read **60 Ω**.

### CAN1 for the OBD-II box

OBD-II uses CAN1 (pins 22/23, header pins 29/30). The second transceiver goes on the OBD
daughter, not the base board: only one box needs it, and its module must have its terminator
removed with no jumper option (the car's bus is already terminated). CAN2 (pins 0/1) is on the
header too, for any future box.

## Daughter header J5 pinout (2x25, 2.54 mm)

Pin 1 top-left, odd pins in one row, even in the other. **Header pin = Teensy pin + 7** for Teensy
pins 0-29, **+5** for 32-41. +12V sits between grounds, away from +3V3. All signals are 3.3 V logic,
**not 5 V tolerant**.

| J5 | Signal | Teensy alt functions | Used by |
|---|---|---|---|
| 1 | **+12V** (after D1/D2, unfused) | | RPM shift light, sensor supplies |
| 2 | GND | | |
| 3 | GND | | |
| 4 | **+5V** (U1) | | Hub: AirLift VIN, display VCC + backlight |
| 5 | **+5V** | | |
| 6 | GND | | |
| 7 | D0 | RX1, CRX2, CS1 | CAN2 RX (spare) |
| 8 | D1 | TX1, CTX2, MISO1 | Speed: ID jumper 1; CAN2 TX (spare) |
| 9 | D2 | PWM | Hub: TFT_DC. BT: ESP32 EN. Speed: ID jumper 2 |
| 10 | D3 | PWM | Speed: ID jumper 3 |
| 11 | D4 | PWM | Hub: TFT_RST |
| 12 | D5 | PWM | Hub: WIFI_CS. RPM: tach in. Speed: wheel 0 |
| 13 | D6 | PWM | Hub: WIFI_RST. Speed: wheel 1 |
| 14 | D7 | **RX2** | BT, GPSRTK: ESP32 link. Speed: wheel 2 |
| 15 | D8 | **TX2** | BT, GPSRTK: ESP32 link. Speed: wheel 3 |
| 16 | D9 | PWM | Hub: WIFI_BUSY. RPM: shift light |
| 17 | D10 | **CS** | (spare SPI chip select) |
| 18 | D11 | **MOSI** | Hub: AirLift + display |
| 19 | D12 | **MISO** | Hub: AirLift |
| 20 | D13 | **SCK**, on-board LED | Hub: AirLift + display. All nodes: status LED (see note) |
| 21 | D14 | A0, TX3 | A/D port 0 |
| 22 | D15 | A1, RX3 | A/D port 1. Hub: TFT_CS |
| 23 | D16 | A2, RX4, SCL1 | A/D port 2. Hub: button SELECT |
| 24 | D17 | A3, TX4, SDA1 | A/D port 3. Hub: button UP |
| 25 | D18 | A4, **SDA** | A/D port 4. IMU, GPS, GPSRTK, IR tire: I2C. Hub: button DOWN |
| 26 | D19 | A5, **SCL** | A/D port 5. IMU, GPS, GPSRTK, IR tire: I2C |
| 27 | D20 | A6, TX5 | A/D port 6 |
| 28 | D21 | A7, RX5 | A/D port 7. Hub: LED REC |
| 29 | D22 | A8, **CTX1** | OBD-II: car CAN. Hub: LED GPS. GPS, GPSRTK: LED |
| 30 | D23 | A9, **CRX1** | OBD-II: car CAN |
| 31 | D24 | A10, TX6, SCL2 | Hub: I2C2 (spare GPS) |
| 32 | D25 | A11, RX6, SDA2 | Hub: I2C2 (spare GPS) |
| 33 | D26 | A12, MOSI1 | (spare: A/D ports 8+) |
| 34 | D27 | A13, SCK1 | (spare) |
| 35 | D28 | RX7 | (spare UART) |
| 36 | D29 | TX7 | (spare UART) |
| 37 | D32 | | (spare GPIO) |
| 38 | D33 | | (spare GPIO) |
| 39 | D34 | RX8 | (spare UART) |
| 40 | D35 | TX8 | (spare UART) |
| 41 | D36 | PWM | (spare GPIO) |
| 42 | D37 | PWM | (spare GPIO) |
| 43 | D38 | A14, CS1 | (spare: A/D ports 8+) |
| 44 | D39 | A15, MISO1 | (spare: A/D ports 8+) |
| 45 | D40 | A16 | (spare: A/D ports 8+) |
| 46 | D41 | A17 | (spare: A/D ports 8+) |
| 47 | **+3V3** (U2, 1 A) | | ESP32, AirLift logic, sensors, I2C pull-ups |
| 48 | **+3V3** | | |
| 49 | GND | | |
| 50 | GND | | |

Totals: 40 signals (every Teensy 4.1 edge pin except CAN3), 8 UARTs (Serial1-8), 2 SPI buses
(SPI and SPI1), 3 I2C buses, 18 analog inputs, CAN1 and CAN2; power 1 × 12 V, 2 × 5 V, 2 × 3.3 V, 5 × GND.

### Notes for daughter designs

- **Pin 13 is both SCK and the Teensy's LED.** Most node firmware blinks pin 13 as its status
  LED. That's fine on a box with no SPI daughter, but a daughter that uses SPI must move the status LED
  elsewhere (the GPSRTK already uses 22).
- **I2C pull-ups go on the daughter** (to +3V3), since the base board has no I2C parts.
- **Power-up from USB only:** with the Teensy's VUSB-VIN pad cut (as on the hub), a USB-only
  bench setup runs the Teensy but not U1/U2. A daughter part on +3V3 is then unpowered while
  Teensy pins may drive it. Use series resistors on links to powered-off parts (as the GPSRTK ESP32 link
  already does), or bench with 12 V applied.
- Current budget: +5V and +3V3 are 1 A each from separate switchers; the Teensy takes
  ~100 mA of the 5 V.

## Node boxes (decided 2026-12-26: base + daughter)

Every node uses this base board with a daughter on J5. The hub has its own single board instead
(`YamuraHubSB_T41`), to keep its box low. On nodes leave **JP1 open**: they're powered from the bus.

Ten node types need four daughter designs, each fitted only with the parts its node uses:

| Daughter (proposed) | Nodes | On the daughter | Teensy pins |
|---|---|---|---|
| **Sensor** | Accel, GPS, GPSRTK, IRTire, BT | I2C connector + pull-ups, sensor mounting, ESP32 socket (GPSRTK, BT) with 1 k in series on the data lines, status LED outputs | I2C 18/19, Serial2 7/8, ESP32 EN 2, LEDs 13/22 |
| **A/D** ([YamuraADDaughter_T41](../YamuraADDaughter_T41/README.md), designed) | AD | 8 analog/digital inputs; jumpers per port for sensor supply (3.3/5/12 V), range and pull-up | 14-21, LED 13 |
| **Pulse** | Speed, RPM | 4 wheel-speed inputs, node ID jumpers, H11L1 tach opto, shift-light transistor | 5-8, 1/2/3, 9 |
| **OBD-II** | OBDII | second SN65HVD230 module (terminator removed), connector to the car's CAN | CAN1 22/23 |
| none | Analyze | base board alone | - |

- **Pin 5 is wheel input 0 on Speed and the tach input on RPM.** Fit the parts for one or the other, or add a jumper.
- **Firmware:** pin numbers don't change, but AD, Accel, GPS, IRTire, Speed, RPM, OBDII and BT still build for
  `teensy40`. Each must be built for `teensy41` when it moves to this base.
- **On hold (2026-12-26):** the Sensor daughter, until the GPS and RTK modules are chosen. The IMU's LSM9DS1 breakout is
  discontinued; proposed replacement: Adafruit 4502 (ISM330DHCX, 6-axis). The firmware never used the magnetometer.
- **Still needed before layout:** the sensor and ESP32 modules' sizes and pin orders; the wheel-speed sensors'
  supply and output voltages (Teensy inputs are 3.3 V only); the panel connectors for the sensor cables.

## Decisions (agreed with the user 2026-12-20)

1. **Header:** 2x25 with every Teensy pin except CAN3.
2. **Mechanical:** all base parts on the back, daughter stacked on the front at 11 mm on the four
   corner M3 holes.
3. **CAN transceiver:** Waveshare SN65HVD230 module in a socket, its 120 Ω removed.
   **Termination:** external terminator plugs.
4. **3.3 V:** separate 1 A R-78E3.3 for the header and CAN module; the Teensy's own 3V3 stays
   local with the hold-up caps.
5. **Power:** 12 V on a Molex Mini-Fit Jr 2-pin header, pigtail to a panel quick-connect (panel
   part still to choose: Deutsch DT, Powerpole, GX12 or XT60); bus power diode-ORed in; JP1 feeds the bus on the hub.
6. **CAN bus connectors:** Molex Mini-Fit Jr 4-pin panel connectors on pigtails, replacing the DB9s.
7. **OBD-II second transceiver** on the OBD daughter, not the base.
8. **Holes (2026-12-20, from the hub daughter layout):** on the display's 102 × 54.88 mm pattern, base 109 mm wide.
   The first layout (93 × 61 at the corners of a 100 mm board) put the stack hardware within 5.4 mm of the display's.
9. **Right-angle Mini-Fit headers (2026-12-21):** J1, J3, J4 are 5569-xxA2 (peg lock) at the left edge, facing
   out, instead of vertical 5566s. The mated vertical plugs stood about 25 mm off the back and set the
   box height. Right-angle headers bring that down to the socketed Teensy, about 16 mm, which makes the hub
   box about 52 mm tall. The flanged 5569-xxA1 are too wide for all three to fit between the holes.
10. **Location:** `YamuraNodeV6.1/hardware/YamuraBase_T41` (not confirmed; easy to move).
