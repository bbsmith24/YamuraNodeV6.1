import pcbnew, json, sys
out={}
for path in sys.argv[2:]:
    b=pcbnew.LoadBoard(path); mm=pcbnew.ToMM; fs=[]
    bb=b.GetBoardEdgesBoundingBox()
    for f in b.GetFootprints():
        pads=[]
        for p in f.Pads():
            q=p.GetPosition(); s=p.GetSize(); d=p.GetDrillSize()
            pads.append(dict(n=p.GetNumber(),x=mm(q.x),y=mm(q.y),w=mm(s.x),h=mm(s.y),rot=p.GetOrientationDegrees(),shape=int(p.GetShape()),net=p.GetNetname(),drill=mm(d.x),attr=int(p.GetAttribute())))
        gs=[]
        for g in f.GraphicalItems():
            if g.GetClass() not in('PCB_SHAPE',): continue
            L=b.GetLayerName(g.GetLayer())
            if not any(k in L for k in('Fab','Silk','Courtyard')): continue
            t=g.GetShapeStr() if hasattr(g,'GetShapeStr') else str(g.GetShape())
            e=dict(layer=L,t=t,s=[mm(g.GetStart().x),mm(g.GetStart().y)],e=[mm(g.GetEnd().x),mm(g.GetEnd().y)])
            if 'Circle' in t or 'Arc' in t:
                e['c']=[mm(g.GetCenter().x),mm(g.GetCenter().y)]; e['r']=mm(g.GetRadius())
                if 'Arc' in t: e['m']=[mm(g.GetArcMid().x),mm(g.GetArcMid().y)]
            if 'Poly' in t:
                ps=g.GetPolyShape(); e['p']=[[mm(ps.Outline(0).CPoint(i).x),mm(ps.Outline(0).CPoint(i).y)] for i in range(ps.Outline(0).PointCount())] if ps.OutlineCount() else []
            gs.append(e)
        fs.append(dict(ref=f.GetReference(),val=f.GetValue(),fp=f.GetFPIDAsString(),back=f.IsFlipped(),x=mm(f.GetPosition().x),y=mm(f.GetPosition().y),rot=f.GetOrientationDegrees(),pads=pads,g=gs))
    out[path.replace('\\','/').split('/')[-2]]=dict(edge=[mm(bb.GetX()),mm(bb.GetY()),mm(bb.GetWidth()),mm(bb.GetHeight())],fps=fs)
json.dump(out,open(sys.argv[1],'w'))
