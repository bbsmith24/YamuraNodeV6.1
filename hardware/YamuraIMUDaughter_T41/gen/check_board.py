"""Independent check of the finished board (not of design.py): walks the copper nets in the .kicad_pcb from
each breakout pin to the Teensy pin the firmware uses. Run with KiCad's python."""
import os, pcbnew
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = pcbnew.LoadBoard(os.path.join(P, "YamuraIMUDaughter_T41.kicad_pcb"))
def net(ref, pin): return next(p.GetNetname() for p in b.FindFootprintByReference(ref).Pads() if p.GetNumber() == str(pin))
def through(ref, n):
    a = [net(ref, 1), net(ref, 2)]; assert n in a, (ref, n, a); a.remove(n); return a[0]
def free(ref, pin): return net(ref, pin) == "" or net(ref, pin).startswith("unconnected")
def teensy(t): return net("J1", t + 7)
VIN, V3O, GND, SCL, SDA, DO, CS, I1, I2 = range(1, 10)
assert net("A1", SDA) == teensy(18) and net("A1", SCL) == teensy(19) and net("A1", I1) == teensy(2)
assert net("J1", 47) == net("J1", 48) == "+3V3" and through("R1", net("A1", VIN)) == "+3V3"      # never 5 V
assert through("R2", teensy(19)) == "+3V3" and through("R3", teensy(18)) == "+3V3"
for c in ("C1", "C2"): assert through(c, net("A1", VIN)) == "GND"
assert all(net(*x) == "GND" for x in (("A1", GND), ("A1", 14), ("J1", 2), ("J1", 3), ("J1", 6), ("J1", 49), ("J1", 50)))
for x in [("A1", n) for n in (V3O, DO, CS, I2, 10, 11, 12, 13)] + [("J1", 1), ("J1", 4), ("J1", 5)]:
    assert net(*x).startswith("unconnected") or net(*x) == "", x
assert free("J1", 13 + 7) and b.FindFootprintByReference("D1") is None      # no status LED
# the pad positions put the breakout's printed axes where the board's arrows point: X along the 9-pin row, Y from it to the 5-pin row
pos = {p.GetNumber(): p.GetPosition() for p in b.FindFootprintByReference("A1").Pads() if p.GetNumber()}
assert pos["9"].x > pos["1"].x and pos["9"].y == pos["1"].y and pos["10"].y < pos["1"].y
print("IMU daughter OK: every connection goes to the pin the firmware uses; the breakout runs from 3.3 V; axes match")
