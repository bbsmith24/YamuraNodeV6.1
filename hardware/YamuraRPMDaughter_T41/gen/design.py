"""YamuraLog RPM daughter board - stacks on the YamuraBase_T41 base board.

Single source of truth for parts, placement and connectivity (same flow as the base board).

Tach input (YamuraNode_RPM, Teensy pin 5), for a 12 V tach wire:

  J10 pin 2 --100k--+-- gate of Q1 (2N7000) ; 100k, 1 nF and a 12 V zener from the gate to GND
  +12V --3.3k--> H11L1 LED --> Q1 --> GND ; H11L1 output, 4.7k to +3V3, --1k--> Teensy pin 5

* The tach wire sees 200k, so the dash tach and the ECM don't notice it. Q1 switches the optocoupler's LED from the board's 12 V.
* Tach high -> Q1 on -> LED on -> H11L1 output low: the falling edge the firmware counts.

Shift light (Teensy pin 9): BC337 switches the light's ground; its 12 V comes through a 0.25 A resettable fuse.
"""

BOARD_W, BOARD_H = 99.5, 68.0            # same outline and holes as the base board
TITLE = "YamuraLog RPM daughter - tach input and shift light"
REV = "A"
NAME = "YamuraRPMDaughter_T41"
LIB = "YamuraRPM"

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

NETCLASS = {
    "Power": (0.6, ["+12V", "+3V3", "LIGHT_12V", "LIGHT_SW"]),
    "Gnd":   (0.5, ["GND"]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+12V", "+3V3"]

def hp(teensy): return str(teensy + 7)
HDR_NETS = {"1": "+12V", "2": "GND", "3": "GND", "6": "GND", "49": "GND", "50": "GND", "47": "+3V3", "48": "+3V3",
            hp(5): "T5_TACH", hp(9): "T9_SHIFT", hp(13): "LED_STATUS"}

ALT = {0: "RX1/CRX2/CS1", 1: "TX1/CTX2/MISO1", 7: "RX2", 8: "TX2", 10: "CS", 11: "MOSI", 12: "MISO",
       13: "SCK/LED", 14: "A0/TX3", 15: "A1/RX3", 16: "A2/RX4/SCL1", 17: "A3/TX4/SDA1", 18: "A4/SDA",
       19: "A5/SCL", 20: "A6/TX5", 21: "A7/RX5", 22: "A8/CTX1", 23: "A9/CRX1", 24: "A10/TX6/SCL2",
       25: "A11/RX6/SDA2", 26: "A12/MOSI1", 27: "A13/SCK1", 28: "RX7", 29: "TX7", 34: "RX8", 35: "TX8",
       38: "A14/CS1", 39: "A15/MISO1", 40: "A16", 41: "A17"}
HDR_NAMES = {}
for p, net in {1: "+12V", 2: "GND", 3: "GND", 4: "+5V", 5: "+5V", 6: "GND",
               47: "+3V3", 48: "+3V3", 49: "GND", 50: "GND"}.items():
    HDR_NAMES[str(p)] = net
for t in list(range(0, 30)) + list(range(32, 42)):
    HDR_NAMES[str(t + 7 if t < 30 else t + 5)] = "D%d" % t + ("/" + ALT[t] if t in ALT else "")

DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
R_7 = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal"
DO35 = "Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal"
DO41 = "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal"
TO92 = "Package_TO_SOT_THT:TO-92_Inline"
MF_IN = 6.6                              # as on the A/D daughter: face 2.3 mm past the board edge
MF3 = LIB + ":MicroFit3_43650-0300_BoardEdge"
MF2 = LIB + ":MicroFit2_43650-0200_BoardEdge"
MF2_KICAD = "Molex_Micro-Fit_3.0_43650-0200_1x02_P3.00mm_Horizontal"
PTC = "Capacitor_THT:C_Disc_D7.5mm_W4.4mm_P5.00mm"      # MF-R025

TX, LX = 6.25, 43.81                     # left edges of the tach and light cells: the A/D daughter's ports 4 and 6
def y(d): return BOARD_H - d             # d = distance from the DB9 edge

PARTS = [
    dict(ref="J1", value="To base J5: 2x25 male header, underside", fp=LIB + ":Daughter_Interface",
         pos=(0.0, 0.0), rot=0, side="F", hide_ref=True, sym="local:DaughterHeader", pins=HDR_NETS),
]
def vert(ref, val, fp, px, near, sym, pins, length):
    """two-lead part standing along y; pin 1 nearest the DB9 edge"""
    PARTS.append(dict(ref=ref, value=val, fp=fp, pos=(px, y(near)), rot=90, side="F",
                      ref_pos=(px, y(near + length / 2)), ref_ang=90, ref_size=0.8, sym=sym, pins=pins))
def horiz(ref, val, x, yy, pins):
    PARTS.append(dict(ref=ref, value=val, fp=R_7, pos=(x, yy), rot=0, side="F", ref_pos=(x + 3.81, yy), ref_size=0.8, sym="Device:R", pins=pins))
def to92(ref, val, sym, x, yy, pins):
    PARTS.append(dict(ref=ref, value=val, fp=TO92, pos=(x, yy), rot=0, side="F", ref_pos=(x + 1.27, yy + 2.5), ref_size=0.8, sym=sym, pins=pins))

# tach input
PARTS.append(dict(ref="J10", value="Tach (Micro-Fit 3.0, 3-pin)", fp=MF3, pos=(TX + 9.9, y(MF_IN)), rot=180, side="F", hide_ref=True,
                  sym="Connector_Generic:Conn_01x03", pins={"2": "TACH", "3": "GND"}))
vert("R1", "100k", R_7, TX + 3.0, 13.0, "Device:R", {"1": "TACH", "2": "GATE"}, 7.62)
vert("R2", "100k", R_7, TX + 6.5, 13.0, "Device:R", {"1": "GND", "2": "GATE"}, 7.62)
vert("C1", "1nF", DISC, TX + 10.0, 14.3, "Device:C", {"1": "GND", "2": "GATE"}, 5.0)
vert("D2", "12V zener", DO35, TX + 13.5, 20.62, "Device:D_Zener", {"1": "GATE", "2": "GND"}, -7.62)
PARTS[-1].update(rot=270)
to92("Q1", "2N7000", "Transistor_FET:2N7000", TX + 3.5, y(28.0), {"1": "GND", "2": "GATE", "3": "OPTO_K"})
horiz("R3", "3.3k", 12.0, 26.5, {"1": "+12V", "2": "OPTO_A"})
PARTS.append(dict(ref="U1", value="H11L1", fp="Package_DIP:DIP-6_W7.62mm_Socket", pos=(25.0, 32.0), rot=0, side="F",
                  ref_pos=(28.81, 34.54), sym="Isolator:H11L1", pins={"1": "OPTO_A", "2": "OPTO_K", "4": "TACH_OUT", "5": "GND", "6": "+3V3"}))
PARTS.append(dict(ref="C2", value="100nF", fp=DISC, pos=(36.5, 27.5), rot=0, side="F", ref_pos=(39.0, 27.5), ref_size=0.8, sym="Device:C",
                  pins={"1": "+3V3", "2": "GND"}))
horiz("R4", "4.7k", 36.5, 32.5, {"1": "+3V3", "2": "TACH_OUT"})
horiz("R5", "1k", 50.0, 37.08, {"1": "TACH_OUT", "2": "T5_TACH"})
# shift light
PARTS.append(dict(ref="J11", value="Shift light, 12 V (Micro-Fit 3.0, 2-pin)", fp=MF2, pos=(LX + 8.4, y(MF_IN)), rot=180, side="F", hide_ref=True,
                  sym="Connector_Generic:Conn_01x02", pins={"1": "LIGHT_12V", "2": "LIGHT_SW"}))
vert("F1", "MF-R025", PTC, LX + 16.28, 2.4, "Device:Polyfuse", {"1": "LIGHT_12V", "2": "+12V"}, 5.0)
vert("D3", "1N4007", DO41, LX + 13.2, 12.5, "Device:D", {"1": "LIGHT_12V", "2": "LIGHT_SW"}, 10.16)
to92("Q2", "BC337-40", "Transistor_BJT:Q_NPN_CBE", LX + 2.5, y(16.0), {"1": "LIGHT_SW", "2": "SHIFT_B", "3": "GND"})
horiz("R6", "680", LX - 0.5, y(25.0), {"1": "SHIFT_B", "2": "T9_SHIFT"})
vert("R7", "10k", R_7, LX + 9.0, 13.0, "Device:R", {"1": "GND", "2": "SHIFT_B"}, 7.62)
# status LED, same place as on the other daughters
horiz("R8", "1k", 88.9, 25.0, {"1": "LED_STATUS", "2": "LED_A"})
PARTS.append(dict(ref="D1", value="Status (green)", fp="LED_THT:LED_D3.0mm", pos=(91.5, 30.0), rot=0, side="F", ref_pos=(96.1, 30.0), ref_size=0.8,
                  sym="Device:LED", pins={"1": "GND", "2": "LED_A"}))

SILK = [("TACH", TX + 7.5, y(10.2), 1.2, 0), ("SHIFT LIGHT", LX + 6.5, y(10.2), 1.2, 0),       # (text, x, y, size, angle)
        ("YamuraLog", 92.8, 13.0, 1.0, 0), ("RPM", 92.8, 15.2, 1.0, 0), ("rev " + REV, 92.8, 17.4, 1.0, 0), ("STATUS", 92.8, 33.2, 0.8, 0),
        ("TEENSY USB SIDE", 41.0, 2.5, 1.2, 0)]
for i, t in enumerate(("Pins, left to right:", "Tach: GND TACH --", "Light: switched, +12V", "12 V light, 0.25 A max")):
    SILK.append((t, 89.5 + 1.8 * i, 48.0, 0.8, 90))
KEEPOUTS = []

def all_nets():
    s = set()
    for p in PARTS: s.update(p["pins"].values())
    return sorted(s)

def net_width(net):
    for _, (w, nets) in NETCLASS.items():
        if net in nets: return w
    return SIGNAL_W
