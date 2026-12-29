"""Build YamuraADDaughter_T41.kicad_pcb from design.py: jumper footprints, placement,
nets, net classes, outline, silkscreen. Routing is done afterwards by route.py.
Run with KiCad's bundled python."""
import os, sys
import pcbnew
sys.path.insert(0, os.path.dirname(__file__))
import design as D

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
LIBDIR = os.path.join(PROJ, D.LIB + ".pretty")
PCB = os.path.join(PROJ, D.NAME + ".kicad_pcb")
MM = pcbnew.FromMM

def V(x, y): return pcbnew.VECTOR2I(MM(x), MM(y))

def make_jumper_t(name, five):
    """Supply selector: a 1x3 header (3.3 V, out, 12 V) and a single pin (5 V) beside its middle pin.
    Every choice uses the middle pin, so only one jumper fits and two rails can't be bridged by
    a jumper on 'out'. five = -1: 5 V pin above the row, +1: below."""
    fp = pcbnew.FOOTPRINT(None); fp.SetFPID(pcbnew.LIB_ID(D.LIB, name)); fp.SetAttributes(pcbnew.FP_THROUGH_HOLE)
    fp.Reference().SetText("REF**"); fp.Value().SetText(name)
    for num, x, y in (("1", -2.54, 0), ("2", 0, 0), ("3", 2.54, 0), ("4", 0, 2.54 * five)):
        p = pcbnew.PAD(fp); p.SetNumber(num); p.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
        p.SetShape(pcbnew.PAD_SHAPE_RECT if num == "2" else pcbnew.PAD_SHAPE_CIRCLE)
        p.SetSize(V(1.7, 1.7)); p.SetDrillSize(V(1.0, 1.0)); p.SetLayerSet(p.PTHMask()); p.SetPosition(V(x, y)); fp.Add(p)
    def outline(layer, m, w):
        a, b, f = 3.81 + m, 1.27 + m, five
        pts = [(-a, -b * f), (a, -b * f), (a, b * f), (b, b * f), (b, (2.54 + b) * f), (-b, (2.54 + b) * f), (-b, b * f), (-a, b * f)]
        for p0, p1 in zip(pts, pts[1:] + pts[:1]):
            s = pcbnew.PCB_SHAPE(fp); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
            s.SetStart(V(*p0)); s.SetEnd(V(*p1)); s.SetLayer(layer); s.SetWidth(MM(w)); fp.Add(s)
    outline(pcbnew.F_SilkS, 0.06, 0.12); outline(pcbnew.F_Fab, 0, 0.1); outline(pcbnew.F_CrtYd, 0.4, 0.05)
    pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP).FootprintSave(LIBDIR, fp)

def load_fp(spec):
    lib, name = spec.split(":")
    path = LIBDIR if lib == D.LIB else D.KLIB + lib + ".pretty"
    fp = pcbnew.FootprintLoad(path, name)
    if fp is None: raise RuntimeError("missing footprint " + spec)
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp

def text(board, s, x, y, size=1.2, layer=pcbnew.F_SilkS, angle=0, just=pcbnew.GR_TEXT_H_ALIGN_CENTER):
    t = pcbnew.PCB_TEXT(board); t.SetText(s); t.SetLayer(layer)
    t.SetPosition(V(x, y)); t.SetTextSize(V(size, size)); t.SetTextThickness(MM(size * 0.15))
    if layer in (pcbnew.B_SilkS, pcbnew.B_Fab):
        # mirrored text runs the other way, so swap left/right justification to keep the
        # text on the same side of its anchor as on the front
        t.SetMirrored(True)
        just = {pcbnew.GR_TEXT_H_ALIGN_LEFT: pcbnew.GR_TEXT_H_ALIGN_RIGHT,
                pcbnew.GR_TEXT_H_ALIGN_RIGHT: pcbnew.GR_TEXT_H_ALIGN_LEFT}.get(just, just)
    t.SetHorizJustify(just)
    if angle: t.SetTextAngle(pcbnew.EDA_ANGLE(angle, pcbnew.DEGREES_T))
    board.Add(t)

def silk(p):
    """Silkscreen layer for a part's labels: the side it is mounted on."""
    return pcbnew.B_SilkS if p.get("side") == "B" else pcbnew.F_SilkS

def make_microfit():
    """KiCad's 43650-0300 footprint without the silkscreen that would run past the board edge."""
    io = pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP)
    fp = pcbnew.FootprintLoad(D.KLIB + "Connector_Molex.pretty", D.MF3_KICAD)
    for g in list(fp.GraphicalItems()):
        if g.GetLayer() == pcbnew.F_SilkS and isinstance(g, pcbnew.PCB_SHAPE) and g.GetBoundingBox().GetTop() < -MM(D.MF3_IN - 0.3):
            fp.Remove(g)
    fp.SetFPID(pcbnew.LIB_ID(D.LIB, D.MF3.split(":")[1]))
    io.FootprintSave(LIBDIR, fp)

def main():
    make_jumper_t("JP_T3", -1); make_jumper_t("JP_T3_B", 1)
    board = pcbnew.BOARD()
    make_microfit()
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)
    # net classes
    ns = ds.m_NetSettings
    dflt = ns.GetDefaultNetclass()
    dflt.SetClearance(MM(D.CLEARANCE)); dflt.SetTrackWidth(MM(D.SIGNAL_W))
    dflt.SetViaDiameter(MM(0.8)); dflt.SetViaDrill(MM(0.4))
    # pad nets come from the schematic netlist (kicad-cli sch export netlist), so the
    # board always matches the schematic; cross-check against design.py
    import re
    nl = open(os.path.join(PROJ, "gen", "out", D.NAME + ".net"), encoding="utf-8").read()
    padnet = {}
    for blk in re.split(r'\(net\s*\(code', nl[nl.index("(nets"):])[1:]:
        name = re.search(r'\(name "([^"]*)"\)', blk).group(1)
        for ref, pin in re.findall(r'\(node\s*\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', blk):
            padnet[(ref, pin)] = name
    for p in D.PARTS:
        for pin, n in p["pins"].items():
            assert padnet.get((p["ref"], pin)) == n, (p["ref"], pin, n, padnet.get((p["ref"], pin)))
    nets = {}
    for n in sorted(set(padnet.values())):
        ni = pcbnew.NETINFO_ITEM(board, n); board.Add(ni); nets[n] = ni
    for cname, (w, members) in D.NETCLASS.items():
        nc = pcbnew.NETCLASS(cname)
        nc.SetClearance(MM(D.CLEARANCE)); nc.SetTrackWidth(MM(w))
        nc.SetViaDiameter(MM(max(0.8, w + 0.3))); nc.SetViaDrill(MM(0.4 if w < 0.8 else 0.6))
        ns.SetNetclass(cname, nc)
        for m in members:
            ns.SetNetclassPatternAssignment(m, cname)
    # outline
    W, H = D.BOARD_W, D.BOARD_H
    for a, b in (((0, 0), (W, 0)), ((W, 0), (W, H)), ((W, H), (0, H)), ((0, H), (0, 0))):
        s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(V(*a)); s.SetEnd(V(*b)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(MM(0.1)); board.Add(s)
    # footprints; side "B" parts are flipped to the back (mirrored in x about their origin)
    for p in D.PARTS:
        fp = load_fp(p["fp"])
        fp.SetReference(p["ref"]); fp.SetValue(p["value"])
        fp.SetPosition(V(*p["pos"]))
        if p["rot"]: fp.SetOrientationDegrees(p["rot"])
        board.Add(fp)
        if p.get("side") == "B":
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        for pad in fp.Pads():
            n = padnet.get((p["ref"], pad.GetNumber()))
            if n: pad.SetNet(nets[n])
        fp.Value().SetVisible(False)
        rs = p.get("ref_size", 1.0); fp.Reference().SetTextSize(V(rs, rs)); fp.Reference().SetTextThickness(MM(0.15 * rs))
        if p.get("hide_ref"): fp.Reference().SetVisible(False)
        if "ref_pos" in p:
            fp.Reference().SetPosition(V(*p["ref_pos"])); fp.Reference().SetTextAngle(pcbnew.EDA_ANGLE(p.get("ref_ang", 0), pcbnew.DEGREES_T))
        for s_, x_, y_ in p.get("silk", []):
            text(board, s_, x_, y_, 0.8, layer=silk(p))
    F, B = pcbnew.F_SilkS, pcbnew.B_SilkS
    for t, x, y, size, ang in D.SILK: text(board, t, x, y, size, F, ang)
    text(board, "YamuraLog A/D daughter", 115.0, 37.5, 1.0, F); text(board, "rev " + D.REV + "   STATUS", 115.0, 24.0, 0.9, F)
    for i, t in enumerate(("Sensor pins (left to right):", "ports 0-3  V+ SIG GND", "ports 4-7  GND SIG V+", "T jumper: sensor supply",
                           "Range: 5V / 12V sensor", "none = 3.3V or digital", "PU: 4.7k to 3.3V")):
        text(board, t, 115.0, 40.5 + 1.9 * i, 0.8, F)
    text(board, D.TITLE + "  rev " + D.REV, 48.0, 32.0, 1.0, B)
    text(board, "J1: 2x25 male header on this side, into base J5", 48.0, 36.5, 0.8, B)
    for a, b in (((D.BASE_DX, 0.3), (D.BASE_DX, D.BOARD_H - 0.3)),):      # base board's left edge
        sh = pcbnew.PCB_SHAPE(board); sh.SetShape(pcbnew.SHAPE_T_SEGMENT)
        sh.SetStart(V(*a)); sh.SetEnd(V(*b)); sh.SetLayer(pcbnew.Dwgs_User); sh.SetWidth(MM(0.1)); board.Add(sh)
    # box-shaped 3D stand-ins for parts without a KiCad model (for STEP export)
    sys.path.insert(0, os.path.join(os.path.dirname(PROJ), "3dmodels"))
    import export_step
    export_step.attach(board, D.NAME)
    pcbnew.SaveBoard(PCB, board)
    print("saved", PCB)

if __name__ == "__main__":
    main()
