# 3D stand-ins and STEP files for box design

`../step/YamuraHub_stack.step` is the whole hub: base board, daughter, display, 11 mm and 5 mm standoffs, and
DB9 cable plugs. Insert it into Fusion and draw the box
around it. `../step/YamuraBase_T41.step` and `../step/YamuraHubDaughter_T41.step` are the boards alone.

`../step/YamuraHubSB_box.step` is the same for the single-board hub (`YamuraHubSB_T41`), on 5 mm sockets.
The `_LP` and `_flat` stand-ins are its low-profile versions.

KiCad has no 3D models for some parts, so `make_models.py` draws them as plain boxes. They're
envelopes, not accurate models.

| Stand-in | Size from |
|---|---|
| Display MSP4031 | LCD wiki: PCB 108 × 60.88, LCD 94.57 × 60.88 × 2.5, touch glass 1.35 mm. **Glass and active area assumed centred along the length: measure before cutting the window** |
| PTC MF-R110 (F1) | Bourns: 8.9 wide × 14.0 long × 3.0 mm thick, folded flat (hub only) |
| Rocker switch (KCD11 type) | About 10.5 × 15 × 18 mm deep from shop listings; cut-out not confirmed (hub only) |
| Tactile switch, 11.5 mm | 6 × 6 mm body, standard 3.5 mm base height and plunger (hub only) |
| AirLift | Adafruit outline 33.0 × 31.8 mm; ESP32 position estimated |
| Teensy 4.1 | 61 × 17.8 mm outline; USB, SD slot and chip positions estimated |
| CAN module | the zone reserved for it in the base design; **measure yours** |
| Micro-Fit header (A/D board) | outline from the KiCad footprint; **7 mm height estimated** |
| DB9 cable plug | 32 × 15 × 40 mm outside a 2 mm box wall, **estimated**; the DB9 itself is KiCad's model |

Regenerate, from `hardware/`:
```
python 3dmodels/make_models.py
"C:/Program Files/KiCad/10.0/bin/python.exe" 3dmodels/export_step.py
```
The second command also refreshes the model links in both `.kicad_pcb` files (nothing else in them
changes). Close the boards in KiCad first.
