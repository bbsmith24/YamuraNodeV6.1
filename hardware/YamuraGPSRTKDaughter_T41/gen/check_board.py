"""Independent check of the finished board (not of design.py): walks the copper nets in the .kicad_pcb from
each module pin to the Teensy pin the firmware uses. Run with KiCad's python."""
import os, pcbnew
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = pcbnew.LoadBoard(os.path.join(P, "YamuraGPSRTKDaughter_T41.kicad_pcb"))
def net(ref, pin): return next(p.GetNetname() for p in b.FindFootprintByReference(ref).Pads() if p.GetNumber() == str(pin))
def through(ref, n):
    a = [net(ref, 1), net(ref, 2)]; assert n in a, (ref, n, a); a.remove(n); return a[0]
def teensy(t): return net("J1", t + 7)
GPS = {n: i + 1 for i, n in enumerate(["GND", "3V3", "SDA", "SCL", "FENCE", "RTK", "PPS", "RST", "SAFE", "INT", "GND2", "5V", "3V3b", "TX2", "RX2"])}
XIAO = {"D3": 4, "D4": 5, "D5": 6, "D10": 11, "3V3": 12, "GND": 13, "5V": 14}
assert net("A1", GPS["SDA"]) == teensy(18) and net("A1", GPS["SCL"]) == teensy(19)
assert through("R1", net("A2", XIAO["D3"])) == net("A1", GPS["RX2"])          # RTCM to the F9P
assert through("R2", net("A1", GPS["TX2"])) == net("A2", XIAO["D4"])          # GGA to the ESP32
assert through("R3", net("A2", XIAO["D5"])) == teensy(7)                      # link to the Teensy's RX2
assert through("R4", teensy(8)) == net("A2", XIAO["D10"])                     # link from the Teensy's TX2
assert through("R5", net("A1", GPS["PPS"])) == teensy(9)
for d, mod, pin in (("D1", "A2", XIAO["5V"]), ("D2", "A1", GPS["5V"])):       # pad 1 = cathode, at the module
    assert net(d, 1) == net(mod, pin) and net(d, 2) == net("J1", 4) == net("J1", 5) == "+5V" and net(d, 1) != "+5V"
assert all(net(*x) == "GND" for x in (("A1", 1), ("A1", 11), ("A2", XIAO["GND"]), ("J1", 2), ("J1", 3), ("J1", 6), ("J1", 49), ("J1", 50)))
for x in (("A1", 2), ("A1", 13), ("A2", XIAO["3V3"]), ("J1", 1), ("J1", 47), ("J1", 48)): assert net(*x).startswith("unconnected") or net(*x) == "", x
for led, r, t in (("D3", "R6", 13), ("D4", "R7", 22)): assert through(r, teensy(t)) == net(led, 2) and net(led, 1) == "GND"
print("GPS-RTK daughter OK: every connection goes to the pin the firmware uses; no module's 3.3 V output is tied to a rail")
