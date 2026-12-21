"""YamuraLog base board - Teensy 4.1 + power + CAN FD transceiver + daughter header.

Single source of truth for parts, placement and connectivity. build_sch.py and build_pcb.py
both read this file, so the schematic and board always agree. See ../DESIGN.md for the
decisions behind it.

The parts every YamuraLog box shares (hub and all nodes): socketed Teensy 4.1, 12 V input
(Molex Mini-Fit Jr pigtail to a panel quick-connect) diode-ORed with bus power, 5 V and 3.3 V
switchers with filtering, SN65HVD230 "VP230" CAN breakout on CAN3 (pins 30/31), and two
Mini-Fit Jr 2x2 bus connectors in parallel (pigtails to panel connectors). Every other Teensy
pin goes to the 2x25 daughter header J5. No bus termination on the board: external
terminator plugs at the two ends of the bus.

Layout: every part is on the back except J5 (2x25 female socket) on the front, so a
daughter board stacks on the front at 11 mm on the four corner M3 holes.
"""

BOARD_W, BOARD_H = 109.0, 68.0
# Mounting holes on the hub display's pattern (MSP4031: 102 x 54.88 mm), so base, daughter and
# display share four screw axes: box - standoff - base - 11 mm standoff - daughter - display.
HOLE_PITCH_X, HOLE_PITCH_Y = 102.0, 54.88
TITLE = "YamuraLog base board - Teensy 4.1"
REV = "A"
NAME = "YamuraBase_T41"          # KiCad project name
LIB = "YamuraBase"               # project symbol / footprint library name

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

# Net classes: (track width mm, nets)
NETCLASS = {
    "Power12": (1.0, ["+12V_IN", "+12V", "+12V_F", "+12V_BUS"]),
    "Power5":  (0.8, ["+5V"]),
    "Power3":  (0.5, ["+3V3", "+3V3_T"]),
    "Gnd":     (0.6, ["GND"]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+12V_IN", "+12V", "+12V_F", "+12V_BUS", "+5V", "+3V3", "+3V3_T"]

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

def teensy_net(name):
    if name == "VIN": return "+5V"
    if name == "3V3": return "+3V3_T"          # the Teensy's own 3.3 V: local, not on the header
    if name == "GND": return "GND"
    if name == "30": return "CAN_RX"           # CRX3 (FlexCAN_T4FD<CAN3>)
    if name == "31": return "CAN_TX"           # CTX3
    return "D" + name
teensy_pinnets = {num: teensy_net(n) for num, n in TEENSY_PINS.items()}

# ---------------------------------------------------------------------------
# Daughter header J5 (2x25). Header pin = Teensy pin + 7 for 0-29, + 5 for 32-41.
ALT = {0: "RX1/CRX2/CS1", 1: "TX1/CTX2/MISO1", 7: "RX2", 8: "TX2", 10: "CS", 11: "MOSI", 12: "MISO",
       13: "SCK/LED", 14: "A0/TX3", 15: "A1/RX3", 16: "A2/RX4/SCL1", 17: "A3/TX4/SDA1", 18: "A4/SDA",
       19: "A5/SCL", 20: "A6/TX5", 21: "A7/RX5", 22: "A8/CTX1", 23: "A9/CRX1", 24: "A10/TX6/SCL2",
       25: "A11/RX6/SDA2", 26: "A12/MOSI1", 27: "A13/SCK1", 28: "RX7", 29: "TX7", 34: "RX8", 35: "TX8",
       38: "A14/CS1", 39: "A15/MISO1", 40: "A16", 41: "A17"}
HDR_NETS, HDR_NAMES = {}, {}
for p, net in {1: "+12V", 2: "GND", 3: "GND", 4: "+5V", 5: "+5V", 6: "GND",
               47: "+3V3", 48: "+3V3", 49: "GND", 50: "GND"}.items():
    HDR_NETS[str(p)] = net; HDR_NAMES[str(p)] = net
for t in list(range(0, 30)) + list(range(32, 42)):
    p = t + 7 if t < 30 else t + 5
    HDR_NETS[str(p)] = "D%d" % t
    HDR_NAMES[str(p)] = "D%d" % t + ("/" + ALT[t] if t in ALT else "")

# ---------------------------------------------------------------------------
# Parts. pins: pad number -> net (unlisted pads are unconnected).
# pos = footprint origin (mm, top view), rot = degrees (KiCad CCW) *before* flipping.
# side "B" parts are flipped to the back (mirrored in x about pos: a pad at local +dx
# lands at pos.x - dx).
_hx0, _hy0 = (BOARD_W - HOLE_PITCH_X) / 2, (BOARD_H - HOLE_PITCH_Y) / 2
CORNER_HOLES = [(_hx0, _hy0), (_hx0 + HOLE_PITCH_X, _hy0), (_hx0, _hy0 + HOLE_PITCH_Y), (_hx0 + HOLE_PITCH_X, _hy0 + HOLE_PITCH_Y)]
TEENSY_X, TEENSY_Y = 83.0, 34.29
J5_POS = (TEENSY_X + 1.27, TEENSY_Y - 30.48)      # pin 1; header centred between the Teensy rows
CANMOD_ZONE = (28.0, 30.5, 46.5, 50.0)             # x0, y0, x1, y1: where the CAN module body sits
# Right-angle Mini-Fit Jr (snap-in peg lock), mating face flush with the left board edge, so the
# mated plugs lie flat beside the board instead of standing ~25 mm off its back. rot 270 on the
# back puts the face at x = pos.x - 13.9 (silk outline - 14.0) and the second pin row at pos.x + 5.5.
MINIFIT2 = "Connector_Molex:Molex_Mini-Fit_Jr_5569-02A2_2x01_P4.20mm_Horizontal"
MINIFIT4 = "Connector_Molex:Molex_Mini-Fit_Jr_5569-04A2_2x02_P4.20mm_Horizontal"
MINIFIT_X = 14.4                  # face 0.5 mm in from the edge (its silk outline overhangs the face)
BUS_PINS = {"1": "CANH", "2": "CANL", "3": "+12V_BUS", "4": "GND"}
BUS_NAMES = ["CANH", "CANL", "+12V", "GND"]
DO201 = "Diode_THT:D_DO-201AD_P15.24mm_Horizontal"
CP8 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
R78 = "Converter_DCDC:Converter_DCDC_RECOM_R-78E-0.5_THT"

PARTS = [
    dict(ref="A1", value="Teensy 4.1", fp=LIB + ":Teensy41", pos=(TEENSY_X, TEENSY_Y), rot=0, side="B",
         ref_pos=(TEENSY_X, 1.6), sym="local:Teensy41", pins=teensy_pinnets),
    dict(ref="J5", value="Daughter header 2x25 (female socket)",
         fp="Connector_PinSocket_2.54mm:PinSocket_2x25_P2.54mm_Vertical", pos=J5_POS, rot=0, side="F",
         ref_pos=(TEENSY_X, 66.9), sym="local:DaughterHeader", pins=HDR_NETS),
    dict(ref="A2", value="SN65HVD230 CAN breakout (VP230), R2 removed",
         fp="Connector_PinSocket_2.54mm:PinSocket_1x06_P2.54mm_Vertical", pos=(27.0, 33.0), rot=0, side="B",
         ref_pos=(27.0, 30.0), sym="local:CANModule",
         pins={"1": "+3V3", "2": "GND", "3": "CAN_TX", "4": "CAN_RX", "5": "CANH", "6": "CANL"},
         pinnames=["3V3", "GND", "CTX", "CRX", "CANH", "CANL"], label_side="left"),
    dict(ref="J1", value="12V in (Mini-Fit Jr 2)", fp=MINIFIT2, pos=(MINIFIT_X, 15.0), rot=270, side="B",
         ref_pos=(3.2, 15.0), sym="Connector_Generic:Conn_01x02",
         pins={"1": "+12V_IN", "2": "GND"}, silk=[("+12V", 14.4, 11.0), ("GND", 19.9, 11.0)]),
    dict(ref="J3", value="CAN bus A (Mini-Fit Jr 2x2)", fp=MINIFIT4, pos=(MINIFIT_X, 25.0), rot=270, side="B",
         ref_pos=(3.2, 27.1), sym="Connector_Generic:Conn_02x02_Odd_Even", pins=BUS_PINS),
    dict(ref="J4", value="CAN bus B (Mini-Fit Jr 2x2)", fp=MINIFIT4, pos=(MINIFIT_X, 39.0), rot=270, side="B",
         ref_pos=(3.2, 41.1), sym="Connector_Generic:Conn_02x02_Odd_Even", pins=BUS_PINS),
    dict(ref="D1", value="1N5822", fp=DO201, pos=(40.0, 10.0), rot=0, side="B", sym="Device:D_Schottky",
         pins={"1": "+12V", "2": "+12V_IN"}),                     # pad1 = cathode
    dict(ref="D2", value="1N5822", fp=DO201, pos=(40.0, 18.0), rot=0, side="B", sym="Device:D_Schottky",
         pins={"1": "+12V", "2": "+12V_BUS"}),                    # bus power in
    dict(ref="D3", value="1.5KE20A (TVS)", fp="Diode_THT:D_DO-201AE_P5.08mm_Vertical_CathodeUp",
         pos=(52.0, 24.0), rot=0, side="B", sym="Device:D_TVS", pins={"1": "+12V", "2": "GND"}),
    dict(ref="F1", value="MF-RG110 (1.1A PTC)", fp="Fuse:Fuse_Bourns_MF-RG1100", pos=(30.0, 62.0), rot=0,
         side="B", sym="Device:Polyfuse", pins={"1": "+12V", "2": "+12V_F"}),
    dict(ref="JP1", value="FEED BUS (hub only)", fp="Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical",
         pos=(20.0, 55.0), rot=0, side="B", ref_pos=(20.0, 52.3), sym="Connector_Generic:Conn_01x02",
         pins={"1": "+12V_F", "2": "+12V_BUS"}, pinnames=["12V", "BUS"], label_side="left"),
    dict(ref="U1", value="R-78E5.0-1.0", fp=R78, pos=(62.5, 13.0), rot=0, side="B", ref_pos=(59.2, 9.0),
         sym="Converter_DCDC:R-78E5.0-1.0", pins={"1": "+12V", "2": "GND", "3": "+5V"}),
    dict(ref="U2", value="R-78E3.3-1.0", fp=R78, pos=(62.5, 40.0), rot=0, side="B", ref_pos=(59.2, 36.0),
         sym="Converter_DCDC:R-78E3.3-1.0", pins={"1": "+12V", "2": "GND", "3": "+3V3"}),
    dict(ref="C1", value="47uF 35V", fp=CP8, pos=(51.0, 11.0), rot=0, side="B", sym="Device:C_Polarized",
         pins={"1": "+12V", "2": "GND"}),
    dict(ref="C6", value="100nF", fp=DISC, pos=(56.0, 18.0), rot=0, side="B", ref_pos=(53.5, 20.3), sym="Device:C",
         pins={"1": "+12V", "2": "GND"}),
    dict(ref="C2", value="47uF 16V", fp=CP8, pos=(70.0, 21.0), rot=0, side="B", sym="Device:C_Polarized",
         pins={"1": "+5V", "2": "GND"}),
    dict(ref="C3", value="100nF", fp=DISC, pos=(66.0, 28.0), rot=0, side="B", sym="Device:C",
         pins={"1": "+5V", "2": "GND"}),
    dict(ref="C4", value="47uF 16V", fp=CP8, pos=(60.0, 48.0), rot=0, side="B", ref_pos=(58.25, 53.4), sym="Device:C_Polarized",
         pins={"1": "+3V3", "2": "GND"}),
    dict(ref="C5", value="100nF", fp=DISC, pos=(72.0, 50.0), rot=0, side="B", sym="Device:C",
         pins={"1": "+3V3", "2": "GND"}),
    # Teensy 3V3 hold-up (hub rev C: microSD hot-insert dipped 3.3 V enough to reset the Teensy),
    # next to the Teensy's 3V3 pad 46 at (75.4, 10.2)
    dict(ref="C7", value="220uF 10V low-ESR", fp="Capacitor_THT:CP_Radial_D6.3mm_P2.50mm",
         pos=(71.5, 4.5), rot=0, side="B", ref_pos=(70.25, 8.9), sym="Device:C_Polarized",
         pins={"1": "+3V3_T", "2": "GND"}),
    dict(ref="C8", value="10uF X7R", fp=DISC, pos=(65.5, 4.5), rot=0, side="B", ref_pos=(63.0, 2.1),
         sym="Device:C", pins={"1": "+3V3_T", "2": "GND"}),
    dict(ref="R1", value="1k", fp="Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal",
         pos=(44.0, 54.0), rot=0, side="B", sym="Device:R", pins={"1": "LED_A", "2": "+5V"}),
    dict(ref="D4", value="LED 3mm (power)", fp="LED_THT:LED_D3.0mm", pos=(50.0, 54.0), rot=0, side="B",
         sym="Device:LED", pins={"1": "GND", "2": "LED_A"}),              # pad1 = cathode
] + [dict(ref=f"H{i+1}", value="M3", hide_ref=True, fp="MountingHole:MountingHole_3.2mm_M3", pos=xy, rot=0,
          side="F", sym="Mechanical:MountingHole", pins={}) for i, xy in enumerate(CORNER_HOLES)]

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
