#!/bin/sh
# Regenerate everything from design.py (run from the board's folder, in Git Bash)
set -e
export PYTHONHASHSEED=0      # same routing every time
B="/c/Program Files/KiCad/10.0/bin"; N=YamuraRPMDaughter_T41
python gen/build_sch.py
"$B/kicad-cli.exe" sch export netlist -o gen/out/$N.net $N.kicad_sch
"$B/python.exe" gen/build_pcb.py --footprint
"$B/python.exe" gen/build_pcb.py
"$B/python.exe" gen/route.py
"$B/python.exe" gen/check_board.py
"$B/kicad-cli.exe" sch erc -o gen/out/erc.rpt $N.kicad_sch
"$B/kicad-cli.exe" pcb drc --schematic-parity -o gen/out/drc.rpt $N.kicad_pcb
