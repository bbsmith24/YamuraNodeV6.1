"""Traces, vias, pads and copper fills of each board, for fit.py. Run with KiCad's Python: copper.py <out.json> <board.kicad_pcb>..."""
import json, sys
import pcbnew
mm = pcbnew.ToMM; out = {}
for path in sys.argv[2:]:
    b = pcbnew.LoadBoard(path); F, B = pcbnew.F_Cu, pcbnew.B_Cu; o = dict(tracks=[], vias=[], pads=[], zones=[])
    for t in b.GetTracks():
        s, e = t.GetStart(), t.GetEnd()
        if t.GetClass() == "PCB_VIA": o["vias"].append([mm(s.x), mm(s.y), mm(t.GetWidth(F)), mm(t.GetDrillValue()), t.GetNetname()])
        elif t.GetClass() == "PCB_TRACK": o["tracks"].append(["F" if t.GetLayer() == F else "B", mm(s.x), mm(s.y), mm(e.x), mm(e.y), mm(t.GetWidth()), t.GetNetname()])
        else: raise SystemExit(f"{path}: {t.GetClass()} not handled")
    for f in b.GetFootprints():
        for p in f.Pads():
            q = p.GetPosition(); z = p.GetBoundingBox()
            o["pads"].append([f.GetReference(), p.GetNumber(), mm(q.x), mm(q.y), mm(z.GetWidth()), mm(z.GetHeight()), p.GetNetname(), int(p.GetAttribute())])
    for z in b.Zones():
        for l, n in ((F, "F"), (B, "B")):
            if z.IsOnLayer(l) and not z.GetIsRuleArea():
                ps = z.GetFilledPolysList(l)
                o["zones"].append([n, z.GetNetname(), [[[mm(ps.Outline(i).CPoint(k).x), mm(ps.Outline(i).CPoint(k).y)] for k in range(ps.Outline(i).PointCount())] for i in range(ps.OutlineCount())]])
    out[path.replace("\\", "/").split("/")[-2]] = o
json.dump(out, open(sys.argv[1], "w"))
