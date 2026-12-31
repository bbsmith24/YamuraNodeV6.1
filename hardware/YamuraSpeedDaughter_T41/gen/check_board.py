"""Independent check of the finished board (not of design.py): walks the copper nets in the .kicad_pcb from
each sensor connector to the Teensy pin the firmware uses. Run with KiCad's python."""
import os, pcbnew
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = pcbnew.LoadBoard(os.path.join(P, "YamuraSpeedDaughter_T41.kicad_pcb"))
def net(ref, pin): return next(p.GetNetname() for p in b.FindFootprintByReference(ref).Pads() if p.GetNumber() == str(pin))
def through(ref, n):
    a = [net(ref, 1), net(ref, 2)]; assert n in a, (ref, n, a); a.remove(n); return a[0]
def val(ref): return b.FindFootprintByReference(ref).GetValue()
def teensy(t): return net("J1", t + 7)
GATE = {1: 2, 3: 4, 5: 6, 9: 8, 11: 10, 13: 12}       # 74HC14 input: output
assert [net("J1", p) for p in (1, 4, 5, 47, 48)] == ["+12V", "+5V", "+5V", "+3V3", "+3V3"]
assert [net("JP1", p) for p in (1, 3)] == ["+5V", "+12V"]
assert net("U1", 14) == "+3V3" and net("U1", 7) == "GND" and through("C1", "+3V3") == "GND"
for w in range(4):
    j = "J1%d" % w; vs, sig = net(j, 1), net(j, 2)
    assert net(j, 3) == "GND" and through("F%d" % w, vs) == net("JP1", 2) and through("C1%d2" % w, vs) == "GND"
    assert through("R1%d2" % w, sig) == "+3V3" and val("R1%d2" % w) == "2.2k"            # never pulled up to 5 V
    flt = through("R1%d1" % w, sig); assert val("R1%d1" % w) == "4.7k" and through("C1%d1" % w, flt) == "GND"
    out = net("U1", next(o for a, o in GATE.items() if net("U1", a) == flt))
    assert through("R1%d3" % w, out) == teensy(5 + w)
    assert through("R1%d4" % w, out) == net("D1%d" % w, 2) and net("D1%d" % w, 1) == "GND"
for i in (1, 2, 3): assert through("JP%d" % (i + 1), teensy(i)) == "GND"
for a in (11, 13): assert net("U1", a) == "GND"
assert all(net("J1", p) == "GND" for p in (2, 3, 6, 49, 50))
print("Wheel speed daughter OK: every sensor goes through its own gate to the pin the firmware uses")
