"""YamuraLog GPS-RTK daughter board - stacks on the YamuraBase_T41 base board.

Single source of truth for parts, placement and connectivity (same flow as the base board).

* A1: SparkFun GPS-RTK-SMA breakout (ZED-F9P, GPS-16481) on two rows of sockets, its antenna SMA over the
  bottom edge (the DB9 side). I2C to the Teensy, UART2 to the XIAO. Its own 2.2k I2C pull-ups are used.
* A2: Seeed XIAO (ESP32-S3) on two 1x7 sockets: the WiFi/NTRIP bridge.
* Each module is fed from +5V through its own Schottky diode, so 5 V from a USB cable plugged into either
  one can't get back into the node's 5 V rail (or into the other module). Each has its own 3.3 V regulator.
* 1k in series on every UART line and on PPS: one board can be powered (by USB) while the other isn't.

The XIAO pads used (D3, D4, D5, D10) are the ones that aren't boot-strapping pins or the boot ROM's serial port
on the S3, C3 or C6 version.
"""

BOARD_W, BOARD_H = 99.5, 68.0            # same outline and holes as the base board
TITLE = "YamuraLog GPS-RTK daughter - ZED-F9P + XIAO ESP32"
REV = "A"
NAME = "YamuraGPSRTKDaughter_T41"
LIB = "YamuraGPSRTK"

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

NETCLASS = {
    "Power": (0.8, ["+5V", "+5V_GPS", "+5V_ESP"]),
    "Gnd":   (0.6, ["GND"]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+5V", "+5V_GPS", "+5V_ESP"]

def hp(teensy): return str(teensy + 7)
HDR_NETS = {"2": "GND", "3": "GND", "6": "GND", "49": "GND", "50": "GND", "4": "+5V", "5": "+5V",
            hp(7): "T7_RX2", hp(8): "T8_TX2", hp(18): "SDA", hp(19): "SCL", hp(9): "T9_PPS",
            hp(13): "LED_FIX", hp(22): "LED_RTK"}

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

# ---------------------------------------------------------------- GPS breakout (SparkFun's dimension drawing, inches)
# Origin = the breakout's top-left corner, seen from the top with the SMA at the bottom. 1.70 x 1.70 in.
GPS_SIZE = 1.70 * 25.4
GPS_LEFT = ["GND", "3V3", "SDA", "SCL", "FENCE", "RTK", "PPS", "RST", "SAFE", "INT"]       # pads 1-10
GPS_RIGHT = ["GND", "5V", "3V3", "TX2", "RX2", "CS", "RX/MOSI", "TX/MISO", "SCK"]          # pads 11-19
GPS_PADS = {str(i + 1): (0.05 * 25.4, (0.55 + 0.1 * i) * 25.4) for i in range(10)}
GPS_PADS.update({str(i + 11): (1.65 * 25.4, (0.55 + 0.1 * i) * 25.4) for i in range(9)})
GPS_HOLES = [(a * 25.4, b * 25.4) for a in (0.1, 1.6) for b in (0.1, 1.6)]
GPS_SMA_X = 0.765 * 25.4                 # antenna connector axis; it reaches 7.7 mm past the edge
GPS_NAMES = {str(i + 1): n for i, n in enumerate(GPS_LEFT + GPS_RIGHT)}
GPS_POS = (8.5, BOARD_H - GPS_SIZE)      # its antenna edge on this board's bottom edge

# ---------------------------------------------------------------- XIAO: origin = centre, USB at the top
XIAO_NAMES = {str(i + 1): n for i, n in enumerate(["D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10", "3V3", "GND", "5V"])}
XIAO_PADS = {str(i + 1): (-7.62, -7.62 + 2.54 * i) for i in range(7)}
XIAO_PADS.update({str(i + 8): (7.62, 7.62 - 2.54 * i) for i in range(7)})
XIAO_POS = (66.0, 12.3)                  # USB connector's face about 0.6 mm inside the top edge

DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
CP6 = "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm"
R_7 = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal"
DO41 = "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal"

def res(ref, val, x, y, a, b):
    return dict(ref=ref, value=val, fp=R_7, pos=(x, y), rot=0, side="F", ref_pos=(x + 3.81, y), ref_size=0.8, sym="Device:R", pins={"1": a, "2": b})

PARTS = [
    dict(ref="J1", value="To base J5: 2x25 male header, underside", fp=LIB + ":Daughter_Interface",
         pos=(0.0, 0.0), rot=0, side="F", hide_ref=True, sym="local:DaughterHeader", pins=HDR_NETS),
    dict(ref="A1", value="SparkFun GPS-RTK-SMA breakout (ZED-F9P)", fp=LIB + ":GPS_RTK_SMA_Socket", pos=GPS_POS, rot=0, side="F",
         ref_pos=(GPS_POS[0] + 17.0, GPS_POS[1] + 4.0), sym="local:GPS_RTK_SMA",
         pins={"1": "GND", "3": "SDA", "4": "SCL", "7": "GPS_PPS", "11": "GND", "12": "+5V_GPS", "14": "GPS_TX2", "15": "GPS_RX2"}),
    dict(ref="A2", value="Seeed XIAO ESP32-S3", fp=LIB + ":XIAO_Socket", pos=XIAO_POS, rot=0, side="F",
         ref_pos=(XIAO_POS[0], XIAO_POS[1] - 1.5), sym="local:XIAO",
         pins={"4": "ESP_D3", "5": "ESP_D4", "6": "ESP_D5", "11": "ESP_D10", "13": "GND", "14": "+5V_ESP"}),
    dict(ref="D1", value="1N5817", fp=DO41, pos=(73.66, 26.2), rot=180, side="F", ref_pos=(68.58, 26.2), ref_size=0.8, sym="Device:D_Schottky",
         pins={"1": "+5V_ESP", "2": "+5V"}),
    dict(ref="D2", value="1N5817", fp=DO41, pos=(55.0, 38.5), rot=0, side="F", ref_pos=(60.08, 38.5), ref_size=0.8, sym="Device:D_Schottky",
         pins={"1": "+5V_GPS", "2": "+5V"}),
    res("R1", "1k", 55.0, 30.5, "GPS_RX2", "ESP_D3"),
    res("R2", "1k", 55.0, 33.7, "GPS_TX2", "ESP_D4"),
    res("R3", "1k", 67.0, 30.5, "ESP_D5", "T7_RX2"),
    res("R4", "1k", 67.0, 33.7, "ESP_D10", "T8_TX2"),
    res("R5", "1k", 55.0, 58.0, "GPS_PPS", "T9_PPS"),
    dict(ref="C1", value="47uF 16V", fp=CP6, pos=(70.0, 40.0), rot=0, side="F", ref_pos=(71.25, 44.0), ref_size=0.8, sym="Device:C_Polarized",
         pins={"1": "+5V_ESP", "2": "GND"}),
    dict(ref="C2", value="100nF", fp=DISC, pos=(69.0, 47.0), rot=0, side="F", ref_pos=(71.5, 47.0), ref_size=0.8, sym="Device:C",
         pins={"1": "+5V_ESP", "2": "GND"}),
    dict(ref="C3", value="47uF 16V", fp=CP6, pos=(56.5, 45.0), rot=0, side="F", ref_pos=(57.75, 49.0), ref_size=0.8, sym="Device:C_Polarized",
         pins={"1": "+5V_GPS", "2": "GND"}),
    dict(ref="C4", value="100nF", fp=DISC, pos=(55.5, 52.5), rot=0, side="F", ref_pos=(58.0, 52.5), ref_size=0.8, sym="Device:C",
         pins={"1": "+5V_GPS", "2": "GND"}),
    res("R6", "1k", 88.9, 25.0, "LED_FIX", "LEDF_A"),
    dict(ref="D3", value="Fix (green)", fp="LED_THT:LED_D3.0mm", pos=(91.5, 30.0), rot=0, side="F", ref_pos=(96.1, 30.0), ref_size=0.8, sym="Device:LED",
         pins={"1": "GND", "2": "LEDF_A"}),
    res("R7", "1k", 88.9, 39.5, "LED_RTK", "LEDR_A"),
    dict(ref="D4", value="RTK (yellow)", fp="LED_THT:LED_D3.0mm", pos=(91.5, 44.5), rot=0, side="F", ref_pos=(96.1, 44.5), ref_size=0.8, sym="Device:LED",
         pins={"1": "GND", "2": "LEDR_A"}),
]
SILK = [("YamuraLog", 92.8, 13.0, 1.0, 0), ("GPS-RTK", 92.8, 15.2, 1.0, 0), ("rev " + REV, 92.8, 17.4, 1.0, 0),
        ("FIX", 92.8, 33.2, 0.8, 0), ("on: 3D fix", 92.8, 34.7, 0.8, 0),
        ("RTK", 92.8, 47.7, 0.8, 0), ("blink: float", 92.8, 49.2, 0.8, 0), ("on: fixed", 92.8, 50.7, 0.8, 0),
        ("ESP32 USB", XIAO_POS[0], XIAO_POS[1] - 7.0, 0.8, 0),
        ("XIAO S3", XIAO_POS[0], XIAO_POS[1] + 1.0, 0.8, 0),
        ("SparkFun GPS-RTK-SMA", GPS_POS[0] + 21.6, GPS_POS[1] + 18.0, 1.0, 0),
        ("(ZED-F9P), parts side up", GPS_POS[0] + 21.6, GPS_POS[1] + 20.0, 0.8, 0),
        ("ANTENNA", GPS_POS[0] + GPS_SMA_X, BOARD_H - 2.0, 1.0, 0)]
for _i, (_n, (_x, _y)) in enumerate(GPS_PADS.items()):
    _l = int(_n) <= 10
    SILK.append((GPS_NAMES[_n], GPS_POS[0] + _x + (1.6 if _l else -1.6), GPS_POS[1] + _y, 0.8, 0, "L" if _l else "R"))
for _n, (_x, _y) in XIAO_PADS.items():
    _l = int(_n) <= 7
    SILK.append((XIAO_NAMES[_n], XIAO_POS[0] + _x + (1.6 if _l else -1.6), XIAO_POS[1] + _y, 0.8, 0, "L" if _l else "R"))
KEEPOUTS = []

def all_nets():
    s = set()
    for p in PARTS: s.update(p["pins"].values())
    return sorted(s)

def net_width(net):
    for _, (w, nets) in NETCLASS.items():
        if net in nets: return w
    return SIGNAL_W
