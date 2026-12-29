"""YamuraLog A/D daughter board - stacks on the YamuraBase_T41 base board.

Single source of truth for parts, placement and connectivity (same flow as the base board).

Eight identical ports (YamuraNode_AD ports 0-7 = Teensy pins 14-21). For each port:

  +3V3/+5V/+12V --JP1n--> PTC --> connector pin 1 (sensor supply)
  connector pin 2 (signal) --100k--+-- op-amp follower (3.3 V supply) --1k--> Teensy pin
        |                          +-- 10 nF to GND
        +--JP3n-- 4.7k to +3V3     +--JP2n-- 150k to GND (5 V range) or 24k to GND (12 V range)

* JP1n is a T of four pins, supply out in the middle: one jumper block can only pick one rail, and
  there's no way to bridge two rails.
* The follower runs from 3.3 V, so its output can't exceed what the Teensy pin takes whatever is on the
  signal wire; 100k holds the current into its input clamp to 0.13 mA at 16 V.
* No JP2n jumper = 1:1, for 3.3 V sensors and for every digital signal (5 V and 12 V ones just clamp).
"""

BASE_W, BASE_DX = 109.0, 18.0            # overhangs the base board's left edge
BOARD_W, BOARD_H = BASE_DX + BASE_W, 68.0
TITLE = "YamuraLog A/D daughter - 8 ports, 3.3/5/12 V sensors"
REV = "B"                               # B: right-angle Micro-Fit sensor connectors through the box walls
NAME = "YamuraADDaughter_T41"
LIB = "YamuraADD"
PORTS = 8

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

NETCLASS = {
    "Power": (0.6, ["+12V", "+5V", "+3V3"]),
    "Gnd":   (0.5, ["GND"]),
    "Sensor": (0.5, ["SEL%d" % n for n in range(PORTS)] + ["VS%d" % n for n in range(PORTS)]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+12V", "+5V", "+3V3"]

def hp(teensy): return str(teensy + 7)
HDR_NETS = {"1": "+12V", "2": "GND", "3": "GND", "6": "GND", "49": "GND", "50": "GND", "4": "+5V", "5": "+5V",
            "47": "+3V3", "48": "+3V3", hp(13): "LED_DRV"}
for _n in range(PORTS): HDR_NETS[hp(14 + _n)] = "AD%d" % _n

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
# Micro-Fit 3.0 right-angle header: body 12.65 wide, from 8.92 mm in front of the pins to 0.98 behind. With the pins
# 6.6 mm in, its face stands 2.3 mm past the board edge, into the box wall. Further out, its peg hole nears the edge.
MF3_KICAD = "Molex_Micro-Fit_3.0_43650-0300_1x03_P3.00mm_Horizontal"
MF3 = LIB + ":MicroFit3_43650-0300_BoardEdge"     # project copy: silkscreen trimmed at the board edge
MF3_IN = 6.6
PTC = "Capacitor_THT:C_Disc_D7.5mm_W4.4mm_P5.00mm"      # MF-R025: 7.4 x 3.1 mm, 5.1 mm lead spacing
DIP14 = "Package_DIP:DIP-14_W7.62mm_Socket"

# ports 0-3 along the top edge, 4-7 along the bottom edge (mirrored), left to right
CELL_X = [0.3, 26.0, 50.2, 74.4]        # the base board's corner hole is in the first cell, beside the connector
def cell(n):
    """port -> (x0 of its cell, function mapping a distance from its board edge to y, is_bottom)"""
    bot = n >= 4
    return CELL_X[n % 4], (lambda d: BOARD_H - d if bot else d), bot

PARTS = [
    dict(ref="J1", value="To base J5: 2x25 male header, underside", fp=LIB + ":Daughter_Interface",
         pos=(BASE_DX, 0.0), rot=0, side="F", hide_ref=True, sym="local:DaughterHeader", pins=HDR_NETS),
]
SILK = []       # (text, x, y, size, angle)
for n in range(PORTS):
    x, y, bot = cell(n)
    s = str(n); up = -90 if not bot else 90
    def vert(ref, val, fp, px, near, far_net_first, pins, length):
        """two-lead part standing along y; pin 1 nearest the board edge"""
        PARTS.append(dict(ref=ref, value=val, fp=fp, pos=(px, y(near)), rot=-90 if not bot else 90, side="F",
                          ref_pos=(px, y(near + length / 2)), ref_ang=90, ref_size=0.8, sym=far_net_first, pins=pins))
    # sensor connector
    PARTS.append(dict(ref="J1%d" % n, value="Port %d sensor (Micro-Fit 3.0, 3-pin)" % n, fp=MF3,
                      pos=(x + 3.9 + (6.0 if bot else 0), y(MF3_IN)), rot=180 if bot else 0, side="F", hide_ref=True,
                      sym="Connector_Generic:Conn_01x03", pins={"1": "VS" + s, "2": "SIG" + s, "3": "GND"},
                      pinnames=["V+", "SIG", "GND"]))
    # fuse and pull-up beside the connector; where the corner hole is, the fuse goes further in
    fx, fy, rx, ry = (21.2, 11.3, 15.8, 1.9) if n % 4 == 0 else (16.5, 2.4, 20.6, 1.9)
    vert("F%d" % n, "MF-R025", PTC, x + fx, fy, "Device:Polyfuse", {"1": "VS" + s, "2": "SEL" + s}, 5.0)
    vert("R1%d5" % n, "4.7k", R_7, x + rx, ry, "Device:R", {"1": "PU" + s, "2": "+3V3"}, 7.62)
    # JP1n: supply T, pads 1 = 3.3 V, 2 = out (middle), 3 = 12 V, 4 = 5 V (toward the board edge)
    PARTS.append(dict(ref="JP1%d" % n, value="Supply: 3.3 / 5 / 12 V", fp=LIB + (":JP_T3_B" if bot else ":JP_T3"),
                      pos=(x + 4.25, y(15.2)), rot=0, side="F", hide_ref=True, sym="Connector_Generic:Conn_01x04",
                      pins={"1": "+3V3", "2": "SEL" + s, "3": "+12V", "4": "+5V"}, pinnames=["3.3V", "OUT", "12V", "5V"]))
    PARTS.append(dict(ref="JP2%d" % n, value="Range: 5V / off = 3.3V+digital / 12V", fp=HDR % 3, pos=(x + 10.3, y(13.0)), rot=90,
                      side="F", hide_ref=True, sym="Connector_Generic:Conn_01x03",
                      pins={"1": "DA" + s, "2": "SNS" + s, "3": "DB" + s}, pinnames=["5V", "SNS", "12V"]))
    PARTS.append(dict(ref="JP3%d" % n, value="Pull-up", fp=HDR % 2, pos=(x + 11.3, y(16.9)), rot=90, side="F", hide_ref=True,
                      sym="Connector_Generic:Conn_01x02", pins={"1": "SIG" + s, "2": "PU" + s}, pinnames=["SIG", "PU"]))
    vert("R1%d1" % n, "100k 1%", R_7, x + 1.5, 19.8, "Device:R", {"1": "SIG" + s, "2": "SNS" + s}, 7.62)
    vert("R1%d2" % n, "150k 1%", R_7, x + 4.6, 19.8, "Device:R", {"1": "DA" + s, "2": "GND"}, 7.62)
    vert("R1%d3" % n, "24k 1%", R_7, x + 7.7, 19.8, "Device:R", {"1": "DB" + s, "2": "GND"}, 7.62)
    vert("C1%d1" % n, "10nF", DISC, x + 10.8, 21.1, "Device:C", {"1": "GND", "2": "SNS" + s}, 5.0)
    vert("R1%d4" % n, "1k", R_7, x + 13.9, 19.8, "Device:R", {"1": "AD" + s, "2": "BUF" + s}, 7.62)
    # silkscreen
    c = x + 4.5
    SILK += [("P%d" % n, x + 9.5, y(9.5), 1.3, 0),
             ("3.3", x + 1.71, y(17.45), 0.8, 0), ("5", x + 6.2, y(12.0), 0.8, 0), ("12", x + 6.79, y(17.45), 0.8, 0),
             ("5V", x + 10.3, y(14.95), 0.8, 0), ("12V", x + 15.4, y(14.95), 0.8, 0), ("PU", x + 16.4, y(17.0), 0.8, 0)]

def opamp(ref, x, ports):
    """MCP6004 lying along x: pins 8-14 toward the top edge (sections D, C), 1-7 toward the bottom (A, B)."""
    d, c, a, b = ports
    pins = {"4": "+3V3", "11": "GND"}
    for port, (out, neg, pos) in ((a, "123"), (b, "765"), (c, ("8", "9", "10")), (d, ("14", "13", "12"))):
        pins[out] = pins[neg] = "BUF%d" % port; pins[pos] = "SNS%d" % port
    PARTS.append(dict(ref=ref, value="MCP6004-I/P", fp=DIP14, pos=(x, BOARD_H / 2 + 3.81), rot=90, side="F",
                      ref_pos=(x + 7.62, BOARD_H / 2), sym="local:MCP6004", pins=pins))
opamp("U1", 14.4, (0, 1, 4, 5))
opamp("U2", 62.4, (2, 3, 6, 7))
PARTS += [
    dict(ref="C1", value="100nF", fp=DISC, pos=(33.0, 34.0), rot=0, side="F", ref_pos=(35.5, 34.0), sym="Device:C",
         pins={"1": "+3V3", "2": "GND"}),
    dict(ref="C2", value="100nF", fp=DISC, pos=(81.0, 34.0), rot=0, side="F", ref_pos=(83.5, 34.0), sym="Device:C",
         pins={"1": "+3V3", "2": "GND"}),
    dict(ref="R1", value="1k", fp=R_7, pos=(107.0, 28.0), rot=0, side="F", ref_pos=(110.8, 28.0), sym="Device:R",
         pins={"1": "LED_DRV", "2": "LED_A"}),
    dict(ref="D1", value="Status (green)", fp="LED_THT:LED_D3.0mm", pos=(119.0, 28.0), rot=0, side="F", ref_pos=(120.3, 31.2),
         sym="Device:LED", pins={"2": "LED_A", "1": "GND"}),
]
KEEPOUTS = []

def all_nets():
    s = set()
    for p in PARTS: s.update(p["pins"].values())
    return sorted(s)

def net_width(net):
    for _, (w, nets) in NETCLASS.items():
        if net in nets: return w
    return SIGNAL_W
