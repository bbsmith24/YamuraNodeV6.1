"""Reads the finished drawings back and compares every printed pin with the KiCad schematic netlists.
   python check.py <folder with the .xml netlists> <pinouts.html>"""
import sys, os, re, html, xml.etree.ElementTree as ET
text = open(sys.argv[2], encoding="utf-8").read(); bad = n = 0
for name in sorted(set(re.findall(r'data-board="(\w+)"', text))):
    part = "".join(re.findall(rf'<section[^>]*data-board="{name}">(.*?)</section>', text, re.S))
    drawn = {}
    for r, p, net in re.findall(r'data-pin="([^|]+)\|([^|]+)\|([^"]*)"', part):
        net = html.unescape(net)
        if drawn.setdefault((r, p), net) != net: bad += 1; print(name, "drawn two ways", r, p)
    want = {}
    for e in ET.parse(os.path.join(sys.argv[1], name + ".xml")).getroot().iter("net"):
        v = e.get("name").lstrip("/")
        for k in e.iter("node"): want[(k.get("ref"), k.get("pin"))] = "" if v.startswith("unconnected") else v
    want = {k: v for k, v in want.items() if k[0][0] != "H" and k[1] != "SH"}
    for k in sorted(set(want) | set(drawn)):
        if want.get(k, "" if k not in want else None) != drawn.get(k): bad += 1; print(name, k, "schematic", want.get(k), "drawn", drawn.get(k))
    n += len(drawn); print(f"{name}: {len(drawn)} pins drawn, {len(want)} in the schematic")
print(n, "pins,", bad, "differences")
