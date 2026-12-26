"""Independent check of the finished board (not of design.py): walks each port's copper nets in the
.kicad_pcb from the sensor connector to the Teensy pin, and prints the range arithmetic.
Run with KiCad's python."""
import os, pcbnew
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = pcbnew.LoadBoard(os.path.join(P, "YamuraADDaughter_T41.kicad_pcb"))
def net(ref, pin): return next(p.GetNetname() for p in b.FindFootprintByReference(ref).Pads() if p.GetNumber() == str(pin))
def pair(ref): return {net(ref, 1), net(ref, 2)}
def val(ref): return b.FindFootprintByReference(ref).GetValue()
SEC = {0: ("U1", 12, 13, 14), 1: ("U1", 10, 9, 8), 4: ("U1", 3, 2, 1), 5: ("U1", 5, 6, 7),
       2: ("U2", 12, 13, 14), 3: ("U2", 10, 9, 8), 6: ("U2", 3, 2, 1), 7: ("U2", 5, 6, 7)}
for u in ("U1", "U2"): assert net(u, 4) == "+3V3" and net(u, 11) == "GND"
assert [net("J1", p) for p in (1, 4, 5, 47, 48, 2, 3, 6, 49, 50)] == ["+12V", "+5V", "+5V", "+3V3", "+3V3"] + ["GND"] * 5
seen = set()
for n in range(8):
    vs, sig, gnd = (net("J1%d" % n, p) for p in (1, 2, 3)); assert gnd == "GND"
    rail, out, r12, r5 = (net("JP1%d" % n, p) for p in (1, 2, 3, 4))
    assert (rail, r12, r5) == ("+3V3", "+12V", "+5V") and pair("F%d" % n) == {vs, out}
    da, sns, db = (net("JP2%d" % n, p) for p in (1, 2, 3))
    assert pair("R1%d1" % n) == {sig, sns} and pair("R1%d2" % n) == {da, "GND"} and pair("R1%d3" % n) == {db, "GND"}
    assert pair("C1%d1" % n) == {sns, "GND"}
    pu = (pair("JP3%d" % n) - {sig}).pop(); assert sig in pair("JP3%d" % n) and pair("R1%d5" % n) == {pu, "+3V3"}
    u, p, m, o = SEC[n]; assert net(u, p) == sns and net(u, m) == net(u, o)
    ad = net("J1", 21 + n)                       # Teensy pin 14 + n = header pin 21 + n
    assert pair("R1%d4" % n) == {net(u, o), ad}
    assert [val("R1%d%d" % (n, k)) for k in (1, 2, 3, 4, 5)] == ["100k 1%", "150k 1%", "24k 1%", "1k", "4.7k"]
    here = {vs, sig, out, da, sns, db, pu, net(u, o), ad}; assert len(here) == 9 and not here & seen; seen |= here
print("8 ports OK: every connection as intended, no net shared between ports")
for name, low in (("none", None), ("5V", 150e3), ("12V", 24e3)):
    k = 1 if low is None else low / (low + 100e3)
    kmax = 1 if low is None else low * 1.01 / (low * 1.01 + 99e3)
    print("range %-4s x%.4f  full scale %.2f V (worst case with 1%% parts %.2f V)  multiply by %.4f" % (name, k, 3.3 / k, 3.3 / kmax, 1 / k))
print("input current with 16 V and no range jumper: %.2f mA" % ((16 - 3.6) / 100))
