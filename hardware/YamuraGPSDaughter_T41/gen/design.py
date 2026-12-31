"""YamuraLog GPS daughter board - stacks on the YamuraBase_T41 base board.

Single source of truth for parts, placement and connectivity (same flow as the base board).

* A1: SparkFun GPS-15193 breakout (u-blox ZOE-M8Q) on two rows of sockets. I2C to the Teensy; its own 2.2k pull-ups are used.
* It has no regulator and needs 3.3 V: the base board's +3V3, through R1 with C1/C2 because that comes from a switching
  regulator. R1 is only 2.2 ohm: the receiver and an active antenna draw tens of mA (0.1 V at 50 mA).
* The antenna is external: a U.FL to SMA cable from the breakout to a bulkhead SMA in the box wall, on the DB9 side.
"""

BOARD_W, BOARD_H = 99.5, 68.0            # same outline and holes as the base board
TITLE = "YamuraLog GPS daughter - SparkFun ZOE-M8Q (GPS-15193)"
REV = "A"
NAME = "YamuraGPSDaughter_T41"
LIB = "YamuraGPS"

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

NETCLASS = {
    "Power": (0.6, ["+3V3", "GPS_3V3"]),
    "Gnd":   (0.6, ["GND"]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+3V3", "GPS_3V3"]

def hp(teensy): return str(teensy + 7)
HDR_NETS = {"2": "GND", "3": "GND", "6": "GND", "49": "GND", "50": "GND", "47": "+3V3", "48": "+3V3",
            hp(18): "SDA", hp(19): "SCL", hp(9): "T9_PPS", hp(13): "LED_STATUS", hp(22): "LED_GPS"}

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

# ---------------------------------------------------------------- SparkFun GPS-15193 (SparkFun's board file, mm)
# Origin = the breakout's top-left corner, seen from the top with the 8-pin row at the bottom.
GPS_SIZE = 25.4
GPS_LABELS = ["NC", "TXO", "RXI", "3V3", "NC", "GND", "SCL", "SDA",     # pads 1-8, bottom row
              "INT", "RST", "PPS", "SFB"]                              # pads 9-12, top row
GPS_PADS = {str(i + 1): (2.54 + 2.54 * i, 24.13) for i in range(8)}
GPS_PADS.update({str(i + 9): (7.62 + 2.54 * i, 1.27) for i in range(4)})
GPS_HOLES = [(2.54, 2.54), (22.86, 2.54)]                               # 3.05 mm
GPS_NAMES = {str(i + 1): n for i, n in enumerate(GPS_LABELS)}
GPS_POS = (15.2, 16.0)                   # centred on the antenna hole, which is where the GPS-RTK box has its own
ANT_X = 27.9

DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
R_7 = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal"

def res(ref, val, x, y, a, b):
    return dict(ref=ref, value=val, fp=R_7, pos=(x, y), rot=0, side="F", ref_pos=(x + 3.81, y), ref_size=0.8, sym="Device:R", pins={"1": a, "2": b})
def led(ref, val, x, y, a):
    return dict(ref=ref, value=val, fp="LED_THT:LED_D3.0mm", pos=(x, y), rot=0, side="F", ref_pos=(96.1, y), ref_size=0.8, sym="Device:LED",
                pins={"1": "GND", "2": a})

PARTS = [
    dict(ref="J1", value="To base J5: 2x25 male header, underside", fp=LIB + ":Daughter_Interface",
         pos=(0.0, 0.0), rot=0, side="F", hide_ref=True, sym="local:DaughterHeader", pins=HDR_NETS),
    dict(ref="A1", value="SparkFun GPS-15193 breakout (ZOE-M8Q)", fp=LIB + ":SparkFun_GPS15193_Socket", pos=GPS_POS, rot=0, side="F",
         ref_pos=(GPS_POS[0] + 12.7, GPS_POS[1] + 9.0), sym="local:GPS_ZOE_M8Q",
         pins={"4": "GPS_3V3", "6": "GND", "7": "SCL", "8": "SDA", "11": "GPS_PPS"}),
    res("R1", "2.2", 50.0, 46.0, "GPS_3V3", "+3V3"),
    dict(ref="C1", value="10uF X7R", fp=DISC, pos=(51.3, 36.0), rot=0, side="F", ref_pos=(53.8, 36.0), ref_size=0.8, sym="Device:C",
         pins={"1": "GPS_3V3", "2": "GND"}),
    dict(ref="C2", value="100nF", fp=DISC, pos=(51.3, 41.0), rot=0, side="F", ref_pos=(53.8, 41.0), ref_size=0.8, sym="Device:C",
         pins={"1": "GPS_3V3", "2": "GND"}),
    res("R2", "1k", 55.0, 22.0, "GPS_PPS", "T9_PPS"),
    res("R3", "1k", 88.9, 25.0, "LED_STATUS", "LEDS_A"),
    led("D1", "Status (yellow)", 91.5, 30.0, "LEDS_A"),
    res("R4", "1k", 88.9, 39.5, "LED_GPS", "LEDG_A"),
    led("D2", "GPS (green)", 91.5, 44.5, "LEDG_A"),
]

LINES = []                               # (x0, y0, x1, y1, width): where the bulkhead SMA goes, in the box wall
for a, b in (((ANT_X - 6.5, BOARD_H - 0.6), (ANT_X - 6.5, 54.0)), ((ANT_X - 6.5, 54.0), (ANT_X + 6.5, 54.0)), ((ANT_X + 6.5, 54.0), (ANT_X + 6.5, BOARD_H - 0.6))):
    LINES.append((*a, *b, 0.2))
CIRCLES = []

SILK = [("YamuraLog", 92.8, 13.0, 1.0, 0), ("GPS", 92.8, 15.2, 1.0, 0), ("rev " + REV, 92.8, 17.4, 1.0, 0),
        ("STATUS", 92.8, 33.2, 0.8, 0), ("GPS", 92.8, 47.7, 0.8, 0), ("satellites", 92.8, 49.2, 0.8, 0),
        ("SparkFun ZOE-M8Q", GPS_POS[0] + 12.7, GPS_POS[1] + 12.0, 1.0, 0), ("GPS-15193", GPS_POS[0] + 12.7, GPS_POS[1] + 14.0, 1.0, 0),
        ("ANTENNA", ANT_X, 57.0, 1.2, 0), ("SMA in the", ANT_X, 60.0, 0.9, 0), ("box wall", ANT_X, 61.6, 0.9, 0), ("keep clear", ANT_X, 64.5, 0.9, 0),
        ("CAN BUS (DB9) SIDE", 55.0, BOARD_H - 2.5, 1.2, 0), ("TEENSY USB SIDE", 41.0, 2.5, 1.2, 0)]
for _n, (_x, _y) in GPS_PADS.items():
    SILK.append((GPS_NAMES[_n], GPS_POS[0] + _x, GPS_POS[1] + (_y - 1.7 if int(_n) <= 8 else _y + 1.7), 0.8, 0))
KEEPOUTS = []

def all_nets():
    s = set()
    for p in PARTS: s.update(p["pins"].values())
    return sorted(s)

def net_width(net):
    for _, (w, nets) in NETCLASS.items():
        if net in nets: return w
    return SIGNAL_W
