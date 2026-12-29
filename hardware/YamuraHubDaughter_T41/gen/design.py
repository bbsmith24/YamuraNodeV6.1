"""YamuraLog hub daughter board - stacks on the YamuraBase_T41 base board.

Single source of truth for parts, placement and connectivity (same flow as the base board).

Carries the hub-specific parts:
  * Hosyond / LCDwiki MSP4031 4.0" 320x480 ST7796S SPI display (capacitive touch not used),
    its own 14 pins soldered into J2, 5 mm above the front on M3 standoffs at its own four holes.
    Nothing else may stand on the front.
  * Adafruit AirLift (ESP32 WiFi co-processor, 4201), soldered flat to the underside by its
    12-pin header (no room for a socket in the 11 mm stack), antenna end at the left edge where
    the daughter overhangs the base board, with no copper under it.
  * Panel-mounted buttons (J3: SEL, UP, DOWN, GND) and LEDs (J4: REC red, GPS green, GND), with
    the 330 R LED resistors on the board.
Pins from YamuraHubV6.1 src/main.h (teensy41 branch), via the base board's J5 (header pin =
Teensy pin + 7 for 0-29). Display SD_CS, touch (CTP_*) and SDO are left unconnected: the firmware
never reads the display, and the ST7796S SDO doesn't tri-state (it would fight the AirLift on MISO).

Coordinates are daughter top view. The base board sits under it at x offset BASE_DX.
"""

BOARD_W, BOARD_H = 122.0, 68.0          # display 108 x 60.88 + margins (= hub carrier rev B)
TITLE = "YamuraLog hub daughter - display + AirLift"
REV = "B"                               # B: display soldered in (no socket), C3 moved to the underside
NAME = "YamuraHubDaughter_T41"
LIB = "YamuraHubD"
BASE_W = 109.0
BASE_DX = (BOARD_W - BASE_W) / 2        # base board (109 x 68) centred: its holes = the display's

KLIB = "C:/Program Files/KiCad/10.0/share/kicad/footprints/"

NETCLASS = {
    "Power5": (0.8, ["+5V"]),
    "Gnd":    (0.6, ["GND"]),
}
SIGNAL_W = 0.3
CLEARANCE = 0.2
POWER_NETS = ["+5V"]

# Base board J5 pin -> net, for the pins the hub uses (header pin = Teensy pin + 7)
def hp(teensy): return str(teensy + 7)
HDR_NETS = {"2": "GND", "3": "GND", "6": "GND", "49": "GND", "50": "GND", "4": "+5V", "5": "+5V",
            hp(2): "TFT_DC", hp(4): "TFT_RST", hp(15): "TFT_CS",
            hp(5): "WIFI_CS", hp(6): "WIFI_RST", hp(9): "WIFI_BUSY",
            hp(11): "MOSI", hp(12): "MISO", hp(13): "SCK",
            hp(16): "BTN_SELECT", hp(17): "BTN_UP", hp(18): "BTN_DOWN",
            hp(21): "LED_REC_DRV", hp(22): "LED_GPS_DRV"}

# names of all 50 J5 pins (same as the base board's symbol)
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

# Display MSP4031: PCB 108 x 60.88, M3 holes 3.0 mm in from each edge, 14-pin header 2.0 mm in from
# the left short edge, centred, pin 1 (VCC) nearest the bottom edge (front view) - as hub carrier rev B
DISP_W, DISP_H = 108.0, 60.88
DISP_X0, DISP_Y0 = (BOARD_W - DISP_W) / 2, (BOARD_H - DISP_H) / 2
DISP_HOLES = [(DISP_X0 + 3.0, DISP_Y0 + 3.0), (DISP_X0 + 105.0, DISP_Y0 + 3.0),
              (DISP_X0 + 3.0, DISP_Y0 + 57.88), (DISP_X0 + 105.0, DISP_Y0 + 57.88)]
DISP_HDR_X, DISP_HDR_PIN1_Y = DISP_X0 + 2.0, DISP_Y0 + 13.93 + 33.02

# AirLift: 33.0 x 31.8 mm (Adafruit). Header assumed along the edge opposite the antenna. It hangs
# under the daughter with its header vertical at AIRLIFT_X and its antenna end toward x = 0.
AIRLIFT_X = 33.0
AIRLIFT_PIN1_Y = BOARD_H / 2 - 5.5 * 2.54
AIRLIFT_BODY = (AIRLIFT_X - 31.8 + 1.3, BOARD_H / 2 - 16.5, AIRLIFT_X + 1.3, BOARD_H / 2 + 16.5)
ANTENNA_KEEPOUT = (0.0, AIRLIFT_BODY[1], 7.3, AIRLIFT_BODY[3])    # no copper here (display header pads at x 9)

DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
R_AX = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal"
HDR = "Connector_PinHeader_2.54mm:PinHeader_1x%02d_P2.54mm_Vertical"

PARTS = [
    # base board connection: male 2x25 header on the underside; the footprint also carries the
    # base board's four M3 holes (stack standoffs) and its outline
    dict(ref="J1", value="To base J5: 2x25 male header, underside", fp=LIB + ":Daughter_Interface",
         pos=(BASE_DX, 0.0), rot=0, side="F", hide_ref=True, sym="local:DaughterHeader", pins=HDR_NETS),
    dict(ref="J2", value="Display MSP4031, soldered in (14 pins)", fp=HDR % 14,
         pos=(DISP_HDR_X, DISP_HDR_PIN1_Y), rot=180, side="F", sym="Connector_Generic:Conn_01x14",
         pins={"1": "+5V", "2": "GND", "3": "TFT_CS", "4": "TFT_RST", "5": "TFT_DC", "6": "MOSI",
               "7": "SCK", "8": "+5V"},
         pinnames=["VCC", "GND", "LCD_CS", "LCD_RST", "LCD_RS", "SDI", "SCK", "LED", "SDO",
                   "CTP_SCL", "CTP_RST", "CTP_SDA", "CTP_INT", "SD_CS"], label_side="right"),
    dict(ref="A1", value="Adafruit AirLift (4201), soldered", fp=HDR % 12,
         pos=(AIRLIFT_X, AIRLIFT_PIN1_Y), rot=0, side="B", ref_pos=(AIRLIFT_X, AIRLIFT_PIN1_Y - 3.0),
         sym="local:AirLift",
         pins={"1": "+5V", "3": "GND", "4": "SCK", "5": "MISO", "6": "MOSI", "7": "WIFI_CS",
               "8": "WIFI_BUSY", "9": "WIFI_RST"},
         pinnames=["VIN", "3Vo", "GND", "SCK", "MISO", "MOSI", "CS", "BUSY", "~RST", "GP0", "RXI", "TXO"],
         label_side="right"),
    dict(ref="J3", value="Panel buttons", fp=HDR % 4, pos=(117.0, 17.0), rot=0, side="B",
         ref_pos=(117.0, 14.2), sym="Connector_Generic:Conn_01x04",
         pins={"1": "BTN_SELECT", "2": "BTN_UP", "3": "BTN_DOWN", "4": "GND"},
         pinnames=["SEL", "UP", "DOWN", "GND"], label_side="left"),
    dict(ref="J4", value="Panel LEDs (REC red, GPS green)", fp=HDR % 3, pos=(117.0, 30.0), rot=0, side="B",
         ref_pos=(117.0, 27.2), sym="Connector_Generic:Conn_01x03",
         pins={"1": "LED_REC", "2": "LED_GPS", "3": "GND"}, pinnames=["REC", "GPS", "GND"], label_side="left"),
    dict(ref="R1", value="330", fp=R_AX, pos=(80.0, 30.0), rot=0, side="B", sym="Device:R",
         pins={"1": "LED_REC_DRV", "2": "LED_REC"}),
    dict(ref="R2", value="330", fp=R_AX, pos=(80.0, 35.0), rot=0, side="B", sym="Device:R",
         pins={"1": "LED_GPS_DRV", "2": "LED_GPS"}),
    # +5V bulk for the AirLift's transmit bursts and the backlight; in the right overhang, where
    # nothing of the base board is underneath (no height limit)
    dict(ref="C1", value="47uF 16V", fp="Capacitor_THT:CP_Radial_D6.3mm_P2.50mm", pos=(118.5, 44.0),
         rot=0, side="B", sym="Device:C_Polarized", pins={"1": "+5V", "2": "GND"}),
    dict(ref="C2", value="100nF", fp=DISC, pos=(40.0, 52.0), rot=0, side="B", sym="Device:C",
         pins={"1": "+5V", "2": "GND"}),          # at the AirLift
    dict(ref="C3", value="100nF", fp=DISC, pos=(20.0, 56.0), rot=0, side="B", sym="Device:C",
         pins={"1": "+5V", "2": "GND"}),          # at the display
]
# The four M3 holes come with J1's Daughter_Interface footprint (the base board's holes), and sit on
# the display's own holes: one set of screw axes for base, daughter and display.
assert all(abs(a - (BASE_DX + b)) < 0.01 for a, b in zip([h[0] for h in DISP_HOLES], [3.5, 105.5, 3.5, 105.5]))

KEEPOUTS = [ANTENNA_KEEPOUT]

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
