"""YamuraLog wheel speed daughter board - stacks on the YamuraBase_T41 base board.

Single source of truth for parts, placement and connectivity (same flow as the base board).

Four identical ports (YamuraNode_Speed wheels 0-3 = Teensy pins 5-8) for 3-wire hall switches with an open-collector output:

  +5V/+12V --JP1 (all ports)--> PTC --> connector pin 1, 100 nF to GND
  connector pin 2 (signal), 2.2k to +3V3, --4.7k--+-- 74HC14 (3.3 V supply) --+-- 1k --> Teensy pin
                                                  +-- 10 nF to GND            +-- 1k --> LED

* The sensor pulls low at the target and the 74HC14 inverts, so the Teensy sees a clean rising edge as the target arrives
  (the edge the firmware uses) and the LED lights while it's there. An unplugged port stays low and quiet.
* 4.7k limits the current into the 74HC14's input clamps to 3 mA if the signal wire ever sees 16 V.
"""

BOARD_W, BOARD_H = 99.5, 68.0            # same outline and holes as the base board
TITLE = "YamuraLog wheel speed daughter - 4 hall sensors"
REV = "A"
NAME = "YamuraSpeedDaughter_T41"
LIB = "YamuraSPD"
PORTS = 4

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

NETCLASS = {
    "Power": (0.6, ["+12V", "+5V", "+3V3", "VSENS"]),
    "Gnd":   (0.5, ["GND"]),
    "Sensor": (0.5, ["VS%d" % n for n in range(PORTS)]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+12V", "+5V", "+3V3"]

def hp(teensy): return str(teensy + 7)
HDR_NETS = {"1": "+12V", "2": "GND", "3": "GND", "6": "GND", "49": "GND", "50": "GND", "4": "+5V", "5": "+5V",
            "47": "+3V3", "48": "+3V3", hp(1): "ID1", hp(2): "ID2", hp(3): "ID3"}
for _n in range(PORTS): HDR_NETS[hp(5 + _n)] = "WHEEL%d" % _n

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
HDR = "Connector_PinHeader_2.54mm:PinHeader_1x%02d_P2.54mm_Vertical"
MF3_KICAD = "Molex_Micro-Fit_3.0_43650-0300_1x03_P3.00mm_Horizontal"
MF3 = LIB + ":MicroFit3_43650-0300_BoardEdge"     # as on the A/D daughter: face 2.3 mm past the board edge
MF3_IN = 6.6
PTC = "Capacitor_THT:C_Disc_D7.5mm_W4.4mm_P5.00mm"      # MF-R025
DIP14 = "Package_DIP:DIP-14_W7.62mm_Socket"

CELL_X = [6.25 + 18.78 * i for i in range(PORTS)]       # same places as the A/D daughter's ports 4-7
def y(d): return BOARD_H - d                             # d = distance from the DB9 edge

PARTS = [
    dict(ref="J1", value="To base J5: 2x25 male header, underside", fp=LIB + ":Daughter_Interface",
         pos=(0.0, 0.0), rot=0, side="F", hide_ref=True, sym="local:DaughterHeader", pins=HDR_NETS),
]
SILK = []       # (text, x, y, size, angle)
for n in range(PORTS):
    x, s = CELL_X[n], str(n)
    def vert(ref, val, fp, px, near, sym, pins, length):
        """two-lead part standing along y; pin 1 nearest the DB9 edge"""
        PARTS.append(dict(ref=ref, value=val, fp=fp, pos=(px, y(near)), rot=90, side="F",
                          ref_pos=(px, y(near + length / 2)), ref_ang=90, ref_size=0.8, sym=sym, pins=pins))
    PARTS.append(dict(ref="J1" + s, value="Wheel %d sensor (Micro-Fit 3.0, 3-pin)" % n, fp=MF3, pos=(x + 9.9, y(MF3_IN)), rot=180,
                      side="F", hide_ref=True, sym="Connector_Generic:Conn_01x03", pins={"1": "VS" + s, "2": "SIG" + s, "3": "GND"}))
    vert("F" + s, "MF-R025", PTC, x + 16.28, 2.4, "Device:Polyfuse", {"1": "VS" + s, "2": "VSENS"}, 5.0)
    vert("R1%d2" % n, "2.2k", R_7, x + 3.0, 13.0, "Device:R", {"1": "SIG" + s, "2": "+3V3"}, 7.62)
    vert("R1%d1" % n, "4.7k", R_7, x + 6.5, 13.0, "Device:R", {"1": "SIG" + s, "2": "FLT" + s}, 7.62)
    vert("C1%d1" % n, "10nF", DISC, x + 10.0, 14.3, "Device:C", {"1": "GND", "2": "FLT" + s}, 5.0)
    vert("C1%d2" % n, "100nF", DISC, x + 13.5, 14.3, "Device:C", {"1": "VS" + s, "2": "GND"}, 5.0)
    vert("R1%d3" % n, "1k", R_7, x + 3.0, 24.5, "Device:R", {"1": "WHEEL" + s, "2": "DET" + s}, 7.62)
    vert("R1%d4" % n, "1k", R_7, x + 6.5, 24.5, "Device:R", {"1": "LEDA" + s, "2": "DET" + s}, 7.62)
    PARTS.append(dict(ref="D1" + s, value="Wheel %d target (red)" % n, fp="LED_THT:LED_D3.0mm", pos=(x + 11.0, y(28.3)), rot=0, side="F",
                      ref_pos=(x + 12.27, y(25.0)), ref_size=0.8, sym="Device:LED", pins={"1": "GND", "2": "LEDA" + s}))
    SILK.append(("WHEEL " + s, x + 7.5, y(10.2), 1.2, 0))

HC14 = {"7": "GND", "14": "+3V3", "11": "GND", "13": "GND"}      # two spare gates, inputs grounded
for n, (a, o) in enumerate((("1", "2"), ("3", "4"), ("5", "6"), ("9", "8"))):
    HC14[a] = "FLT%d" % n; HC14[o] = "DET%d" % n
PARTS += [
    dict(ref="U1", value="74HC14 (SN74HC14N)", fp=DIP14, pos=(36.0, 27.8), rot=90, side="F", ref_pos=(43.62, 24.0), sym="local:74HC14", pins=HC14),
    dict(ref="C1", value="100nF", fp=DISC, pos=(26.0, 20.2), rot=0, side="F", ref_pos=(28.5, 20.2), ref_size=0.8, sym="Device:C",
         pins={"1": "GND", "2": "+3V3"}),
    dict(ref="JP1", value="Sensor supply: 5 V / 12 V", fp=HDR % 3, pos=(14.0, 11.5), rot=90, side="F", hide_ref=True,
         sym="Connector_Generic:Conn_01x03", pins={"1": "+5V", "2": "VSENS", "3": "+12V"}),
]
SILK += [("SENSOR SUPPLY", 16.54, 8.6, 1.0, 0), ("5V", 14.6, 14.0, 1.0, 0), ("12V", 18.6, 14.0, 1.0, 0), ("one jumper, all wheels", 16.54, 16.0, 0.8, 0),
         ("BOX ID", 64.5, 7.0, 1.0, 0), ("all on = CAN 0x80", 64.5, 16.4, 0.8, 0)]
for i in range(3):
    PARTS.append(dict(ref="JP%d" % (i + 2), value="Box ID %d (Teensy %d)" % (i + 1, i + 1), fp=HDR % 2, pos=(57.0 + 7.5 * i, 9.6), rot=0, side="F",
                      hide_ref=True, sym="Connector_Generic:Conn_01x02", pins={"1": "ID%d" % (i + 1), "2": "GND"}))
    SILK.append((str(i + 1), 57.0 + 7.5 * i, 14.6, 0.9, 0))
SILK += [("YamuraLog", 92.8, 13.0, 1.0, 0), ("Wheel speed", 92.8, 15.2, 1.0, 0), ("rev " + REV, 92.8, 17.4, 1.0, 0), ("TEENSY USB SIDE", 41.0, 2.5, 1.2, 0)]
for i, t in enumerate(("Sensor pins, left to right:", "GND  SIG  V+", "Hall switch, NPN output", "LED on = target in range")):
    SILK.append((t, 89.5 + 1.8 * i, 46.0, 0.8, 90))
KEEPOUTS = []

def all_nets():
    s = set()
    for p in PARTS: s.update(p["pins"].values())
    return sorted(s)

def net_width(net):
    for _, (w, nets) in NETCLASS.items():
        if net in nets: return w
    return SIGNAL_W
