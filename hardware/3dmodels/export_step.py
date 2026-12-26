"""Attach the stand-in 3D models to the boards and export STEP files for box design.
Run with KiCad's python, after make_models.py:
    "C:/Program Files/KiCad/10.0/bin/python.exe" 3dmodels/export_step.py [board name ...]   (default: all)

Writes, in hardware/step/:
    YamuraBase_T41.step, YamuraHubDaughter_T41.step   each board with its parts
    YamuraHub_stack.step                              base + daughter + display + standoffs + plugs
    YamuraADDaughter_T41.step                         the A/D node's daughter with its parts
    YamuraHubSB_T41.step                              the single-board hub with its parts and display
    YamuraHubSB_box.step                              the same + display standoffs and plugs (for the box)
Origin of all: the board's top-left corner (the stack: the daughter's), z = 0 at the board's back.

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
    "YamuraBase_T41": {
        "A1": (False, [(SOCKET24, (-7.62, 29.21, 0), (0, 0, 0)), (SOCKET24, (7.62, 29.21, 0), (0, 0, 0)),
                       (OURS % "Teensy41_board", (0, 0, 0), (0, 0, 0))]),
        "A2": (True, [(OURS % "CANModule_VP230", (0, 0, 0), (0, 0, 0))]),
        "J1": (False, [(OURS % "MiniFit_5569_2", (0, 0, 0), (0, 0, 0))]),
        "J3": (False, [(OURS % "MiniFit_5569_4", (0, 0, 0), (0, 0, 0))]),
        "J4": (False, [(OURS % "MiniFit_5569_4", (0, 0, 0), (0, 0, 0))]),
        "F1": (False, [(OURS % "PTC_MF-R110", (0, 0, 0), (0, 0, 0))]),
    },
    "YamuraHubDaughter_T41": {
        # J1 is a front footprint but its header is on the underside: turned over about y
        "J1": (False, [(HEADER50, (84.27, -3.81, -1.6), (0, 180, 0))]),
        "J2": (True, [(OURS % "Display_MSP4031", (0, 0, 0), (0, 0, 0))]),
        "A1": (True, [(OURS % "AirLift_4201", (0, 0, 0), (0, 0, 0))]),
    },
    "YamuraADDaughter_T41": {
        "J1": (False, [(HEADER50, (84.27, -3.81, -1.6), (0, 180, 0))]),
    },
    "YamuraHubSB_T41": {
        "A1": (False, [(OURS % "Teensy41_LP", (0, 0, 0), (0, 0, 0))]),
        "A2": (False, [(OURS % "CANModule_VP230_LP", (0, 0, 0), (0, 0, 0))]),
        "A3": (False, [(OURS % "AirLift_4201_LP", (0, 0, 0), (0, 0, 0))]),
        "J1": (False, [(OURS % "MiniFit_5569_2", (0, 0, 0), (0, 0, 0))]),
        "J2": (False, [(OURS % "Display_MSP4031_LP", (0, 0, 0), (0, 0, 0))]),
        "J3": (False, [(OURS % "MiniFit_5569_4", (0, 0, 0), (0, 0, 0))]),
        "J4": (False, [(OURS % "MiniFit_5569_4", (0, 0, 0), (0, 0, 0))]),
        "F1": (False, [(OURS % "PTC_MF-R110_flat", (0, 0, 0), (0, 0, 0))]),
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
    """A scratch board (gen/out, not committed) with extra models, for the stack export."""
    proj = os.path.join(HW, name)
    board = pcbnew.LoadBoard(os.path.join(proj, name + ".kicad_pcb"))
    extra(board)
    for fp in board.GetFootprints():      # ${KIPRJMOD} would point at the scratch folder
        ms = [(m.m_Filename.replace("${KIPRJMOD}", proj.replace("\\", "/")), (m.m_Offset.x, m.m_Offset.y, m.m_Offset.z),
               (m.m_Rotation.x, m.m_Rotation.y, m.m_Rotation.z)) for m in fp.Models()]
        fp.Models().clear()
        for m in ms: add_model(fp, *m)
    path = os.path.join(proj, "gen", "out", name + "_stack.kicad_pcb")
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

    def plugs(board):
        for ref, n in (("J1", 2), ("J3", 4), ("J4", 4)):
            add_model(board.FindFootprintByReference(ref), OURS % ("MiniFit_plug_%d" % n), (0, 0, 0), (0, 0, 0))

    def display_standoffs(board):
        plugs(board)
        for i in range(4):
            add_model(board.FindFootprintByReference("H%d" % (i + 1)), OURS % "Standoff_7mm5", (0, 0, 0), (0, 0, 0))
    if "YamuraHubSB_T41" in names:
        export(temp_copy("YamuraHubSB_T41", display_standoffs), os.path.join(OUT, "YamuraHubSB_box.step"))
    if not {"YamuraBase_T41", "YamuraHubDaughter_T41"} & set(names): return
    base = os.path.join(HW, "YamuraBase_T41", "gen", "out", "base_for_stack.step")
    export(temp_copy("YamuraBase_T41", plugs), base)

    def stack(board):
        j1 = board.FindFootprintByReference("J1")       # origin = the base's top-left corner, front side
        T = board.GetDesignSettings().GetBoardThickness() / 1e6
        add_model(j1, base.replace("\\", "/"), (0, 0, -T - 11.0 - T), (0, 0, 0))
        for p in j1.Pads():
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                x = (p.GetPosition().x - j1.GetPosition().x) / 1e6
                y = (p.GetPosition().y - j1.GetPosition().y) / 1e6
                for z in (0, -T - 11.0):                # daughter to display, base to daughter
                    add_model(j1, OURS % "Standoff_11mm", (x, -y, z), (0, 0, 0))
    export(temp_copy("YamuraHubDaughter_T41", stack), os.path.join(OUT, "YamuraHub_stack.step"))


if __name__ == "__main__":
    main()
