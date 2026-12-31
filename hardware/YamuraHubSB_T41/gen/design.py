"""YamuraLog hub - single board: Teensy 4.1 + AirLift + 5 V / 3.3 V + CAN transceiver + display.

Single source of truth for parts, placement and connectivity (same scripted flow as YamuraBase_T41).
Replaces the base + hub daughter stack where box height matters. Pins from YamuraHubV6.1 src/main.h
(teensy41 branch), so the hub firmware runs unchanged.

Layout (coordinates are the top view, display side):
  * FRONT: the MSP4031 display, its pins soldered into J2, 5 mm above the board on 4 shared M3 holes, and two LEDs.
  * BACK: everything else, no taller than about 12.5 mm (low-profile 5 mm sockets, fuse folded flat).
  * The board runs 22 mm on below the display. The CAN DB9s (back) sit on that bottom edge, through the
    box wall. The buttons and power switch are on the panel; J5 and J7 are on the BACK, beside the
    DB9s; keep x 86-98 clear between them for the Teensy's USB plug.
  * microSD slot at the top edge, USB towards the bottom edge, over the strip.
"""

BOARD_W, MAIN_H = 116.0, 71.5           # display 108 x 60.88, + 4 mm each side and 3.5 mm on top for the corner screws
BOARD_H = MAIN_H + 22.0                 # + the strip with the LEDs and DB9s
TITLE = "YamuraLog hub - single board"
REV = "M"                               # M: display header J2 turned round, pin 1 at the top as on the real MSP4031; CAN module socket A2 turned round for a module fitted chip side up. L: J5 and J7 up against the Teensy, more room for their plugs. K: 116 mm wide, box screws in the 4 corners, buttons back on the panel (J5), LEDs centred under the display. J (no I): buttons 25 mm apart for race gloves. H: panel button and LED connectors J5/J6 removed, 11.5 mm buttons. G: strip 5 mm further from the display. F: 8 mm shorter, box screws clear of the display, buttons and LEDs on board. E: J5-J7 on the back. D: power switch connector J7. C: display soldered in (no socket). B: DB9 females for the bus instead of Mini-Fit Jr; all power from the bus
NAME = "YamuraHubSB_T41"
LIB = "YamuraHubSB"

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

# Net classes: (track width mm, nets)
NETCLASS = {
    "Power12": (1.0, ["+12V_IN", "+12V", "+12V_BUS", "+12V_SW"]),
    "Power5":  (0.8, ["+5V"]),
    "Power3":  (0.5, ["+3V3", "+3V3_T"]),
    "Gnd":     (0.6, ["GND"]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+12V_IN", "+12V", "+12V_BUS", "+12V_SW", "+5V", "+3V3", "+3V3_T"]

# ---------------------------------------------------------------------------
# Teensy 4.1 pinout, DIP-style numbering of the 48 edge pins (top view, USB up):
# left row top->bottom = 1..24, right row bottom->top = 25..48
TEENSY_LEFT = ["GND", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12",
               "3V3", "24", "25", "26", "27", "28", "29", "30", "31", "32"]
TEENSY_RIGHT_TOP_DOWN = ["VIN", "GND", "3V3", "23", "22", "21", "20", "19", "18", "17", "16",
                         "15", "14", "13", "GND", "41", "40", "39", "38", "37", "36", "35", "34", "33"]
TEENSY_PINS = {}            # pad number -> name
for i, n in enumerate(TEENSY_LEFT):
    TEENSY_PINS[str(i + 1)] = n
for k, n in enumerate(TEENSY_RIGHT_TOP_DOWN):
    TEENSY_PINS[str(48 - k)] = n

TEENSY_NETS = {"VIN": "+5V", "3V3": "+3V3_T", "GND": "GND",      # +3V3_T: the Teensy's own 3.3 V, local
    "2": "TFT_DC", "4": "TFT_RST", "15": "TFT_CS",
    "5": "WIFI_CS", "6": "WIFI_RST", "9": "WIFI_BUSY",
    "11": "MOSI", "12": "MISO", "13": "SCK",
    "16": "BTN_SELECT", "17": "BTN_UP", "18": "BTN_DOWN",
    "21": "LED_REC_DRV", "22": "LED_GPS_DRV",
    "30": "CAN_RX", "31": "CAN_TX"}               # FlexCAN_T4FD<CAN3>
teensy_pinnets = {num: TEENSY_NETS[n] for num, n in TEENSY_PINS.items() if n in TEENSY_NETS}

# ---------------------------------------------------------------------------
# Display MSP4031: PCB 108 x 60.88, M3 holes 3.0 mm in from each edge, 14-pin header 2.0 mm in from
# the left short edge, centred, pin 1 (VCC) nearest the TOP edge (front view; LCD wiki MSP4031 size drawing, 2023-11-16)
DISP_W, DISP_H = 108.0, 60.88
DISP_X0, DISP_Y0 = (BOARD_W - DISP_W) / 2, 7.06
DISP_HOLES = [(DISP_X0 + 3.0, DISP_Y0 + 3.0), (DISP_X0 + 105.0, DISP_Y0 + 3.0),
              (DISP_X0 + 3.0, DISP_Y0 + 57.88), (DISP_X0 + 105.0, DISP_Y0 + 57.88)]
DISP_HDR_X, DISP_HDR_PIN1_Y = DISP_X0 + 2.0, DISP_Y0 + 13.93
# Box mounting: M3 holes in the board's 4 corners, outside the display, so the screws can be reached from the front with
# the display soldered on. The display's own holes only hold the display.
BOX_HOLES = [(3.5, 3.5), (BOARD_W - 3.5, 3.5), (3.5, BOARD_H - 3.5), (BOARD_W - 3.5, BOARD_H - 3.5)]
WIRE_HOLE = (92.0, 84.0)        # 6 mm: panel wires, from the front to J5 and J7 on the back
# LEDs on the front of the strip, centred under the display; pads stay above the DB9 bodies on the back (y 81.1)
LED_Y = 77.3

# AirLift 33.0 x 31.8 mm, socketed on the back; header assumed along the edge opposite the antenna.
# Antenna end at the top board edge, no copper under it. Pin 1 is at the right end (front view).
AIRLIFT_PIN1_X, AIRLIFT_Y = 40.64, 31.115
_ax = AIRLIFT_PIN1_X - 13.97
AIRLIFT_BODY = (_ax - 16.5, AIRLIFT_Y - 30.5, _ax + 16.5, AIRLIFT_Y + 1.3)
KEEPOUTS = [(AIRLIFT_BODY[0], 0.0, AIRLIFT_BODY[2], 7.3)]

TEENSY_X, TEENSY_Y = 92.075, 31.75
CANMOD_X, CANMOD_Y = 38.1, 36.195
CANMOD_ZONE = (CANMOD_X + 1.8, CANMOD_Y - 2.5, CANMOD_X + 19.5, CANMOD_Y + 17.0)

# Side "B" parts are flipped (mirrored in x) after rotating. A pad at local (lx, ly) lands at
# rot 0: (-lx, ly); rot 180: (lx, -ly); rot 270: (ly, lx), relative to pos.
# DB9 female, right-angle (same family as the hub carrier rev C's males, so its pinout carries over).
# The board edge is 10.54 mm from pin 1; the flange sits just outside it, against the box wall.
# On the back, body x = pos.x - 9.9 .. + 21.0, and it reaches 12.4 mm in from the edge.
DB9 = "Connector_Dsub:DSUB-9_Socket_Horizontal_P2.77x2.84mm_EdgePinOffset7.70mm_Housed_MountingHolesOffset9.12mm"
DB9_SYM = "Connector:DE9_Socket_MountingHoles"
DB9_Y = BOARD_H - 10.54
BUS_PINS = {"2": "CANL", "7": "CANH", "3": "GND", "6": "GND", "9": "+12V_BUS", "SH": "GND"}
CP8 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
CP6 = "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm"
DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
R78 = "Converter_DCDC:Converter_DCDC_RECOM_R-78E-0.5_THT"
R_AX = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal"
SOCK = "Connector_PinSocket_2.54mm:PinSocket_1x%02d_P2.54mm_Vertical"
# JST XH right-angle, facing the bottom edge at rot 0: body reaches 9.2 mm in front of the pins, 6.1 mm high
XH = "Connector_JST:JST_XH_S%dB-XH-A_1x%02d_P2.50mm_Horizontal"

def cap(ref, value, fp, pos, net, rot=0, **k):
    return dict(ref=ref, value=value, fp=fp, pos=pos, rot=rot, side="B",
                sym="Device:C" if fp == DISC else "Device:C_Polarized", pins={"1": net, "2": "GND"}, **k)

PARTS = [
    dict(ref="A1", value="Teensy 4.1", fp=LIB + ":Teensy41", pos=(TEENSY_X, TEENSY_Y), rot=180, side="B",
         ref_pos=(TEENSY_X, 20.0), sym="local:Teensy41", pins=teensy_pinnets),
    dict(ref="A2", value="SN65HVD230 CAN breakout (VP230), R2 removed", fp=SOCK % 6, pos=(CANMOD_X, CANMOD_Y + 12.7),   # module chip side up: pin 1 at the bottom
         rot=180, side="B", ref_pos=(CANMOD_X, CANMOD_Y + 14.9), sym="local:CANModule",
         pins={"1": "+3V3", "2": "GND", "3": "CAN_TX", "4": "CAN_RX", "5": "CANH", "6": "CANL"},
         pinnames=["3V3", "GND", "CTX", "CRX", "CANH", "CANL"], label_side="right"),
    dict(ref="A3", value="Adafruit AirLift (4201)", fp=SOCK % 12, pos=(AIRLIFT_PIN1_X, AIRLIFT_Y), rot=90, side="B",
         ref_pos=(45.3, 31.0), sym="local:AirLift",
         pins={"1": "+5V", "3": "GND", "4": "SCK", "5": "MISO", "6": "MOSI", "7": "WIFI_CS",
               "8": "WIFI_BUSY", "9": "WIFI_RST"},
         pinnames=["VIN", "3Vo", "GND", "SCK", "MISO", "MOSI", "CS", "BUSY", "~RST", "GP0", "RXI", "TXO"],
         label_side="below"),
    dict(ref="J2", value="Display MSP4031, soldered in (14 pins)",
         fp="Connector_PinHeader_2.54mm:PinHeader_1x14_P2.54mm_Vertical",
         pos=(DISP_HDR_X, DISP_HDR_PIN1_Y), rot=0, side="F", sym="Connector_Generic:Conn_01x14",
         ref_pos=(9.6, 18.5), pins={"1": "+5V", "2": "GND", "3": "TFT_CS", "4": "TFT_RST", "5": "TFT_DC", "6": "MOSI",
               "7": "SCK", "8": "+5V"},
         pinnames=["VCC", "GND", "LCD_CS", "LCD_RST", "LCD_RS", "SDI", "SCK", "LED", "SDO",
                   "CTP_SCL", "CTP_RST", "CTP_SDA", "CTP_INT", "SD_CS"], label_side="right"),
    dict(ref="J3", value="CAN bus A (DB9 female)", fp=DB9, pos=(17.6, DB9_Y), rot=0, side="B",
         ref_pos=(23.14, 89.0), sym=DB9_SYM, pins=BUS_PINS),
    dict(ref="J4", value="CAN bus B (DB9 female)", fp=DB9, pos=(51.6, DB9_Y), rot=0, side="B",
         ref_pos=(57.14, 89.0), sym=DB9_SYM, pins=BUS_PINS),
    dict(ref="J5", value="Panel buttons (JST XH, 4-pin)", fp=XH % (4, 4), pos=(83.2, 65.9), rot=0, side="B",
         ref_pos=(70.6, 68.5), sym="Connector_Generic:Conn_01x04",
         pins={"1": "BTN_SELECT", "2": "BTN_UP", "3": "BTN_DOWN", "4": "GND"},
         pinnames=["SEL", "UP", "DN", "GND"], label_side="below", label_off=9.9),
    # Panel power switch, in series after the fuse: hub only, the nodes stay on.
    dict(ref="J7", value="Power switch (JST XH, right-angle)", fp=XH % (2, 2),
         pos=(102.95, 65.9), rot=0, side="B", ref_pos=(108.0, 71.0), sym="Connector_Generic:Conn_01x02",
         pins={"1": "+12V_SW", "2": "+12V_IN"}),
    # 12 V: bus (DB9 pin 9) -> F1 -> J7 (panel power switch) -> D1 (reverse polarity) -> +12V. Pin 9 runs straight through J3-J4 to the nodes
    dict(ref="D1", value="1N5822", fp="Diode_THT:D_DO-201AD_P15.24mm_Horizontal", pos=(76.835, 44.45), rot=270,
         side="B", sym="Device:D_Schottky", pins={"1": "+12V", "2": "+12V_IN"}),        # pad1 = cathode
    dict(ref="D2", value="1.5KE20A (TVS)", fp="Diode_THT:D_DO-201AE_P5.08mm_Vertical_CathodeUp",
         pos=(69.215, 41.275), rot=0, side="B", sym="Device:D_TVS", pins={"1": "+12V", "2": "GND"}),
    dict(ref="F1", value="MF-R110 (1.1A PTC)", fp=LIB + ":PTC_MF-R110_FoldedFlat", pos=(66.04, 35.56), rot=0,
         side="B", ref_pos=(63.57, 30.0), sym="Device:Polyfuse", pins={"1": "+12V_SW", "2": "+12V_BUS"}),
    dict(ref="U1", value="R-78E5.0-1.0", fp=R78, pos=(78.105, 35.56), rot=0, side="B",
         sym="Converter_DCDC:R-78E5.0-1.0", ref_pos=(75.57, 32.0), pins={"1": "+12V", "2": "GND", "3": "+5V"}),
    dict(ref="U2", value="R-78E3.3-1.0", fp=R78, pos=(78.105, 24.13), rot=0, side="B",
         sym="Converter_DCDC:R-78E3.3-1.0", ref_pos=(75.57, 20.5), pins={"1": "+12V", "2": "GND", "3": "+3V3"}),
    cap("C1", "47uF 35V", CP8, (79.375, 12.065), "+12V", ref_pos=(79.47, 9.8)),
    cap("C6", "100nF", DISC, (80.01, 5.08), "+12V"),
    cap("C2", "47uF 16V", CP6, (61.595, 12.065), "+5V"),
    cap("C3", "100nF", DISC, (61.595, 5.08), "+5V"),
    cap("C4", "47uF 16V", CP6, (69.85, 12.065), "+3V3"),
    cap("C5", "100nF", DISC, (70.485, 5.08), "+3V3"),
    # Teensy 3V3 hold-up for microSD hot-insert, next to its 3V3 pad 46 at (99.695, 55.88)
    cap("C7", "220uF 10V low-ESR", CP6, (103.67, 51.435), "+3V3_T", rot=180),
    cap("C8", "10uF X7R", DISC, (102.67, 45.085), "+3V3_T", rot=180),
    # +5V at the AirLift (transmit bursts) and at the display (backlight)
    cap("C9", "47uF 16V", CP6, (31.75, 40.64), "+5V"),
    cap("C10", "100nF", DISC, (24.13, 40.64), "+5V"),
    cap("C11", "100nF", DISC, (16.51, 52.07), "+5V"),
    dict(ref="R1", value="330", fp=R_AX, pos=(54.61, 57.15), rot=0, side="B", sym="Device:R",
         pins={"1": "LED_REC_DRV", "2": "LED_REC"}),
    dict(ref="R2", value="330", fp=R_AX, pos=(54.61, 61.595), rot=0, side="B", sym="Device:R",
         pins={"1": "LED_GPS_DRV", "2": "LED_GPS"}),
] + [dict(ref=ref, value=val, fp="LED_THT:LED_D5.0mm", hide_ref=True, pos=(x - 1.27, LED_Y), rot=0, side="F",
          sym="Device:LED", pins={"1": "GND", "2": net})
     for ref, val, x, net in [("D3", "REC, red 5 mm LED", 54.0, "LED_REC"), ("D4", "GPS, green 5 mm LED", 62.0, "LED_GPS")]
] + [dict(ref=f"H{i+1}", value="M3", hide_ref=True, fp="MountingHole:MountingHole_3.2mm_M3", pos=xy, rot=0,
          side="F", sym="Mechanical:MountingHole", pins={}) for i, xy in enumerate(DISP_HOLES + BOX_HOLES)
] + [dict(ref="H9", value="Wire hole", hide_ref=True, fp="MountingHole:MountingHole_6mm", pos=WIRE_HOLE, rot=0,
          side="F", sym="Mechanical:MountingHole", pins={})]

def all_nets():
    s = set()
    for p in PARTS:
        s.update(p["pins"].values())
    return sorted(s)

def net_width(net):
    for _, (w, nets) in NETCLASS.items():
        if net in nets:
            return w
    return SIGNAL_W
