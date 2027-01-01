"""Independent check of the finished board (not of design.py): walks the copper nets in the .kicad_pcb from
each breakout pin to the Teensy pin the firmware uses. Run with KiCad's python."""
import os, pcbnew
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = pcbnew.LoadBoard(os.path.join(P, "YamuraGPSDaughter_T41.kicad_pcb"))
def net(ref, pin): return next(p.GetNetname() for p in b.FindFootprintByReference(ref).Pads() if p.GetNumber() == str(pin))
def through(ref, n):
    a = [net(ref, 1), net(ref, 2)]; assert n in a, (ref, n, a); a.remove(n); return a[0]
def free(ref, pin): return net(ref, pin) == "" or net(ref, pin).startswith("unconnected")
def teensy(t): return net("J1", t + 7)
NC1, TXO, RXI, V33, NC2, GND, SCL, SDA, INT, RST, PPS, SAFE = range(1, 13)
assert net("A1", SDA) == teensy(18) and net("A1", SCL) == teensy(19)
assert net("J1", 47) == net("J1", 48) == "+3V3" and through("R1", net("A1", V33)) == "+3V3"      # never 5 V
for c in ("C1", "C2"): assert through(c, net("A1", V33)) == "GND"
assert through("R2", net("A1", PPS)) == teensy(9)
assert all(net(*x) == "GND" for x in (("A1", GND), ("J1", 2), ("J1", 3), ("J1", 6), ("J1", 49), ("J1", 50)))
for x in [("A1", n) for n in (NC1, TXO, RXI, NC2, INT, RST, SAFE)] + [("J1", 1), ("J1", 4), ("J1", 5)]:
    assert net(*x).startswith("unconnected") or net(*x) == "", x
assert free("J1", 13 + 7) and b.FindFootprintByReference("D1") is None      # no status LED
for d, r, t in (("D2", "R4", 22),): assert through(r, teensy(t)) == net(d, 2) and net(d, 1) == "GND"
print("GPS daughter OK: every connection goes to the pin the firmware uses; the breakout runs from 3.3 V")
