"""Generate YamuraHubSB_T41.kicad_sch (+ project symbol library) from design.py.

Every pin gets a net label at its connection point (no wires), so the schematic is
a readable, ERC-able netlist that matches the board exactly. Unused pins get
no-connect flags."""
import os, sys, re, uuid, datetime
sys.path.insert(0, os.path.dirname(__file__))
import design as D

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
KSYM = "C:/Program Files/KiCad/10.0/share/kicad/symbols/"
SCH = os.path.join(PROJ, D.NAME + ".kicad_sch")
LOCAL_LIB = os.path.join(PROJ, D.LIB + ".kicad_sym")
ROOT_UUID = str(uuid.uuid5(uuid.NAMESPACE_URL, "yamurahubsb-t41-root"))
_uid_n = [0]
def uid():
    _uid_n[0] += 1
    return str(uuid.uuid5(uuid.NAMESPACE_URL, f"yamurahubsb-t41-{_uid_n[0]}"))

# ------------------------------------------------------------------ s-expressions
class Sym(str): pass                    # bare atom
def parse(text):
    tok = re.compile(r'\s*(\(|\)|"(?:\\.|[^"\\])*"|[^\s()"]+)')
    pos, stack, cur = 0, [], []
    while True:
        m = tok.match(text, pos)
        if not m: break
        t = m.group(1); pos = m.end()
        if t == "(": stack.append(cur); cur = []
        elif t == ")": done = cur; cur = stack.pop(); cur.append(done)
        elif t.startswith('"'): cur.append(t[1:-1].replace('\\"', '"').replace("\\\\", "\\"))
        else: cur.append(Sym(t))
    return cur[0]
def dump(e, ind=0):
    if isinstance(e, list):
        if not e: return "()"
        simple = all(not isinstance(x, list) for x in e)
        if simple: return "(" + " ".join(dump(x) for x in e) + ")"
        out = "(" + dump(e[0])
        for x in e[1:]: out += "\n" + "\t" * (ind + 1) + dump(x, ind + 1)
        return out + "\n" + "\t" * ind + ")"
    if isinstance(e, Sym): return str(e)
    if isinstance(e, (int, float)): return fmt(e)
    return '"' + str(e).replace("\\", "\\\\").replace('"', '\\"') + '"'
def fmt(v):
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s
def find(e, key):
    return [x for x in e if isinstance(x, list) and x and x[0] == key]

_libs = {}
def libfile(name):
    if name not in _libs:
        path = LOCAL_LIB if name == "local" else KSYM + name + ".kicad_sym"
        _libs[name] = parse(open(path, encoding="utf-8").read())
    return _libs[name]
def lib_symbol(libid):
    """Flattened library symbol (handles 'extends'), renamed for embedding."""
    lib, name = libid.split(":")
    root = libfile(lib)
    syms = {x[1]: x for x in find(root, "symbol")}
    s = syms[name]
    ext = find(s, "extends")
    if ext:
        parent = lib_symbol(lib + ":" + ext[0][1])
        pname = ext[0][1]
        body = [x for x in parent[2:] if not (isinstance(x, list) and x[0] == "property")]
        body = [[x[0], x[1].replace(pname + "_", name + "_", 1)] + x[2:] if isinstance(x, list) and x[0] == "symbol" else x for x in body]
        props = find(s, "property")
        s = [Sym("symbol"), name] + props + body
    s = [Sym("symbol"), (D.LIB if lib == "local" else lib) + ":" + name] + s[2:]
    return s
def pins_of(symexpr):
    out = []
    for sub in find(symexpr, "symbol"):
        for p in find(sub, "pin"):
            at = find(p, "at")[0]; num = find(p, "number")[0][1]; nm = find(p, "name")[0][1]
            out.append(dict(num=num, name=nm, x=float(at[1]), y=float(at[2]), ang=int(float(at[3])) if len(at) > 3 else 0, type=str(p[1])))
    return out

# ------------------------------------------------------------------ local symbols
def pin_sx(ptype, x, y, ang, name, num, length=2.54):
    return (f'(pin {ptype} line (at {fmt(x)} {fmt(y)} {ang}) (length {fmt(length)}) '
            f'(name "{name}" (effects (font (size 1.27 1.27)))) (number "{num}" (effects (font (size 1.27 1.27)))))')
def local_symbol(name, ref, value, pins, rect, desc, fp=""):
    x0, y0, x1, y1 = rect
    body = (f'(symbol "{name}" (exclude_from_sim no) (in_bom yes) (on_board yes)\n'
            f' (property "Reference" "{ref}" (at {fmt(x0)} {fmt(y0 + 1.27)} 0) (effects (font (size 1.27 1.27)) (justify left)))\n'
            f' (property "Value" "{value}" (at {fmt(x0)} {fmt(y1 - 1.27)} 0) (effects (font (size 1.27 1.27)) (justify left)))\n'
            f' (property "Footprint" "{fp}" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))\n'
            f' (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))\n'
            f' (property "Description" "{desc}" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))\n'
            f' (symbol "{name}_0_1" (rectangle (start {fmt(x0)} {fmt(y0)}) (end {fmt(x1)} {fmt(y1)}) (stroke (width 0.254) (type default)) (fill (type background))))\n'
            f' (symbol "{name}_1_1"\n  ' + "\n  ".join(pins) + "))")
    return body
def build_local_lib():
    syms = []
    # Teensy 4.1: physical pin numbering 1..48, left/right as on the board
    tp = []
    def ttype(n, name):
        if name == "GND" or name == "VIN": return "power_in"
        if name == "3V3": return "power_out" if n == "46" else "passive"
        return "bidirectional"
    for i in range(24):
        n = str(i + 1); nm = D.TEENSY_PINS[n]; y = (12 - i) * 2.54
        tp.append(pin_sx(ttype(n, nm), -15.24, y, 0, nm if nm in ("GND", "3V3") else "D" + nm, n))
    for k in range(24):
        n = str(48 - k); nm = D.TEENSY_PINS[n]; y = (12 - k) * 2.54
        tp.append(pin_sx(ttype(n, nm), 15.24, y, 180, nm if nm in ("GND", "3V3", "VIN") else "D" + nm, n))
    syms.append(local_symbol("Teensy41", "A", "Teensy 4.1", tp, (-12.7, 33.02, 12.7, -30.48),
                             "PJRC Teensy 4.1 (48 edge pins, built-in SDIO microSD)", D.LIB + ":Teensy41"))
    # SN65HVD230 "VP230" breakout, one 1x6 row
    cp = []
    for i, (nm, ty) in enumerate([("3V3", "power_in"), ("GND", "power_in"), ("CTX", "input"), ("CRX", "output"),
                                  ("CANH", "bidirectional"), ("CANL", "bidirectional")]):
        cp.append(pin_sx(ty, -10.16, (3 - i) * 2.54, 0, nm, str(i + 1)))
    syms.append(local_symbol("CANModule", "A", "SN65HVD230 CAN breakout", cp, (-7.62, 10.16, 7.62, -7.62),
                             "Generic SN65HVD230 (VP230) CAN transceiver breakout, 1x6: 3V3 GND CTX CRX CANH CANL. Remove its R2 (120R terminator)."))
    ap = []
    types = ["power_in", "power_out", "power_in", "input", "output", "input", "input", "output", "input", "bidirectional", "input", "output"]
    for i, nm in enumerate(["VIN", "3Vo", "GND", "SCK", "MISO", "MOSI", "CS", "BUSY", "~{RST}", "GP0", "RXI", "TXO"]):
        ap.append(pin_sx(types[i], -10.16, (6 - i) * 2.54, 0, nm, str(i + 1)))
    syms.append(local_symbol("AirLift", "A", "Adafruit AirLift", ap, (-7.62, 17.78, 7.62, -15.24),
                             "Adafruit AirLift ESP32 WiFi co-processor breakout (4201), 12-pin header"))
    txt = "(kicad_symbol_lib (version 20241209) (generator \"yamurahubsb_gen\") (generator_version \"10.0\")\n" + "\n".join(syms) + "\n)\n"
    open(LOCAL_LIB, "w", encoding="utf-8").write(txt)
    open(os.path.join(PROJ, "sym-lib-table"), "w").write(
        '(sym_lib_table\n  (version 7)\n  (lib (name "%s")(type "KiCad")(uri "${KIPRJMOD}/%s.kicad_sym")(options "")(descr "YamuraLog single-board hub project symbols"))\n)\n' % (D.LIB, D.LIB))
    open(os.path.join(PROJ, "fp-lib-table"), "w").write(
        '(fp_lib_table\n  (version 7)\n  (lib (name "%s")(type "KiCad")(uri "${KIPRJMOD}/%s.pretty")(options "")(descr "YamuraLog single-board hub project footprints"))\n)\n' % (D.LIB, D.LIB))

# ------------------------------------------------------------------ placement on the sheet (A3, mm)
SCH_POS = {
    "A1": (160.02, 127.0), "A2": (264.16, 78.74), "A3": (264.16, 127.0), "J2": (350.52, 96.52),
    "J5": (350.52, 154.94), "J6": (350.52, 185.42), "R1": (297.18, 165.1), "R2": (312.42, 165.1),
    "D1": (63.5, 200.66), "D2": (81.28, 238.76), "F1": (101.6, 195.58), "J7": (81.28, 175.26),
    "J3": (284.48, 226.06), "J4": (317.5, 226.06), "C1": (101.6, 238.76), "C6": (116.84, 238.76),
    "U1": (147.32, 200.66), "U2": (147.32, 233.68), "C2": (185.42, 205.74), "C3": (200.66, 205.74),
    "C4": (185.42, 238.76), "C5": (200.66, 238.76), "C9": (220.98, 205.74), "C10": (236.22, 205.74), "C11": (251.46, 205.74),
    "C7": (86.36, 127.0), "C8": (101.6, 127.0),
    "H1": (340.36, 251.46), "H2": (350.52, 251.46), "H3": (360.68, 251.46), "H4": (370.84, 251.46), "H5": (381.0, 251.46), "H6": (391.16, 251.46), "H7": (320.04, 251.46), "H8": (330.2, 251.46), "H9": (309.88, 251.46),
    "SW1": (386.08, 144.78), "SW2": (386.08, 157.48), "SW3": (386.08, 170.18), "D3": (386.08, 185.42), "D4": (386.08, 198.12),
}
LABEL_ANG = {0: 180, 180: 0, 90: 270, 270: 90}

def prop(name, val, x, y, hide=False, ang=0):
    p = [Sym("property"), name, val, [Sym("at"), x, y, ang],
         [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]]]]
    if hide: p.insert(4, [Sym("hide"), Sym("yes")])
    return p

def main():
    build_local_lib()
    _libs.pop("local", None)
    lib_syms, items, used = {}, [], set()
    def place(libid, ref, value, fp, x, y, pinnets, props_extra=(), on_board=True, in_bom=True):
        if libid not in lib_syms: lib_syms[libid] = lib_symbol(libid)
        sexpr = lib_syms[libid]
        pins = pins_of(sexpr)
        embed = sexpr[1]
        s = [Sym("symbol"), [Sym("lib_id"), embed], [Sym("at"), x, y, 0], [Sym("unit"), 1],
             [Sym("exclude_from_sim"), Sym("no")], [Sym("in_bom"), Sym("yes" if in_bom else "no")],
             [Sym("on_board"), Sym("yes" if on_board else "no")], [Sym("dnp"), Sym("no")],
             [Sym("uuid"), uid()],
             prop("Reference", ref, x, y - 3.81 - (33 if ref == "A1" else 12.7 if ref in ("J3", "J4") else 0)),
             prop("Value", value, x, y + 3.81 + (33 if ref == "A1" else 15.24 if ref in ("J3", "J4") else 0)),
             prop("Footprint", fp, x, y, hide=True), prop("Datasheet", "", x, y, hide=True)]
        s += list(props_extra)
        seen = set()
        for p in pins:
            if p["num"] in seen: continue
            seen.add(p["num"]); s.append([Sym("pin"), p["num"], [Sym("uuid"), uid()]])
        s.append([Sym("instances"), [Sym("project"), D.NAME,
                  [Sym("path"), "/" + ROOT_UUID, [Sym("reference"), ref], [Sym("unit"), 1]]]])
        items.append(s)
        done = set()
        for p in pins:
            px, py = x + p["x"], y - p["y"]
            key = (round(px, 3), round(py, 3))
            if key in done: continue
            done.add(key)
            net = pinnets.get(p["num"])
            if net:
                a = LABEL_ANG[p["ang"] % 360]
                just = "left bottom" if a in (0, 90) else "right bottom"
                items.append([Sym("global_label"), net, [Sym("shape"), Sym("passive")], [Sym("at"), px, py, a],
                              [Sym("fields_autoplaced"), Sym("yes")],
                              [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]], [Sym("justify"), Sym("left" if a in (0, 90) else "right")]],
                              [Sym("uuid"), uid()],
                              [Sym("property"), "Intersheetrefs", "${INTERSHEET_REFS}", [Sym("at"), px, py, 0],
                               [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]], [Sym("hide"), Sym("yes")]]]])
            else:
                items.append([Sym("no_connect"), [Sym("at"), px, py], [Sym("uuid"), uid()]])
    for p in D.PARTS:
        x, y = SCH_POS[p["ref"]]
        libid = p["sym"].replace("local:", "local:")
        place(libid, p["ref"], p["value"], p["fp"], x, y, p["pins"], in_bom=not p["ref"].startswith("H"))
    # power flags on externally-sourced nets
    for i, net in enumerate(["+12V_BUS", "+12V", "GND"]):
        place("power:PWR_FLAG", f"#FLG0{i+1}", "PWR_FLAG", "", 30.48 + 20.32 * i, 30.48, {"1": net}, in_bom=False, on_board=False)
    # notes
    notes = [
        (25.4, 269.24, "Single-board hub. Pins from YamuraHubV6.1 src/main.h (teensy41). Display (MSP4031, ST7796S) on J2: SD_CS, touch and SDO not connected (SDO doesn't tri-state and would fight the AirLift on MISO)."),
        (25.4, 274.32, "CAN FD = FlexCAN_T4FD<CAN3> on pins 30 (CRX3) / 31 (CTX3) -> A2 SN65HVD230 breakout. Remove A2's R2 (120R): the bus is terminated by external plugs at its two ends."),
        (25.4, 279.4, "Bus connectors J3/J4 (DB9 female, parallel): 2 CANL, 7 CANH, 3/6/shell GND, 9 +12V bus. Power comes in on pin 9: bus -> F1 -> J7 (panel power switch, hub only) -> D1 -> +12V."),
        (25.4, 284.48, "Teensy 4.1: cut the VUSB-VIN pad. +3V3_T (Teensy's own 3.3 V) is local, with C7/C8 hold-up for microSD hot-insert; +3V3 for the CAN module comes from U2."),
    ]
    for x, y, t in notes:
        items.append([Sym("text"), t, [Sym("exclude_from_sim"), Sym("no")], [Sym("at"), x, y, 0],
                      [Sym("effects"), [Sym("font"), [Sym("size"), 1.6, 1.6]], [Sym("justify"), Sym("left"), Sym("bottom")]],
                      [Sym("uuid"), uid()]])
    doc = [Sym("kicad_sch"), [Sym("version"), Sym("20250610")], [Sym("generator"), "eeschema"],
           [Sym("generator_version"), "10.0"], [Sym("uuid"), ROOT_UUID], [Sym("paper"), "A3"],
           [Sym("title_block"), [Sym("title"), D.TITLE], [Sym("date"), datetime.date.today().isoformat()],
            [Sym("rev"), D.REV], [Sym("company"), "Yamura Motors LLC"],
            [Sym("comment"), 1, "Teensy 4.1, AirLift, 5V/3V3, CAN FD, 4in display"]],
           [Sym("lib_symbols")] + list(lib_syms.values())] + items + \
          [[Sym("sheet_instances"), [Sym("path"), "/", [Sym("page"), "1"]]], [Sym("embedded_fonts"), Sym("no")]]
    open(SCH, "w", encoding="utf-8").write(dump(doc) + "\n")
    print("saved", SCH)

if __name__ == "__main__":
    main()
