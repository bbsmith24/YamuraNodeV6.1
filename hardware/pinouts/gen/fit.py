"""Paper fit check, letter paper. Per board: a real-size sheet with the sides that carry parts, front and back
copper enlarged, and the connection list from the schematic (the script stops if the board's nets differ from it).
Run:  python fit.py <work folder>      (needs KiCad 10, Edge and PyMuPDF; writes ../Yamura_fit_check.pdf)
KiCad plots each side itself (outline, part outlines, lettering, pads); the back is mirrored so it reads as seen from the back.
"""
import html, json, math, os, re, subprocess, sys
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); HW = os.path.dirname(os.path.dirname(HERE)); W = os.path.abspath(sys.argv[1])
CLI = "C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"
EDGE = "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe"
# name, title, board size, sides, what to lay on it
COMMON = "M3 screws go through the four corner holes."
BOARDS = [
 ("YamuraHubSB_T41", "Hub (rev M)", (116.0, 93.5), ("F", "B"),
  ["<b>Front:</b> the display: its pins at the left, its four screw holes, and the two LEDs clear of it",
   "<b>Back:</b> Teensy 4.1, AirLift, CAN module (chip side up), both DB9s, the two JST connectors",
   "Regulators U1 and U2, fuse F1 (folded flat), diodes, and capacitors C1, C2, C4, C7, C9"]),
 ("YamuraBase_T41", "Node base (rev E)", (99.5, 68.0), ("B", "F"),
  ["<b>Back:</b> Teensy 4.1, CAN module (chip side up: does it clear the parts beside it?), both DB9s (mounting posts 25 mm apart)",
   "Regulators U1 and U2, diodes D2 and D3, and capacitors C1, C2, C4, C7", "<b>Front:</b> the 2x25 socket J5"]),
 ("YamuraADDaughter_T41", "A/D daughter (rev D)", (99.5, 68.0), ("F",),
  ["Eight Micro-Fit connectors with their plugs in (is there room between them?)", "Fuses F0-F7 (MF-R025) and the two DIP-14 sockets", "The 2x25 header J1 (fits from underneath)"]),
 ("YamuraGPSDaughter_T41", "GPS daughter (rev B)", (99.5, 68.0), ("F",),
  ["SparkFun GPS breakout (GPS-15193): pins and edges", "The 2x25 header J1 (fits from underneath)"]),
 ("YamuraGPSRTKDaughter_T41", "GPS-RTK daughter (rev A)", (99.5, 68.0), ("F",),
  ["ZED-F9P breakout, SparkFun or the cheaper one: <b>both pin rows</b>, its four screw holes, and the antenna connector past the board edge",
   "XIAO ESP32-S3: pins, and USB at the top edge", "The 2x25 header J1 (fits from underneath)"]),
 ("YamuraIMUDaughter_T41", "IMU daughter (rev B)", (99.5, 68.0), ("F",),
  ["Adafruit 4502: both pin rows and its two screw holes", "<b>Its printed X and Y arrows point the same way as the board's</b>", "The 2x25 header J1 (fits from underneath)"]),
 ("YamuraSpeedDaughter_T41", "Wheel speed daughter (rev A)", (99.5, 68.0), ("F",),
  ["Four Micro-Fit connectors with their plugs in", "Fuses (MF-R025) and the DIP-14 socket", "The 2x25 header J1 (fits from underneath)"]),
 ("YamuraRPMDaughter_T41", "RPM daughter (rev B)", (99.5, 68.0), ("F",),
  ["The 3-pin and 2-pin Micro-Fit connectors with their plugs in", "Fuse F1 (MF-R025), the DIP-6 socket and the two transistors", "The 2x25 header J1 (fits from underneath)"]),
]
def plot(job):
    b, side, what, layers = job; out = f"{W}/{b}_{side}_{what}.svg"
    cmd = [CLI, "pcb", "export", "svg", "--mode-single", "--page-size-mode", "0", "--exclude-drawing-sheet", "--black-and-white", "-l", layers, "-o", out]
    subprocess.run(cmd + [f"{HW}/{b}/{b}.kicad_pcb"], check=True, capture_output=True)
def svg(b, side, what):
    s = open(f"{W}/{b}_{side}_{what}.svg", encoding="utf-8").read()
    w = re.search(r'viewBox="([\d. -]+)"', s)[1].split()
    assert re.search(r'width="([\d.]+)mm"', s)[1] == w[2][:len(re.search(r'width="([\d.]+)mm"', s)[1])], "KiCad's SVG isn't in mm"
    s = s[s.index(">", s.index("<svg")) + 1:s.rindex("</svg>")]
    return re.sub(r"<(title|desc)>.*?</\1>", "", s, flags=re.S)
def holes(b):
    t = open(f"{HW}/{b}/fab/gerbers/{b}.drl").read(); assert "METRIC" in t
    size = {m[0]: float(m[1]) for m in re.findall(r"^T(\d+)C([\d.]+)", t, re.M)}; cur = None; o = []
    for l in t.splitlines():
        if re.fullmatch(r"T\d+", l): cur = l[1:]
        m = re.fullmatch(r"X(-?[\d.]+)Y(-?[\d.]+)(G85X(-?[\d.]+)Y(-?[\d.]+))?", l)
        if m and m[3]: raise SystemExit(f"{b}: slot not handled")
        if m and size.get(cur, 0) > 0.5: o.append((float(m[1]), -float(m[2]), size[cur]))      # not the vias
    return o
def netlist(b):
    subprocess.run([CLI, "sch", "export", "netlist", "--format", "kicadxml", "-o", f"{W}/{b}.xml", f"{HW}/{b}/{b}.kicad_sch"], check=True, capture_output=True)
    t = ET.parse(f"{W}/{b}.xml").getroot(); names = {}
    for lp in t.iter("libpart"): names[lp.get("lib"), lp.get("part")] = {p.get("num"): p.get("name") for p in lp.iter("pin")}
    part = {c.get("ref"): names.get((c.find("libsource").get("lib"), c.find("libsource").get("part")), {}) for c in t.find("components")}
    return {n.get("name").replace("{slash}", "/"): [(x.get("ref"), x.get("pin"), re.sub(r"~\{(.*?)\}", r"\1", part[x.get("ref")].get(x.get("pin")) or "")) for x in n.iter("node")] for n in t.iter("net")}
def natural(v): return [int(z) if z.isdigit() else z for z in re.split(r"(\d+)", v)]
def traces(b, side):                                          # real size, in board coordinates
    return "".join(f'<path class="{t[0]}" stroke-width="{t[5]}" d="M{t[1]:.3f} {t[2]:.3f}L{t[3]:.3f} {t[4]:.3f}"/>' for s in ("B", "F")
                   for t in copper[b]["tracks"] if t[0] == (s if side == "F" else "FB"[s == "F"]))
def copper_view(b, side, size, k):
    c = copper[b]; w, h = size; X = (lambda v: w - v) if side == "B" else (lambda v: v); o = []
    for l, net, polys in c["zones"]:
        if l == side: o += [f'<path class="fill" d="M{"L".join(f"{X(x):.2f} {y:.2f}" for x, y in q)}Z"/>' for q in polys]
    for l, cls in (("FB"[side == "F"], "other"), (side, side)):
        o += [f'<path class="{cls}" stroke-width="{t[5]}" d="M{X(t[1]):.3f} {t[2]:.3f}L{X(t[3]):.3f} {t[4]:.3f}"/>' for t in c["tracks"] if t[0] == l]
    o += [f'<circle class="via" cx="{X(x):.2f}" cy="{y:.2f}" r="{d / 2:.2f}"/><circle fill="#fefefe" cx="{X(x):.2f}" cy="{y:.2f}" r="{q / 2:.2f}"/>' for x, y, d, q, _ in c["vias"]]
    at = {}
    for ref, num, x, y, pw, ph, net, attr in c["pads"]:
        if attr == 3: o.append(f'<circle class="npth" cx="{X(x):.2f}" cy="{y:.2f}" r="{pw / 2:.2f}"/>'); continue
        at.setdefault(ref, []).append((X(x), y))
        cls = "gnd" if net == "GND" else "nc" if net.startswith("unconnected-") or not net else "pad"
        o.append(f'<rect class="{cls}" x="{X(x) - pw / 2:.2f}" y="{y - ph / 2:.2f}" width="{pw:.2f}" height="{ph:.2f}" rx="{0 if num == "1" else min(pw, ph) / 2:.2f}"/><text class="num" x="{X(x):.2f}" y="{y + .33:.2f}">{num}</text>')
    o.append(f'<rect class="edge" width="{w}" height="{h}"/>')
    boxes = [(X(p[2]), p[3], p[4] / 2, p[5] / 2) for p in c["pads"]]
    hit = lambda x, y, tw, th, bs: sum(max(0, tw + bw - abs(x - bx)) * max(0, th + bh - abs(y - by)) for bx, by, bw, bh in bs)
    names = []                                                # part names: in the middle of the part, or right beside it if its pads are there
    for ref, q in at.items():
        xs, ys = [v[0] for v in q], [v[1] for v in q]; x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys); tw = .36 * len(ref) + .1
        xm, ym = (x0 + x1) / 2, (y0 + y1) / 2
        spots = [(xm, ym)] + [(xm, v) for d in (1.6, 2.2) for v in (y0 - d, y1 + d)] + [(v, ym) for v in (x0 - 1.1 - tw, x1 + 1.1 + tw)]
        x, y = min(spots, key=lambda v: (round(hit(*v, tw, .5, boxes) * 3 + hit(*v, tw, .5, names) + (100 if not (tw < v[0] < w - tw and .6 < v[1] < h - .6) else 0), 1), spots.index(v)))
        names.append((x, y, tw, .5))
        if hit(x, y, tw, .5, boxes) > .3: print(f"{b} {side}: {ref} covers a pad")
    taken = boxes + names; nn = []                            # each net's name once per side, on a straight trace, clear of pads and names
    for net in sorted({t[6] for t in c["tracks"] if t[0] == side}):
        tw = .55 * len(net) + .3; best = None
        for t in c["tracks"]:
            if t[0] != side or t[6] != net: continue
            xa, ya, xb, yb = X(t[1]), t[2], X(t[3]), t[4]; L = math.hypot(xb - xa, yb - ya)
            if L < tw: continue
            ux, uy = (xb - xa) / L, (yb - ya) / L; m = int(tw / .5) + 1
            for z in range(int((L - tw) / .5) + 1):
                mid = tw / 2 + z * .5; cost = sum(hit(xa + ux * v, ya + uy * v, .3, .45, taken) for v in (mid - tw / 2 + tw * e / m for e in range(m + 1))) + abs(mid - L / 2) * .002
                if best is None or cost < best[0]: best = (cost, xa + ux * mid, ya + uy * mid, math.degrees(math.atan2(uy, ux)), ux, uy, m)
        if best is None or best[0] > .6: continue             # no clear spot: follow it to its pads, or see the connection list
        _, x, y, a, ux, uy, m = best; a = a - 180 if a > 90 else a + 180 if a <= -90 else a
        taken += [(x + ux * (e / m - .5) * tw, y + uy * (e / m - .5) * tw, .3, .45) for e in range(m + 1)]
        nn.append(f'<text class="net" transform="translate({x:.2f} {y:.2f}) rotate({a:.1f})" y=".33">{html.escape(net)}</text>')
    o += nn + [f'<text class="ref" x="{x:.2f}" y="{y + .43:.2f}">{ref}</text>' for ref, (x, y, _, _) in zip(at, names)]
    return f'<svg class="cu" viewBox="-.5 -.5 {w + 1} {h + 1}" style="width:{(w + 1) * k:.1f}mm;height:{(h + 1) * k:.1f}mm">{"".join(o)}</svg>'
def ruler(vertical):
    o = []
    for i in range(101):
        n = 5 if i % 10 == 0 else 3.5 if i % 5 == 0 else 2
        o.append(f'<line x1="0" y1="{i}" x2="{n}" y2="{i}"/>' if vertical else f'<line x1="{i}" y1="0" x2="{i}" y2="{n}"/>')
        if i % 10 == 0: o.append(f'<text x="6" y="{i + 1}">{i}</text>' if vertical else f'<text x="{i}" y="8" text-anchor="middle">{i}</text>')
    vb, st = (("-1 -3 15 106", "width:15mm;height:106mm") if vertical else ("-3 -1 112 10", "width:112mm;height:10mm"))
    return f'<svg class="ruler" viewBox="{vb}" style="{st}">{"".join(o)}</svg>'
def view(b, side, size):
    w, h = size; M = (2, 4, 2, 10); back = side == "B"            # margins: room for parts past the edges
    x0, y0, vw, vh = -M[0], -M[1], w + M[0] + M[2], h + M[1] + M[3]
    flip = f' transform="translate({w} 0) scale(-1 1)"' if back else ""
    hs = "".join(f'<circle cx="{x}" cy="{y}" r="{d / 2}"/>' + (f'<path d="M{x - 1} {y}h2M{x} {y - 1}v2"/>' if d > 2 else "") for x, y, d in holes(b))
    return (f'<figure><figcaption>{"Back, as seen from the back" if back else "Front, as seen from the front"}</figcaption><svg viewBox="{x0} {y0} {vw} {vh}" style="width:{vw}mm;height:{vh}mm">'
            f'<g{flip}><g class="tr">{traces(b, side)}</g><g class="pads">{svg(b, side, "pads")}</g>{svg(b, side, "lines")}<g class="holes">{hs}</g></g></svg></figure>')
jobs = [(b, s, k, l) for b, _, _, sides, _ in BOARDS for s in sides for k, l in (("pads", f"{s}.Mask"), ("lines", f"Edge.Cuts,{s}.Silkscreen,{s}.Fab"))]
with ThreadPoolExecutor(4) as ex: list(ex.map(plot, jobs))
KPY = "C:/Program Files/KiCad/10.0/bin/python.exe"
subprocess.run([KPY, f"{HERE}/copper.py", f"{W}/copper.json"] + [f"{HW}/{b[0]}/{b[0]}.kicad_pcb" for b in BOARDS], check=True, capture_output=True)
copper = json.loads(open(f"{W}/copper.json").read().replace("{slash}", "/"))    # KiCad's escape
with ThreadPoolExecutor(4) as ex: nets = dict(zip([b[0] for b in BOARDS], ex.map(netlist, [b[0] for b in BOARDS])))
for b in nets:
    brd = {(p[0], p[1], p[6]) for p in copper[b]["pads"] if p[6]}; sch = {(r_, n_, net) for net, q in nets[b].items() for r_, n_, _ in q}
    assert brd == sch, f"{b}: board and schematic differ: {sorted(brd ^ sch)[:6]}"
pages = []
for n, (b, title, size, sides, todo) in enumerate(BOARDS, 1):
    checks = "".join(f"<li>{t}</li>" for t in todo + [COMMON])
    pages.append(f'''<section><h1>{title}: paper fit check <small>{b}, {size[0]:g} x {size[1]:g} mm, sheet {n} of {len(BOARDS)}</small></h1>
<div class="scale">{ruler(False)}<p><b>Print at 100% ("Actual size"), not "Fit to page".</b> First put a real ruler on both printed rulers: 0 to 100 must be exactly 100 mm. If not, don't use this sheet.</p></div>
<div class="row">{ruler(True)}{"".join(view(b, s, size) for s in sides)}</div><ul>{checks}</ul><p class="key"><i class="F"></i> front traces <i class="B"></i> back traces. The ground fill isn't drawn here. The next pages show the traces enlarged.</p></section>''')
    k = min(2, 246 / (size[0] + 1), 176 / (size[1] + 1))
    for s, where in (("F", "Front"), ("B", "Back")):
        pages.append(f'''<section><h1>{title}: {where.lower()} traces <small>as seen from the {where.lower()}, enlarged {k:.2f} times. Don't lay parts on this page.</small></h1>
<p class="key"><i class="{s}"></i> traces on this side <i class="other"></i> traces on the other side <i class="via"></i> via <i class="gnd"></i> ground pad <i class="nc"></i> not connected <i class="fill"></i> ground fill.<br>The fill joins the ground pads and vias in it. Square pad = pin 1. Numbers are pad numbers; the connection list gives the pin names.</p>{copper_view(b, s, size, k)}</section>''')
    pin = lambda q: f"<b>{q[0]}</b>.{q[1]}" + (f" {html.escape(q[2])}" if q[2] and q[2] != q[1] and not q[2].startswith("Pin_") else "")
    real = sorted((n for n, q in nets[b].items() if len(q) > 1), key=lambda n: (n.startswith("Net-"), natural(n)))
    single = [q[0] for n, q in nets[b].items() if len(q) == 1]
    rows = "".join(f'<li><b class="n">{html.escape(n)}</b> {", ".join(pin(q) for q in sorted(nets[b][n], key=lambda q: (natural(q[0]), natural(q[1]))))}</li>' for n in real)
    pages.append(f'''<section><h1>{title}: connections <small>{len(real)} nets, from the schematic. Every pin on a line is joined together. Written as part.pin, then the pin's name.</small></h1>
<ul class="nets">{rows}</ul><p class="key"><b>Not connected on purpose:</b> {", ".join(pin(q) for q in sorted(single, key=lambda q: (natural(q[0]), natural(q[1])))) or "none"}</p></section>''')
css = '''@page{size:letter landscape;margin:8mm}body{margin:0;font:9pt/1.3 Arial,sans-serif;color:#000}section{break-after:page}section:last-child{break-after:auto}
h1{font-size:14pt;margin:0 0 2mm}small{font-size:9pt;font-weight:normal;color:#444}svg{display:block;flex:none}figure{margin:0;flex:none}figcaption{font-weight:bold;margin:0 0 0 2mm}
.row{display:flex;gap:2mm;align-items:flex-start}.scale{display:flex;gap:4mm;align-items:center;margin-bottom:1mm}.scale p{margin:0}.ruler line{stroke:#000;stroke-width:.15}.ruler text{font:2.6px Arial}
.pads{opacity:.28}.holes circle{fill:#fff;stroke:#000;stroke-width:.12}.holes path{stroke:#000;stroke-width:.12;fill:none}ul{list-style:none;padding:0;margin:1mm 0 0}li:before{content:"\\2610  ";font-size:11pt}
.tr path{fill:none;stroke-linecap:round;opacity:.55}.F{stroke:#d22;background:#d22}.B{stroke:#26c;background:#26c}.key{margin:0 0 1mm;font-size:8pt}.key i{display:inline-block;width:5mm;height:2mm;margin:0 1mm 0 3mm}
.cu path.F,.cu path.B,.cu path.other{fill:none;stroke-linecap:round}.other{stroke:#ccc;background:#ccc}.cu .fill,i.fill{fill:#eef6e6;background:#dcebcc}.via,i.via{fill:#a60;background:#a60}
.gnd{fill:#383;background:#383}.nc{fill:#aaa;background:#aaa}.pad{fill:#333}.npth,.edge{fill:none;stroke:#000;stroke-width:.12}.cu text{font-family:Arial;text-anchor:middle}.num{font-size:.9px;fill:#fff}
.net,.ref{stroke:#fff;stroke-width:.35;paint-order:stroke}.net{font-size:1px;font-weight:bold}.ref{font-size:1.2px;font-weight:bold;fill:#a0a}
ul.nets{columns:3;column-gap:6mm;font-size:7.5pt;line-height:1.3}ul.nets li{break-inside:avoid;padding-left:4mm;text-indent:-4mm;margin-bottom:.6mm}.nets li:before{font-size:8pt}.nets .n{color:#a0a}'''
open(f"{W}/fit.html", "w", encoding="utf-8").write(f'<!doctype html><meta charset="utf-8"><title>Yamura boards: paper fit check</title><style>{css}</style>{"".join(pages)}')
subprocess.run([EDGE, "--headless=new", "--disable-gpu", "--no-pdf-header-footer", f"--user-data-dir={W}/edge", f"--print-to-pdf={W}/fit.pdf", f"file:///{W}/fit.html".replace("\\", "/")], check=True, capture_output=True)
import fitz                                                   # measure the result: Edge shrinks every page if one is too wide
K = 25.4 / 72; d = fitz.open(f"{W}/fit.pdf"); fits = [p for p in d if "paper fit check" in p.get_text()]; assert len(fits) == len(BOARDS) and len(d) == len(pages), f"{len(d)} pages, {len(pages)} expected"
for p, (b, _, size, sides, _) in zip(fits, BOARDS):
    got = [((g["rect"].x0 + g["rect"].x1) / 2 * K, (g["rect"].y0 + g["rect"].y1) / 2 * K) for g in p.get_drawings() if g["type"] == "fs" and g["fill"] == (1, 1, 1)]
    H = holes(b); assert len(got) == len(H) * len(sides), f"{b}: {len(got)} holes drawn"
    for k, s in enumerate(sides):
        g = got[k * len(H):][:len(H)]; e = [(size[0] - x if s == "B" else x, y) for x, y, _ in H]
        err = max(max(abs(a[0] - g[0][0] - c[0] + e[0][0]), abs(a[1] - g[0][1] - c[1] + e[0][1])) for a, c in zip(g, e))
        print(f"{b} {s}: {len(H)} holes, worst position error {err:.3f} mm"); assert err < 0.05, "not real size"
d.close(); open(os.path.join(os.path.dirname(HERE), "Yamura_fit_check.pdf"), "wb").write(open(f"{W}/fit.pdf", "rb").read()); print("ok", len(pages), "pages")
