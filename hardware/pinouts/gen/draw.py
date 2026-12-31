"""Draws the pinout of every part on the hub and node boards as one HTML file.
   python draw.py <folder with pcb.json and the .xml netlists> <out.html>
dump.py (run with KiCad's python) makes pcb.json; kicad-cli makes the netlists."""
import sys, os, html, math, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
work, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
os.chdir(work)
from model import load
data = load()
esc = html.escape
ORDER = [("YamuraHubSB_T41", "Hub (rev M)"),
         ("YamuraBase_T41", "Node base board (rev D)"),
         ("YamuraADDaughter_T41", "A/D daughter"), ("YamuraGPSDaughter_T41", "GPS daughter"),
         ("YamuraGPSRTKDaughter_T41", "GPS-RTK daughter"), ("YamuraIMUDaughter_T41", "IMU daughter"),
         ("YamuraSpeedDaughter_T41", "Wheel speed daughter"), ("YamuraRPMDaughter_T41", "RPM daughter")]
DISPLAY = ["VCC", "GND", "LCD_CS", "LCD_RST", "LCD_RS", "SDI (MOSI)", "SCK", "LED", "SDO (MISO)", "CTP_SCL", "CTP_RST", "CTP_SDA", "CTP_INT", "SD_CS"]
def names(f):
    v, n = f["val"], dict(f["names"])
    if "isplay" in v and len(f["pads"]) == 14: return {str(i + 1): s for i, s in enumerate(DISPLAY)}
    if v == "H11L1": return dict(zip("123456", ["Anode", "Cathode", "NC", "VO", "GND", "VCC"]))
    if f["fp"].find("CP_Radial") >= 0: return {"1": "+", "2": "-"}
    if v.startswith("1.5KE"): return {"1": "Cathode (band)", "2": "Anode"}
    if "LED_D" in f["fp"]: return {"1": "Cathode (short leg)", "2": "Anode (long leg)"}
    if f["ref"][0] == "D": return {"1": "Cathode (band)", "2": "Anode"}
    if f["ref"][0] == "Q": return {k: {"S": "Source", "G": "Gate", "D": "Drain", "C": "Collector", "B": "Base", "E": "Emitter"}[x] for k, x in n.items()}
    return {k: ("" if (x or "").startswith("Pin_") or x == k else (x or "").replace("~{", "/").replace("}", "")) for k, x in n.items()}
def net(p):
    n = p["net"].lstrip("/")
    return "" if not n or n.startswith("unconnected") else n
def colour(n):
    return "#999" if not n else "#111" if n == "GND" else "#b3261e" if n[0] == "+" or n.startswith(("VS", "IMU_3V3", "GPS_3V3", "LIGHT_12V")) else "#0b57a4"
# --- what each part was compared with
OK, CHECK, BAD = "ok", "check", "bad"
def status(f):
    v = f["val"]
    if "isplay" in v and len(f["pads"]) == 14:
        return OK, "Confirmed by the user on the real display, and matches the maker's drawing."
    if "AirLift" in v: return OK, "Confirmed by the user, and matches Adafruit's board file."
    if "4502" in v: return OK, "Matches Adafruit's board file for the sister board (LSM6DSOX). Adafruit's file for 4502 itself was not found, so compare the printed labels."
    if "15193" in v: return OK, "Matches SparkFun's board file, pin for pin."
    if "RTK-SMA" in v: return OK, "Matches SparkFun's board file (v12-SMA), pin for pin."
    if v == "H11L1": return OK, "Matches onsemi's datasheet (H11L1M)."
    if v == "2N7000": return OK, "Matches onsemi's datasheet. Flat side as drawn. Other makers can differ."
    if v.startswith("R-78E"): return OK, "Confirmed by the user, and matches RECOM's datasheet. Body 11.6 x 8.5 x 10.4 mm, pins 2.0 mm in from the edge."
    if "VP230" in v: return OK, "Order confirmed by the user. Fit it chip side up: with the header on the right as you look at the back of the board, 3V3 is at the bottom."

    if v.startswith("BC337"): return CHECK, "Datasheet not read. Check C-B-E with the flat side as drawn."
    if "XIAO" in v: return CHECK, "Compare with the labels on the module, USB at the top as drawn."
    if v == "Teensy 4.1": return OK, "Confirmed by the user."
    if v.startswith(("MCP6004", "74HC14")): return CHECK, "Datasheet not read. Compare with it before ordering."
    if "Micro-Fit" in v: return CHECK, "Check which end is pin 1 on the real header and plug."
    if "DB9" in v: return OK, "Confirmed by the user."
    if v.startswith("1.5KE"): return CHECK, "The 1.5KE20A works one way round only: band to +12 V. (The CA version works either way.)"
    if "JST" in v: return CHECK, "Check which end is pin 1 on the real header."
    return None, ""
NOTE = {"To base J5": "Male pins on the underside, plugged into the base's J5. Seen from the top of the daughter.",
        "Daughter header": "Socket on the front. Pin numbers are the same as each daughter's J1."}
VIEW = {"isplay": "Seen from the screen side", "TO-92": "Seen from above, legs pointing away from you", "DSUB": "Seen from the solder side of the row, looking down on the part"}
S = 1.75                                             # drawing scale: 1 mm on the part = 1.75 mm
def component(f, side_names=True, nets=True):
    nm = names(f)
    m = -1 if f["back"] else 1
    header = "Daughter_Interface" in f["fp"]          # its board screw holes are far away: leave them out
    base = [dict(p, X=m * (p["x"] - f["x"]), Y=p["y"] - f["y"]) for p in f["pads"] if p["n"] or not header]
    num = [p for p in base if p["n"] and p["n"] != "SH"]
    def turn(q, x, y):
        for _ in range(q): x, y = -y, x
        return x, y
    best = None
    for q in range(4):
        P = [turn(q, p["X"], p["Y"]) for p in num]
        w, h = max(a for a, _ in P) - min(a for a, _ in P), max(b for _, b in P) - min(b for _, b in P)
        one = P[[p["n"] for p in num].index("1")]
        cost = 100 * len({round(a, 1) for a, _ in P}) + (one[1] - min(b for _, b in P)) * 2 + (one[0] - min(a for a, _ in P))
        if best is None or cost < best[0] - 1e-6: best = (cost, q)
    q = best[1]
    for p in base: p["X"], p["Y"] = turn(q, p["X"], p["Y"])
    def tr(pt): return turn(q, m * (pt[0] - f["x"]), pt[1] - f["y"])
    x0, x1 = min(p["X"] for p in num), max(p["X"] for p in num)
    # body outline
    g, bx = [], []
    lay = [e for e in f["g"] if "Fab" in e["layer"]]
    if "Daughter_Interface" in f["fp"]: lay = []
    lim = 16
    ymin, ymax = min(p["Y"] for p in num), max(p["Y"] for p in num)
    for e in lay:
        a, b = tr(e["s"]), tr(e["e"])
        if "Circle" in e["t"]:
            c = tr(e["c"]); g.append(f'<circle cx="{c[0]*S:.2f}" cy="{c[1]*S:.2f}" r="{e["r"]*S:.2f}"/>'); bx += [(c[0]-e["r"], c[1]-e["r"]), (c[0]+e["r"], c[1]+e["r"])]
        elif "Arc" in e["t"]:
            k = tr(e["m"]); cr = (b[0]-a[0])*(k[1]-a[1]) - (b[1]-a[1])*(k[0]-a[0])
            c = tr(e["c"]); large = 1 if ((k[0]-c[0])*((a[0]+b[0])/2-c[0]) + (k[1]-c[1])*((a[1]+b[1])/2-c[1])) < 0 else 0
            g.append(f'<path d="M{a[0]*S:.2f} {a[1]*S:.2f}A{e["r"]*S:.2f} {e["r"]*S:.2f} 0 {large} {1 if cr<0 else 0} {b[0]*S:.2f} {b[1]*S:.2f}"/>'); bx += [a, b, k]
        elif "Rect" in e["t"]:
            g.append(f'<rect x="{min(a[0],b[0])*S:.2f}" y="{min(a[1],b[1])*S:.2f}" width="{abs(a[0]-b[0])*S:.2f}" height="{abs(a[1]-b[1])*S:.2f}"/>'); bx += [a, b]
        elif e.get("p"):
            P = [tr(z) for z in e["p"]]; g.append('<polygon points="' + " ".join(f"{u*S:.2f},{v*S:.2f}" for u, v in P) + '"/>'); bx += P
        else:
            g.append(f'<line x1="{a[0]*S:.2f}" y1="{a[1]*S:.2f}" x2="{b[0]*S:.2f}" y2="{b[1]*S:.2f}"/>'); bx += [a, b]
    if not bx: bx = [(x0 - 1.3, ymin - 1.3), (x1 + 1.3, ymax + 1.3)]; g.append(f'<rect x="{bx[0][0]*S:.2f}" y="{bx[0][1]*S:.2f}" width="{(bx[1][0]-bx[0][0])*S:.2f}" height="{(bx[1][1]-bx[0][1])*S:.2f}"/>')
    X0, X1 = min(a for a, _ in bx), max(a for a, _ in bx); Y0, Y1 = min(b for _, b in bx), max(b for _, b in bx)
    for p in base:
        X0, X1, Y0, Y1 = min(X0, p["X"]-1), max(X1, p["X"]+1), min(Y0, p["Y"]-1), max(Y1, p["Y"]+1)
    two = x1 - x0 > 1.0
    mid = (x0 + x1) / 2
    side = {}
    for p in num:
        side.setdefault(("L" if p["X"] < mid else "R") if two else ("L" if (X0 + X1) / 2 > mid + 1 else "R"), []).append(p)
    pads, labels, w = [], [], {"L": 0, "R": 0}
    seen = set()
    for p in base:
        dia = min(max(min(p["w"], p["h"]), 1.2), 2.2) * S
        cx, cy = p["X"] * S, p["Y"] * S
        if not p["n"]:
            pads.append(f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="{max(p["drill"],1)*S/2:.2f}" class="hole"/>'); continue
        first = p["n"] == "1"
        shp = f'<rect x="{cx-dia/2:.2f}" y="{cy-dia/2:.2f}" width="{dia:.2f}" height="{dia:.2f}" class="p1"/>' if first else f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="{dia/2:.2f}" class="pad"/>'
        pads.append(shp + f'<text x="{cx:.2f}" y="{cy+.62:.2f}" class="num{" n1" if first else ""}" style="font-size:{1.75 if len(p["n"])<2 else 1.55}px">{esc(p["n"])}</text>')
    step = 3.7
    ly0, ly1 = Y0 * S, Y1 * S
    for s, ps in side.items():
        ps.sort(key=lambda p: p["Y"])
        ys = [p["Y"] * S for p in ps]
        for i in range(1, len(ys)): ys[i] = max(ys[i], ys[i-1] + step)
        shift = (sum(p["Y"] * S for p in ps) - sum(ys)) / len(ys); ys = [y + shift for y in ys]
        edge = X0 * S - 2.2 if s == "L" else X1 * S + 2.2
        for p, y in zip(ps, ys):
            a, n = nm.get(p["n"], ""), net(p)
            an = "end" if s == "L" else "start"
            nt = esc(n) if n else "not connected"
            if not nets: nt = ""
            t1 = f'<tspan class="nm">{esc(a)}</tspan>' if a else ""
            t2 = f'<tspan fill="{colour(n)}" class="{"nt" if n else "nc"}">{nt}</tspan>'
            parts = [t1, t2] if s == "R" else [t2, t1]
            txt = "&#160;&#160;".join(z for z in parts if z)
            labels.append(f'<polyline points="{p["X"]*S:.2f},{p["Y"]*S:.2f} {edge:.2f},{y:.2f}" class="lead"/><text x="{edge + (-.6 if s=="L" else .6):.2f}" y="{y+.8:.2f}" text-anchor="{an}" class="lab" data-pin="{f["ref"]}|{p["n"]}|{esc(n)}">{txt}</text>')
            w[s] = max(w[s], (len(a) * 1.42 if a else 0) + len(nt.replace("&#160;", "")) * 1.32 + 5)
            ly0, ly1 = min(ly0, y - 2.5), max(ly1, y + 2.5)
    vx0, vx1 = X0 * S - 3 - w["L"], X1 * S + 3 + w["R"]
    vy0, vy1 = ly0 - 1, ly1 + 1
    return f'<svg viewBox="{vx0:.2f} {vy0:.2f} {vx1-vx0:.2f} {vy1-vy0:.2f}" style="width:{vx1-vx0:.1f}mm;height:{vy1-vy0:.1f}mm"><g class="body">{"".join(g)}</g>{"".join(labels)}{"".join(pads)}</svg>'
def board_map(b, back):
    x, y, w, h = b["edge"]
    o = [f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" class="edge"/>']
    t = []
    X = (lambda v: 2 * x + w - v) if back else (lambda v: v)
    for f in b["fps"]:
        mine = f["back"] == back
        for p in f["pads"]:
            o.append(f'<circle cx="{X(p["x"]):.2f}" cy="{p["y"]:.2f}" r="{max(min(p["w"],p["h"])/2,p["drill"]/2):.2f}" class="{("mp1" if p["n"]=="1" else "mp") if mine and p["n"] else "mo"}"/>')
        if not mine: continue
        for e in f["g"]:
            if "Fab" not in e["layer"] or "Daughter_Interface" in f["fp"]: continue
            a, c = e["s"], e["e"]
            if "Circle" in e["t"]: o.append(f'<circle cx="{X(e["c"][0]):.2f}" cy="{e["c"][1]:.2f}" r="{e["r"]:.2f}" class="mf"/>')
            elif "Rect" in e["t"]: o.append(f'<rect x="{min(X(a[0]),X(c[0])):.2f}" y="{min(a[1],c[1]):.2f}" width="{abs(a[0]-c[0]):.2f}" height="{abs(a[1]-c[1]):.2f}" class="mf"/>')
            elif "Arc" not in e["t"] and not e.get("p"): o.append(f'<line x1="{X(a[0]):.2f}" y1="{a[1]:.2f}" x2="{X(c[0]):.2f}" y2="{c[1]:.2f}" class="mf"/>')
        if f["ref"][0] != "H":
            xs, ys = [X(p["x"]) for p in f["pads"] if p["n"]], [p["y"] for p in f["pads"] if p["n"]]
            cx, cy = (min(xs)+max(xs))/2, (min(ys)+max(ys))/2
            up = max(ys) - min(ys) > max(xs) - min(xs) and len(xs) < 5
            t.append(f'<text transform="translate({cx:.2f} {cy:.2f}){" rotate(-90)" if up else ""}" y=".6" class="mr">{esc(f["ref"])}</text>')
    return f'<svg viewBox="{x-1:.2f} {y-1:.2f} {w+2:.2f} {h+2:.2f}" style="width:{w+2:.2f}mm;height:{h+2:.2f}mm">{"".join(o)}{"".join(t)}</svg>'
def key(r): return [int(z) if z.isdigit() else z for z in re.split(r"(\d+)", r)]
def two_way(f): return f["ref"][0] == "R" or f["ref"][0] == "F" or "C_Disc" in f["fp"]
secs, total, drawn = [], 0, 0
for name, title in ORDER:
    b = data[name]; parts = sorted([f for f in b["fps"] if f["ref"][0] != "H"], key=lambda f: key(f["ref"]))
    total += len(parts)
    maps = [(s, lbl) for s, lbl in ((False, "Front"), (True, "Back")) if any(f["back"] == s for f in parts)]
    groups, plain = [], []
    for f in parts:
        if two_way(f): plain.append(f); continue
        fam = re.sub(r"^(Port|Wheel) \d+ ", r"\1 ", f["val"])
        fam = re.sub(r"Box ID \d.*", "Box ID", fam)
        k = (f["fp"], fam, f["back"])
        multi = f["ref"].startswith("JP") or "Micro-Fit" in fam or fam == "Wheel target (red)"
        for G in groups:
            if multi and G[0] == k: G[1].append(f); break
        else: groups.append((k, [f]))
    groups.sort(key=lambda G: -len(G[1][0]["pads"]))
    cards = []
    for k, fs in groups:
        f = fs[0]; st, msg = status(f); drawn += len(fs)
        refs = ", ".join(z["ref"] for z in fs)
        view = next((v for a, v in VIEW.items() if (a in f["val"] or a in f["fp"]) and (a != "isplay" or len(f["pads"]) == 14)), "Seen from the part's own side")
        if "DSUB" in f["fp"]: view = "Seen from the side the part is on"
        note = next((v for a, v in NOTE.items() if f["val"].startswith(a)), "")
        extra = ""
        if len(fs) > 1:
            ps = sorted({p["n"] for p in f["pads"] if p["n"]}, key=key)
            extra = '<table class="t"><tr><th>Part</th>' + "".join(f"<th>Pin {p}</th>" for p in ps) + "</tr>" + "".join("<tr><td>" + z["ref"] + "</td>" + "".join(f'<td data-pin="{z["ref"]}|{q}|{esc(net(p))}" style="color:{colour(net(p))}">{esc(net(p)) or "n.c."}</td>' for q in ps for p in [next(p for p in z["pads"] if p["n"] == q)]) + "</tr>" for z in fs) + "</table>"
        sh = [p for p in f["pads"] if p["n"] == "SH"]
        if sh: note = "Shell (SH) = " + net(sh[0]) + "."
        val = k[1] if len(fs) > 1 else f["val"]
        cards.append(f'<div class="card {st or ""}"><h3><b>{refs}</b> {esc(val)}</h3><p class="v">{"Back" if f["back"] else "Front"} of board. {view}.{" " + note if note else ""}</p>'
                     f'<div class="row">{component(f)}{extra}</div>' + (f'<p class="s">{ {"ok":"&#10003; ","check":"&#9744; ","bad":"&#10007; "}[st] }{esc(msg)}</p>' if st else "") + "</div>")
    drawn += len(plain)
    rows = [f'<tr><td><b>{f["ref"]}</b></td><td>{esc(f["val"])}</td>' + "".join(f'<td data-pin="{f["ref"]}|{p["n"]}|{esc(net(p))}" style="color:{colour(net(p))}">{esc(net(p)) or "n.c."}</td>' for p in sorted(f["pads"], key=lambda p: p["n"])) + "</tr>" for f in plain]
    tables = "".join('<table class="t"><tr><th>Part</th><th>Value</th><th>Pin 1</th><th>Pin 2</th></tr>' + "".join(rows[i:i + 24]) + "</table>" for i in range(0, len(rows), 24))
    ptab = f'<div class="plain"><h3>Resistors, disc capacitors and resettable fuses: either way round</h3><div class="cols">{tables}</div></div>' if plain else ""
    secs.append(f'<section data-board="{name}"><h2>{esc(title)}</h2><p class="v">{name}, {b["edge"][2]-.1:.1f} x {b["edge"][3]-.1:.1f} mm. Printed at 100% these maps are real size, so you can lay a part on them. Orange = pin 1.</p>'
                f'<div class="maps">{"".join(f"<div><h3>{l} view</h3>{board_map(b, s)}</div>" for s, l in maps)}</div></section><section class="parts" data-board="{name}"><h2 class="cont">{esc(title)}: parts</h2><div class="cards">{"".join(cards)}</div>{ptab}</section>')
print("parts", total, "drawn or listed", drawn)
assert total == drawn
front = f'''<section class="first"><h1>YamuraLog hub and node boards: part pinouts for review</h1>
<p>Drawn {__import__("datetime").date.today().isoformat()} from the KiCad board and schematic files. {total} parts on {len(ORDER)} boards. Every pad's connection is the same in the schematic and on the board.</p>
<h2>How to use these drawings</h2>
<div class="row"><ul><li><b>Orange square</b> = pin 1. Black text = the part's own pin name. Coloured text = what the board connects it to (<span style="color:#b3261e">power</span>, <b>GND</b>, <span style="color:#0b57a4">signal</span>, <span style="color:#999">not connected</span>).</li>
<li>Each part is seen from the side of the board it sits on, and turned so pin 1 is at or near the top. Hold your part the same way.</li>
<li>Drawings of single parts are enlarged {S} times. Board maps are real size.</li></ul>
<table class="t"><tr><th colspan="2">Marks</th></tr><tr><td class="okc">&#10003;</td><td>Confirmed by the user, or matches the maker's board file or datasheet</td></tr><tr><td class="ckc">&#9744;</td><td>Not confirmed yet: please check</td></tr></table></div>
<h2>Please check these against your real parts</h2>
<table class="t wide"><tr><th>Part</th><th>Boards</th><th>What to look at</th></tr>


<tr><td>XIAO ESP32-S3</td><td>GPS-RTK A2</td><td>Labels on the module, USB at the top as drawn.</td></tr>
<tr><td>BC337, MCP6004, 74HC14</td><td>RPM Q2, A/D U1 and U2, Wheel speed U1</td><td>The datasheet for the exact part you buy.</td></tr>
<tr><td>Micro-Fit and JST XH connectors</td><td>All</td><td>Which end is pin 1 on the header and on its plug, before crimping any cable.</td></tr>
<tr><td>1.5KE20A</td><td>Hub D2, Base D3</td><td>Band goes to +12 V. The schematic symbol shows a two-way part, but the 1.5KE20A is one-way.</td></tr></table></section>'''
css = '''@page{size:letter landscape;margin:9mm}*{box-sizing:border-box}body{font:9.5pt/1.35 Arial,Helvetica,sans-serif;color:#111;margin:0;background:#fff}
section{break-before:page}section.first{break-before:auto}h1{font-size:18pt;margin:0 0 2mm}h2{font-size:13pt;margin:3mm 0 1.5mm}h3{font-size:9.5pt;margin:0 0 .5mm;font-weight:normal}p{margin:0 0 1.5mm}.v{color:#555;font-size:8pt}
.row{display:flex;gap:5mm;align-items:flex-start;flex-wrap:nowrap}.row ul{margin:0;padding-left:5mm;max-width:150mm}.maps{display:flex;gap:3mm;flex-wrap:nowrap}.maps h3{font-weight:bold}
.cards{display:flex;flex-wrap:wrap;gap:3mm;align-items:flex-start}.card{border:.3mm solid #bbb;border-radius:1.5mm;padding:2mm 2.5mm;break-inside:avoid;max-width:258mm}.card h3{font-size:9.5pt}.card p{max-width:110mm;margin-bottom:.8mm}
.card.ok{border-left:1.2mm solid #2e7d32}.card.check{border-left:1.2mm solid #e0a100}.card.bad{border:.8mm solid #b3261e;background:#fff5f4}.s{font-size:8pt;margin-top:1mm}.ok .s{color:#2e7d32}.check .s{color:#7a5600}.bad .s{color:#b3261e;font-weight:bold}
.alert{border:.8mm solid #b3261e;background:#fff5f4;border-radius:2mm;padding:1mm 4mm 2mm;margin:2mm 0}.alert h2{color:#b3261e}.alert .tx{max-width:82mm}.alert h3{font-weight:bold}
.t{border-collapse:collapse;font-size:8pt}.t td,.t th{border:.2mm solid #ccc;padding:.5mm 1.6mm;text-align:left}.t th{background:#f1f1f1}.t tr{break-inside:avoid}.okc{color:#2e7d32}.ckc{color:#7a5600}.bdc{color:#b3261e}
.plain{margin-top:4mm;break-inside:avoid}.cols{display:flex;gap:5mm;align-items:flex-start}.plain h3{font-weight:bold;break-after:avoid;margin-bottom:1mm}svg{display:block;flex:none;font-family:Arial,Helvetica,sans-serif}
.body *{fill:none;stroke:#777;stroke-width:.28}.pad{fill:#fff;stroke:#333;stroke-width:.25}.p1{fill:#e8710a;stroke:#8a3f00;stroke-width:.25}.hole{fill:#fff;stroke:#bbb;stroke-width:.25}.num{text-anchor:middle;fill:#111}.n1{fill:#fff;font-weight:bold}.lead{fill:none;stroke:#bbb;stroke-width:.18}.lab{font-size:2.35px}.nm{font-weight:bold;fill:#111}.nc{font-size:2px}
.edge{fill:#fff;stroke:#111;stroke-width:.35}.mf{fill:none;stroke:#8aa;stroke-width:.15}.mp{fill:#ddd;stroke:#555;stroke-width:.12}.mp1{fill:#e8710a}.mo{fill:none;stroke:#ccc;stroke-width:.1}.mr{font-size:2.1px;font-weight:bold;text-anchor:middle;fill:#0b3d6e;paint-order:stroke;stroke:#fff;stroke-width:.6}
@media screen{body{padding:9mm;max-width:285mm;margin:auto}section{margin-bottom:12mm}}'''
open(out, "w", encoding="utf-8", newline="\n").write(f'<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>YamuraLog board pinouts</title><style>{css}</style></head><body>{front}{"".join(secs)}</body></html>')
