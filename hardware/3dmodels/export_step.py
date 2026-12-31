"""Attach the stand-in 3D models to the boards and export STEP files for box design.
Run with KiCad's python, after make_models.py:
    "C:/Program Files/KiCad/10.0/bin/python.exe" 3dmodels/export_step.py [board name ...]   (default: all)

Writes, in hardware/step/:
    YamuraBase_T41.step                               the base board with its parts
    YamuraADDaughter_T41.step                         the A/D node's daughter with its parts
    YamuraGPSRTKDaughter_T41.step                     the GPS-RTK node's daughter with its modules
    YamuraIMUDaughter_T41.step                        the IMU node's daughter with its breakout
    YamuraGPSDaughter_T41.step                        the GPS node's daughter with its breakout
    YamuraSpeedDaughter_T41.step                      the wheel speed node's daughter with its parts
    YamuraRPMDaughter_T41.step                        the RPM node's daughter with its parts
    YamuraHubSB_T41.step                              the single-board hub with its parts and display
    YamuraHubSB_box.step                              the same + display standoffs and plugs (for the box)
Origin of all: the board's top-left corner z = 0 at the board's back.

Only the 3D model links in the .kicad_pcb files change; copper, holes and silkscreen don't. Each
board's build_pcb.py calls attach() too, so a rebuild keeps the models.
"""
import os, subprocess, sys
import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
OUT = os.path.join(HW, "step")
CLI = "C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"
OURS = "${KIPRJMOD}/../3dmodels/%s.step"
LIB = "${KICAD10_3DMODEL_DIR}/%s.step"
SOCKET24 = LIB % "Connector_PinSocket_2.54mm.3dshapes/PinSocket_1x24_P2.54mm_Vertical"
HEADER50 = LIB % "Connector_PinHeader_2.54mm.3dshapes/PinHeader_2x25_P2.54mm_Vertical"

# board -> ref -> (keep the footprint's own models?, [(file, offset x, y(up), z, rotation x, y, z)])
MODELS = {
    # the CAN module model has pin 1 at the top; the sockets have it at the bottom (chip side up)
    "YamuraBase_T41": {
        "A1": (False, [(SOCKET24, (-7.62, 29.21, 0), (0, 0, 0)), (SOCKET24, (7.62, 29.21, 0), (0, 0, 0)),
                       (OURS % "Teensy41_board", (0, 0, 0), (0, 0, 0))]),
        "A2": (True, [(OURS % "CANModule_VP230", (0, -12.7, 0), (0, 0, 180))]),
    },
    "YamuraADDaughter_T41": {
        # J1 is a front footprint but its header is on the underside: turned over about y
        "J1": (False, [(HEADER50, (84.77, -3.81, -1.6), (0, 180, 0))]),
        **{"J1%d" % n: (False, [(OURS % "MicroFit_43650_3", (0, 0, 0), (0, 0, 0))]) for n in range(8)},
    },
    "YamuraGPSRTKDaughter_T41": {
        "J1": (False, [(HEADER50, (84.77, -3.81, -1.6), (0, 180, 0))]),
        "A1": (False, [(OURS % "GPS_RTK_SMA", (0, 0, 0), (0, 0, 0))]),
        "A2": (False, [(OURS % "XIAO", (0, 0, 0), (0, 0, 0))]),
    },
    "YamuraIMUDaughter_T41": {
        "J1": (False, [(HEADER50, (84.77, -3.81, -1.6), (0, 180, 0))]),
        "A1": (False, [(OURS % "IMU_4502", (0, 0, 0), (0, 0, 0))]),
    },
    "YamuraGPSDaughter_T41": {
        "J1": (False, [(HEADER50, (84.77, -3.81, -1.6), (0, 180, 0))]),
        "A1": (False, [(OURS % "GPS_15193", (0, 0, 0), (0, 0, 0))]),
    },
    "YamuraSpeedDaughter_T41": {
        "J1": (False, [(HEADER50, (84.77, -3.81, -1.6), (0, 180, 0))]),
        **{"J1%d" % n: (False, [(OURS % "MicroFit_43650_3", (0, 0, 0), (0, 0, 0))]) for n in range(4)},
    },
    "YamuraRPMDaughter_T41": {
        "J1": (False, [(HEADER50, (84.77, -3.81, -1.6), (0, 180, 0))]),
        "J10": (False, [(OURS % "MicroFit_43650_3", (0, 0, 0), (0, 0, 0))]),
        "J11": (False, [(OURS % "MicroFit_43650_2", (0, 0, 0), (0, 0, 0))]),
    },
    "YamuraHubSB_T41": {
        "A1": (False, [(OURS % "Teensy41_LP", (0, 0, 0), (0, 0, 0))]),
        "A2": (False, [(OURS % "CANModule_VP230_LP", (0, -12.7, 0), (0, 0, 180))]),
        "A3": (False, [(OURS % "AirLift_4201_LP", (0, 0, 0), (0, 0, 0))]),
        # the model was drawn for a header with pin 1 at the bottom; J2 has it at the top since rev M
        "J2": (False, [(OURS % "Display_MSP4031_soldered", (0, -33.02, 0), (0, 0, 180))]),
        "F1": (False, [(OURS % "PTC_MF-R110_flat", (0, 0, 0), (0, 0, 0))]),
        # LEDs stand 4 mm off the board so their domes reach through the lid
        **{r: (False, [(LIB % "LED_THT.3dshapes/LED_D5.0mm", (0, 0, 4), (0, 0, 0))]) for r in ("D3", "D4")},
    },
}


def add_model(fp, path, off, rot):
    m = pcbnew.FP_3DMODEL()
    m.m_Filename = path
    m.m_Offset = pcbnew.VECTOR3D(*map(float, off))
    m.m_Rotation = pcbnew.VECTOR3D(*map(float, rot))
    m.m_Scale = pcbnew.VECTOR3D(1., 1., 1.)
    fp.Models().push_back(m)


def attach(board, name):
    for ref, (keep, models) in MODELS[name].items():
        fp = board.FindFootprintByReference(ref)
        own = [(m.m_Filename, (m.m_Offset.x, m.m_Offset.y, m.m_Offset.z), (m.m_Rotation.x, m.m_Rotation.y, m.m_Rotation.z))
               for m in fp.Models() if keep and "/../3dmodels/" not in m.m_Filename]
        fp.Models().clear()
        for m in own + models:
            add_model(fp, *m)


def export(pcb, step):
    r = subprocess.run([CLI, "pcb", "export", "step", "-f", "--subst-models", "--user-origin", "0x0mm", "-o", step, pcb],
                       capture_output=True, text=True)
    bad = [l for l in (r.stdout + r.stderr).splitlines() if "Could not" in l or "not found" in l.lower() or "rror" in l]
    if r.returncode or bad: raise SystemExit("\n".join(bad) or r.stdout + r.stderr)
    print("wrote", os.path.relpath(step, HW), os.path.getsize(step) // 1024, "KB")


def temp_copy(name, extra):
    """A scratch board (gen/out, not committed) with extra models, for the box export."""
    proj = os.path.join(HW, name)
    board = pcbnew.LoadBoard(os.path.join(proj, name + ".kicad_pcb"))
    extra(board)
    for fp in board.GetFootprints():      # ${KIPRJMOD} would point at the scratch folder
        ms = [(m.m_Filename.replace("${KIPRJMOD}", proj.replace("\\", "/")), (m.m_Offset.x, m.m_Offset.y, m.m_Offset.z),
               (m.m_Rotation.x, m.m_Rotation.y, m.m_Rotation.z)) for m in fp.Models()]
        fp.Models().clear()
        for m in ms: add_model(fp, *m)
    path = os.path.join(proj, "gen", "out", name + "_box.kicad_pcb")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    pcbnew.SaveBoard(path, board)
    return path


def main():
    os.makedirs(OUT, exist_ok=True)
    names = sys.argv[1:] or list(MODELS)
    for name in names:
        pcb = os.path.join(HW, name, name + ".kicad_pcb")
        board = pcbnew.LoadBoard(pcb)
        attach(board, name)
        pcbnew.SaveBoard(pcb, board)
        export(pcb, os.path.join(OUT, name + ".step"))

    def box_parts(board):
        for ref in ("J3", "J4"):
            add_model(board.FindFootprintByReference(ref), OURS % "DB9_plug", (0, 0, 0), (0, 0, 0))
        for i in range(4):
            add_model(board.FindFootprintByReference("H%d" % (i + 1)), OURS % "Standoff_5mm", (0, 0, 0), (0, 0, 0))
    if "YamuraHubSB_T41" in names:
        export(temp_copy("YamuraHubSB_T41", box_parts), os.path.join(OUT, "YamuraHubSB_box.step"))


if __name__ == "__main__":
    main()
