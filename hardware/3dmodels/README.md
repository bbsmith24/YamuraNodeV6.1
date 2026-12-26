# 3D stand-ins and STEP files for box design

`../step/YamuraHub_stack.step` is the whole hub: base board, daughter, display, 11 mm standoffs, and
the mated Mini-Fit plugs with their wire-bend room (red). Insert it into Fusion and draw the box
around it. `../step/YamuraBase_T41.step` and `../step/YamuraHubDaughter_T41.step` are the boards alone.

`../step/YamuraHubSB_box.step` is the same for the single-board hub (`YamuraHubSB_T41`), on 5 mm sockets.
The `_LP` and `_flat` stand-ins are its low-profile versions.

KiCad has no 3D models for some parts, so `make_models.py` draws them as plain boxes. They're
envelopes, not accurate models.

| Stand-in | Size from |
|---|---|
| Display MSP4031 | LCD wiki: PCB 108 × 60.88, LCD 94.57 × 60.88 × 2.5, touch glass 1.35 mm. **Glass and active area assumed centred along the length: measure before cutting the window** |
| PTC MF-R110 (F1) | Bourns: 8.9 wide × 14.0 tall × 3.0 mm thick |
| AirLift | Adafruit outline 33.0 × 31.8 mm; ESP32 position estimated |
| Teensy 4.1 | 61 × 17.8 mm outline; USB, SD slot and chip positions estimated |
| CAN module | the zone reserved for it in the base design; **measure yours** |
| Mini-Fit headers | outline from the KiCad footprint; **10 mm height estimated** |
| Mini-Fit plugs and wire bend | **25 mm past the header face, estimated** |

Regenerate, from `hardware/`:
```
python 3dmodels/make_models.py
"C:/Program Files/KiCad/10.0/bin/python.exe" 3dmodels/export_step.py
```
The second command also refreshes the model links in both `.kicad_pcb` files (nothing else in them
changes). Close the boards in KiCad first.
