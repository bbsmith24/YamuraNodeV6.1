# 3D stand-ins and STEP files for box design

`../step/YamuraHubSB_box.step` is the whole hub: the single-board hub (`YamuraHubSB_T41`) with its display, 5 mm
standoffs and DB9 cable plugs. Insert it into Fusion and draw the box around it. The other files in `../step/` are
the boards alone. The `_LP` and `_flat` stand-ins are low-profile versions for the hub.

KiCad has no 3D models for some parts, so `make_models.py` draws them as plain boxes. They're
envelopes, not accurate models.

| Stand-in | Size from |
|---|---|
| Display MSP4031 | LCD wiki: PCB 108 × 60.88, LCD 94.57 × 60.88 × 2.5, touch glass 1.35 mm. **Glass and active area assumed centred along the length: measure before cutting the window** |
| PTC MF-R110 (F1) | Bourns: 8.9 wide × 14.0 long × 3.0 mm thick, folded flat (hub only) |
| AirLift | Adafruit outline 33.0 × 31.8 mm; ESP32 position estimated |
| Teensy 4.1 | 61 × 17.8 mm outline; USB, SD slot and chip positions estimated |
| GPS-RTK-SMA breakout | SparkFun drawing: 43.18 mm square, pins and antenna connector; **part heights estimated** |
| Adafruit 4502 IMU | Adafruit board file: 25.4 × 17.78 mm; **part heights estimated** |
| GPS-15193 (ZOE-M8Q) | SparkFun board file: 25.4 mm square; **part heights estimated** |
| XIAO | KiCad footprint: 21 × 17.8 mm, USB; **heights estimated** |
| CAN module | the zone reserved for it in the base design; **measure yours** |
| Micro-Fit headers (A/D, wheel speed and RPM boards) | outline from the KiCad footprint; **7 mm height estimated** |
| DB9 cable plug | 32 × 15 × 40 mm outside a 2 mm box wall, **estimated**; the DB9 itself is KiCad's model |

Regenerate, from `hardware/`:
```
python 3dmodels/make_models.py
"C:/Program Files/KiCad/10.0/bin/python.exe" 3dmodels/export_step.py
```
The second command also refreshes the model links in the `.kicad_pcb` files (nothing else in them
changes). Close the boards in KiCad first.
