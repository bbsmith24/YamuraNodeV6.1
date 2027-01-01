"""Independent check of the finished board (not of design.py): walks the copper nets in the .kicad_pcb from
the connectors to the Teensy pins the firmware uses. Run with KiCad's python."""
import os, pcbnew
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = pcbnew.LoadBoard(os.path.join(P, "YamuraRPMDaughter_T41.kicad_pcb"))
def net(ref, pin): return next(p.GetNetname() for p in b.FindFootprintByReference(ref).Pads() if p.GetNumber() == str(pin))
def through(ref, n):
    a = [net(ref, 1), net(ref, 2)]; assert n in a, (ref, n, a); a.remove(n); return a[0]
def val(ref): return b.FindFootprintByReference(ref).GetValue()
def teensy(t): return net("J1", t + 7)
def free(ref, pin): return net(ref, pin) == "" or net(ref, pin).startswith("unconnected")
assert [net("J1", p) for p in (1, 47, 48)] == ["+12V", "+3V3", "+3V3"] and all(net("J1", p) == "GND" for p in (2, 3, 6, 49, 50))
# tach: 2N7000 1 S, 2 G, 3 D; H11L1 1 anode, 2 cathode, 4 output, 5 GND, 6 VCC
gate = through("R1", net("J10", 2)); assert val("R1") == "100k" and gate == net("Q1", 2) and net("J10", 3) == "GND" and free("J10", 1)
assert through("R2", gate) == "GND" and through("C1", gate) == "GND" and net("D2", 1) == gate and net("D2", 2) == "GND"
assert net("Q1", 1) == "GND" and net("Q1", 3) == net("U1", 2) and through("R3", net("U1", 1)) == "+12V"
assert net("U1", 5) == "GND" and net("U1", 6) == "+3V3" and through("C2", "+3V3") == "GND"
assert through("R4", net("U1", 4)) == "+3V3" and through("R5", net("U1", 4)) == teensy(5)
# shift light: BC337 1 C, 2 B, 3 E
assert through("F1", net("J11", 1)) == "+12V" and net("Q2", 1) == net("J11", 2) and net("Q2", 3) == "GND"
assert through("R6", teensy(9)) == net("Q2", 2) and through("R7", net("Q2", 2)) == "GND"
assert net("D3", 1) == net("J11", 1) and net("D3", 2) == net("J11", 2)
assert free("J1", 13 + 7) and b.FindFootprintByReference("D1") is None      # no status LED
print("RPM daughter OK: tach goes through the buffer and opto to Teensy 5, the shift light hangs off Teensy 9")
