"""Generate YamuraGPSRTKDaughter_T41.kicad_sch (+ project symbol library) from design.py.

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
ROOT_UUID = str(uuid.uuid5(uuid.NAMESPACE_URL, "yamuragpsrtk-t41-root"))
_uid_n = [0]
def uid():
    _uid_n[0] += 1
    return str(uuid.uuid5(uuid.NAMESPACE_URL, f"yamuragpsrtk-t41-{_uid_n[0]}"))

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
    def two_sided(name, ref, value, names, nleft, types, desc):
        """module symbol: pads 1..nleft down the left, the rest down the right in the order given by the module's own numbering"""
        n = len(names); h = max(nleft, n - nleft); top = (h - 1) * 1.27
        ps = []
        for i in range(n):
            left = i < nleft; row = i if left else i - nleft
            ps.append(pin_sx(types.get(names[str(i + 1)], "passive"), -15.24 if left else 15.24, 1.27 * (h // 2) * 2 - row * 2.54, 0 if left else 180, names[str(i + 1)], str(i + 1)))
        y = 1.27 * (h // 2) * 2
        syms.append(local_symbol(name, ref, value, ps, (-12.7, y + 2.54, 12.7, y - (h - 1) * 2.54 - 2.54), desc))
    two_sided("GPS_RTK_SMA", "A", "GPS-RTK-SMA breakout", D.GPS_NAMES, 10, {}, "SparkFun GPS-RTK-SMA breakout (ZED-F9P), GPS-16481")
    two_sided("XIAO", "A", "Seeed XIAO", D.XIAO_NAMES, 7, {}, "Seeed Studio XIAO, 14 pins")
    hp = []
    for n in range(1, 51):
        row = (n - 1) // 2
        x, ang = (-12.7, 0) if n % 2 else (12.7, 180)
        hp.append(pin_sx("passive", x, (12 - row) * 2.54, ang, D.HDR_NAMES[str(n)], str(n)))
    syms.append(local_symbol("DaughterHeader", "J", "Base board header 2x25", hp, (-10.16, 33.02, 10.16, -30.48),
                             "Plugs into YamuraBase_T41 J5 (male 2x25 on the daughter underside)"))
    txt = "(kicad_symbol_lib (version 20241209) (generator \"yamurabase_gen\") (generator_version \"10.0\")\n" + "\n".join(syms) + "\n)\n"
    open(LOCAL_LIB, "w", encoding="utf-8").write(txt)
    open(os.path.join(PROJ, "sym-lib-table"), "w").write(
        '(sym_lib_table\n  (version 7)\n  (lib (name "%s")(type "KiCad")(uri "${KIPRJMOD}/%s.kicad_sym")(options "")(descr "YamuraLog GPS-RTK daughter project symbols"))\n)\n' % (D.LIB, D.LIB))
    open(os.path.join(PROJ, "fp-lib-table"), "w").write(
        '(fp_lib_table\n  (version 7)\n  (lib (name "%s")(type "KiCad")(uri "${KIPRJMOD}/%s.pretty")(options "")(descr "YamuraLog GPS-RTK daughter project footprints"))\n)\n' % (D.LIB, D.LIB))

# ------------------------------------------------------------------ placement on the sheet (A3, mm)
SCH_POS = {"J1": (71.12, 91.44), "A1": (180.34, 63.5), "A2": (180.34, 127.0),
           "D1": (254.0, 45.72), "C1": (289.56, 45.72), "C2": (314.96, 45.72), "D2": (254.0, 76.2), "C3": (289.56, 76.2), "C4": (314.96, 76.2),
           "R1": (254.0, 109.22), "R2": (279.4, 109.22), "R3": (304.8, 109.22), "R4": (330.2, 109.22), "R5": (355.6, 109.22),
           "R6": (254.0, 147.32), "D3": (284.48, 147.32), "R7": (325.12, 147.32), "D4": (355.6, 147.32)}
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
             prop("Reference", ref, x, y - 3.81 - (33 if ref == "J1" else 15.24 if ref in ("A1", "A2") else 0)),
             prop("Value", value, x, y + 3.81 + (33 if ref == "J1" else 15.24 if ref in ("A1", "A2") else 0)),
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
    for i, net in enumerate(["+5V", "+5V_GPS", "+5V_ESP", "GND"]):
        place("power:PWR_FLAG", f"#FLG0{i+1}", "PWR_FLAG", "", 30.48 + 20.32 * i, 30.48, {"1": net}, in_bom=False, on_board=False)
    # notes
    notes = [
        (25.4, 187.96, "GPS-RTK daughter: stacks 11 mm above YamuraBase_T41; J1 = male 2x25 on the underside into the base's J5. Pins match YamuraNode_GPSRTK (Teensy 7/8, 18/19, 13, 22)."),
        (25.4, 194.31, "D1, D2: 5 V from a USB cable in either module can't reach the node's 5 V rail. Each module makes its own 3.3 V; their 3V3 pins are outputs and stay unconnected."),
        (25.4, 200.66, "I2C pull-ups (2.2k) are on the GPS breakout: leave its I2C jumper closed. PPS to Teensy 9 is wired but the firmware doesn't use it yet."),
    ]
    for x, y, t in notes:
        items.append([Sym("text"), t, [Sym("exclude_from_sim"), Sym("no")], [Sym("at"), x, y, 0],
                      [Sym("effects"), [Sym("font"), [Sym("size"), 1.6, 1.6]], [Sym("justify"), Sym("left"), Sym("bottom")]],
                      [Sym("uuid"), uid()]])
    doc = [Sym("kicad_sch"), [Sym("version"), Sym("20250610")], [Sym("generator"), "eeschema"],
           [Sym("generator_version"), "10.0"], [Sym("uuid"), ROOT_UUID], [Sym("paper"), "A3"],
           [Sym("title_block"), [Sym("title"), D.TITLE], [Sym("date"), datetime.date.today().isoformat()],
            [Sym("rev"), D.REV], [Sym("company"), "Yamura Motors LLC"],
            [Sym("comment"), 1, "2-layer through-hole; ZED-F9P breakout and ESP32 NTRIP bridge"]],
           [Sym("lib_symbols")] + list(lib_syms.values())] + items + \
          [[Sym("sheet_instances"), [Sym("path"), "/", [Sym("page"), "1"]]], [Sym("embedded_fonts"), Sym("no")]]
    open(SCH, "w", encoding="utf-8").write(dump(doc) + "\n")
    print("saved", SCH)

if __name__ == "__main__":
    main()
