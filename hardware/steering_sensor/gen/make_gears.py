"""Steering sensor gear drive: STEP files for the 12-tooth, one- and two-middle-shaft versions.
Needs Python 3.12 with cadquery-ocp-novtk. Run: python make_gears.py   (writes the STEP files to the folder above)
Millimetres. Column axis = Z at the origin, split plane y = 0. Layers: collar z -8.5..-1, gears 0..6 and 7..13.
"""
import math, os, sys
from OCP.gp import gp_Ax1, gp_Ax2, gp_Dir, gp_Pnt, gp_Trsf, gp_Vec
from OCP.GC import GC_MakeArcOfCircle
from OCP.BRepBuilderAPI import BRepBuilderAPI_MakeEdge, BRepBuilderAPI_MakeFace, BRepBuilderAPI_MakeWire, BRepBuilderAPI_Transform
from OCP.BRepPrimAPI import BRepPrimAPI_MakeBox, BRepPrimAPI_MakeCylinder, BRepPrimAPI_MakePrism
from OCP.BRepAlgoAPI import BRepAlgoAPI_Common, BRepAlgoAPI_Cut, BRepAlgoAPI_Fuse
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.BRepGProp import BRepGProp
from OCP.BRepExtrema import BRepExtrema_DistShapeShape
from OCP.GProp import GProp_GProps
from OCP.ShapeUpgrade import ShapeUpgrade_UnifySameDomain
from OCP.TopAbs import TopAbs_SOLID
from OCP.TopExp import TopExp_Explorer
OUT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
M, PA = 1.0, math.radians(20)           # module, pressure angle
COLUMN, SHAFT = 25.0, 5.0               # diameters
PLAY = 0.15                             # added to every shaft spacing for printing
W, GAP, COLLAR = 6.0, 1.0, 7.5          # gear width, gap between layers, collar width
P = lambda r, a, z=0: gp_Pnt(r * math.cos(a), r * math.sin(a), z)
def undercut(n):
    """Tooth base a standard rack cutter (ISO 53: 1.25 deep, 0.38 tip radius) leaves below 17 teeth.
    Points (radius, angle from the middle of the gap), root to where it meets the involute."""
    r, rb = M * n / 2, M * n / 2 * math.cos(PA); rho, d = .38 * M, .87 * M; xc = M * (math.pi / 4 - math.tan(PA)) - rho * math.cos(PA)
    def pt(u):
        x, y = xc + u, -d; h = math.hypot(x, y); x, y = x + rho * x / h, r + y + rho * y / h; return math.hypot(x, y), math.atan2(x, y) - u / r
    inv = lambda v: math.tan(v) - v; space = lambda q: math.pi / (2 * n) - inv(PA) + inv(math.acos(min(1, rb / q)))
    u = -xc; step = .0005 * M                                # follow the cutter tip until its path crosses the involute
    while not (pt(u)[0] > rb and pt(u)[1] <= space(pt(u)[0])): u += step
    return [pt(-xc + (u + xc) * i / 8) for i in range(9)]
def gear(n, z0, z1, phase=0.0):
    """Solid spur gear, tooth 0 centred on angle `phase`. Each flank is three arcs on the true involute."""
    r, ra, rf = M * n / 2, M * (n + 2) / 2, M * (n - 2.5) / 2; rb = r * math.cos(PA); inv = lambda x: math.tan(x) - x
    half = lambda q: math.pi / (2 * n) + inv(PA) - inv(math.acos(min(1, rb / q)))       # half tooth angle at radius q
    w = BRepBuilderAPI_MakeWire(); arc = lambda a, b, c: w.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(a, b, c).Value()).Edge())
    low = undercut(n) if n < 17 else None
    lo = low[-1][0] if low else max(rb, rf); q = [lo + (ra - lo) * (i / 6) ** 1.5 for i in range(7)]; tau = 2 * math.pi / n
    for k in range(n):
        c = phase + k * tau
        if low:
            e = [(v, c - tau / 2 + a) for v, a in low]; e[-1] = (lo, c - half(lo))
            for i in (0, 2, 4, 6): arc(*(P(*e[i + j], z0) for j in range(3)))
        elif rf < rb: w.Add(BRepBuilderAPI_MakeEdge(P(rf, c - half(lo), z0), P(lo, c - half(lo), z0)).Edge())
        for i in (0, 2, 4): arc(*(P(q[i + j], c - half(q[i + j]), z0) for j in range(3)))
        arc(P(ra, c - half(ra), z0), P(ra, c, z0), P(ra, c + half(ra), z0))
        for i in (6, 4, 2): arc(*(P(q[i - j], c + half(q[i - j]), z0) for j in range(3)))
        if low:
            e = [(v, c + tau / 2 - a) for v, a in low]; e[-1] = (lo, c + half(lo))
            for i in (8, 6, 4, 2): arc(*(P(*e[i - j], z0) for j in range(3)))
            arc(P(rf, c + tau / 2 - low[0][1], z0), P(rf, c + tau / 2, z0), P(rf, c + tau / 2 + low[0][1], z0)) if low[0][1] > 1e-6 else None
            continue
        if rf < rb: w.Add(BRepBuilderAPI_MakeEdge(P(lo, c + half(lo), z0), P(rf, c + half(lo), z0)).Edge())
        arc(P(rf, c + half(lo), z0), P(rf, c + tau / 2, z0), P(rf, c + tau - half(lo), z0))
    return BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(w.Wire()).Face(), gp_Vec(0, 0, z1 - z0)).Shape()
def cyl(r, z0, z1): return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0, 0, z0), gp_Dir(0, 0, 1)), r, z1 - z0).Shape()
def ycyl(x, z, r, y0, y1): return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x, y0, z), gp_Dir(0, 1, 0)), r, y1 - y0).Shape()
def box(*a): return BRepPrimAPI_MakeBox(gp_Pnt(*a[:3]), gp_Pnt(*a[3:])).Shape()
def op(f, a, *bs):
    for b in bs:
        o = f(a, b); assert o.IsDone(); a = o.Shape()
    u = ShapeUpgrade_UnifySameDomain(a, True, True, False); u.Build(); return u.Shape()
fuse = lambda a, *b: op(BRepAlgoAPI_Fuse, a, *b); cut = lambda a, *b: op(BRepAlgoAPI_Cut, a, *b)
def turn(s, a, x=0.0, y=0.0):
    t, m = gp_Trsf(), gp_Trsf(); t.SetRotation(gp_Ax1(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1)), a); m.SetTranslation(gp_Vec(x, y, 0))
    return BRepBuilderAPI_Transform(s, m.Multiplied(t), True).Shape()
def volume(s): g = GProp_GProps(); BRepGProp.VolumeProperties_s(s, g); return g.Mass()
def solids(s):
    e, n = TopExp_Explorer(s, TopAbs_SOLID), 0
    while e.More(): n += 1; e.Next()
    return n
def column_half(n=34):
    """Half of the split gear and its collar. Two of these make the pair: turn the second one 180 degrees.
    The collar is wider than the gear, for the inserts, and the teeth run down onto it, so it prints collar-down without supports."""
    zt, zb, r = -GAP, -GAP - COLLAR, 20.0         # the collar stops 1 mm below the other gears, which reach over it
    zc, sx, y0, seat, deep = (zt + zb) / 2, 16.0, 0.2, 4.0, 4.2   # screw height, distance from the column, split relief, head seat, insert hole
    b = fuse(cyl(r, zb, zt), gear(n, zt, W, math.pi / n))    # a valley on the split plane
    return cut(b, cyl(COLUMN / 2, -50, 50), box(-60, -60, -50, 60, y0, 50), ycyl(sx, zc, 1.2, -1, 10), ycyl(sx, zc, 2.0, seat, 30), ycyl(-sx, zc, 1.6, 0, y0 + deep))
def stack(low, high, high_first=False):
    """Two gears in one piece; the small one runs up against the big one. high_first: big gear in the upper layer."""
    a = fuse(gear(low, 0, W + (GAP if high_first else 0)), gear(high, W + (0 if not high_first else GAP), 2 * W + GAP)); return cut(a, cyl(SHAFT / 2 + .1, -1, 30))
def single(n, z): return cut(gear(n, z, z + W), cyl(SHAFT / 2, -1, 30))
def mesh(ca, na, pa, cb, nb):
    """Rotation of gear b (teeth nb) that puts its tooth in gear a's valley on the line of centres."""
    f = math.atan2(cb[1] - ca[1], cb[0] - ca[0]); off = M * na / 2 * (((pa - f + math.pi / na) % (2 * math.pi / na)) - math.pi / na)
    return f + math.pi - (off + math.pi * M / 2) / (M * nb / 2)
def place(c0, r0, c1, r1):                                   # point at distance r0 from c0 and r1 from c1 (left-hand side)
    dx, dy = c1[0] - c0[0], c1[1] - c0[1]; d = math.hypot(dx, dy); a = (r0 * r0 - r1 * r1 + d * d) / (2 * d); h = math.sqrt(r0 * r0 - a * a)
    return (c0[0] + (a * dx - h * dy) / d, c0[1] + (a * dy + h * dx) / d)
sp = lambda a, b: M * (a + b) / 2 + PLAY
O0 = (0.0, 0.0); PH = math.pi / 34
def layout(n, wheel=0.0):
    """[(name, colour, shape, angle, (x, y))] with the wheel turned by `wheel`."""
    L = [("Column gear half 1", (.85, .35, .25), HALF, wheel, O0), ("Column gear half 2", (.95, .6, .45), HALF, wheel + math.pi, O0)]
    if n == 1:
        s2 = (sp(34, 42), 0.0); s3 = place(O0, 37.65, s2, sp(17, 42)); a2 = mesh(O0, 34, PH + wheel, s2, 42); a3 = mesh(s2, 17, a2, s3, 42)
        return L + [("Middle gear 42+17", (.3, .5, .8), MID1, a2, s2), ("Sensor gear 42", (.35, .7, .4), SEN1, a3, s3)], [s2, s3]
    if n == 12:
        s2 = (sp(34, 35), 0.0); s3 = place(O0, 34.65, s2, sp(12, 36)); a2 = mesh(O0, 34, PH + wheel, s2, 35); a3 = mesh(s2, 12, a2, s3, 36)
        return L + [("Middle gear 35+12", (.3, .5, .8), MID12, a2, s2), ("Sensor gear 36", (.35, .7, .4), SEN12, a3, s3)], [s2, s3]
    s2 = (sp(34, 28), 0.0); s3 = place(O0, 33.65, s2, sp(17, 34)); s4 = place(O0, 36.15, s3, sp(17, 32))
    a2 = mesh(O0, 34, PH + wheel, s2, 28); a3 = mesh(s2, 17, a2, s3, 34); a4 = mesh(s3, 17, a3, s4, 32)
    return L + [("Middle gear A 28+17", (.3, .5, .8), MID2A, a2, s2), ("Middle gear B 34+17", (.55, .4, .75), MID2B, a3, s3), ("Sensor gear 32", (.35, .7, .4), SEN2, a4, s4)], [s2, s3, s4]
HALF = column_half(); MID1, SEN1 = stack(42, 17), single(42, W + GAP); MID2A, MID2B, SEN2 = stack(28, 17), stack(17, 34, True), single(32, 0)
MID12, SEN12 = stack(35, 12), single(36, W + GAP)
PARTS = {"12tooth_middle_gear_35_12": MID12, "12tooth_sensor_gear_36": SEN12, "column_gear_half": HALF, "1shaft_middle_gear_42_17": MID1, "1shaft_sensor_gear_42": SEN1,
         "2shaft_middle_gear_A_28_17": MID2A, "2shaft_middle_gear_B_34_17": MID2B, "2shaft_sensor_gear_32": SEN2}
def write(path, items):
    from OCP.TDocStd import TDocStd_Document; from OCP.TCollection import TCollection_ExtendedString as X; from OCP.XCAFDoc import XCAFDoc_DocumentTool as T, XCAFDoc_ColorType as CT
    from OCP.STEPCAFControl import STEPCAFControl_Writer; from OCP.TDataStd import TDataStd_Name; from OCP.Quantity import Quantity_Color, Quantity_TypeOfColor as QT
    from OCP.STEPControl import STEPControl_StepModelType as SM; from OCP.TopoDS import TopoDS_Compound; from OCP.BRep import BRep_Builder
    d = TDocStd_Document(X("MDTV-XCAF")); st = T.ShapeTool_s(d.Main()); ct = T.ColorTool_s(d.Main())
    for name, col, s in items:
        l = st.AddShape(s, False); TDataStd_Name.Set_s(l, X(name)); ct.SetColor(l, Quantity_Color(*col, QT.Quantity_TOC_sRGB), CT.XCAFDoc_ColorSurf)
    w = STEPCAFControl_Writer(); w.SetNameMode(True); w.SetColorMode(True); assert w.Transfer(d, SM.STEPControl_AsIs); assert int(w.Write(path)) == 1
if __name__ == "__main__":
    for n, s in PARTS.items():
        assert BRepCheck_Analyzer(s).IsValid() and solids(s) == 1, n
        write(f"{OUT}/{n}.step", [(n.replace("_", " "), (.7, .7, .75), s)]); print(f"{n}: one valid solid, {volume(s) / 1000:.2f} cm3")
    for n, tag in ((12, "12tooth"), (1, "1shaft"), (2, "2shaft")):
        L, sh = layout(n); items = [(a, c, turn(s, r, *p)) for a, c, s, r, p in L]
        items.append(("Steering column (reference)", (.6, .6, .6), cyl(COLUMN / 2, -25, 35)))
        items += [(f"Shaft {i + 2} (reference)", (.6, .6, .6), turn(cyl(SHAFT / 2, -12, 20), 0, *p)) for i, p in enumerate(sh)]
        write(f"{OUT}/{tag}_assembly.step", items); print(f"{tag}: shafts at", [(round(x, 2), round(y, 2)) for x, y in sh])
