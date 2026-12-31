"""YamuraLog IMU daughter board - stacks on the YamuraBase_T41 base board.

Single source of truth for parts, placement and connectivity (same flow as the base board).

* A1: Adafruit 4502 breakout (ISM330DHCX), SOLDERED on both its pin rows, not socketed: a socket would let it
  shake on its own. Near a corner standoff, where the board is stiffest.
* It MUST run from 3.3 V: the breakout pulls SDA and SCL up to its VIN, and the Teensy's pins aren't 5 V tolerant.
* R1/C1/C2 filter its supply (3.3 V comes from a switching regulator).
* R2, R3: extra I2C pull-ups; the breakout's own 10k is weak for 400 kHz.
* The silkscreen arrows are the sensor's own X and Y axes, as printed on the breakout.
"""

BOARD_W, BOARD_H = 99.5, 68.0            # same outline and holes as the base board
TITLE = "YamuraLog IMU daughter - Adafruit 4502 (ISM330DHCX)"
REV = "A"
NAME = "YamuraIMUDaughter_T41"
LIB = "YamuraIMU"

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

NETCLASS = {
    "Power": (0.6, ["+3V3", "IMU_3V3"]),
    "Gnd":   (0.6, ["GND"]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+3V3", "IMU_3V3"]

def hp(teensy): return str(teensy + 7)
HDR_NETS = {"2": "GND", "3": "GND", "6": "GND", "49": "GND", "50": "GND", "47": "+3V3", "48": "+3V3",
            hp(18): "SDA", hp(19): "SCL", hp(2): "IMU_INT1", hp(13): "LED_STATUS"}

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

# ---------------------------------------------------------------- Adafruit 4502 (Adafruit's board file, mm)
# Origin = the breakout's top-left corner, seen from the top with the 9-pin row at the bottom.
IMU_W, IMU_H = 25.4, 17.78
IMU_LABELS = ["VIN", "3Vo", "GND", "SCL", "SDA", "DO", "CS", "I1", "I2",      # pads 1-9, bottom row
              "SCX", "SDX", "CS", "DO", "GND"]                              # pads 10-14, top row
IMU_PADS = {str(i + 1): (2.54 + 2.54 * i, 15.24) for i in range(9)}
IMU_PADS.update({str(i + 10): (7.62 + 2.54 * i, 2.54) for i in range(5)})
IMU_HOLES = [(2.54, 2.54), (22.86, 2.54)]                                   # 2.5 mm
IMU_NAMES = {str(i + 1): n for i, n in enumerate(IMU_LABELS)}
IMU_POS = (11.0, 10.0)

DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
R_7 = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal"

def res(ref, val, x, y, a, b):
    return dict(ref=ref, value=val, fp=R_7, pos=(x, y), rot=0, side="F", ref_pos=(x + 3.81, y), ref_size=0.8, sym="Device:R", pins={"1": a, "2": b})

PARTS = [
    dict(ref="J1", value="To base J5: 2x25 male header, underside", fp=LIB + ":Daughter_Interface",
         pos=(0.0, 0.0), rot=0, side="F", hide_ref=True, sym="local:DaughterHeader", pins=HDR_NETS),
    dict(ref="A1", value="Adafruit 4502 IMU breakout (ISM330DHCX)", fp=LIB + ":Adafruit_4502", pos=IMU_POS, rot=0, side="F",
         ref_pos=(IMU_POS[0] + 12.7, IMU_POS[1] + 6.5), sym="local:IMU_4502",
         pins={"1": "IMU_3V3", "3": "GND", "4": "SCL", "5": "SDA", "8": "IMU_INT1", "14": "GND"}),
    res("R1", "10", 12.5, 38.0, "IMU_3V3", "+3V3"),
    dict(ref="C1", value="10uF X7R", fp=DISC, pos=(13.8, 33.0), rot=0, side="F", ref_pos=(16.3, 33.0), ref_size=0.8, sym="Device:C",
         pins={"1": "IMU_3V3", "2": "GND"}),
    dict(ref="C2", value="100nF", fp=DISC, pos=(24.0, 33.0), rot=0, side="F", ref_pos=(26.5, 33.0), ref_size=0.8, sym="Device:C",
         pins={"1": "IMU_3V3", "2": "GND"}),
    res("R2", "4.7k", 66.0, 40.0, "SCL", "+3V3"),
    res("R3", "4.7k", 66.0, 44.0, "SDA", "+3V3"),
    res("R4", "1k", 88.9, 25.0, "LED_STATUS", "LED_A"),
    dict(ref="D1", value="Status (green)", fp="LED_THT:LED_D3.0mm", pos=(91.5, 30.0), rot=0, side="F", ref_pos=(96.1, 30.0), ref_size=0.8, sym="Device:LED",
         pins={"1": "GND", "2": "LED_A"}),
]

# ---------------------------------------------------------------- axes: X right, Y up the board, Z out of it (right-handed)
AX, AY, ALEN = 50.0, 30.0, 16.0          # corner of the two arrows, their length
LINES = []                               # (x0, y0, x1, y1, width)
def arrow(x0, y0, x1, y1, w=0.5, head=2.4):
    dx, dy = (x1 > x0) - (x1 < x0), (y1 > y0) - (y1 < y0)
    LINES.append((x0, y0, x1, y1, w))
    for s in (1, -1):
        LINES.append((x1, y1, x1 - dx * head + dy * s * head * 0.5, y1 - dy * head + dx * s * head * 0.5, w))
arrow(AX + 2.2, AY, AX + ALEN, AY)
arrow(AX, AY - 2.2, AX, AY - ALEN)
CIRCLES = [(AX, AY, 2.2, 0.4, False), (AX, AY, 0.5, 0.4, True)]      # circle with a dot = arrow coming at you

SILK = [("+X", AX + ALEN + 3.0, AY, 2.5, 0), ("+Y", AX, AY - ALEN - 2.4, 2.5, 0), ("+Z up", AX - 0.5, AY + 4.0, 1.5, 0),
        ("SENSOR AXES", AX + 11.0, AY - 11.0, 1.2, 0),
        ("YamuraLog", 92.8, 13.0, 1.0, 0), ("IMU", 92.8, 15.2, 1.0, 0), ("rev " + REV, 92.8, 17.4, 1.0, 0),
        ("STATUS", 92.8, 33.2, 0.8, 0),
        ("Adafruit 4502", IMU_POS[0] + 12.7, IMU_POS[1] + 8.5, 1.0, 0), ("SOLDER, no socket", IMU_POS[0] + 12.7, IMU_POS[1] + 10.3, 0.8, 0),
        ("3.3 V only", IMU_POS[0] + 12.7, IMU_POS[1] + 4.7, 0.8, 0),
        ("CAN BUS (DB9) SIDE", 41.0, BOARD_H - 2.5, 1.2, 0), ("TEENSY USB SIDE", 41.0, 2.5, 1.2, 0)]
for _n, (_x, _y) in IMU_PADS.items():
    SILK.append((IMU_NAMES[_n], IMU_POS[0] + _x, IMU_POS[1] + _y - 1.7, 0.8, 0))
KEEPOUTS = []

def all_nets():
    s = set()
    for p in PARTS: s.update(p["pins"].values())
    return sorted(s)

def net_width(net):
    for _, (w, nets) in NETCLASS.items():
        if net in nets: return w
    return SIGNAL_W
