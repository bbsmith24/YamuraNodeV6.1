"""Build YamuraHubDaughter_T41.kicad_pcb from design.py: custom Teensy footprint, placement,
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

def make_teensy41():
    fp = pcbnew.FOOTPRINT(None)
    fp.SetFPID(pcbnew.LIB_ID(D.LIB, "Teensy41"))
    fp.SetAttributes(pcbnew.FP_THROUGH_HOLE)
    fp.Reference().SetText("REF**"); fp.Value().SetText("Teensy41")
    for num, name in D.TEENSY_PINS.items():
        n = int(num)
        if n <= 24: x, y = -7.62, -29.21 + (n - 1) * 2.54
        else:       x, y = 7.62, 29.21 - (n - 25) * 2.54
        pad = pcbnew.PAD(fp)
        pad.SetNumber(num); pad.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
        pad.SetShape(pcbnew.PAD_SHAPE_RECT if n == 1 else pcbnew.PAD_SHAPE_CIRCLE)
        pad.SetSize(V(1.7, 1.7)); pad.SetDrillSize(V(1.0, 1.0))
        pad.SetLayerSet(pad.PTHMask()); pad.SetPosition(V(x, y))
        fp.Add(pad)
    def rect(layer, x0, y0, x1, y1, w=0.12):
        for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
            s = pcbnew.PCB_SHAPE(fp); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
            s.SetStart(V(*a)); s.SetEnd(V(*b)); s.SetLayer(layer); s.SetWidth(MM(w)); fp.Add(s)
    def seg(layer, a, b, w=0.12):
        s = pcbnew.PCB_SHAPE(fp); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(V(*a)); s.SetEnd(V(*b)); s.SetLayer(layer); s.SetWidth(MM(w)); fp.Add(s)
    # silk outline, with the top and bottom edges open where J5's end pins cross them
    for y in (-30.48, 30.48):
        seg(pcbnew.F_SilkS, (-8.89, y), (-3.6, y)); seg(pcbnew.F_SilkS, (3.6, y), (8.89, y))
    seg(pcbnew.F_SilkS, (-8.89, -30.48), (-8.89, 30.48)); seg(pcbnew.F_SilkS, (8.89, -30.48), (8.89, 30.48))
    rect(pcbnew.F_Fab, -8.89, -30.48, 8.89, 30.48, 0.1)
    rect(pcbnew.F_CrtYd, -9.2, -31.0, 9.2, 31.0, 0.05)
    # no USB / SD / name silk in the middle: the daughter header J5 sits between the rows
    for txt, y in (("USB", -31.9), ("SD", 31.9)):
        t = pcbnew.PCB_TEXT(fp); t.SetText(txt); t.SetLayer(pcbnew.F_Fab)
        t.SetPosition(V(0, y)); t.SetTextSize(V(1.0, 1.0)); t.SetTextThickness(MM(0.15)); fp.Add(t)
    # pin names on silkscreen, inside the rows
    for num, name in D.TEENSY_PINS.items():
        n = int(num)
        if n <= 24: x, y, j = -5.9, -29.21 + (n - 1) * 2.54, pcbnew.GR_TEXT_H_ALIGN_LEFT
        else:       x, y, j = 5.9, 29.21 - (n - 25) * 2.54, pcbnew.GR_TEXT_H_ALIGN_RIGHT
        t = pcbnew.PCB_TEXT(fp); t.SetText(name); t.SetLayer(pcbnew.F_SilkS)
        t.SetPosition(V(x, y)); t.SetTextSize(V(0.8, 0.8)); t.SetTextThickness(MM(0.12))
        t.SetHorizJustify(j); fp.Add(t)
    os.makedirs(LIBDIR, exist_ok=True)
    io = pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP)
    io.FootprintSave(LIBDIR, fp)

def make_daughter_fp(board):
    """Reference footprint for a daughter board: the 2x25 pads where J5's are (male header on the
    daughter's underside, same pin numbering seen from the top), the four M3 holes and the base
    outline. Origin = base board top-left corner, so placing it at (0, 0) on a daughter layout
    lines everything up."""
    fp = pcbnew.FOOTPRINT(None)
    fp.SetFPID(pcbnew.LIB_ID(D.LIB, "Daughter_Interface"))
    fp.SetAttributes(pcbnew.FP_THROUGH_HOLE)
    fp.Reference().SetText("J"); fp.Value().SetText("Daughter_Interface")
    j5 = board.FindFootprintByReference("J5")
    for pad in j5.Pads():
        p = pcbnew.PAD(fp); n = pad.GetNumber()
        p.SetNumber(n); p.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
        p.SetShape(pcbnew.PAD_SHAPE_RECT if n == "1" else pcbnew.PAD_SHAPE_CIRCLE)
        p.SetSize(V(1.7, 1.7)); p.SetDrillSize(V(1.0, 1.0)); p.SetLayerSet(p.PTHMask())
        p.SetPosition(pad.GetPosition()); fp.Add(p)
    for (x, y) in D.CORNER_HOLES:
        p = pcbnew.PAD(fp); p.SetNumber(""); p.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
        p.SetShape(pcbnew.PAD_SHAPE_CIRCLE); p.SetSize(V(3.2, 3.2)); p.SetDrillSize(V(3.2, 3.2))
        p.SetLayerSet(p.UnplatedHoleMask()); p.SetPosition(V(x, y)); fp.Add(p)
    W, H = D.BOARD_W, D.BOARD_H
    for layer, w in ((pcbnew.F_Fab, 0.1), (pcbnew.Dwgs_User, 0.1)):
        for a, b in (((0, 0), (W, 0)), ((W, 0), (W, H)), ((W, H), (0, H)), ((0, H), (0, 0))):
            s_ = pcbnew.PCB_SHAPE(fp); s_.SetShape(pcbnew.SHAPE_T_SEGMENT)
            s_.SetStart(V(*a)); s_.SetEnd(V(*b)); s_.SetLayer(layer); s_.SetWidth(MM(w)); fp.Add(s_)
    x1 = max(pd.GetPosition().x for pd in j5.Pads()) / 1e6; y0 = min(pd.GetPosition().y for pd in j5.Pads()) / 1e6
    t = pcbnew.PCB_TEXT(fp); t.SetText("1"); t.SetLayer(pcbnew.F_SilkS)
    t.SetPosition(V(x1 + 1.8, y0)); t.SetTextSize(V(1.0, 1.0)); t.SetTextThickness(MM(0.15)); fp.Add(t)
    io = pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP)
    io.FootprintSave(LIBDIR, fp)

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

def main():
    board = pcbnew.BOARD()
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
        fp.Reference().SetTextSize(V(1.0, 1.0)); fp.Reference().SetTextThickness(MM(0.15))
        if p.get("hide_ref"): fp.Reference().SetVisible(False)
        if "ref_pos" in p:
            fp.Reference().SetPosition(V(*p["ref_pos"])); fp.Reference().SetTextAngle(pcbnew.EDA_ANGLE(0, pcbnew.DEGREES_T))
        for s_, x_, y_ in p.get("silk", []):
            text(board, s_, x_, y_, 0.8, layer=silk(p))
    # silkscreen pin labels for modules / headers, on the side the part is mounted
    def label_pads(p):
        fp = board.FindFootprintByReference(p["ref"])
        pads = [pd for pd in fp.Pads() if pd.GetNumber().isdigit()]
        xs = {round(pd.GetPosition().x / 1e6, 2) for pd in pads}
        horiz = len(xs) > 1
        side = p.get("label_side", "below")
        layer = silk(p)
        for pd in pads:
            i = int(pd.GetNumber()) - 1
            if i >= len(p["pinnames"]): continue
            x, y = pd.GetPosition().x / 1e6, pd.GetPosition().y / 1e6
            r = max(pd.GetSize().x, pd.GetSize().y) / 2e6 + 0.75
            if horiz and side == "below":   # text runs up the board, ending just below the pad
                text(board, p["pinnames"][i], x, y + r, 0.8, layer, 90, pcbnew.GR_TEXT_H_ALIGN_RIGHT)
            elif horiz:                       # above: starts just above the pad
                text(board, p["pinnames"][i], x, y - r, 0.8, layer, 90, pcbnew.GR_TEXT_H_ALIGN_LEFT)
            elif side == "right":             # vertical header: text to the right
                text(board, p["pinnames"][i], x + r, y, 0.8, layer, 0, pcbnew.GR_TEXT_H_ALIGN_LEFT)
            else:                             # vertical header: text to the left
                text(board, p["pinnames"][i], x - r, y, 0.8, layer, 0, pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    for p in D.PARTS:
        if "pinnames" in p and p["ref"] != "A1":
            label_pads(p)
    def rect(layer, x0, y0, x1, y1, w=0.15):
        for a_, b_ in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
            sh = pcbnew.PCB_SHAPE(board); sh.SetShape(pcbnew.SHAPE_T_SEGMENT)
            sh.SetStart(V(*a_)); sh.SetEnd(V(*b_)); sh.SetLayer(layer); sh.SetWidth(MM(w)); board.Add(sh)
    F, B = pcbnew.F_SilkS, pcbnew.B_SilkS
    # front: the display covers almost all of it - outline, and notes clear of pads
    rect(pcbnew.F_Fab, D.DISP_X0, D.DISP_Y0, D.DISP_X0 + D.DISP_W, D.DISP_Y0 + D.DISP_H, 0.1)
    text(board, "DISPLAY MSP4031 (4.0in ST7796S) - solder into J2", 60.0, 11.5, 1.0, F)
    text(board, "5 mm M3 standoffs on the 4 corner holes. Trim all leads here to 1.5 mm or less", 60.0, 14.0, 0.8, F)
    text(board, D.TITLE + "  rev " + D.REV, 60.0, 16.5, 0.8, F)
    text(board, "Stacks 11 mm above YamuraBase_T41 (J1 underside -> base J5)", 60.0, 19.0, 0.8, F)
    # back: AirLift body and antenna keep-out, the base board outline, labels
    rect(pcbnew.B_Fab, *D.AIRLIFT_BODY, 0.1)
    ax = (D.AIRLIFT_BODY[0] + D.AIRLIFT_BODY[2]) / 2
    text(board, "AirLift: fit after display", ax + 2.0, D.AIRLIFT_BODY[1] + 2.5, 1.0, B)
    text(board, "antenna end", 4.0, 34.0, 0.8, B, 90)
    kx0, ky0, kx1, ky1 = D.KEEPOUTS[0]
    rect(B, kx0 + 0.6, ky0, kx1, ky1, 0.12)
    rect(pcbnew.Dwgs_User, D.BASE_DX, 0.3, D.BASE_DX + D.BASE_W, D.BOARD_H - 0.3, 0.1)
    text(board, "base board outline (Dwgs.User)", 60.0, 66.3, 0.8, pcbnew.Dwgs_User)
    text(board, D.TITLE + "  rev " + D.REV, 60.0, 62.0, 1.0, B)
    text(board, "J3/J4: panel buttons and LEDs", 104.0, 52.0, 0.8, B)
    # copper keep-out under the AirLift antenna (both layers: no tracks, vias or pour)
    x0, y0, x1, y1 = D.KEEPOUTS[0]
    z = pcbnew.ZONE(board); z.SetIsRuleArea(True)
    z.SetLayerSet(pcbnew.LSET.AllCuMask())
    z.SetDoNotAllowTracks(True); z.SetDoNotAllowVias(True); z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowPads(False); z.SetDoNotAllowFootprints(False)
    ol = z.Outline(); ol.NewOutline()
    for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
        ol.Append(MM(x), MM(y))
    z.SetZoneName("antenna_keepout")
    board.Add(z)
    # box-shaped 3D stand-ins for parts without a KiCad model (for STEP export)
    sys.path.insert(0, os.path.join(os.path.dirname(PROJ), "3dmodels"))
    import export_step
    export_step.attach(board, D.NAME)
    pcbnew.SaveBoard(PCB, board)
    print("saved", PCB)

if __name__ == "__main__":
    main()
