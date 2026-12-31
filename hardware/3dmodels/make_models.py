"""Write simple box-shaped STEP stand-ins for the parts KiCad has no 3D model for, so the boards can
be exported for box design (Fusion). Plain python, no CAD library needed.

These are envelopes, not accurate models. Sizes marked (approx) are estimates to measure.

Coordinates are the footprint's, front view: x right, y DOWN (as in KiCad's PCB editor), z up from
the board surface the part is mounted on. The writer flips y for the 3D model.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))

PCB_GREEN, BLACK, GREY, SILVER = (0.05, 0.35, 0.2), (0.1, 0.1, 0.1), (0.35, 0.35, 0.38), (0.75, 0.75, 0.78)
YELLOW, WHITE, RED, BLUE = (0.95, 0.75, 0.1), (0.9, 0.9, 0.85), (0.8, 0.2, 0.15), (0.05, 0.15, 0.45)

SOCKET_H = 8.5      # 2.54 mm female header
SPACER_H = 2.5      # plastic of the male header plugged into it
SEAT = SOCKET_H + SPACER_H     # board surface to the plugged-in module's PCB = 11 mm
T = 1.6             # PCB thickness

# name -> list of (solid name, x0, y0, z0, x1, y1, z1, colour)
MODELS = {
    # Teensy 4.1, 61 x 17.8 mm, on two 1x24 sockets (the sockets are KiCad library models)
    "Teensy41_board": [
        ("Pin strip L", -8.89, -30.48, SOCKET_H, -6.35, 30.48, SEAT, BLACK),
        ("Pin strip R", 6.35, -30.48, SOCKET_H, 8.89, 30.48, SEAT, BLACK),
        ("Teensy 4.1 PCB", -8.89, -30.48, SEAT, 8.89, 30.48, SEAT + T, PCB_GREEN),
        ("MCU", -6.0, -14.0, SEAT + T, 6.0, -2.0, SEAT + T + 1.4, BLACK),
        ("Micro USB", -3.8, -31.5, SEAT + T, 3.8, -25.8, SEAT + T + 3.0, SILVER),
        ("microSD slot", -6.0, 16.5, SEAT + T, 6.0, 30.9, SEAT + T + 1.6, SILVER),
    ],
    # SN65HVD230 "VP230" breakout on the 1x6 socket A2, which is on the back: local +x = board -x.
    # Outline = CANMOD_ZONE in the base design.py (approx: measure the module).
    "CANModule_VP230": [
        ("Pin strip", -1.27, -1.27, SOCKET_H, 1.27, 13.97, SEAT, BLACK),
        ("CAN module PCB", -19.5, -2.5, SEAT, 1.5, 17.0, SEAT + T, BLUE),
        ("Module parts", -14.0, 2.0, SEAT + T, -5.0, 12.0, SEAT + T + 1.8, BLACK),
    ],
    # Molex Micro-Fit 3.0 43650-0300: outline from the KiCad footprint, height approx
    "MicroFit_43650_3": [("Micro-Fit 3-pin header", -3.325, -8.92, 0, 9.325, 0.98, 7.0, BLACK)],
    "MicroFit_43650_2": [("Micro-Fit 2-pin header", -3.325, -8.92, 0, 6.325, 0.98, 7.0, BLACK)],
    # SparkFun GPS-RTK-SMA breakout, 43.18 mm square (SparkFun's drawing), on 8.5 mm sockets. Origin = its top-left
    # corner, SMA at the bottom. Part heights approx.
    "GPS_RTK_SMA": [
        ("GPS socket L", 0.0, 12.7, 0, 2.54, 38.1, SOCKET_H, BLACK), ("GPS socket R", 40.64, 12.7, 0, 43.18, 35.56, SOCKET_H, BLACK),
        ("GPS pin strip L", 0.0, 12.7, SOCKET_H, 2.54, 38.1, SEAT, BLACK), ("GPS pin strip R", 40.64, 12.7, SOCKET_H, 43.18, 35.56, SEAT, BLACK),
        ("GPS breakout PCB", 0, 0, SEAT, 43.18, 43.18, SEAT + T, RED),
        ("ZED-F9P", 10.6, 17.0, SEAT + T, 32.6, 34.0, SEAT + T + 2.4, SILVER),
        ("GPS USB-C", 8.4, -1.5, SEAT + T, 17.4, 6.0, SEAT + T + 3.3, SILVER),
        ("GPS SMA body", 16.25, 38.7, SEAT - 2.4, 22.6, 43.2, SEAT + T + 2.4, YELLOW),
        ("GPS SMA barrel", 16.25, 43.2, SEAT - 2.4, 22.6, 50.9, SEAT + T + 2.4, YELLOW),
    ],
    # Adafruit 4502 IMU breakout, 25.4 x 17.78 mm, soldered on pin headers. Origin = its top-left corner. Heights approx.
    "IMU_4502": [
        ("IMU pin strip, 9", 1.27, 13.97, 0, 24.13, 16.51, SPACER_H, BLACK), ("IMU pin strip, 5", 6.35, 1.27, 0, 19.05, 3.81, SPACER_H, BLACK),
        ("IMU breakout PCB", 0, 0, SPACER_H, 25.4, 17.78, SPACER_H + T, BLACK),
        ("STEMMA QT L", 0.2, 6.2, SPACER_H + T, 4.7, 12.4, SPACER_H + T + 3.0, GREY), ("STEMMA QT R", 20.7, 6.2, SPACER_H + T, 25.2, 12.4, SPACER_H + T + 3.0, GREY),
        ("ISM330DHCX", 11.2, 7.6, SPACER_H + T, 14.2, 10.1, SPACER_H + T + 0.9, SILVER),
    ],
    # SparkFun GPS-15193 breakout (ZOE-M8Q), 25.4 mm square (SparkFun's board file), on 8.5 mm sockets. Origin = its
    # top-left corner, 8-pin row at the bottom. Part heights approx.
    "GPS_15193": [
        ("GPS socket, 8", 1.27, 22.86, 0, 21.59, 25.4, SOCKET_H, BLACK), ("GPS socket, 4", 6.35, 0.0, 0, 16.51, 2.54, SOCKET_H, BLACK),
        ("GPS pin strip, 8", 1.27, 22.86, SOCKET_H, 21.59, 25.4, SEAT, BLACK), ("GPS pin strip, 4", 6.35, 0.0, SOCKET_H, 16.51, 2.54, SEAT, BLACK),
        ("GPS breakout PCB", 0, 0, SEAT, 25.4, 25.4, SEAT + T, RED),
        ("ZOE-M8Q", 10.45, 10.45, SEAT + T, 14.95, 14.95, SEAT + T + 1.0, BLACK),
        ("Qwiic", 0.3, 9.7, SEAT + T, 5.1, 15.7, SEAT + T + 3.0, BLACK),
        ("U.FL with plug", 10.7, 5.0, SEAT + T, 13.7, 8.0, SEAT + T + 2.5, YELLOW),
    ],
    # Seeed XIAO, 21 x 17.8 mm, on 8.5 mm sockets. Origin = centre, USB at the top.
    "XIAO": [
        ("XIAO socket L", -8.89, -8.89, 0, -6.35, 8.89, SOCKET_H, BLACK), ("XIAO socket R", 6.35, -8.89, 0, 8.89, 8.89, SOCKET_H, BLACK),
        ("XIAO pin strip L", -8.89, -8.89, SOCKET_H, -6.35, 8.89, SEAT, BLACK), ("XIAO pin strip R", 6.35, -8.89, SOCKET_H, 8.89, 8.89, SEAT, BLACK),
        ("XIAO PCB", -8.9, -10.5, SEAT, 8.9, 10.5, SEAT + 1.0, BLACK),
        ("XIAO USB-C", -4.5, -11.7, SEAT + 1.0, 4.5, -4.3, SEAT + 4.3, SILVER),
        ("ESP32 shield", -5.5, -3.0, SEAT + 1.0, 5.5, 8.0, SEAT + 2.8, SILVER),
    ],
    # Cable plug on the DB9 (KiCad has a model of the DB9 itself), outside a 2 mm box wall (approx).
    "DB9_plug": [("DB9 cable plug (outside the box)", -21.54, 13.0, -1.3, 10.46, 53.0, 14.0, GREY)],
    # AirLift 4201, 33.0 x 31.8 mm, flat on the daughter's underside: local +x = board -x
    "AirLift_4201": [
        ("AirLift PCB", -1.3, -2.53, SPACER_H, 30.5, 30.47, SPACER_H + T, BLACK),
        ("ESP32 module", 5.0, 5.0, SPACER_H + T, 30.5, 23.0, SPACER_H + 4.8, SILVER),
    ],
    # MSP4031 display, its pins soldered straight into J2 of either hub board, 5 mm above it (footprint rotated 180,
    # so local = J2 - board). PCB 108 x 60.88, LCD 94.57 x 60.88 x 2.5 + touch glass 1.35 (LCD wiki); glass assumed
    # centred along the length.
    "Display_MSP4031_soldered": [
        ("Display pins", -0.32, -0.32, -T - 1.0, 0.32, 33.34, 2.5, SILVER),
        ("Display pin strip", -1.27, -1.27, 2.5, 1.27, 34.29, 5.0, BLACK),
        ("Display PCB", -106.0, -13.93, 5.0, 2.0, 46.95, 5.0 + T, PCB_GREEN),
        ("LCD", -99.285, -13.93, 5.0 + T, -4.715, 46.95, 5.0 + T + 2.5, SILVER),
        ("Touch glass", -99.285, -13.93, 5.0 + T + 2.5, -4.715, 46.95, 5.0 + T + 3.85, BLACK),
        ("Active area", -93.76, -11.33, 5.0 + T + 3.85, -10.24, 44.35, 5.0 + T + 3.9, BLUE),
    ],
    "Standoff_5mm": [("M3 standoff 5 mm", -2.75, -2.75, 0, 2.75, 2.75, 5.0, SILVER)],
    # 11 mm M3 standoff, 5.5 mm across flats, shown square. Origin = screw axis. Stack STEP only.
    "Standoff_11mm": [("M3 standoff 11 mm", -2.75, -2.75, 0, 2.75, 2.75, 11.0, SILVER)],
}


# ---- low-profile versions for the single-board hub (YamuraHubSB_T41): 5 mm sockets, seat at 7.5 mm.
# These include their sockets (KiCad's library sockets are 8.5 mm).
LP_SOCKET_H = 5.0


def low_profile(name, sockets, lift):
    """Copy of a stand-in moved up by `lift` (negative = down) onto 5 mm sockets."""
    return ([("Socket %d" % (i + 1), x0, y0, 0, x1, y1, LP_SOCKET_H, BLACK) for i, (x0, y0, x1, y1) in enumerate(sockets)]
            + [(n, x0, y0, z0 + lift, x1, y1, z1 + lift, c) for n, x0, y0, z0, x1, y1, z1, c in MODELS[name]])


_down = LP_SOCKET_H - SOCKET_H
MODELS.update({
    "Teensy41_LP": low_profile("Teensy41_board", [(-8.89, -30.48, -6.35, 30.48), (6.35, -30.48, 8.89, 30.48)], _down),
    "CANModule_VP230_LP": low_profile("CANModule_VP230", [(-1.27, -1.27, 1.27, 13.97)], _down),
    "AirLift_4201_LP": low_profile("AirLift_4201", [(-1.27, -1.27, 1.27, 29.21)], LP_SOCKET_H)
                       + [("Pin strip", -1.27, -1.27, LP_SOCKET_H, 1.27, 29.21, LP_SOCKET_H + SPACER_H, BLACK)],
    # Bourns MF-R110 (1.1 A hold): 8.9 x 14.0 x 3.0 mm max, leads bent so the body lies flat
    "PTC_MF-R110_flat": [("PTC 1.1 A", -1.9, -15.4, 0.5, 7.0, -1.4, 3.5, YELLOW)],
})


class Step:
    def __init__(self): self.e = []

    def add(self, s):
        self.e.append(s); return "#%d" % len(self.e)

    def pt(self, p): return self.add("CARTESIAN_POINT('',(%.5f,%.5f,%.5f))" % p)
    def dr(self, d): return self.add("DIRECTION('',(%.1f,%.1f,%.1f))" % d)

    def axis(self, p, z, x):
        return self.add("AXIS2_PLACEMENT_3D('',%s,%s,%s)" % (self.pt(p), self.dr(z), self.dr(x)))

    def box(self, name, lo, hi):
        """Closed box solid with shared edges and outward faces."""
        P = {(i, j, k): ((lo, hi)[i][0], (lo, hi)[j][1], (lo, hi)[k][2])
             for i in (0, 1) for j in (0, 1) for k in (0, 1)}
        vert = {c: self.add("VERTEX_POINT('',%s)" % self.pt(p)) for c, p in P.items()}
        edge = {}
        for c in P:
            for ax in range(3):
                if c[ax] == 0:
                    c2 = tuple(1 if a == ax else c[a] for a in range(3))
                    d = tuple(1.0 if a == ax else 0.0 for a in range(3))
                    vec = self.add("VECTOR('',%s,1.)" % self.dr(d))
                    line = self.add("LINE('',%s,%s)" % (self.pt(P[c]), vec))
                    edge[(c, c2)] = self.add("EDGE_CURVE('',%s,%s,%s,.T.)" % (vert[c], vert[c2], line))
        faces = []
        for ax in range(3):
            u, v = (ax + 1) % 3, (ax + 2) % 3        # u x v = +ax
            for s in (0, 1):
                def corner(a, b):
                    c = [0, 0, 0]; c[ax], c[u], c[v] = s, a, b
                    return tuple(c)
                loop = [corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1)]
                if s == 0: loop.reverse()            # counter-clockwise seen from outside
                oe = []
                for a, b in zip(loop, loop[1:] + loop[:1]):
                    fwd = (a, b) in edge
                    oe.append(self.add("ORIENTED_EDGE('',*,*,%s,%s)" % (edge[(a, b) if fwd else (b, a)],
                                                                      ".T." if fwd else ".F.")))
                el = self.add("EDGE_LOOP('',(%s))" % ",".join(oe))
                bound = self.add("FACE_OUTER_BOUND('',%s,.T.)" % el)
                n = tuple((1.0 if s else -1.0) if a == ax else 0.0 for a in range(3))
                x = tuple(1.0 if a == u else 0.0 for a in range(3))
                plane = self.add("PLANE('',%s)" % self.axis(P[loop[0]], n, x))
                faces.append(self.add("ADVANCED_FACE('',(%s),%s,.T.)" % (bound, plane)))
        shell = self.add("CLOSED_SHELL('',(%s))" % ",".join(faces))
        return self.add("MANIFOLD_SOLID_BREP('%s',%s)" % (name, shell))

    def colour(self, solid, rgb):
        c = self.add("COLOUR_RGB('',%.3f,%.3f,%.3f)" % rgb)
        f = self.add("FILL_AREA_STYLE_COLOUR('',%s)" % c)
        f = self.add("FILL_AREA_STYLE('',(%s))" % f)
        f = self.add("SURFACE_STYLE_FILL_AREA(%s)" % f)
        f = self.add("SURFACE_SIDE_STYLE('',(%s))" % f)
        f = self.add("SURFACE_STYLE_USAGE(.BOTH.,%s)" % f)
        f = self.add("PRESENTATION_STYLE_ASSIGNMENT((%s))" % f)
        return self.add("STYLED_ITEM('color',(%s),%s)" % (f, solid))


def write(name, solids):
    s = Step()
    app = s.add("APPLICATION_CONTEXT('core data for automotive mechanical design processes')")
    s.add("APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000,%s)" % app)
    pc = s.add("PRODUCT_CONTEXT('',%s,'mechanical')" % app)
    prod = s.add("PRODUCT('%s','%s','',(%s))" % (name, name, pc))
    s.add("PRODUCT_RELATED_PRODUCT_CATEGORY('part',$,(%s))" % prod)
    form = s.add("PRODUCT_DEFINITION_FORMATION('','',%s)" % prod)
    pdc = s.add("PRODUCT_DEFINITION_CONTEXT('part definition',%s,'design')" % app)
    pdef = s.add("PRODUCT_DEFINITION('design','',%s,%s)" % (form, pdc))
    shape = s.add("PRODUCT_DEFINITION_SHAPE('','',%s)" % pdef)
    mm = s.add("(LENGTH_UNIT() NAMED_UNIT(*) SI_UNIT(.MILLI.,.METRE.))")
    rad = s.add("(NAMED_UNIT(*) PLANE_ANGLE_UNIT() SI_UNIT($,.RADIAN.))")
    sr = s.add("(NAMED_UNIT(*) SI_UNIT($,.STERADIAN.) SOLID_ANGLE_UNIT())")
    unc = s.add("UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-05),%s,'distance_accuracy_value','')" % mm)
    ctx = s.add("(GEOMETRIC_REPRESENTATION_CONTEXT(3) GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((%s)) "
                "GLOBAL_UNIT_ASSIGNED_CONTEXT((%s,%s,%s)) REPRESENTATION_CONTEXT('',''))" % (unc, mm, rad, sr))
    items, styles = [s.axis((0., 0., 0.), (0., 0., 1.), (1., 0., 0.))], []
    for nm, x0, y0, z0, x1, y1, z1, rgb in solids:
        assert x0 < x1 and y0 < y1 and z0 < z1, (name, nm)
        b = s.box(nm, (x0, -y1, z0), (x1, -y0, z1))
        items.append(b); styles.append(s.colour(b, rgb))
    rep = s.add("ADVANCED_BREP_SHAPE_REPRESENTATION('%s',(%s),%s)" % (name, ",".join(items), ctx))
    s.add("SHAPE_DEFINITION_REPRESENTATION(%s,%s)" % (shape, rep))
    s.add("MECHANICAL_DESIGN_GEOMETRIC_PRESENTATION_REPRESENTATION('',(%s),%s)" % (",".join(styles), ctx))
    out = ["ISO-10303-21;", "HEADER;", "FILE_DESCRIPTION(('box stand-in, not an accurate model'),'2;1');",
           "FILE_NAME('%s.step','2026-12-22T00:00:00',(''),(''),'make_models.py','','');" % name,
           "FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));", "ENDSEC;", "DATA;"]
    out += ["#%d=%s;" % (i + 1, e) for i, e in enumerate(s.e)] + ["ENDSEC;", "END-ISO-10303-21;", ""]
    with open(os.path.join(HERE, name + ".step"), "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(out))


if __name__ == "__main__":
    for n, solids in MODELS.items():
        write(n, solids)
    print("wrote", len(MODELS), "models")
